#include "rejected/core/CaptureEngine.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <locale>
#include <sstream>
#include <string_view>

namespace rejected::core {
namespace {

constexpr float silenceDbfs = -96.0F;
constexpr std::int64_t videoIdleTimeoutNs = 2'000'000'000;

std::int64_t nowNs() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

float peakDbfs(int peak) {
    if (peak == 0) {
        return silenceDbfs;
    }
    return std::max(silenceDbfs, 20.0F * std::log10(peak / 32768.0F));
}

std::string_view signalName(SignalState state) {
    switch (state) {
    case SignalState::Disconnected: return "Disconnected";
    case SignalState::Initializing: return "Initializing";
    case SignalState::NoCable: return "NoCable";
    case SignalState::NoSignal: return "NoSignal";
    case SignalState::OutOfRange: return "OutOfRange";
    case SignalState::Locked: return "Locked";
    }
    return "Unknown";
}

std::string_view pixelFormatName(PixelFormat format) {
    switch (format) {
    case PixelFormat::Unknown: return "Unknown";
    case PixelFormat::YUY2: return "YUY2";
    case PixelFormat::NV12: return "NV12";
    case PixelFormat::BGRA: return "BGRA";
    case PixelFormat::RGBA: return "RGBA";
    }
    return "Unknown";
}

std::string_view usbSpeedName(std::string_view speed) {
    static constexpr std::array<std::string_view, 16> knownSpeeds{
        "Low", "Full", "High", "Super", "SuperPlus", "LowSpeed", "FullSpeed", "HighSpeed",
        "Low Speed", "Full Speed", "High Speed", "SuperSpeed", "SuperSpeed+", "SuperSpeedPlus",
        "USB 2.0", "USB 3.0"
    };
    return std::ranges::find(knownSpeeds, speed) != knownSpeeds.end() ? speed : "Unknown";
}

double jsonNumber(double value) {
    return std::isfinite(value) ? value : 0.0;
}

template <typename Ring, typename Gen>
auto tryPopConsumerItem(Ring& ring, Gen& generation) {
    while (auto item = ring.tryPop()) {
        if (item->generation == generation.load(std::memory_order_acquire)) {
            return std::move(item->value);
        }
    }
    return decltype(ring.tryPop()->value){};
}

} // namespace

CaptureEngine::CaptureEngine() : CaptureEngine(QueueCapacities{}) {}

CaptureEngine::CaptureEngine(QueueCapacities capacities)
    : previewVideo_(capacities.previewVideo),
      previewAudio_(capacities.previewAudio),
      recording_(capacities.recordingVideo, capacities.recordingAudio),
      streaming_(capacities.streamingVideo, capacities.streamingAudio) {}

CaptureEngine::~CaptureEngine() {
    close();
}

bool CaptureEngine::open(std::unique_ptr<ICaptureBackend> backend, const std::string& deviceId) {
    const std::scoped_lock lock(backendMutex_);
    closeLocked();
    if (!backend) {
        return false;
    }

    if (!backend->open(deviceId)) {
        backend->close();
        return false;
    }
    backend_ = std::move(backend);
    signal_.store(backend_->pollStatus(), std::memory_order_relaxed);
    backend_->setVideoCallback([this](VideoFrame frame) { onVideo(std::move(frame)); });
    backend_->setAudioCallback([this](AudioChunk chunk) { onAudio(std::move(chunk)); });
    backend_->setStatusCallback([this](SignalState state) {
        signal_.store(state, std::memory_order_relaxed);
    });
    return true;
}

bool CaptureEngine::start() {
    const std::scoped_lock lock(backendMutex_);
    if (!backend_) {
        return false;
    }
    if (running_.load(std::memory_order_relaxed)) {
        return true;
    }

    resetSession();
    running_.store(true, std::memory_order_release);
    if (backend_->start()) {
        return true;
    }
    stopLocked();
    resetSession();
    return false;
}

void CaptureEngine::stopLocked() {
    if (running_.exchange(false, std::memory_order_acq_rel)) {
        backend_->stop();
    }
    {
        const std::scoped_lock lock(virtualCamMutex_);
        virtualCamLatest_.reset();
    }
    leftDbfs_.store(silenceDbfs, std::memory_order_relaxed);
    rightDbfs_.store(silenceDbfs, std::memory_order_relaxed);
}

void CaptureEngine::stop() {
    const std::scoped_lock lock(backendMutex_);
    stopLocked();
}

void CaptureEngine::closeLocked() {
    stopLocked();
    if (backend_) {
        backend_->setVideoCallback({});
        backend_->setAudioCallback({});
        backend_->setStatusCallback({});
        backend_->close();
        backend_.reset();
    }

    setRecordingEnabled(false);
    setStreamingEnabled(false);
    resetSession();
    authCounters_.reset();
    signal_.store(SignalState::Disconnected, std::memory_order_relaxed);
}

void CaptureEngine::close() {
    const std::scoped_lock lock(backendMutex_);
    closeLocked();
}

bool CaptureEngine::isRunning() const noexcept {
    return running_.load(std::memory_order_acquire);
}

SignalState CaptureEngine::pollStatus() {
    const std::scoped_lock lock(backendMutex_);
    if (backend_) {
        signal_.store(backend_->pollStatus(), std::memory_order_relaxed);
    }
    return signalState();
}

SignalState CaptureEngine::signalState() const noexcept {
    return signal_.load(std::memory_order_relaxed);
}

static void setConsumerEnabled(std::mutex& mutex, std::atomic<std::uint64_t>& generation,
                               bool enabled, auto& video, auto& audio) {
    const std::scoped_lock lock(mutex);
    const auto current = generation.load(std::memory_order_relaxed);
    if (static_cast<bool>(current & 1U) == enabled) {
        return;
    }
    if (!enabled) {
        generation.store(current + 1, std::memory_order_release);
    }
    video.clear();
    audio.clear();
    if (enabled) {
        generation.store(current + 1, std::memory_order_release);
    }
}

void CaptureEngine::setRecordingEnabled(bool enabled) {
    setConsumerEnabled(recording_.mutex, recording_.generation, enabled,
                       recording_.video, recording_.audio);
}

void CaptureEngine::setStreamingEnabled(bool enabled) {
    setConsumerEnabled(streaming_.mutex, streaming_.generation, enabled,
                       streaming_.video, streaming_.audio);
}

void CaptureEngine::setVirtualCamEnabled(bool enabled) {
    virtualCamEnabled_.store(enabled, std::memory_order_release);
    if (!enabled) {
        const std::scoped_lock lock(virtualCamMutex_);
        virtualCamLatest_.reset();
    }
}

CaptureEngine::VideoFramePtr CaptureEngine::tryPopPreviewFrame() {
    auto frame = previewVideo_.tryPop();
    return frame ? std::move(*frame) : nullptr;
}

CaptureEngine::AudioChunkPtr CaptureEngine::tryPopPreviewAudio() {
    auto chunk = previewAudio_.tryPop();
    return chunk ? std::move(*chunk) : nullptr;
}

CaptureEngine::VideoFramePtr CaptureEngine::tryPopRecordingFrame() {
    return tryPopConsumerItem(recording_.video, recording_.generation);
}

CaptureEngine::AudioChunkPtr CaptureEngine::tryPopRecordingAudio() {
    return tryPopConsumerItem(recording_.audio, recording_.generation);
}

CaptureEngine::VideoFramePtr CaptureEngine::tryPopStreamingFrame() {
    return tryPopConsumerItem(streaming_.video, streaming_.generation);
}

CaptureEngine::AudioChunkPtr CaptureEngine::tryPopStreamingAudio() {
    return tryPopConsumerItem(streaming_.audio, streaming_.generation);
}

CaptureEngine::VideoFramePtr CaptureEngine::tryTakeVirtualCamFrame() {
    const std::scoped_lock lock(virtualCamMutex_);
    return std::exchange(virtualCamLatest_, nullptr);
}

void CaptureEngine::resetSession() {
    {
        const std::scoped_lock lock(recording_.mutex);
        recording_.video.clear();
        recording_.audio.clear();
        recording_.video.resetStatistics();
        recording_.audio.resetStatistics();
    }
    {
        const std::scoped_lock lock(streaming_.mutex);
        streaming_.video.clear();
        streaming_.audio.clear();
        streaming_.video.resetStatistics();
        streaming_.audio.resetStatistics();
    }
    previewVideo_.clear();
    previewAudio_.clear();
    previewVideo_.resetStatistics();
    previewAudio_.resetStatistics();
    {
        const std::scoped_lock lock(virtualCamMutex_);
        virtualCamLatest_.reset();
    }
    leftDbfs_.store(silenceDbfs, std::memory_order_relaxed);
    rightDbfs_.store(silenceDbfs, std::memory_order_relaxed);
    audioSampleRate_.store(0, std::memory_order_relaxed);
    deliveredFrames_.store(0, std::memory_order_relaxed);
    firstVideoNs_.store(0, std::memory_order_relaxed);
    lastVideoNs_.store(0, std::memory_order_relaxed);
}

void CaptureEngine::onVideo(VideoFrame frame) {
    if (!isRunning()) {
        return;
    }
    const auto recGen = recording_.generation.load(std::memory_order_acquire);
    const auto streamGen = streaming_.generation.load(std::memory_order_acquire);
    const auto arrival = nowNs();
    std::int64_t noFrame = 0;
    firstVideoNs_.compare_exchange_strong(noFrame, arrival, std::memory_order_relaxed);
    lastVideoNs_.store(arrival, std::memory_order_relaxed);
    deliveredFrames_.fetch_add(1, std::memory_order_relaxed);

    auto value = std::make_shared<const VideoFrame>(std::move(frame));
    previewVideo_.tryPush(value);
    if (virtualCamEnabled_.load(std::memory_order_acquire)) {
        const std::scoped_lock lock(virtualCamMutex_);
        virtualCamLatest_ = value;
    }
    if (recGen & 1U) {
        recording_.video.tryPush({recGen, value});
    }
    if (streamGen & 1U) {
        streaming_.video.tryPush({streamGen, std::move(value)});
    }
}

void CaptureEngine::onAudio(AudioChunk chunk) {
    if (!isRunning() || chunk.channels < 1 || chunk.sampleRate < 1) {
        return;
    }
    const auto recGen = recording_.generation.load(std::memory_order_acquire);
    const auto streamGen = streaming_.generation.load(std::memory_order_acquire);
    int left = 0;
    int right = 0;
    const auto channels = static_cast<std::size_t>(chunk.channels);
    const auto frameCount = chunk.samples.size() / channels;
    const auto rightChannel = channels > 1 ? 1U : 0U;
    for (std::size_t frame = 0; frame < frameCount; ++frame) {
        const auto offset = frame * channels;
        left = std::max(left, std::abs(static_cast<int>(chunk.samples[offset])));
        right = std::max(right, std::abs(static_cast<int>(chunk.samples[offset + rightChannel])));
    }
    leftDbfs_.store(peakDbfs(left), std::memory_order_relaxed);
    rightDbfs_.store(peakDbfs(right), std::memory_order_relaxed);
    audioSampleRate_.store(chunk.sampleRate, std::memory_order_relaxed);

    auto value = std::make_shared<const AudioChunk>(std::move(chunk));
    previewAudio_.tryPush(value);
    if (recGen & 1U) {
        recording_.audio.tryPush({recGen, value});
    }
    if (streamGen & 1U) {
        streaming_.audio.tryPush({streamGen, std::move(value)});
    }
}

AudioLevels CaptureEngine::audioLevels() const noexcept {
    return {leftDbfs_.load(std::memory_order_relaxed), rightDbfs_.load(std::memory_order_relaxed)};
}

DeviceCapabilities CaptureEngine::capabilities() const {
    const std::scoped_lock lock(backendMutex_);
    return backend_ ? backend_->capabilities() : DeviceCapabilities{};
}

std::optional<AuthCounterInfo> CaptureEngine::readAuthCountersReadOnly() {
    const std::scoped_lock lock(backendMutex_);
    if (backend_ && backend_->capabilities().supportsAuthCounterRead) {
        authCounters_ = backend_->readAuthCountersReadOnly();
    }
    return authCounters_;
}

DiagnosticsSnapshot CaptureEngine::diagnostics() const {
    const std::scoped_lock lock(backendMutex_);
    auto snapshot = backend_ ? backend_->diagnostics() : DiagnosticsSnapshot{};
    snapshot.signalState = signalState();
    if (authCounters_) {
        snapshot.authCounters = *authCounters_;
    }

    const int sampleRate = audioSampleRate_.load(std::memory_order_relaxed);
    if (sampleRate > 0) {
        snapshot.audioSampleRate = sampleRate;
    }

    const auto frames = deliveredFrames_.load(std::memory_order_relaxed);
    const auto first = firstVideoNs_.load(std::memory_order_relaxed);
    const auto last = lastVideoNs_.load(std::memory_order_relaxed);
    snapshot.videoFpsDelivered = 0.0;
    if (isRunning() && frames > 1 && last > first && nowNs() - last < videoIdleTimeoutNs) {
        snapshot.videoFpsDelivered = static_cast<double>(frames - 1) * 1.0e9 / (last - first);
    }

    const auto lostVideo = previewVideo_.droppedCount() + recording_.video.droppedCount() + streaming_.video.droppedCount();
    snapshot.droppedFrames += lostVideo;
    snapshot.bufferOverruns += lostVideo + previewAudio_.overrunCount() + recording_.audio.overrunCount() + streaming_.audio.overrunCount();
    return snapshot;
}

std::string CaptureEngine::exportSanitizedDiagnosticsJson() const {
    const auto snapshot = diagnostics();
    const auto& auth = snapshot.authCounters;
    std::ostringstream json;
    json.imbue(std::locale::classic());
    json << std::boolalpha;
    // Export only typed fields and fixed vocabulary. Backend identifiers and free text
    // may carry a device serial, a local path, or an operating-system error message.
    json << "{\n"
         << "  \"usbVid\": " << snapshot.usbVid << ",\n"
         << "  \"usbPid\": " << snapshot.usbPid << ",\n"
         << "  \"usbSpeed\": \"" << usbSpeedName(snapshot.usbSpeed) << "\",\n"
         << "  \"hdmiWidth\": " << snapshot.hdmiWidth << ",\n"
         << "  \"hdmiHeight\": " << snapshot.hdmiHeight << ",\n"
         << "  \"hdmiFps\": " << jsonNumber(snapshot.hdmiFps) << ",\n"
         << "  \"hdmiInterlaced\": " << snapshot.hdmiInterlaced << ",\n"
         << "  \"colorFormat\": \"" << pixelFormatName(snapshot.colorFormat) << "\",\n"
         << "  \"videoFpsDelivered\": " << jsonNumber(snapshot.videoFpsDelivered) << ",\n"
         << "  \"audioSampleRate\": " << snapshot.audioSampleRate << ",\n"
         << "  \"droppedFrames\": " << snapshot.droppedFrames << ",\n"
         << "  \"bufferOverruns\": " << snapshot.bufferOverruns << ",\n"
         << "  \"usbTransferErrors\": " << snapshot.usbTransferErrors << ",\n"
         << "  \"throughputMbps\": " << jsonNumber(snapshot.throughputMbps) << ",\n"
         << "  \"signalState\": \"" << signalName(snapshot.signalState) << "\",\n"
         << "  \"authCounters\": {\n"
         << "    \"readable\": " << auth.readable;
    if (auth.readable) {
        json << ",\n    \"keySet0\": " << auth.keySet0
             << ",\n    \"keySet1\": " << auth.keySet1
             << ",\n    \"keySet2\": " << auth.keySet2
             << ",\n    \"pwSet0\": " << auth.pwSet0
             << ",\n    \"pwSet1\": " << auth.pwSet1
             << ",\n    \"pwSet2\": " << auth.pwSet2
             << ",\n    \"pwSet4\": " << auth.pwSet4;
    }
    json << "\n  }\n}\n";
    return json.str();
}

} // namespace rejected::core
