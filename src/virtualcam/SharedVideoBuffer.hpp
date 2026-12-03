#pragma once

#include "rejected/core/Types.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace rejected::virtualcam {

inline constexpr std::uint32_t kSharedMagic = 0x43564A52U; // 'RJVC'
inline constexpr std::uint32_t kSharedVersion = 2U;
inline constexpr int kMaxWidth = 1920;
inline constexpr int kMaxHeight = 1080;
inline constexpr std::size_t kSlotCount = 3U;
inline constexpr std::size_t kMaxSlotBytes = static_cast<std::size_t>(kMaxWidth) * kMaxHeight * 2U;

struct SharedFrameSlot {
    std::uint64_t gen;
    std::uint64_t timestampNs;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t stride;
    std::uint32_t dataBytes;
    std::uint8_t pixels[kMaxSlotBytes];
};

struct SharedVideoBlock {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t activeSlot;
    std::uint32_t reserved;
    std::uint64_t sequence;
    std::uint64_t heartbeatMs;
    std::uint64_t writerEpoch;
    SharedFrameSlot frameSlots[kSlotCount];
};

static_assert(std::is_standard_layout_v<SharedFrameSlot>);
static_assert(std::is_standard_layout_v<SharedVideoBlock>);
static_assert(std::is_trivially_copyable_v<SharedFrameSlot>);
static_assert(std::is_trivially_copyable_v<SharedVideoBlock>);
static_assert(offsetof(SharedVideoBlock, magic) == 0);
static_assert(offsetof(SharedVideoBlock, version) == 4);
static_assert(offsetof(SharedVideoBlock, activeSlot) == 8);
static_assert(offsetof(SharedVideoBlock, sequence) == 16);
static_assert(offsetof(SharedVideoBlock, heartbeatMs) == 24);
static_assert(offsetof(SharedVideoBlock, writerEpoch) == 32);
static_assert(offsetof(SharedVideoBlock, frameSlots) == 40);
static_assert(std::atomic_ref<std::uint32_t>::is_always_lock_free);
static_assert(std::atomic_ref<std::uint64_t>::is_always_lock_free);

// Writes full-resolution YUY2 frames into a triple-buffered shared memory block.
class VirtualCamWriter {
public:
    VirtualCamWriter();
    ~VirtualCamWriter();

    VirtualCamWriter(const VirtualCamWriter&) = delete;
    VirtualCamWriter& operator=(const VirtualCamWriter&) = delete;

    bool open();
    void close();
    bool isOpen() const noexcept;

    // Converts incoming VideoFrame (YUY2, BGRA, RGBA, NV12) to YUY2 and publishes it.
    // Returns false (non-blocking drop) if not open or all slots are locked by readers.
    bool publishFrame(const core::VideoFrame& frame, std::uint64_t nowMs);

    // Clear active heartbeat (renders downstream standby immediately without tearing).
    void clearSignal();

    // Pure helper usable in unit tests without OS shared-memory handles.
    static bool writeIntoBlock(SharedVideoBlock& block, const core::VideoFrame& frame,
                               std::uint64_t nowMs, std::uint32_t* outSlot = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Reads the newest YUY2 frame from the triple-buffered shared memory block.
class VirtualCamReader {
public:
    VirtualCamReader();
    ~VirtualCamReader();

    VirtualCamReader(const VirtualCamReader&) = delete;
    VirtualCamReader& operator=(const VirtualCamReader&) = delete;

    bool open();
    void close();

    // Copies latest YUY2 frame into caller-owned buffer. Returns false if inactive or stale.
    bool copyLatestYuy2(std::uint8_t* dst, std::size_t dstCapacity,
                        int& outWidth, int& outHeight, int& outStride,
                        std::uint64_t nowMs, std::uint64_t staleAfterMs = 2500);

    static bool readFromBlock(const SharedVideoBlock& block,
                              std::uint8_t* dst, std::size_t dstCapacity,
                              int& outWidth, int& outHeight, int& outStride,
                              std::uint64_t nowMs, std::uint64_t staleAfterMs = 2500);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rejected::virtualcam
