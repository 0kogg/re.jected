#pragma once

#include "rejected/core/Types.hpp"

#include <functional>
#include <optional>

namespace rejected::core {

class ICaptureBackend {
public:
    using VideoCallback = std::function<void(VideoFrame)>;
    using AudioCallback = std::function<void(AudioChunk)>;
    using StatusCallback = std::function<void(SignalState)>;

    virtual ~ICaptureBackend() = default;

    virtual std::vector<DeviceDescriptor> enumerateDevices() = 0;
    virtual bool open(const std::string& deviceId) = 0;
    virtual bool start() = 0;
    // stop() must quiesce all callback producers before returning.
    virtual void stop() = 0;
    virtual void close() = 0;
    virtual SignalState pollStatus() = 0;

    // Opt-in, strictly read-only. Unsupported backends can use this default.
    virtual std::optional<AuthCounterInfo> readAuthCountersReadOnly() { return std::nullopt; }
    virtual DeviceCapabilities capabilities() const = 0;
    virtual DiagnosticsSnapshot diagnostics() const = 0;

    virtual void setVideoCallback(VideoCallback callback) = 0;
    virtual void setAudioCallback(AudioCallback callback) = 0;
    virtual void setStatusCallback(StatusCallback callback) = 0;
};

} // namespace rejected::core
