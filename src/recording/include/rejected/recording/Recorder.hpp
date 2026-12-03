#pragma once

#include "rejected/core/Types.hpp"

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace rejected::recording {

enum class Container { MKV, MP4 };
enum class VideoCodec { H264, HEVC, FFV1 };
enum class ScreenshotFormat { PNG, Raw };

struct RecordingOptions {
    std::filesystem::path outputDirectory{"."};
    // Supply a filename within outputDirectory, or leave it empty for a timestamped name.
    std::filesystem::path fileName;
    Container container{Container::MKV};
    VideoCodec codec{VideoCodec::H264};
    int bitrateKbps{8000};
    int width{};
    int height{};
    double fps{60.0};
    core::PixelFormat pixelFormat{core::PixelFormat::YUY2};
    bool audioEnabled{true};
    int audioSampleRate{48000};
    int audioChannels{2};
    bool preferHardware{true};
    bool crashResistantMatroska{true};
    bool remuxToMp4OnStop{};
    std::string streamUrl;
};

class Recorder {
public:
    Recorder();
    ~Recorder();

    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    static bool isAvailable() noexcept;
    static std::vector<std::string> probeHardwareEncoders();

    // Serialize operations on the recording consumer thread. Capture callbacks should queue
    // frames for that consumer so encoding or disk writes cannot stall capture.
    bool start(const RecordingOptions& options);
    bool writeVideo(const core::VideoFrame& frame);
    bool writeAudio(const core::AudioChunk& chunk);
    bool stop();

    bool isRecording() const noexcept;
    std::chrono::milliseconds elapsed() const noexcept;
    std::optional<std::uintmax_t> availableDiskSpace() const;
    static std::optional<std::uintmax_t> availableDiskSpace(const std::filesystem::path& directory);
    const std::filesystem::path& outputPath() const noexcept { return outputPath_; }
    const std::string& encoderName() const noexcept { return encoderName_; }
    const std::string& lastError() const noexcept { return lastError_; }

    static bool remux(const std::filesystem::path& source, const std::filesystem::path& destination,
                      Container container, std::string* error = nullptr);
    // Raw writes the validated pixel layout, including its original row padding.
    static bool captureScreenshot(const core::VideoFrame& frame, const std::filesystem::path& path,
                                  ScreenshotFormat format, std::string* error = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    RecordingOptions options_;
    std::filesystem::path outputPath_;
    std::string encoderName_;
    std::string lastError_;
    std::chrono::steady_clock::time_point startedAt_{};
    std::chrono::milliseconds finishedElapsed_{};
};

class PreviewScaler {
public:
    PreviewScaler();
    ~PreviewScaler();

    PreviewScaler(const PreviewScaler&) = delete;
    PreviewScaler& operator=(const PreviewScaler&) = delete;

    // Scales a valid frame into packed BGRA8888 in destination using Lanczos/area filtering.
    bool scaleToBgra(const core::VideoFrame& source, int dstWidth, int dstHeight,
                     std::uint8_t* dstData, int dstStride);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rejected::recording
