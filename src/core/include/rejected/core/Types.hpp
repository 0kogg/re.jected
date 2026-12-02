#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace rejected::core {

enum class PixelFormat { Unknown, YUY2, NV12, BGRA, RGBA };
enum class SignalState { Disconnected, Initializing, NoCable, NoSignal, OutOfRange, Locked };
enum class DeviceCompatibilityStatus { Tested, Experimental, Partial, Unsupported, Research };

struct AuthCounterInfo {
    bool readable{};
    std::uint32_t keySet0{};
    std::uint32_t keySet1{};
    std::uint32_t keySet2{};
    std::uint32_t pwSet0{};
    std::uint32_t pwSet1{};
    std::uint32_t pwSet2{};
    std::uint32_t pwSet4{};
    std::string note;
};

struct DeviceCapabilities {
    std::vector<std::string> supportedInputs;
    bool supportsAudio{};
    bool supportsAuthCounterRead{};
    bool supportsPassthrough{};
    int maxWidth{};
    int maxHeight{};
    double maxFps{};
};

struct DeviceDescriptor {
    std::string backendId;
    std::string deviceId;
    std::string displayName;
    std::string manufacturer;
    std::string model;
    std::uint16_t usbVid{};
    std::uint16_t usbPid{};
    std::string usbSpeed;
    std::string platform;
    DeviceCompatibilityStatus compatibilityStatus{DeviceCompatibilityStatus::Experimental};
};

struct VideoFrame {
    int width{};
    int height{};
    int stride{};
    PixelFormat format{PixelFormat::Unknown};
    // Audio and video timestamps share a nanosecond timebase for the capture session.
    std::uint64_t ptsNs{};
    std::uint64_t sequence{};
    std::vector<std::uint8_t> payload;
};

struct AudioChunk {
    int sampleRate{};
    int channels{};
    std::uint64_t ptsNs{};
    // Interleaved signed 16-bit PCM.
    std::vector<std::int16_t> samples;
};

struct DiagnosticsSnapshot {
    std::uint16_t usbVid{};
    std::uint16_t usbPid{};
    std::string usbSpeed;
    std::string firmwareRevision;
    std::string hardwareRevision;
    int hdmiWidth{};
    int hdmiHeight{};
    double hdmiFps{};
    bool hdmiInterlaced{};
    PixelFormat colorFormat{PixelFormat::Unknown};
    double videoFpsDelivered{};
    int audioSampleRate{};
    std::uint64_t droppedFrames{};
    std::uint64_t bufferOverruns{};
    std::uint64_t usbTransferErrors{};
    double throughputMbps{};
    SignalState signalState{SignalState::Disconnected};
    std::string initStatus;
    AuthCounterInfo authCounters;
};

struct HardwareSafetyPolicy {
    static constexpr std::uint8_t firstAT88AuthOpcode = 0x05;
    static constexpr std::uint8_t lastAT88AuthOpcode = 0x09;
    static constexpr std::uint8_t spiWriteOpcode = 0x0D;
    static constexpr std::uint8_t spiEraseOpcode = 0x0F;
    static constexpr std::uint8_t spiAlternateWriteOpcode = 0x10;

    // Validators apply to decoded opcodes, never to bytes inside command payloads.
    static constexpr bool forbidAT88AuthOpcodes(std::uint8_t opcode) noexcept {
        return opcode >= firstAT88AuthOpcode && opcode <= lastAT88AuthOpcode;
    }

    static constexpr bool forbidSpiFlashWriteOpcodes(std::uint8_t opcode) noexcept {
        return opcode == spiWriteOpcode || opcode == spiEraseOpcode ||
               opcode == spiAlternateWriteOpcode;
    }

    // Model-specific command allowlists still apply after these exclusions.
    static constexpr bool isSafeOpcode(std::uint8_t opcode) noexcept {
        return !forbidAT88AuthOpcodes(opcode) && !forbidSpiFlashWriteOpcodes(opcode);
    }

    static constexpr bool auditOpcodes(std::span<const std::uint8_t> opcodes) noexcept {
        for (const auto opcode : opcodes) {
            if (!isSafeOpcode(opcode)) {
                return false;
            }
        }
        return true;
    }
};

} // namespace rejected::core
