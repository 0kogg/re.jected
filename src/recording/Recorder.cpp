#include "rejected/recording/Recorder.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string_view>
#include <system_error>
#include <utility>

#ifdef REJECTED_HAVE_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/error.h>
#include <libavutil/hwcontext.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}
#include <thread>
#endif

namespace rejected::recording {
namespace {

namespace fs = std::filesystem;
using core::PixelFormat;

#ifndef REJECTED_HAVE_FFMPEG
constexpr auto missingFfmpeg =
    "This build has no FFmpeg recording support. Install the FFmpeg development libraries and rebuild.";
#endif

bool fail(std::string* error, std::string message) {
    if (error) {
        *error = std::move(message);
    }
    return false;
}

bool validFrame(const core::VideoFrame& frame) {
    if (frame.width < 1 || frame.height < 1 || frame.stride < 1) {
        return false;
    }
    const auto width = static_cast<std::size_t>(frame.width);
    const auto height = static_cast<std::size_t>(frame.height);
    const auto stride = static_cast<std::size_t>(frame.stride);
    std::size_t rows = height;
    switch (frame.format) {
    case PixelFormat::YUY2:
        if (width % 2 != 0 || stride / 2 < width) {
            return false;
        }
        break;
    case PixelFormat::NV12:
        if (stride < width + width % 2) {
            return false;
        }
        rows += height / 2 + height % 2;
        break;
    case PixelFormat::RGBA:
    case PixelFormat::BGRA:
        if (stride / 4 < width) {
            return false;
        }
        break;
    default:
        return false;
    }
    return frame.payload.size() / stride >= rows;
}

std::FILE* createFile(const fs::path& path) {
#ifdef _WIN32
    return ::_wfopen(path.c_str(), L"wbx");
#else
    return std::fopen(path.c_str(), "wbx");
#endif
}

void discard(const fs::path& path) {
    std::error_code ignored;
    fs::remove(path, ignored);
}

bool writeNewFile(const fs::path& path, const std::uint8_t* data, std::size_t size, std::string* error) {
    auto* file = createFile(path);
    if (!file) {
        return fail(error, "Could not create screenshot: " + std::error_code(errno, std::generic_category()).message());
    }
    const bool written = std::fwrite(data, 1, size, file) == size;
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed) {
        discard(path);
        return fail(error, "Could not write screenshot.");
    }
    return true;
}

#ifdef REJECTED_HAVE_FFMPEG

template <typename T, void (*Free)(T**)>
struct AvDeleter {
    void operator()(T* value) const { Free(&value); }
};

using CodecPtr = std::unique_ptr<AVCodecContext, AvDeleter<AVCodecContext, avcodec_free_context>>;
using FramePtr = std::unique_ptr<AVFrame, AvDeleter<AVFrame, av_frame_free>>;
using PacketPtr = std::unique_ptr<AVPacket, AvDeleter<AVPacket, av_packet_free>>;
using BufferPtr = std::unique_ptr<AVBufferRef, AvDeleter<AVBufferRef, av_buffer_unref>>;
using InputPtr = std::unique_ptr<AVFormatContext, AvDeleter<AVFormatContext, avformat_close_input>>;
using ScalerPtr = std::unique_ptr<SwsContext, decltype(&sws_freeContext)>;
using ResamplerPtr = std::unique_ptr<SwrContext, AvDeleter<SwrContext, swr_free>>;
using FifoPtr = std::unique_ptr<AVAudioFifo, decltype(&av_audio_fifo_free)>;

struct OutputDeleter {
    void operator()(AVFormatContext* context) const {
        if (context->pb) {
            avio_closep(&context->pb);
        }
        avformat_free_context(context);
    }
};

using OutputPtr = std::unique_ptr<AVFormatContext, OutputDeleter>;

struct Dictionary {
    AVDictionary* values{};
    ~Dictionary() { av_dict_free(&values); }
};

constexpr AVRational nanoseconds{1, 1'000'000'000};

std::string ffmpegError(std::string_view context, int code) {
    std::array<char, AV_ERROR_MAX_STRING_SIZE> description{};
    av_strerror(code, description.data(), description.size());
    return std::string(context) + ": " + description.data();
}

std::string utf8Path(const fs::path& path) {
    const auto value = path.u8string();
    return {value.begin(), value.end()};
}

const char* muxerName(Container container) {
    return container == Container::MKV ? "matroska" : "mp4";
}

const char* extension(Container container) {
    return container == Container::MKV ? ".mkv" : ".mp4";
}

bool isStreamUrl(std::string_view url) {
    return url.rfind("rtmp://", 0) == 0 || url.rfind("rtmps://", 0) == 0 || url.rfind("srt://", 0) == 0;
}

const char* streamMuxerName(std::string_view url) {
    return url.rfind("srt://", 0) == 0 ? "mpegts" : "flv";
}

OutputPtr makeOutput(Container container, const fs::path& path, std::string* error) {
    AVFormatContext* context = nullptr;
    const auto url = utf8Path(path);
    const int result = avformat_alloc_output_context2(&context, nullptr, muxerName(container), url.c_str());
    if (result < 0) {
        fail(error, ffmpegError("Could not open the container format", result));
    }
    return OutputPtr(context);
}

OutputPtr makeStreamOutput(const std::string& streamUrl, std::string* error) {
    avformat_network_init();
    AVFormatContext* context = nullptr;
    const int result = avformat_alloc_output_context2(
        &context, nullptr, streamMuxerName(streamUrl), streamUrl.c_str());
    if (result < 0) {
        fail(error, ffmpegError("Could not initialize the stream muxer", result));
    }
    return OutputPtr(context);
}

bool openStreamOutput(AVFormatContext& output, const std::string& streamUrl,
                      AVDictionary** muxOptions, std::string* error) {
    Dictionary ioOptions;
    av_dict_set(&ioOptions.values, "rw_timeout", "5000000", 0);
    if (streamUrl.rfind("srt://", 0) == 0) {
        av_dict_set(&ioOptions.values, "timeout", "5000000", 0);
    }

    int result = avio_open2(&output.pb, output.url, AVIO_FLAG_WRITE, nullptr, &ioOptions.values);
    if (result >= 0) {
        result = avformat_write_header(&output, muxOptions);
    }
    if (result >= 0 && output.pb) {
        avio_flush(output.pb);
        result = output.pb->error;
    }
    if (result < 0) {
        if (output.pb) {
            avio_closep(&output.pb);
        }
        return fail(error, ffmpegError("Could not connect to ingest server", result));
    }
    return true;
}

bool openOutput(AVFormatContext& output, const fs::path& path, AVDictionary** options, std::string* error) {
    auto* reserved = createFile(path);
    if (!reserved) {
        return fail(error, "Could not create output: " + std::error_code(errno, std::generic_category()).message());
    }
    const int closeResult = std::fclose(reserved);
    if (closeResult != 0) {
        discard(path);
        return fail(error, "Could not reserve the output file.");
    }

    int result = avio_open(&output.pb, output.url, AVIO_FLAG_WRITE);
    if (result >= 0) {
        result = avformat_write_header(&output, options);
    }
    if (result >= 0) {
        avio_flush(output.pb);
        result = output.pb->error;
    }
    if (result < 0) {
        if (output.pb) {
            avio_closep(&output.pb);
        }
        discard(path);
        return fail(error, ffmpegError("Could not write the container header", result));
    }
    return true;
}

int finishOutput(AVFormatContext& output) {
    const int trailer = av_write_trailer(&output);
    const int close = avio_closep(&output.pb);
    return trailer < 0 ? trailer : close;
}

AVPixelFormat sourceFormat(PixelFormat format) {
    switch (format) {
    case PixelFormat::YUY2: return AV_PIX_FMT_YUYV422;
    case PixelFormat::NV12: return AV_PIX_FMT_NV12;
    case PixelFormat::BGRA: return AV_PIX_FMT_BGRA;
    case PixelFormat::RGBA: return AV_PIX_FMT_RGBA;
    case PixelFormat::Unknown: return AV_PIX_FMT_NONE;
    }
    return AV_PIX_FMT_NONE;
}

AVPixelFormat losslessFormat(PixelFormat format) {
    switch (format) {
    case PixelFormat::YUY2: return AV_PIX_FMT_YUV422P;
    case PixelFormat::NV12: return AV_PIX_FMT_YUV420P;
    case PixelFormat::BGRA:
    case PixelFormat::RGBA: return AV_PIX_FMT_BGRA;
    case PixelFormat::Unknown: return AV_PIX_FMT_NONE;
    }
    return AV_PIX_FMT_NONE;
}

FramePtr allocateVideoFrame(int width, int height, AVPixelFormat format) {
    FramePtr frame(av_frame_alloc());
    if (frame) {
        frame->width = width;
        frame->height = height;
        frame->format = format;
        if (av_frame_get_buffer(frame.get(), 32) < 0) {
            frame.reset();
        }
    }
    return frame;
}

int convertFrame(SwsContext& scaler, const core::VideoFrame& source, AVFrame& paddedSource,
                 AVFrame& destination) {
    const auto* pixels = source.payload.data();
    std::array<const std::uint8_t*, 4> data{pixels};
    std::array<int, 4> strides{source.stride};
    if (source.format == PixelFormat::NV12) {
        data[1] = pixels + static_cast<std::size_t>(source.stride) * source.height;
        strides[1] = source.stride;
    }
    // libswscale may read past the active pixels. Stage tightly packed input in its
    // own aligned buffer so even the final row has readable padding.
    av_image_copy(paddedSource.data, paddedSource.linesize, data.data(), strides.data(),
                  static_cast<AVPixelFormat>(paddedSource.format), source.width, source.height);
    return sws_scale(&scaler, paddedSource.data, paddedSource.linesize, 0, source.height,
                     destination.data, destination.linesize);
}

ScalerPtr makeThreadedScaler(int srcW, int srcH, AVPixelFormat srcFmt,
                             int dstW, int dstH, AVPixelFormat dstFmt, int flags) {
    SwsContext* ctx = sws_alloc_context();
    if (!ctx) {
        return {nullptr, sws_freeContext};
    }
    const unsigned hwThreads = std::thread::hardware_concurrency();
    const int threads = static_cast<int>(std::clamp(hwThreads ? hwThreads : 4U, 2U, 4U));
    av_opt_set_int(ctx, "srcw", srcW, 0);
    av_opt_set_int(ctx, "srch", srcH, 0);
    av_opt_set_int(ctx, "src_format", static_cast<int>(srcFmt), 0);
    av_opt_set_int(ctx, "dstw", dstW, 0);
    av_opt_set_int(ctx, "dsth", dstH, 0);
    av_opt_set_int(ctx, "dst_format", static_cast<int>(dstFmt), 0);
    av_opt_set_int(ctx, "sws_flags", flags, 0);
    av_opt_set_int(ctx, "threads", threads, 0);
    if (sws_init_context(ctx, nullptr, nullptr) < 0) {
        sws_freeContext(ctx);
        return {sws_getContext(srcW, srcH, srcFmt, dstW, dstH, dstFmt, flags, nullptr, nullptr, nullptr),
                sws_freeContext};
    }
    return {ctx, sws_freeContext};
}

int setVaapiFrames(AVCodecContext& context) {
    AVBufferRef* reference = nullptr;
    int result = av_hwdevice_ctx_create(&reference, AV_HWDEVICE_TYPE_VAAPI, nullptr, nullptr, 0);
    if (result < 0) {
        return result;
    }
    BufferPtr device(reference);
    BufferPtr frames(av_hwframe_ctx_alloc(device.get()));
    if (!frames) {
        return AVERROR(ENOMEM);
    }
    auto* layout = reinterpret_cast<AVHWFramesContext*>(frames->data);
    layout->format = AV_PIX_FMT_VAAPI;
    layout->sw_format = AV_PIX_FMT_NV12;
    layout->width = context.width;
    layout->height = context.height;
    result = av_hwframe_ctx_init(frames.get());
    if (result >= 0) {
        context.hw_frames_ctx = frames.release();
    }
    return result;
}

struct EncoderCandidate {
    const char* name;
    AVPixelFormat pixelFormat;
};

CodecPtr openVideoEncoder(const RecordingOptions& options, bool globalHeader, std::string& error) {
    std::array candidates{
        EncoderCandidate{"h264_nvenc", AV_PIX_FMT_NV12},
        EncoderCandidate{"h264_videotoolbox", AV_PIX_FMT_NV12},
        EncoderCandidate{"h264_vaapi", AV_PIX_FMT_VAAPI},
        EncoderCandidate{"h264_qsv", AV_PIX_FMT_NV12},
        EncoderCandidate{"h264_amf", AV_PIX_FMT_NV12},
        EncoderCandidate{"h264_mf", AV_PIX_FMT_NV12},
        EncoderCandidate{"libx264", AV_PIX_FMT_YUV420P},
        EncoderCandidate{"libopenh264", AV_PIX_FMT_YUV420P},
    };
    if (options.codec == VideoCodec::HEVC) {
        candidates = {{{"hevc_nvenc", AV_PIX_FMT_NV12}, {"hevc_videotoolbox", AV_PIX_FMT_NV12},
                       {"hevc_vaapi", AV_PIX_FMT_VAAPI}, {"hevc_qsv", AV_PIX_FMT_NV12},
                       {"hevc_amf", AV_PIX_FMT_NV12}, {"hevc_mf", AV_PIX_FMT_NV12},
                       {"libx265", AV_PIX_FMT_YUV420P}, {nullptr, AV_PIX_FMT_NONE}}};
    } else if (options.codec == VideoCodec::FFV1) {
        candidates = {};
        candidates[6] = {"ffv1", losslessFormat(options.pixelFormat)};
    }

    const auto fps = av_d2q(options.fps, 100'000);
    for (std::size_t i = options.preferHardware ? 0 : 6; i < candidates.size(); ++i) {
        const auto& candidate = candidates[i];
        if (!candidate.name) {
            continue;
        }
        const auto* codec = avcodec_find_encoder_by_name(candidate.name);
        if (!codec) {
            continue;
        }
        CodecPtr context(avcodec_alloc_context3(codec));
        if (!context) {
            error = "Could not allocate the video encoder.";
            break;
        }
        context->width = options.width;
        context->height = options.height;
        context->time_base = av_inv_q(fps);
        context->framerate = fps;
        context->pix_fmt = candidate.pixelFormat;
        const auto gop = options.streamUrl.empty()
            ? std::max(1, static_cast<int>(std::lround(options.fps)))
            : std::max(1, static_cast<int>(std::lround(options.fps * 2.0)));
        context->gop_size = gop;
        context->max_b_frames = 0;
        if (options.codec != VideoCodec::FFV1) {
            context->bit_rate = static_cast<std::int64_t>(options.bitrateKbps) * 1000;
            if (!options.streamUrl.empty()) {
                context->rc_max_rate = context->bit_rate;
                context->rc_buffer_size = context->bit_rate * 2;
            }
        }
        if (globalHeader) {
            context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        }

        Dictionary parameters;
        const std::string_view name = candidate.name;
        if (name == "libx264" || name == "libx265") {
            av_dict_set(&parameters.values, "preset", "veryfast", 0);
            av_dict_set(&parameters.values, "tune", "zerolatency", 0);
        } else if (name == "h264_vaapi" || name == "hevc_vaapi") {
            av_dict_set(&parameters.values, "async_depth", "4", 0);
        } else if (name == "h264_nvenc" || name == "hevc_nvenc") {
            av_dict_set(&parameters.values, "preset", "p4", 0);
            av_dict_set(&parameters.values, "tune", "ll", 0);
        } else if (name == "h264_qsv" || name == "hevc_qsv") {
            av_dict_set(&parameters.values, "preset", "veryfast", 0);
            av_dict_set(&parameters.values, "async_depth", "4", 0);
        }
        if (context->pix_fmt == AV_PIX_FMT_VAAPI) {
            const int result = setVaapiFrames(*context);
            if (result < 0) {
                error = ffmpegError("VAAPI device or frame allocation failed", result);
                continue;
            }
        }
        const int result = avcodec_open2(context.get(), codec, &parameters.values);
        if (result >= 0) {
            error.clear();
            return context;
        }
        error = ffmpegError("Could not start " + std::string(candidate.name), result);
    }
    if (error.empty()) {
        error = "FFmpeg has no encoder for the selected video codec.";
    }
    return {};
}

CodecPtr openAudioEncoder(const RecordingOptions& options, bool globalHeader, std::string& error) {
    const bool lossless = options.codec == VideoCodec::FFV1;
    const auto* codec = avcodec_find_encoder(lossless ? AV_CODEC_ID_FLAC : AV_CODEC_ID_AAC);
    CodecPtr context(codec ? avcodec_alloc_context3(codec) : nullptr);
    if (!context) {
        error = "Could not allocate the audio encoder.";
        return {};
    }
    context->sample_rate = options.audioSampleRate;
    context->time_base = {1, context->sample_rate};
    context->sample_fmt = lossless ? AV_SAMPLE_FMT_S16 : AV_SAMPLE_FMT_FLTP;
    av_channel_layout_default(&context->ch_layout, options.audioChannels);
    if (!lossless) {
        context->bit_rate = 96'000 * options.audioChannels;
    }
    if (globalHeader) {
        context->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    const int result = avcodec_open2(context.get(), codec, nullptr);
    if (result < 0) {
        error = ffmpegError("Could not start the audio encoder", result);
        return {};
    }
    return context;
}

int addStream(AVFormatContext& output, AVCodecContext& codec, AVStream*& stream) {
    stream = avformat_new_stream(&output, nullptr);
    if (!stream) {
        return AVERROR(ENOMEM);
    }
    stream->time_base = codec.time_base;
    stream->avg_frame_rate = codec.framerate;
    return avcodec_parameters_from_context(stream->codecpar, &codec);
}

#endif

} // namespace

#ifdef REJECTED_HAVE_FFMPEG

struct Recorder::Impl {
    OutputPtr output;
    CodecPtr video;
    CodecPtr audio;
    AVStream* videoStream{};
    AVStream* audioStream{};
    FramePtr videoSource;
    FramePtr videoFrame;
    PacketPtr packet{av_packet_alloc()};
    ScalerPtr scaler{nullptr, sws_freeContext};
    ResamplerPtr resampler;
    FifoPtr audioFifo{nullptr, av_audio_fifo_free};
    std::optional<std::uint64_t> originNs;
    std::int64_t lastVideoPts{AV_NOPTS_VALUE};
    std::int64_t nextAudioPts{AV_NOPTS_VALUE};
    std::int64_t expectedAudioPts{AV_NOPTS_VALUE};
    int inputAudioRate{};
    int inputAudioChannels{};
    std::string fatalError;

    std::int64_t timestamp(std::uint64_t ptsNs, AVRational timeBase) {
        const auto origin = originNs.value_or(ptsNs);
        originNs = origin;
        const auto difference = ptsNs >= origin ? ptsNs - origin : origin - ptsNs;
        const auto elapsed = static_cast<std::int64_t>(
            std::min(difference, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())));
        return av_rescale_q(ptsNs >= origin ? elapsed : -elapsed, nanoseconds, timeBase);
    }

    int encode(AVCodecContext& codec, AVStream& stream, const AVFrame* frame) {
        int result = avcodec_send_frame(&codec, frame);
        if (result < 0) {
            return result;
        }

        while ((result = avcodec_receive_packet(&codec, packet.get())) >= 0) {
            av_packet_rescale_ts(packet.get(), codec.time_base, stream.time_base);
            packet->stream_index = stream.index;
            result = av_interleaved_write_frame(output.get(), packet.get());
            if (result < 0) {
                return result;
            }
        }
        return result == AVERROR(EAGAIN) || result == AVERROR_EOF ? 0 : result;
    }

    int writeVideo(const core::VideoFrame& frame) {
        int result = av_frame_make_writable(videoFrame.get());
        if (result < 0) {
            return result;
        }
        result = convertFrame(*scaler, frame, *videoSource, *videoFrame);
        if (result != frame.height) {
            return result < 0 ? result : AVERROR(EINVAL);
        }
        auto pts = timestamp(frame.ptsNs, video->time_base);
        if (lastVideoPts != AV_NOPTS_VALUE && pts <= lastVideoPts) {
            pts = lastVideoPts + 1;
        }
        lastVideoPts = pts;
        if (!video->hw_frames_ctx) {
            videoFrame->pts = pts;
            return encode(*video, *videoStream, videoFrame.get());
        }

        FramePtr hardwareFrame(av_frame_alloc());
        if (!hardwareFrame) {
            return AVERROR(ENOMEM);
        }
        result = av_hwframe_get_buffer(video->hw_frames_ctx, hardwareFrame.get(), 0);
        if (result >= 0) {
            result = av_hwframe_transfer_data(hardwareFrame.get(), videoFrame.get(), 0);
        }
        if (result < 0) {
            return result;
        }
        hardwareFrame->pts = pts;
        return encode(*video, *videoStream, hardwareFrame.get());
    }

    int prepareAudio(int inputRate, int inputChannels) {
        AVChannelLayout inputLayout{};
        av_channel_layout_default(&inputLayout, inputChannels);
        SwrContext* context = nullptr;
        int result = swr_alloc_set_opts2(&context, &audio->ch_layout, audio->sample_fmt,
            audio->sample_rate, &inputLayout, AV_SAMPLE_FMT_S16, inputRate, 0, nullptr);
        av_channel_layout_uninit(&inputLayout);
        resampler.reset(context);
        if (result < 0) {
            return result;
        }
        result = swr_init(resampler.get());
        if (result >= 0) {
            inputAudioRate = inputRate;
            inputAudioChannels = inputChannels;
        }
        return result;
    }

    FramePtr allocateAudioFrame(int samples) const {
        FramePtr frame(av_frame_alloc());
        if (frame) {
            frame->nb_samples = samples;
            frame->format = audio->sample_fmt;
            frame->sample_rate = audio->sample_rate;
            if (av_channel_layout_copy(&frame->ch_layout, &audio->ch_layout) < 0 ||
                av_frame_get_buffer(frame.get(), 0) < 0) {
                return {};
            }
        }
        return frame;
    }

    int convertAudio(const std::uint8_t** input, int inputCount) {
        const int capacity = swr_get_out_samples(resampler.get(), inputCount);
        if (capacity <= 0) {
            return capacity;
        }
        auto converted = allocateAudioFrame(capacity);
        if (!converted) {
            return AVERROR(ENOMEM);
        }
        const int samples = swr_convert(resampler.get(), converted->extended_data, capacity,
                                        input, inputCount);
        if (samples <= 0) {
            return samples;
        }
        const int written = av_audio_fifo_write(audioFifo.get(),
            reinterpret_cast<void**>(converted->extended_data), samples);
        if (written < 0) {
            return written;
        }
        return written == samples ? written : AVERROR(EIO);
    }

    int drainAudio(bool flushPartial, bool final = false) {
        const int frameSize = audio->frame_size > 0 ? audio->frame_size : 1024;
        const int capabilities = audio->codec->capabilities;
        const bool shortFrame = (capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE) ||
            (final && (capabilities & AV_CODEC_CAP_SMALL_LAST_FRAME));
        int buffered = av_audio_fifo_size(audioFifo.get());
        while (buffered >= frameSize || (flushPartial && buffered > 0)) {
            const int readCount = std::min(buffered, frameSize);
            const int frameCount = shortFrame ? readCount : frameSize;
            auto frame = allocateAudioFrame(frameCount);
            if (!frame) {
                return AVERROR(ENOMEM);
            }
            const int samples = av_audio_fifo_read(audioFifo.get(),
                reinterpret_cast<void**>(frame->extended_data), readCount);
            if (samples != readCount) {
                return samples < 0 ? samples : AVERROR(EIO);
            }
            if (readCount < frameCount &&
                av_samples_set_silence(frame->extended_data, readCount, frameCount - readCount,
                                       audio->ch_layout.nb_channels, audio->sample_fmt) < 0) {
                return AVERROR(EINVAL);
            }
            frame->pts = nextAudioPts;
            nextAudioPts += frameCount;
            const int result = encode(*audio, *audioStream, frame.get());
            if (result < 0) {
                return result;
            }
            buffered -= readCount;
        }
        return 0;
    }

    int flushAudioSegment(bool final) {
        if (!resampler) {
            return 0;
        }
        int result;
        do {
            result = convertAudio(nullptr, 0);
        } while (result > 0);
        return result < 0 ? result : drainAudio(true, final);
    }

    int writeAudio(const core::AudioChunk& chunk) {
        const auto input = static_cast<int>(chunk.samples.size() / chunk.channels);
        const auto pts = timestamp(chunk.ptsNs, audio->time_base);
        const auto jitterTolerance = audio->sample_rate / 100;
        const bool discontinuity = expectedAudioPts != AV_NOPTS_VALUE &&
            std::abs(pts - expectedAudioPts) > jitterTolerance;
        if (!resampler || inputAudioRate != chunk.sampleRate ||
            inputAudioChannels != chunk.channels || discontinuity) {
            const int flushed = flushAudioSegment(false);
            if (flushed < 0) {
                return flushed;
            }
            const int prepared = prepareAudio(chunk.sampleRate, chunk.channels);
            if (prepared < 0) {
                return prepared;
            }
            nextAudioPts = nextAudioPts == AV_NOPTS_VALUE ? pts : std::max(nextAudioPts, pts);
        }
        expectedAudioPts = pts + av_rescale_q(input, {1, chunk.sampleRate}, audio->time_base);
        const std::uint8_t* samples = reinterpret_cast<const std::uint8_t*>(chunk.samples.data());
        const int result = convertAudio(&samples, input);
        return result < 0 ? result : drainAudio(false);
    }
};

#else

struct Recorder::Impl {};

#endif

Recorder::Recorder() = default;

Recorder::~Recorder() {
    stop();
}

bool Recorder::isAvailable() noexcept {
#ifdef REJECTED_HAVE_FFMPEG
    return true;
#else
    return false;
#endif
}

std::vector<std::string> Recorder::probeHardwareEncoders() {
    std::vector<std::string> found;
#ifdef REJECTED_HAVE_FFMPEG
    constexpr std::array hwNames{
        "h264_nvenc",
        "h264_videotoolbox",
        "h264_vaapi",
        "h264_qsv",
        "h264_amf",
        "h264_mf",
    };
    for (const char* name : hwNames) {
        if (!avcodec_find_encoder_by_name(name)) {
            continue;
        }
        if (std::string_view(name) == "h264_vaapi") {
            AVBufferRef* ref = nullptr;
            if (av_hwdevice_ctx_create(&ref, AV_HWDEVICE_TYPE_VAAPI, nullptr, nullptr, 0) < 0) {
                continue;
            }
            av_buffer_unref(&ref);
        }
        found.emplace_back(name);
    }
#endif
    return found;
}

bool Recorder::start(const RecordingOptions& options) {
#ifdef REJECTED_HAVE_FFMPEG
    if (impl_) {
        return fail(&lastError_, "A recording is already running.");
    }
    lastError_.clear();
    encoderName_.clear();
    outputPath_.clear();
    finishedElapsed_ = {};
    options_ = options;
    const auto pixelFormat = sourceFormat(options.pixelFormat);
    if (options.width < 1 || options.height < 1 ||
        av_image_check_size(options.width, options.height, 0, nullptr) < 0 ||
        !std::isfinite(options.fps) || options.fps < 0.01 || options.fps > 1000.0 ||
        pixelFormat == AV_PIX_FMT_NONE || (options.pixelFormat == PixelFormat::YUY2 && options.width % 2 != 0) ||
        (options.codec != VideoCodec::FFV1 &&
         (options.bitrateKbps < 1 || options.width % 2 != 0 || options.height % 2 != 0))) {
        return fail(&lastError_, "Invalid recording dimensions, frame rate, pixel format, or bitrate.");
    }
    if (options.audioEnabled && (options.audioSampleRate < 1 || options.audioChannels < 1 ||
                                 options.audioChannels > 8)) {
        return fail(&lastError_, "Invalid recording audio sample rate or channel count.");
    }

    const bool streaming = !options.streamUrl.empty();
    fs::path path;
    if (streaming) {
        if (!isStreamUrl(options.streamUrl)) {
            return fail(&lastError_, "Stream URL must start with rtmp://, rtmps://, or srt://.");
        }
        if (options.codec == VideoCodec::FFV1) {
            return fail(&lastError_, "FFV1 is not supported for live streaming.");
        }
    } else {
        if (options.codec == VideoCodec::FFV1 &&
            (options.container == Container::MP4 || options.remuxToMp4OnStop)) {
            return fail(&lastError_, "FFV1 recording requires MKV and cannot be remuxed to MP4.");
        }
        if (options.fileName.has_parent_path() || options.fileName.has_root_path() ||
            options.fileName == "." || options.fileName == "..") {
            return fail(&lastError_, "The recording name must be a filename within the output directory.");
        }

        std::error_code fileError;
        const auto directory = fs::absolute(options.outputDirectory.empty() ? fs::path(".") : options.outputDirectory,
                                            fileError);
        if (fileError) {
            return fail(&lastError_, "Could not resolve the output directory: " + fileError.message());
        }
        fs::create_directories(directory, fileError);
        if (fileError) {
            return fail(&lastError_, "Could not create the output directory: " + fileError.message());
        }

        auto name = options.fileName;
        if (name.empty()) {
            const auto now = std::chrono::system_clock::now().time_since_epoch();
            const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(now).count();
            name = "REjected-" + std::to_string(micros);
        }
        if (!name.has_extension()) {
            name += extension(options.container);
        }
        path = directory / name;
    }

    auto state = std::make_unique<Impl>();
    state->output = streaming
        ? makeStreamOutput(options.streamUrl, &lastError_)
        : makeOutput(options.container, path, &lastError_);
    if (!state->output) {
        return false;
    }

    const bool globalHeader = (state->output->oformat->flags & AVFMT_GLOBALHEADER) != 0;
    state->video = openVideoEncoder(options, globalHeader, lastError_);
    if (!state->video) {
        return false;
    }
    const auto encoderFormat = state->video->hw_frames_ctx ? AV_PIX_FMT_NV12 : state->video->pix_fmt;
    state->videoSource = allocateVideoFrame(options.width, options.height, pixelFormat);
    state->videoFrame = allocateVideoFrame(options.width, options.height, encoderFormat);
    if (!state->videoSource || !state->videoFrame || !state->packet) {
        return fail(&lastError_, "Could not allocate recording frames or packets.");
    }
    int result = addStream(*state->output, *state->video, state->videoStream);
    if (result < 0) {
        return fail(&lastError_, ffmpegError("Could not set up the video stream", result));
    }
    state->scaler = makeThreadedScaler(options.width, options.height, pixelFormat,
        options.width, options.height, encoderFormat, SWS_FAST_BILINEAR);
    if (!state->scaler) {
        return fail(&lastError_, "Could not initialize the video pixel format converter.");
    }

    if (options.audioEnabled) {
        state->audio = openAudioEncoder(options, globalHeader, lastError_);
        if (!state->audio) {
            return false;
        }
        result = addStream(*state->output, *state->audio, state->audioStream);
        if (result < 0) {
            return fail(&lastError_, ffmpegError("Could not set up the audio stream", result));
        }
        state->audioFifo.reset(av_audio_fifo_alloc(state->audio->sample_fmt, options.audioChannels, 1));
        if (!state->audioFifo) {
            return fail(&lastError_, "Could not allocate the recording audio queue.");
        }
    }

    Dictionary muxOptions;
    if (streaming) {
        state->output->flags |= AVFMT_FLAG_FLUSH_PACKETS;
        state->output->max_interleave_delta = 1'000'000;
        if (std::string_view(streamMuxerName(options.streamUrl)) == "flv") {
            av_dict_set(&muxOptions.values, "flvflags", "no_duration_filesize", 0);
        }
        if (!openStreamOutput(*state->output, options.streamUrl, &muxOptions.values, &lastError_)) {
            return false;
        }
    } else {
        if (options.container == Container::MKV && options.crashResistantMatroska) {
            state->output->max_interleave_delta = 1'000'000;
            av_dict_set(&muxOptions.values, "cluster_time_limit", "1000", 0);
            av_dict_set(&muxOptions.values, "cluster_size_limit", "1048576", 0);
        }
        if (!openOutput(*state->output, path, &muxOptions.values, &lastError_)) {
            return false;
        }
        outputPath_ = path;
    }
    encoderName_ = state->video->codec->name;
    startedAt_ = std::chrono::steady_clock::now();
    impl_ = std::move(state);
    return true;
#else
    options_ = options;
    return fail(&lastError_, missingFfmpeg);
#endif
}

bool Recorder::writeVideo(const core::VideoFrame& frame) {
#ifdef REJECTED_HAVE_FFMPEG
    if (!impl_) {
        return fail(&lastError_, "No recording is running.");
    }
    if (!impl_->fatalError.empty()) {
        return false;
    }
    if (!validFrame(frame) || frame.width != options_.width || frame.height != options_.height ||
        frame.format != options_.pixelFormat) {
        return fail(&lastError_, "The video frame does not match the recording format.");
    }
    const int result = impl_->writeVideo(frame);
    if (result < 0) {
        impl_->fatalError = ffmpegError("Could not write video", result);
        return fail(&lastError_, impl_->fatalError);
    }
    lastError_.clear();
    return true;
#else
    (void)frame;
    return fail(&lastError_, missingFfmpeg);
#endif
}

bool Recorder::writeAudio(const core::AudioChunk& chunk) {
#ifdef REJECTED_HAVE_FFMPEG
    if (!impl_) {
        return fail(&lastError_, "No recording is running.");
    }
    if (!impl_->fatalError.empty()) {
        return false;
    }
    if (!impl_->audio || chunk.samples.empty()) {
        return true;
    }
    if (chunk.sampleRate < 1 || chunk.channels < 1 || chunk.channels > 8 ||
        chunk.samples.size() % chunk.channels != 0 ||
        chunk.samples.size() / chunk.channels > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return fail(&lastError_, "Invalid interleaved PCM audio chunk.");
    }
    const int result = impl_->writeAudio(chunk);
    if (result < 0) {
        impl_->fatalError = ffmpegError("Could not write audio", result);
        return fail(&lastError_, impl_->fatalError);
    }
    lastError_.clear();
    return true;
#else
    (void)chunk;
    return fail(&lastError_, missingFfmpeg);
#endif
}

bool Recorder::stop() {
#ifdef REJECTED_HAVE_FFMPEG
    if (!impl_) {
        return true;
    }
    finishedElapsed_ = elapsed();
    auto state = std::move(impl_);
    lastError_ = state->fatalError;
    const auto rememberError = [&](std::string_view operation, int result) {
        if (result < 0 && lastError_.empty()) {
            lastError_ = ffmpegError(operation, result);
        }
    };
    if (state->audio) {
        rememberError("Could not finish the audio samples", state->flushAudioSegment(true));
        rememberError("Could not flush the audio encoder", state->encode(*state->audio, *state->audioStream, nullptr));
    }
    rememberError("Could not flush the video encoder", state->encode(*state->video, *state->videoStream, nullptr));
    rememberError("Could not finalize the recording", finishOutput(*state->output));
    if (!lastError_.empty()) {
        return false;
    }
    if (options_.streamUrl.empty() && options_.container == Container::MKV && options_.remuxToMp4OnStop) {
        auto mp4 = outputPath_;
        mp4.replace_extension(".mp4");
        return remux(outputPath_, mp4, Container::MP4, &lastError_);
    }
#endif
    return true;
}

bool Recorder::isRecording() const noexcept {
    return static_cast<bool>(impl_);
}

std::chrono::milliseconds Recorder::elapsed() const noexcept {
    if (!impl_) {
        return finishedElapsed_;
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startedAt_);
}

std::optional<std::uintmax_t> Recorder::availableDiskSpace() const {
    return availableDiskSpace(outputPath_.empty() ? options_.outputDirectory : outputPath_.parent_path());
}

std::optional<std::uintmax_t> Recorder::availableDiskSpace(const fs::path& directory) {
    std::error_code error;
    const auto space = fs::space(directory.empty() ? fs::path(".") : directory, error);
    if (error || space.available == static_cast<std::uintmax_t>(-1)) {
        return std::nullopt;
    }
    return space.available;
}

bool Recorder::remux(const fs::path& source, const fs::path& destination, Container container, std::string* error) {
#ifdef REJECTED_HAVE_FFMPEG
    if (error) {
        error->clear();
    }
    std::error_code pathError;
    const auto sourcePath = fs::absolute(source, pathError);
    if (pathError) {
        return fail(error, "Could not resolve the input file: " + pathError.message());
    }
    const auto outputPath = fs::absolute(destination, pathError);
    if (pathError) {
        return fail(error, "Could not resolve the output file: " + pathError.message());
    }

    AVFormatContext* context = nullptr;
    const auto inputUrl = utf8Path(sourcePath);
    int result = avformat_open_input(&context, inputUrl.c_str(), nullptr, nullptr);
    if (result < 0) {
        return fail(error, ffmpegError("Could not open the input file", result));
    }
    InputPtr input(context);
    result = avformat_find_stream_info(input.get(), nullptr);
    if (result < 0) {
        return fail(error, ffmpegError("Could not read the recording streams", result));
    }
    auto output = makeOutput(container, outputPath, error);
    if (!output) {
        return false;
    }
    for (unsigned i = 0; i < input->nb_streams; ++i) {
        const auto* from = input->streams[i];
        if (avformat_query_codec(output->oformat, from->codecpar->codec_id, FF_COMPLIANCE_NORMAL) == 0) {
            return fail(error, "A source stream uses a codec incompatible with the output container.");
        }
        auto* to = avformat_new_stream(output.get(), nullptr);
        if (!to) {
            return fail(error, "Could not allocate an output stream.");
        }
        result = avcodec_parameters_copy(to->codecpar, from->codecpar);
        if (result < 0) {
            return fail(error, ffmpegError("Could not copy stream metadata", result));
        }
        to->codecpar->codec_tag = 0;
        to->time_base = from->time_base;
        to->avg_frame_rate = from->avg_frame_rate;
    }

    PacketPtr packet(av_packet_alloc());
    if (!packet) {
        return fail(error, "Could not allocate a remux packet.");
    }
    if (!openOutput(*output, outputPath, nullptr, error)) {
        return false;
    }
    bool reading = true;
    while ((result = av_read_frame(input.get(), packet.get())) >= 0) {
        auto* from = input->streams[packet->stream_index];
        auto* to = output->streams[packet->stream_index];
        av_packet_rescale_ts(packet.get(), from->time_base, to->time_base);
        packet->pos = -1;
        result = av_interleaved_write_frame(output.get(), packet.get());
        if (result < 0) {
            reading = false;
            break;
        }
    }
    if (!reading || result != AVERROR_EOF) {
        output.reset();
        discard(outputPath);
        return fail(error, ffmpegError(reading ? "Could not read a recording packet" :
                                                "Could not write a remuxed packet", result));
    }
    result = finishOutput(*output);
    if (result < 0) {
        discard(outputPath);
        return fail(error, ffmpegError("Could not finalize the remuxed recording", result));
    }
    return true;
#else
    (void)source;
    (void)destination;
    (void)container;
    return fail(error, missingFfmpeg);
#endif
}

bool Recorder::captureScreenshot(const core::VideoFrame& frame, const fs::path& path,
                                 ScreenshotFormat format, std::string* error) {
    if (error) {
        error->clear();
    }
    if (!validFrame(frame)) {
        return fail(error, "Invalid screenshot frame size, format, or payload.");
    }
    if (format == ScreenshotFormat::Raw) {
        auto rows = static_cast<std::size_t>(frame.height);
        if (frame.format == PixelFormat::NV12) {
            rows += rows / 2 + rows % 2;
        }
        return writeNewFile(path, frame.payload.data(), rows * frame.stride, error);
    }

#ifdef REJECTED_HAVE_FFMPEG
    const auto* png = avcodec_find_encoder(AV_CODEC_ID_PNG);
    CodecPtr codec(png ? avcodec_alloc_context3(png) : nullptr);
    const auto inputFormat = sourceFormat(frame.format);
    const auto imageFormat = frame.format == PixelFormat::BGRA || frame.format == PixelFormat::RGBA ?
        AV_PIX_FMT_RGBA : AV_PIX_FMT_RGB24;
    auto paddedSource = allocateVideoFrame(frame.width, frame.height, inputFormat);
    auto image = allocateVideoFrame(frame.width, frame.height, imageFormat);
    PacketPtr packet(av_packet_alloc());
    if (!codec || !paddedSource || !image || !packet) {
        return fail(error, "Could not allocate the PNG encoder, frame, or packet.");
    }
    codec->width = frame.width;
    codec->height = frame.height;
    codec->pix_fmt = imageFormat;
    codec->time_base = {1, 1};

    int result = avcodec_open2(codec.get(), png, nullptr);
    if (result < 0) {
        return fail(error, ffmpegError("Could not initialize the PNG encoder", result));
    }
    ScalerPtr scaler(sws_getContext(frame.width, frame.height, inputFormat,
        frame.width, frame.height, codec->pix_fmt, SWS_BILINEAR, nullptr, nullptr, nullptr), sws_freeContext);
    if (!scaler || convertFrame(*scaler, frame, *paddedSource, *image) != frame.height) {
        return fail(error, "Could not convert the screenshot to PNG pixels.");
    }
    image->pts = 0;
    result = avcodec_send_frame(codec.get(), image.get());
    if (result >= 0) {
        result = avcodec_receive_packet(codec.get(), packet.get());
    }
    if (result < 0) {
        return fail(error, ffmpegError("Could not encode the PNG screenshot", result));
    }
    return writeNewFile(path, packet->data, static_cast<std::size_t>(packet->size), error);
#else
    return fail(error, missingFfmpeg);
#endif
}

struct PreviewScaler::Impl {
#ifdef REJECTED_HAVE_FFMPEG
    ScalerPtr scaler{nullptr, sws_freeContext};
    FramePtr paddedSource;
    int cachedSrcW{};
    int cachedSrcH{};
    AVPixelFormat cachedSrcFmt{AV_PIX_FMT_NONE};
    int cachedDstW{};
    int cachedDstH{};
#endif
};

PreviewScaler::PreviewScaler()
    : impl_(std::make_unique<Impl>()) {}

PreviewScaler::~PreviewScaler() = default;

bool PreviewScaler::scaleToBgra(const core::VideoFrame& source, int dstWidth, int dstHeight,
                                std::uint8_t* dstData, int dstStride) {
#ifdef REJECTED_HAVE_FFMPEG
    if (!dstData || dstWidth < 2 || dstHeight < 2 || dstStride < dstWidth * 4 || !validFrame(source)) {
        return false;
    }
    const auto inputFormat = sourceFormat(source.format);
    if (inputFormat == AV_PIX_FMT_NONE) {
        return false;
    }

    const int flags = (dstHeight <= source.height / 2)
        ? (SWS_AREA | SWS_ACCURATE_RND)
        : (SWS_LANCZOS | SWS_ACCURATE_RND);

    if (!impl_->scaler || impl_->cachedSrcW != source.width || impl_->cachedSrcH != source.height
        || impl_->cachedSrcFmt != inputFormat || impl_->cachedDstW != dstWidth
        || impl_->cachedDstH != dstHeight) {
        ScalerPtr ctx = makeThreadedScaler(
            source.width, source.height, inputFormat,
            dstWidth, dstHeight, AV_PIX_FMT_BGRA, flags);
        if (!ctx) {
            return false;
        }
        impl_->scaler = std::move(ctx);
        const int* coeffs = sws_getCoefficients(source.height >= 720 ? SWS_CS_ITU709 : SWS_CS_ITU601);
        sws_setColorspaceDetails(impl_->scaler.get(), coeffs, 0, coeffs, 1, 0, 1 << 16, 1 << 16);

        impl_->paddedSource = allocateVideoFrame(source.width, source.height, inputFormat);
        if (!impl_->paddedSource) {
            return false;
        }
        impl_->cachedSrcW = source.width;
        impl_->cachedSrcH = source.height;
        impl_->cachedSrcFmt = inputFormat;
        impl_->cachedDstW = dstWidth;
        impl_->cachedDstH = dstHeight;
    }

    const auto* pixels = source.payload.data();
    std::array<const std::uint8_t*, 4> srcPtrs{pixels};
    std::array<int, 4> srcStrides{source.stride};
    if (source.format == PixelFormat::NV12) {
        srcPtrs[1] = pixels + static_cast<std::size_t>(source.stride) * source.height;
        srcStrides[1] = source.stride;
    }
    av_image_copy(impl_->paddedSource->data, impl_->paddedSource->linesize,
                  srcPtrs.data(), srcStrides.data(),
                  inputFormat, source.width, source.height);

    std::array<std::uint8_t*, 4> dstPtrs{dstData};
    std::array<int, 4> dstStrides{dstStride};
    const int scaled = sws_scale(impl_->scaler.get(), impl_->paddedSource->data,
                                 impl_->paddedSource->linesize, 0, source.height,
                                 dstPtrs.data(), dstStrides.data());
    return scaled == dstHeight;
#else
    (void)source;
    (void)dstWidth;
    (void)dstHeight;
    (void)dstData;
    (void)dstStride;
    return false;
#endif
}

} // namespace rejected::recording
