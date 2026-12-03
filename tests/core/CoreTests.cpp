#include "rejected/core/BoundedRingBuffer.hpp"
#include "rejected/core/CaptureEngine.hpp"
#include "rejected/core/DeviceRegistry.hpp"
#ifdef REJECTED_HAS_VIRTUALCAM
#include "SharedVideoBuffer.hpp"
#endif

#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <future>
#include <iostream>
#include <latch>
#include <limits>
#include <memory>
#include <source_location>
#include <thread>
#include <utility>

namespace {

using namespace rejected::core;
using namespace std::chrono_literals;

void require(bool condition, std::string_view message,
             std::source_location where = std::source_location::current()) {
    if (!condition) {
        std::cerr << where.file_name() << ':' << where.line() << ": " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

struct MoveGate {
    std::atomic<bool> armed{};
    std::latch entered{1};
    std::latch release{1};
};

struct Probe {
    explicit Probe(MoveGate* gate = nullptr) : gate(gate) {}

    Probe(Probe&& other) noexcept : gate(std::exchange(other.gate, nullptr)) {
        if (gate && gate->armed.exchange(false)) {
            gate->entered.count_down();
            gate->release.wait();
        }
    }

    MoveGate* gate;
};

void testRingBuffer() {
    BoundedRingBuffer<int> dropOldest(2);
    require(dropOldest.tryPush(1) && dropOldest.tryPush(2) && dropOldest.tryPush(3),
            "drop-oldest accepts the third value");
    require(dropOldest.tryPop() == 2 && dropOldest.tryPop() == 3 && !dropOldest.tryPop(),
            "drop-oldest preserves FIFO order for retained values");
    require(dropOldest.droppedCount() == 1 && dropOldest.overrunCount() == 1,
            "drop-oldest increments both counts");

    BoundedRingBuffer<int> dropIncoming(2, DropPolicy::DropIncoming);
    require(dropIncoming.tryPush(1) && dropIncoming.tryPush(2) && !dropIncoming.tryPush(3),
            "drop-incoming rejects the third value");
    require(dropIncoming.tryPop() == 1 && dropIncoming.tryPop() == 2 && !dropIncoming.tryPop(),
            "drop-incoming preserves the queued values");
    require(dropIncoming.droppedCount() == 1 && dropIncoming.overrunCount() == 1,
            "drop-incoming increments both counts");

    BoundedRingBuffer<int> empty(0);
    require(!empty.tryPush(1) && !empty.tryPop() && empty.droppedCount() == 1,
            "zero capacity drops incoming values");

    MoveGate gate;
    BoundedRingBuffer<Probe> contended(2);
    require(contended.tryPush(Probe{&gate}), "queue contains the contention probe");
    gate.armed.store(true);
    std::jthread consumer([&] { (void)contended.tryPop(); });
    gate.entered.wait();
    auto producer = std::async(std::launch::async, [&] { return contended.tryPush(Probe{}); });
    const auto readiness = producer.wait_for(2s);
    gate.release.count_down();
    require(readiness == std::future_status::ready, "producer completes while the consumer holds the lock");
    require(!producer.get() && contended.droppedCount() == 1 && contended.overrunCount() == 1,
            "a contended push is rejected and counted");
}

void testHardwareSafety() {
    using Policy = HardwareSafetyPolicy;
    for (const auto opcode : {0x05, 0x06, 0x07, 0x08, 0x09}) {
        require(Policy::forbidAT88AuthOpcodes(opcode) && !Policy::isSafeOpcode(opcode),
                "reject AT88 authentication opcodes");
        const std::array sequence{std::uint8_t{0x01}, static_cast<std::uint8_t>(opcode)};
        require(!Policy::auditOpcodes(sequence), "reject sequences containing an AT88 authentication opcode");
    }
    for (const auto opcode : {0x0D, 0x0F, 0x10}) {
        require(Policy::forbidSpiFlashWriteOpcodes(opcode) && !Policy::isSafeOpcode(opcode),
                "reject SPI write and erase opcodes");
        const std::array sequence{std::uint8_t{0x03}, static_cast<std::uint8_t>(opcode)};
        require(!Policy::auditOpcodes(sequence), "reject sequences containing an SPI write opcode");
    }
    constexpr std::array<std::uint8_t, 3> reads{0x01, 0x03, 0x0E};
    static_assert(Policy::auditOpcodes(reads));
    require(Policy::auditOpcodes(reads), "allow audited read-only opcodes");
}

class MockBackend final : public ICaptureBackend {
public:
    std::vector<DeviceDescriptor> enumerateDevices() override {
        DeviceDescriptor descriptor;
        descriptor.deviceId = "usb:/home/operator/serial-TEST-42";
        return {std::move(descriptor)};
    }

    bool open(const std::string& deviceId) override {
        opened = deviceId == "usb:/home/operator/serial-TEST-42";
        return opened;
    }

    bool start() override {
        running = opened;
        return running;
    }

    void stop() override { running = false; }
    void close() override { opened = false; }
    SignalState pollStatus() override { return running ? SignalState::Locked : SignalState::NoSignal; }

    DeviceCapabilities capabilities() const override {
        DeviceCapabilities result;
        result.supportsAudio = true;
        result.supportsAuthCounterRead = true;
        return result;
    }

    DiagnosticsSnapshot diagnostics() const override {
        DiagnosticsSnapshot snapshot;
        snapshot.usbVid = 0x07ca;
        snapshot.usbPid = 0x0710;
        snapshot.usbSpeed = "SuperSpeed (/dev/serial-TEST-42)";
        snapshot.firmwareRevision = "serial-TEST-42";
        snapshot.hardwareRevision = R"(C:\Users\operator\serial-TEST-42)";
        snapshot.hdmiWidth = 1920;
        snapshot.hdmiHeight = 1080;
        snapshot.hdmiFps = 60;
        snapshot.colorFormat = PixelFormat::YUY2;
        snapshot.throughputMbps = std::numeric_limits<double>::quiet_NaN();
        snapshot.initStatus = "loaded from /home/operator/bootstrap";
        snapshot.droppedFrames = 2;
        snapshot.bufferOverruns = 3;
        return snapshot;
    }

    std::optional<AuthCounterInfo> readAuthCountersReadOnly() override {
        ++authReads;
        AuthCounterInfo result;
        result.readable = true;
        result.keySet0 = 7;
        result.note = "serial-TEST-42";
        return result;
    }

    void setVideoCallback(VideoCallback callback) override { video = std::move(callback); }
    void setAudioCallback(AudioCallback callback) override { audio = std::move(callback); }
    void setStatusCallback(StatusCallback callback) override { status = std::move(callback); }

    bool opened{};
    bool running{};
    int authReads{};
    VideoCallback video;
    AudioCallback audio;
    StatusCallback status;
};

void testCaptureEngine() {
    DeviceRegistry registry;
    require(registry.registerBackend("mock", [] { return std::make_unique<MockBackend>(); }),
            "register the mock backend");
    const auto devices = registry.enumerateDevices();
    require(devices.size() == 1 && devices.front().backendId == "mock", "register device backend IDs");
    require(registry.compatibilityMatrix().size() == 7, "expose all specified compatibility rows");

    auto backend = std::make_unique<MockBackend>();
    auto* mock = backend.get();
    CaptureEngine engine({1, 2, 1, 2});
    require(!engine.start(), "starting without a device fails");
    require(engine.open(std::move(backend), devices.front().deviceId), "open the selected device");
    require(engine.start() && engine.isRunning(), "start capture");
    require(engine.pollStatus() == SignalState::Locked, "poll backend signal status");
    mock->status(SignalState::NoCable);
    require(engine.signalState() == SignalState::NoCable, "receive backend status notifications");
    mock->status(SignalState::Locked);

    mock->video({2, 1, 4, PixelFormat::YUY2, 10, 1, {1, 2, 3, 4}});
    require(engine.tryPopPreviewFrame() && !engine.tryPopRecordingFrame(), "route only preview before recording");
    engine.setRecordingEnabled(true);
    mock->video({2, 1, 4, PixelFormat::YUY2, 20, 2, {4, 3, 2, 1}});
    mock->video({2, 1, 4, PixelFormat::YUY2, 30, 3, {5, 6, 7, 8}});
    const auto previewVideo = engine.tryPopPreviewFrame();
    const auto recordingVideo = engine.tryPopRecordingFrame();
    require(previewVideo && previewVideo->sequence == 3 && previewVideo->ptsNs == 30,
            "preview retains the latest frame and timestamp");
    require(recordingVideo && recordingVideo->sequence == 2 && recordingVideo->payload.front() == 4,
            "recording independently retains the earliest queued frame");
    require(engine.diagnostics().videoFpsDelivered > 0, "calculate delivered FPS");

    mock->audio({48000, 2, 42, {-32768, 0, 0, 16384}});
    const auto previewAudio = engine.tryPopPreviewAudio();
    const auto recordingAudio = engine.tryPopRecordingAudio();
    require(previewAudio && previewAudio == recordingAudio && recordingAudio->ptsNs == 42,
            "both consumers get the same immutable PCM chunk and timestamp");
    const auto levels = engine.audioLevels();
    require(std::abs(levels.leftDbfs) < 0.01F && std::abs(levels.rightDbfs + 6.0206F) < 0.01F,
            "full scale and half scale stereo peaks in dBFS");
    mock->audio({48000, 1, 43, {0, 0}});
    require(engine.audioLevels().leftDbfs <= -90 && engine.audioLevels().rightDbfs <= -90,
            "silence is represented by a finite meter floor");

    const auto snapshot = engine.diagnostics();
    require(snapshot.droppedFrames == 4 && snapshot.bufferOverruns == 5, "combine queue and backend metrics");
    require(mock->authReads == 0, "capture and diagnosis never read counters implicitly");
    const auto auth = engine.readAuthCountersReadOnly();
    require(auth && auth->readable && mock->authReads == 1, "explicitly read supported counters");

    const auto json = engine.exportSanitizedDiagnosticsJson();
    for (const auto* secret : {"serial-TEST-42", "/home/", "/dev/", "Users", "bootstrap"}) {
        require(json.find(secret) == std::string::npos, "diagnostic JSON excludes serials and local paths");
    }
    require(json.find("\"signalState\": \"Locked\"") != std::string::npos &&
            json.find("\"audioSampleRate\": 48000") != std::string::npos &&
            json.find("\"throughputMbps\": 0") != std::string::npos &&
            json.find("\"keySet0\": 7") != std::string::npos,
            "sanitized JSON preserves typed diagnostics and valid JSON numbers");
    require(mock->authReads == 1, "export uses the existing counter snapshot");

    engine.setRecordingEnabled(false);
    require(!engine.tryPopRecordingAudio(), "disable invalidates queued recording data");

    // VirtualCam latest-frame mailbox keeps only the newest frame without backlog.
    require(!engine.tryTakeVirtualCamFrame(), "virtual cam mailbox idle when disabled");
    engine.setVirtualCamEnabled(true);
    mock->video({2, 1, 4, PixelFormat::YUY2, 40, 4, {1, 2, 3, 4}});
    mock->video({2, 1, 4, PixelFormat::YUY2, 50, 5, {9, 8, 7, 6}});
    const auto vcamFrame = engine.tryTakeVirtualCamFrame();
    require(vcamFrame && vcamFrame->sequence == 5 && vcamFrame->payload.front() == 9,
            "virtual cam mailbox overwrites unread frames with the latest frame");
    require(!engine.tryTakeVirtualCamFrame(), "taking virtual cam frame empties the mailbox");
    engine.setVirtualCamEnabled(false);

    engine.stop();
    require(!engine.isRunning() && !mock->running, "stop the backend");
    engine.close();
    require(engine.signalState() == SignalState::Disconnected, "close clears the active signal");
}

#ifdef REJECTED_HAS_VIRTUALCAM
void testVirtualCamBuffer() {
    using namespace rejected::virtualcam;
    auto block = std::make_unique<SharedVideoBlock>();

    VideoFrame oddFrame{3, 2, 6, PixelFormat::YUY2, 10, 1, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
    require(!VirtualCamWriter::writeIntoBlock(*block, oddFrame, 100),
            "virtual cam buffer rejects odd widths");

    VideoFrame yuy2{2, 2, 4, PixelFormat::YUY2, 20, 2, {16, 128, 32, 128, 48, 128, 64, 128}};
    std::uint32_t slotUsed = 99;
    require(VirtualCamWriter::writeIntoBlock(*block, yuy2, 1000, &slotUsed),
            "virtual cam accepts packed 2x2 YUY2 frame");
    require(slotUsed < kSlotCount, "published slot stays within triple buffer");

    std::array<std::uint8_t, 16> out{};
    int w = 0;
    int h = 0;
    int stride = 0;
    require(VirtualCamReader::readFromBlock(*block, out.data(), 8, w, h, stride, 1100),
            "virtual cam reader copies valid YUY2 frame");
    require(w == 2 && h == 2 && stride == 4 && out[0] == 16 && out[6] == 64,
            "virtual cam reader preserves geometry and YUY2 bytes");
    require(!VirtualCamReader::readFromBlock(*block, out.data(), 4, w, h, stride, 1100),
            "virtual cam reader rejects destination smaller than frame size");
    require(!VirtualCamReader::readFromBlock(*block, out.data(), 8, w, h, stride, 5000, 2500),
            "virtual cam reader rejects stale writer heartbeats");

    VideoFrame bgra{2, 2, 8, PixelFormat::BGRA, 30, 3, {
        0, 255, 0, 255, 255, 0, 0, 255,
        0, 0, 255, 255, 255, 255, 255, 255,
    }};
    require(VirtualCamWriter::writeIntoBlock(*block, bgra, 1200),
            "virtual cam converts BGRA to YUY2");
    require(VirtualCamReader::readFromBlock(*block, out.data(), 8, w, h, stride, 1300),
            "virtual cam reads converted BGRA frame");

    VideoFrame nv12{2, 2, 2, PixelFormat::NV12, 40, 4, {
        80, 90,
        100, 110,
        120, 140,
    }};
    require(VirtualCamWriter::writeIntoBlock(*block, nv12, 1400),
            "virtual cam converts NV12 to YUY2");
    require(VirtualCamReader::readFromBlock(*block, out.data(), 8, w, h, stride, 1500),
            "virtual cam reads converted NV12 frame");
    require(out[0] == 80 && out[1] == 120 && out[2] == 90 && out[3] == 140,
            "NV12 conversion preserves luma and chroma pairs");
}
#endif

} // namespace

int main() {
    testRingBuffer();
    std::cout << "PASS BoundedRingBuffer non-blocking drop semantics\n";
    testHardwareSafety();
    std::cout << "PASS HardwareSafetyPolicy command auditing\n";
    testCaptureEngine();
    std::cout << "PASS CaptureEngine A/V routing, dBFS, and sanitized diagnostics\n";
#ifdef REJECTED_HAS_VIRTUALCAM
    testVirtualCamBuffer();
    std::cout << "PASS VirtualCam SharedVideoBuffer IPC conversions and bounds\n";
#endif
}
