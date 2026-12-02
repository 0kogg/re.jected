#include <obs-module.h>
#include <util/platform.h>

#include "BackendRegistry.hpp"
#include "rejected/core/CaptureEngine.hpp"
#include "rejected/core/DeviceRegistry.hpp"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

OBS_DECLARE_MODULE()

namespace {

using namespace std::chrono_literals;
using rejected::core::AudioChunk;
using rejected::core::CaptureEngine;
using rejected::core::DeviceDescriptor;
using rejected::core::DeviceRegistry;
using rejected::core::PixelFormat;
using rejected::core::SignalState;
using rejected::core::VideoFrame;

constexpr char sourceName[] = "RE:jected Capture Device";
constexpr char deviceProperty[] = "device";
constexpr char deviceSeparator = '\n';

const DeviceRegistry& registry()
{
    static const auto devices = [] {
        DeviceRegistry result;
        rejected::backends::registerBackends(result);
        return result;
    }();
    return devices;
}

std::string deviceKey(const DeviceDescriptor& device)
{
    return device.backendId + deviceSeparator + device.deviceId;
}

const char* signalText(SignalState signal)
{
    switch (signal) {
    case SignalState::Disconnected: return "Disconnected";
    case SignalState::Initializing: return "Initializing";
    case SignalState::NoCable: return "No HDMI cable";
    case SignalState::NoSignal: return "No HDMI signal";
    case SignalState::OutOfRange: return "Unsupported input mode";
    case SignalState::Locked: return "Signal locked";
    }
    return "Unknown";
}

// Anchor the shared capture timeline to OBS's monotonic clock once per session.
class SessionClock {
public:
    std::uint64_t timestamp(std::uint64_t captureNs)
    {
        if (!captureOrigin_) {
            captureOrigin_ = captureNs;
            obsOrigin_ = os_gettime_ns();
        }
        if (captureNs >= *captureOrigin_) {
            return obsOrigin_ + (captureNs - *captureOrigin_);
        }
        const auto earlierBy = *captureOrigin_ - captureNs;
        return obsOrigin_ > earlierBy ? obsOrigin_ - earlierBy : 0;
    }

private:
    std::optional<std::uint64_t> captureOrigin_;
    std::uint64_t obsOrigin_{};
};

void outputVideo(obs_source_t* source, const VideoFrame& video, SessionClock& clock)
{
    if (video.width <= 0 || video.height <= 0 || video.stride <= 0) {
        return;
    }

    const auto width = static_cast<std::size_t>(video.width);
    const auto height = static_cast<std::size_t>(video.height);
    const auto stride = static_cast<std::size_t>(video.stride);
    std::size_t rowBytes = width;
    std::size_t rows = height;
    obs_source_frame frame{};

    switch (video.format) {
    case PixelFormat::YUY2:
        if (width % 2 != 0) {
            return;
        }
        frame.format = VIDEO_FORMAT_YUY2;
        rowBytes = width * 2;
        break;
    case PixelFormat::BGRA:
    case PixelFormat::RGBA:
        frame.format = video.format == PixelFormat::BGRA ? VIDEO_FORMAT_BGRA : VIDEO_FORMAT_RGBA;
        if (width > std::numeric_limits<std::size_t>::max() / 4) {
            return;
        }
        rowBytes = width * 4;
        break;
    case PixelFormat::NV12:
        if (width % 2 != 0 || height % 2 != 0) {
            return;
        }
        frame.format = VIDEO_FORMAT_NV12;
        rows += height / 2;
        break;
    case PixelFormat::Unknown:
        return;
    }

    if (stride < rowBytes || video.payload.size() / stride < rows) {
        return;
    }

    // obs_source_output_video copies the planes. Its legacy frame interface uses
    // mutable pointers even when the caller's data is read-only.
    frame.data[0] = const_cast<std::uint8_t*>(video.payload.data());
    frame.linesize[0] = static_cast<std::uint32_t>(stride);
    if (frame.format == VIDEO_FORMAT_NV12) {
        frame.data[1] = frame.data[0] + stride * height;
        frame.linesize[1] = frame.linesize[0];
    }
    frame.width = static_cast<std::uint32_t>(width);
    frame.height = static_cast<std::uint32_t>(height);
    frame.timestamp = clock.timestamp(video.ptsNs);
    frame.full_range = !format_is_yuv(frame.format);
    const auto colorSpace = frame.full_range ? VIDEO_CS_SRGB
        : (height > 576 || width > 1024 ? VIDEO_CS_709 : VIDEO_CS_601);
    const auto range = frame.full_range ? VIDEO_RANGE_FULL : VIDEO_RANGE_PARTIAL;
    if (video_format_get_parameters_for_format(colorSpace, range, frame.format,
            frame.color_matrix, frame.color_range_min, frame.color_range_max)) {
        obs_source_output_video(source, &frame);
    }
}

bool outputAudio(obs_source_t* source, const AudioChunk& audio, SessionClock& clock)
{
    const auto frames = audio.samples.size() / 2;
    if (audio.channels != 2 || audio.sampleRate <= 0 || frames == 0 ||
        audio.samples.size() % 2 != 0 || frames > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }

    obs_source_audio chunk{};
    chunk.data[0] = reinterpret_cast<const std::uint8_t*>(audio.samples.data());
    chunk.frames = static_cast<std::uint32_t>(frames);
    chunk.speakers = SPEAKERS_STEREO;
    chunk.format = AUDIO_FORMAT_16BIT;
    chunk.samples_per_sec = static_cast<std::uint32_t>(audio.sampleRate);
    chunk.timestamp = clock.timestamp(audio.ptsNs);
    obs_source_output_audio(source, &chunk);
    return true;
}

class CaptureSource {
public:
    explicit CaptureSource(obs_source_t* source)
        : source_(source), worker_([this] { run(); })
    {
    }

