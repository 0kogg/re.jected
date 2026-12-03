#pragma once

#include "rejected/core/BoundedRingBuffer.hpp"
#include "rejected/core/ICaptureBackend.hpp"

#include <memory>

namespace rejected::core {

struct AudioLevels {
    float leftDbfs{-96.0F};
    float rightDbfs{-96.0F};
};

class CaptureEngine {
public:
    using VideoFramePtr = std::shared_ptr<const VideoFrame>;
    using AudioChunkPtr = std::shared_ptr<const AudioChunk>;

    struct QueueCapacities {
        std::size_t previewVideo{8};
        std::size_t previewAudio{32};
        std::size_t recordingVideo{64};
        std::size_t recordingAudio{256};
        std::size_t streamingVideo{64};
        std::size_t streamingAudio{256};
    };

    CaptureEngine();
    explicit CaptureEngine(QueueCapacities capacities);
    ~CaptureEngine();

    bool open(std::unique_ptr<ICaptureBackend> backend, const std::string& deviceId);
    bool start();
    void stop();
    void close();
    bool isRunning() const noexcept;
    SignalState pollStatus();
    SignalState signalState() const noexcept;

    // Enable consumer queues when ready. Disabling discards queued items.
    void setRecordingEnabled(bool enabled);
    void setStreamingEnabled(bool enabled);
    void setVirtualCamEnabled(bool enabled);
    VideoFramePtr tryPopPreviewFrame();
    AudioChunkPtr tryPopPreviewAudio();
    VideoFramePtr tryPopRecordingFrame();
    AudioChunkPtr tryPopRecordingAudio();
    VideoFramePtr tryPopStreamingFrame();
    AudioChunkPtr tryPopStreamingAudio();
    VideoFramePtr tryTakeVirtualCamFrame();

    AudioLevels audioLevels() const noexcept;
    DeviceCapabilities capabilities() const;
    std::optional<AuthCounterInfo> readAuthCountersReadOnly();
    DiagnosticsSnapshot diagnostics() const;
    std::string exportSanitizedDiagnosticsJson() const;

private:
    template <typename Value>
    struct QueuedItem {
        std::uint64_t generation;
        Value value;
    };

    struct ConsumerQueues {
        ConsumerQueues(std::size_t videoCap, std::size_t audioCap)
            : video(videoCap, DropPolicy::DropIncoming)
            , audio(audioCap, DropPolicy::DropIncoming) {}

        BoundedRingBuffer<QueuedItem<VideoFramePtr>> video;
        BoundedRingBuffer<QueuedItem<AudioChunkPtr>> audio;
        std::mutex mutex;
        // Odd generations accept items; each toggle invalidates stale items.
        std::atomic<std::uint64_t> generation{};
    };

    void stopLocked();
    void closeLocked();
    void resetSession();
    void onVideo(VideoFrame frame);
    void onAudio(AudioChunk chunk);

    mutable std::mutex backendMutex_;
    std::unique_ptr<ICaptureBackend> backend_;
    std::optional<AuthCounterInfo> authCounters_;

    BoundedRingBuffer<VideoFramePtr> previewVideo_;
    BoundedRingBuffer<AudioChunkPtr> previewAudio_;
    ConsumerQueues recording_;
    ConsumerQueues streaming_;
    std::mutex virtualCamMutex_;
    VideoFramePtr virtualCamLatest_;
    std::atomic<bool> virtualCamEnabled_{};
    std::atomic<bool> running_{};
    std::atomic<SignalState> signal_{SignalState::Disconnected};
    std::atomic<float> leftDbfs_{-96.0F};
    std::atomic<float> rightDbfs_{-96.0F};
    std::atomic<int> audioSampleRate_{};
    std::atomic<std::uint64_t> deliveredFrames_{};
    std::atomic<std::int64_t> firstVideoNs_{};
    std::atomic<std::int64_t> lastVideoNs_{};
};

} // namespace rejected::core
