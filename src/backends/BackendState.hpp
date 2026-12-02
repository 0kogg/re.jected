#pragma once

#include "rejected/core/ICaptureBackend.hpp"

#include <mutex>
#include <utility>

namespace rejected::backends {

class BackendState : public core::ICaptureBackend {
public:
    core::SignalState pollStatus() final { return diagnostics().signalState; }

    core::DiagnosticsSnapshot diagnostics() const final
    {
        std::lock_guard lock(mutex_);
        return snapshot_;
    }

    void setVideoCallback(VideoCallback callback) final
    {
        std::lock_guard lock(mutex_);
        video_ = std::move(callback);
    }

    void setAudioCallback(AudioCallback callback) final
    {
        std::lock_guard lock(mutex_);
        audio_ = std::move(callback);
    }

    void setStatusCallback(StatusCallback callback) final
    {
        std::lock_guard lock(mutex_);
        status_ = std::move(callback);
    }

protected:
    template <typename Edit>
    void updateDiagnostics(Edit edit)
    {
        StatusCallback callback;
        core::SignalState signal;
        {
            std::lock_guard lock(mutex_);
            const auto previous = snapshot_.signalState;
            edit(snapshot_);
            signal = snapshot_.signalState;
            if (signal != previous)
                callback = status_;
        }
        if (callback)
            callback(signal);
    }

    void report(core::SignalState signal, std::string message)
    {
        updateDiagnostics([&](auto& snapshot) {
            snapshot.signalState = signal;
            snapshot.initStatus = std::move(message);
        });
    }

    void emitVideo(core::VideoFrame frame)
    {
        VideoCallback callback;
        {
            std::lock_guard lock(mutex_);
            callback = video_;
        }
        if (callback)
            callback(std::move(frame));
    }

    void emitAudio(core::AudioChunk chunk)
    {
        AudioCallback callback;
        {
            std::lock_guard lock(mutex_);
            callback = audio_;
        }
        if (callback)
            callback(std::move(chunk));
    }

private:
    mutable std::mutex mutex_;
    core::DiagnosticsSnapshot snapshot_;
    VideoCallback video_;
    AudioCallback audio_;
    StatusCallback status_;
};

} // namespace rejected::backends