    ~CaptureSource()
    {
        {
            const std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        wake_.notify_one();
        worker_.join();
    }

    void selectDevice(std::string key)
    {
        {
            const std::lock_guard lock(mutex_);
            if (device_ == key) {
                return;
            }
            device_ = std::move(key);
            restart_ = true;
        }
        wake_.notify_one();
    }

    void reset()
    {
        {
            const std::lock_guard lock(mutex_);
            restart_ = true;
        }
        wake_.notify_one();
    }

    struct Properties {
        std::string device;
        std::string status;
        int audioRate{};
    };

    Properties properties() const
    {
        const std::lock_guard lock(mutex_);
        return {device_, status_, audioRate_};
    }

private:
    void publishStatus(std::string status, int audioRate)
    {
        {
            const std::lock_guard lock(mutex_);
            if (stopping_ || (status_ == status && audioRate_ == audioRate)) {
                return;
            }
            status_ = std::move(status);
            audioRate_ = audioRate;
        }
        obs_source_update_properties(source_);
    }

    void startDevice(CaptureEngine& engine, const std::string& key)
    {
        const auto separator = key.find(deviceSeparator);
        if (separator == std::string::npos) {
            publishStatus("Select a capture device.", 0);
            return;
        }
        publishStatus("Initializing", 0);

        auto backend = registry().createBackend(key.substr(0, separator));
        if (!engine.open(std::move(backend), key.substr(separator + 1))) {
            publishStatus("Could not open the device. Check the connection and device support.", 0);
            return;
        }

        if (!engine.start()) {
            const auto diagnostics = engine.diagnostics();
            engine.close();
            publishStatus(diagnostics.initStatus.empty()
                    ? "Could not start capture." : diagnostics.initStatus, 0);
        }
    }

    void run()
    {
        constexpr CaptureEngine::QueueCapacities capacities;
        CaptureEngine engine(capacities);
        SessionClock clock;
        auto nextStatusPoll = std::chrono::steady_clock::time_point{};
        int audioRate = 0;

        for (;;) {
            std::optional<std::string> requestedDevice;
            {
                std::unique_lock lock(mutex_);
                const auto pending = [this] { return stopping_ || restart_; };
                if (engine.isRunning()) {
                    wake_.wait_for(lock, 3ms, pending);
                } else {
                    wake_.wait(lock, pending);
                }
                if (stopping_) {
                    break;
                }
                if (restart_) {
                    requestedDevice = device_;
                    restart_ = false;
                }
            }

            if (requestedDevice) {
                engine.close();
                obs_source_output_video(source_, nullptr);
                clock = {};
                audioRate = 0;
                nextStatusPoll = {};
                startDevice(engine, *requestedDevice);
            }

            if (!engine.isRunning()) {
                continue;
            }

            // Consume at most one queue's capacity per iteration
            // so a continuously refilled queue cannot starve reset or stop.
            for (std::size_t i = 0; i < capacities.previewVideo; ++i) {
                const auto frame = engine.tryPopPreviewFrame();
                if (!frame) {
                    break;
                }
                outputVideo(source_, *frame, clock);
            }
            for (std::size_t i = 0; i < capacities.previewAudio; ++i) {
                const auto audio = engine.tryPopPreviewAudio();
                if (!audio) {
                    break;
                }
                if (outputAudio(source_, *audio, clock)) {
                    audioRate = audio->sampleRate;
                }
            }

            const auto now = std::chrono::steady_clock::now();
            if (now >= nextStatusPoll) {
                const auto signal = engine.pollStatus();
                const auto diagnostics = engine.diagnostics();
                publishStatus(signalText(signal), audioRate > 0 ? audioRate : diagnostics.audioSampleRate);
                nextStatusPoll = now + 1s;
            }
        }
    }

    obs_source_t* source_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::string device_;
    std::string status_{"Select a capture device."};
    int audioRate_{};
    bool restart_{};
    bool stopping_{};
    std::thread worker_;
};

void updateSource(void* data, obs_data_t* settings)
{
    static_cast<CaptureSource*>(data)->selectDevice(obs_data_get_string(settings, deviceProperty));
}

void* createSource(obs_data_t* settings, obs_source_t* source)
{
    auto state = std::make_unique<CaptureSource>(source);
    updateSource(state.get(), settings);
    return state.release();
}

bool resetSource(obs_properties_t*, obs_property_t*, void* data)
{
    if (data) {
        static_cast<CaptureSource*>(data)->reset();
    }
    return false;
}

obs_properties_t* sourceProperties(void* data)
{
    auto* props = obs_properties_create();
    auto* list = obs_properties_add_list(props, deviceProperty, "Device",
        OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(list, "Select a capture device", "");

    const auto state = data ? static_cast<CaptureSource*>(data)->properties()
        : CaptureSource::Properties{};
    bool found = state.device.empty();
    for (const auto& device : registry().enumerateDevices()) {
        const auto key = deviceKey(device);
        obs_property_list_add_string(list, device.displayName.c_str(), key.c_str());
        found = found || key == state.device;
    }
    if (!found) {
        obs_property_list_add_string(list, "Selected device (unavailable)", state.device.c_str());
    }

    const auto rate = state.audioRate > 0 ? std::to_string(state.audioRate) + " Hz" : "Unavailable";
    obs_properties_add_text(props, "audio_rate", ("Audio sample rate: " + rate).c_str(), OBS_TEXT_INFO);
    if (!state.status.empty()) {
        obs_properties_add_text(props, "status", ("Status: " + state.status).c_str(), OBS_TEXT_INFO);
    }

    auto* reset = obs_properties_add_button2(props, "reset", "Reset / Re-initialize", resetSource, data);
    obs_property_set_enabled(reset, data && !state.device.empty());
    return props;
}

} // namespace

MODULE_EXPORT const char* obs_module_description(void)
{
    return "Capture video and audio through RE:jected.";
}

bool obs_module_load(void)
{
    obs_source_info info{};
    info.id = "rejected_capture";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_ASYNC_VIDEO | OBS_SOURCE_AUDIO;
    info.get_name = [](void*) -> const char* { return sourceName; };
    info.create = createSource;
    info.destroy = [](void* data) { delete static_cast<CaptureSource*>(data); };
    info.update = updateSource;
    info.get_properties = sourceProperties;
    obs_register_source(&info);
    return true;
}
