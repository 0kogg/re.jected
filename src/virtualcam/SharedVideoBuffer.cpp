#include "SharedVideoBuffer.hpp"

#include <atomic>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace rejected::virtualcam {
namespace {

inline std::uint8_t clampByte(int v) noexcept {
    return static_cast<std::uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
}

// BT.709 RGB -> YCbCr (studio swing 16..235 luma, 16..240 chroma).
void rgbPairToYuy2(std::uint8_t r0, std::uint8_t g0, std::uint8_t b0,
                   std::uint8_t r1, std::uint8_t g1, std::uint8_t b1,
                   std::uint8_t* dst) noexcept {
    const int y0 = ((47 * r0 + 157 * g0 + 16 * b0 + 128) >> 8) + 16;
    const int y1 = ((47 * r1 + 157 * g1 + 16 * b1 + 128) >> 8) + 16;
    const int rm = (r0 + r1 + 1) >> 1;
    const int gm = (g0 + g1 + 1) >> 1;
    const int bm = (b0 + b1 + 1) >> 1;
    const int u = ((-26 * rm - 86 * gm + 112 * bm + 128) >> 8) + 128;
    const int v = ((112 * rm - 102 * gm - 10 * bm + 128) >> 8) + 128;
    dst[0] = clampByte(y0);
    dst[1] = clampByte(u);
    dst[2] = clampByte(y1);
    dst[3] = clampByte(v);
}

bool convertToYuy2(const core::VideoFrame& source, std::uint8_t* dst, std::uint32_t outStride) noexcept {
    if (!dst || source.width < 2 || source.height < 2 || source.stride <= 0
        || source.width > kMaxWidth || source.height > kMaxHeight
        || (source.width & 1) != 0) {
        return false;
    }

    const auto width = static_cast<std::size_t>(source.width);
    const auto height = static_cast<std::size_t>(source.height);
    const auto srcStride = static_cast<std::size_t>(source.stride);
    const std::size_t rowBytes = width * 2U;
    if (outStride < rowBytes)
        return false;
    const auto* src = source.payload.data();

    switch (source.format) {
    case core::PixelFormat::YUY2: {
        if (srcStride < rowBytes || source.payload.size() < srcStride * (height - 1U) + rowBytes)
            return false;
        for (std::size_t y = 0; y < height; ++y)
            std::memcpy(dst + y * outStride, src + y * srcStride, rowBytes);
        return true;
    }

    case core::PixelFormat::BGRA:
    case core::PixelFormat::RGBA: {
        const std::size_t rgbRow = width * 4U;
        if (srcStride < rgbRow || source.payload.size() < srcStride * (height - 1U) + rgbRow)
            return false;
        const bool isBgra = source.format == core::PixelFormat::BGRA;
        for (std::size_t y = 0; y < height; ++y) {
            const auto* row = src + y * srcStride;
            auto* out = dst + y * outStride;
            for (std::size_t x = 0; x < width; x += 2) {
                const auto* p0 = row + x * 4;
                const auto* p1 = row + (x + 1) * 4;
                const auto r0 = isBgra ? p0[2] : p0[0];
                const auto b0 = isBgra ? p0[0] : p0[2];
                const auto r1 = isBgra ? p1[2] : p1[0];
                const auto b1 = isBgra ? p1[0] : p1[2];
                rgbPairToYuy2(r0, p0[1], b0, r1, p1[1], b1, out + x * 2);
            }
        }
        return true;
    }

    case core::PixelFormat::NV12: {
        if ((height & 1U) != 0)
            return false;
        const std::size_t chromaRows = height / 2U;
        if (srcStride < width || source.payload.size() < srcStride * (height + chromaRows - 1U) + width)
            return false;
        const auto* uvBase = src + srcStride * height;
        for (std::size_t y = 0; y < height; ++y) {
            const auto* yRow = src + y * srcStride;
            const auto* uvRow = uvBase + (y / 2) * srcStride;
            auto* out = dst + y * outStride;
            for (std::size_t x = 0; x < width; x += 2) {
                out[x * 2 + 0] = yRow[x];
                out[x * 2 + 1] = uvRow[x];
                out[x * 2 + 2] = yRow[x + 1];
                out[x * 2 + 3] = uvRow[x + 1];
            }
        }
        return true;
    }

    default:
        return false;
    }
}

bool writeSlotAndPublish(SharedVideoBlock& block, std::uint32_t slotIdx,
                         const core::VideoFrame& frame, std::uint64_t nowMs) {
    if (nowMs == 0)
        nowMs = 1;
    const std::size_t yuy2Stride = static_cast<std::size_t>(frame.width) * 2U;
    const std::size_t totalBytes = yuy2Stride * static_cast<std::size_t>(frame.height);
    if (totalBytes == 0 || totalBytes > kMaxSlotBytes || slotIdx >= kSlotCount)
        return false;

    auto& slot = block.frameSlots[slotIdx];
    std::atomic_ref<std::uint64_t> genRef(slot.gen);
    const std::uint64_t g0 = genRef.load(std::memory_order_relaxed);
    const std::uint64_t odd = (g0 & 1ULL) ? g0 : (g0 + 1ULL);
    genRef.store(odd, std::memory_order_release);

    if (!convertToYuy2(frame, slot.pixels, static_cast<std::uint32_t>(yuy2Stride))) {
        return false;
    }

    slot.width = static_cast<std::uint32_t>(frame.width);
    slot.height = static_cast<std::uint32_t>(frame.height);
    slot.stride = static_cast<std::uint32_t>(yuy2Stride);
    slot.dataBytes = static_cast<std::uint32_t>(totalBytes);
    slot.timestampNs = frame.ptsNs;

    genRef.store(odd + 1ULL, std::memory_order_release);
    std::atomic_ref<std::uint32_t>(block.activeSlot).store(slotIdx, std::memory_order_release);
    std::atomic_ref<std::uint64_t>(block.sequence).fetch_add(1, std::memory_order_release);
    std::atomic_ref<std::uint64_t>(block.heartbeatMs).store(nowMs, std::memory_order_release);
    return true;
}

bool validateAndCopySlot(const SharedFrameSlot& slot, std::uint8_t* dst, std::size_t dstCapacity,
                         int& outWidth, int& outHeight, int& outStride) {
    const std::uint64_t genBefore = std::atomic_ref<const std::uint64_t>(slot.gen).load(std::memory_order_acquire);
    if (genBefore & 1ULL)
        return false;

    const std::uint32_t w = slot.width;
    const std::uint32_t h = slot.height;
    const std::uint32_t s = slot.stride;
    const std::uint32_t bytes = slot.dataBytes;
    if (w < 2 || h < 2 || w > kMaxWidth || h > kMaxHeight || (w & 1U) != 0)
        return false;

    const std::size_t expectedStride = static_cast<std::size_t>(w) * 2U;
    const std::size_t expectedBytes = expectedStride * static_cast<std::size_t>(h);
    if (static_cast<std::size_t>(s) != expectedStride
        || static_cast<std::size_t>(bytes) != expectedBytes
        || expectedBytes > kMaxSlotBytes
        || expectedBytes > dstCapacity) {
        return false;
    }

    std::memcpy(dst, slot.pixels, expectedBytes);
    const std::uint64_t genAfter = std::atomic_ref<const std::uint64_t>(slot.gen).load(std::memory_order_acquire);
    if (genBefore != genAfter)
        return false;

    outWidth = static_cast<int>(w);
    outHeight = static_cast<int>(h);
    outStride = static_cast<int>(s);
    return true;
}

#ifdef _WIN32
constexpr wchar_t kMappingName[] = L"Local\\REjectedVirtualCamV2";
constexpr wchar_t kWriterMutexName[] = L"Local\\REjectedVirtualCamWriterV2";
constexpr const wchar_t* kSlotMutexNames[kSlotCount] = {
    L"Local\\REjectedVirtualCamSlot0V2",
    L"Local\\REjectedVirtualCamSlot1V2",
    L"Local\\REjectedVirtualCamSlot2V2",
};

bool tryAcquireZeroWait(HANDLE mutex) noexcept {
    if (!mutex)
        return false;
    const DWORD wait = WaitForSingleObject(mutex, 0);
    return wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED;
}

bool acquireSlotWait(HANDLE mutex, DWORD timeoutMs) noexcept {
    if (!mutex)
        return false;
    const DWORD wait = WaitForSingleObject(mutex, timeoutMs);
    return wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED;
}
#endif

} // namespace

struct VirtualCamWriter::Impl {
#ifdef _WIN32
    HANDLE writerMutex{};
    bool writerOwned{};
    HANDLE mapping{};
    HANDLE slotMutexes[kSlotCount]{};
#endif
    SharedVideoBlock* block{};
};

VirtualCamWriter::VirtualCamWriter()
    : impl_(std::make_unique<Impl>()) {}

VirtualCamWriter::~VirtualCamWriter() {
    close();
}

bool VirtualCamWriter::open() {
    if (impl_->block)
        return true;
#ifdef _WIN32
    impl_->writerMutex = CreateMutexW(nullptr, FALSE, kWriterMutexName);
    if (!impl_->writerMutex || !tryAcquireZeroWait(impl_->writerMutex)) {
        if (impl_->writerMutex) {
            CloseHandle(impl_->writerMutex);
            impl_->writerMutex = nullptr;
        }
        return false;
    }
    impl_->writerOwned = true;

    for (std::size_t i = 0; i < kSlotCount; ++i) {
        impl_->slotMutexes[i] = CreateMutexW(nullptr, FALSE, kSlotMutexNames[i]);
        if (!impl_->slotMutexes[i]) {
            close();
            return false;
        }
    }

    const ULONGLONG mapSize = sizeof(SharedVideoBlock);
    impl_->mapping = CreateFileMappingW(
        INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
        static_cast<DWORD>(mapSize >> 32), static_cast<DWORD>(mapSize & 0xFFFFFFFFULL),
        kMappingName);
    if (!impl_->mapping) {
        close();
        return false;
    }

    impl_->block = static_cast<SharedVideoBlock*>(
        MapViewOfFile(impl_->mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedVideoBlock)));
    if (!impl_->block) {
        close();
        return false;
    }

    if (impl_->block->magic != kSharedMagic || impl_->block->version != kSharedVersion) {
        std::atomic_ref<std::uint32_t>(impl_->block->activeSlot).store(0, std::memory_order_relaxed);
        std::atomic_ref<std::uint64_t>(impl_->block->sequence).store(0, std::memory_order_relaxed);
        std::atomic_ref<std::uint64_t>(impl_->block->heartbeatMs).store(0, std::memory_order_relaxed);
        for (auto& slot : impl_->block->frameSlots) {
            std::atomic_ref<std::uint64_t>(slot.gen).store(0, std::memory_order_relaxed);
            slot.width = 0;
            slot.height = 0;
            slot.stride = 0;
            slot.dataBytes = 0;
            slot.timestampNs = 0;
        }
        impl_->block->magic = kSharedMagic;
        impl_->block->version = kSharedVersion;
    }
    std::atomic_ref<std::uint64_t>(impl_->block->heartbeatMs).store(0, std::memory_order_release);
    std::atomic_ref<std::uint64_t>(impl_->block->writerEpoch).fetch_add(1, std::memory_order_acq_rel);
    return true;
#else
    return false;
#endif
}

void VirtualCamWriter::clearSignal() {
    if (impl_->block) {
        std::atomic_ref<std::uint64_t>(impl_->block->heartbeatMs).store(0, std::memory_order_release);
    }
}

void VirtualCamWriter::close() {
#ifdef _WIN32
    if (impl_->block) {
        std::atomic_ref<std::uint64_t>(impl_->block->heartbeatMs).store(0, std::memory_order_release);
        UnmapViewOfFile(impl_->block);
        impl_->block = nullptr;
    }
    if (impl_->mapping) {
        CloseHandle(impl_->mapping);
        impl_->mapping = nullptr;
    }
    for (HANDLE& slotMutex : impl_->slotMutexes) {
        if (slotMutex) {
            CloseHandle(slotMutex);
            slotMutex = nullptr;
        }
    }
    if (impl_->writerMutex) {
        if (impl_->writerOwned)
            ReleaseMutex(impl_->writerMutex);
        CloseHandle(impl_->writerMutex);
        impl_->writerMutex = nullptr;
        impl_->writerOwned = false;
    }
#endif
}

bool VirtualCamWriter::isOpen() const noexcept {
    return impl_->block != nullptr;
}

bool VirtualCamWriter::publishFrame(const core::VideoFrame& frame, std::uint64_t nowMs) {
    if (!impl_->block)
        return false;
#ifdef _WIN32
    if (frame.width < 2 || frame.height < 2 || frame.width > kMaxWidth || frame.height > kMaxHeight
        || (frame.width & 1) != 0) {
        return false;
    }

    const std::uint32_t curActive =
        std::atomic_ref<std::uint32_t>(impl_->block->activeSlot).load(std::memory_order_acquire) % kSlotCount;
    for (std::size_t step = 1; step < kSlotCount; ++step) {
        const std::uint32_t cand = static_cast<std::uint32_t>((curActive + step) % kSlotCount);
        if (tryAcquireZeroWait(impl_->slotMutexes[cand])) {
            const bool ok = writeSlotAndPublish(*impl_->block, cand, frame, nowMs);
            ReleaseMutex(impl_->slotMutexes[cand]);
            return ok;
        }
    }
    return false;
#else
    return writeIntoBlock(*impl_->block, frame, nowMs);
#endif
}

bool VirtualCamWriter::writeIntoBlock(SharedVideoBlock& block, const core::VideoFrame& frame,
                                      std::uint64_t nowMs, std::uint32_t* outSlot) {
    if (frame.width < 2 || frame.height < 2 || frame.width > kMaxWidth || frame.height > kMaxHeight
        || (frame.width & 1) != 0) {
        return false;
    }

    if (block.magic != kSharedMagic || block.version != kSharedVersion) {
        block.magic = kSharedMagic;
        block.version = kSharedVersion;
        std::atomic_ref<std::uint32_t>(block.activeSlot).store(0, std::memory_order_relaxed);
        std::atomic_ref<std::uint64_t>(block.sequence).store(0, std::memory_order_relaxed);
        std::atomic_ref<std::uint64_t>(block.heartbeatMs).store(0, std::memory_order_relaxed);
    }

    const std::uint32_t curActive =
        std::atomic_ref<std::uint32_t>(block.activeSlot).load(std::memory_order_relaxed) % kSlotCount;
    const std::uint32_t nextSlot = static_cast<std::uint32_t>((curActive + 1U) % kSlotCount);
    if (!writeSlotAndPublish(block, nextSlot, frame, nowMs))
        return false;
    if (outSlot)
        *outSlot = nextSlot;
    return true;
}

struct VirtualCamReader::Impl {
#ifdef _WIN32
    HANDLE mapping{};
    HANDLE slotMutexes[kSlotCount]{};
#endif
    const SharedVideoBlock* block{};
};

VirtualCamReader::VirtualCamReader()
    : impl_(std::make_unique<Impl>()) {}

VirtualCamReader::~VirtualCamReader() {
    close();
}

bool VirtualCamReader::open() {
    if (impl_->block)
        return true;
#ifdef _WIN32
    impl_->mapping = OpenFileMappingW(FILE_MAP_READ, FALSE, kMappingName);
    if (!impl_->mapping)
        return false;
    impl_->block = static_cast<const SharedVideoBlock*>(
        MapViewOfFile(impl_->mapping, FILE_MAP_READ, 0, 0, sizeof(SharedVideoBlock)));
    if (!impl_->block) {
        close();
        return false;
    }
    for (std::size_t i = 0; i < kSlotCount; ++i) {
        impl_->slotMutexes[i] = CreateMutexW(nullptr, FALSE, kSlotMutexNames[i]);
        if (!impl_->slotMutexes[i]) {
            close();
            return false;
        }
    }
    return true;
#else
    return false;
#endif
}

void VirtualCamReader::close() {
#ifdef _WIN32
    if (impl_->block) {
        UnmapViewOfFile(impl_->block);
        impl_->block = nullptr;
    }
    if (impl_->mapping) {
        CloseHandle(impl_->mapping);
        impl_->mapping = nullptr;
    }
    for (HANDLE& slotMutex : impl_->slotMutexes) {
        if (slotMutex) {
            CloseHandle(slotMutex);
            slotMutex = nullptr;
        }
    }
#endif
}

bool VirtualCamReader::copyLatestYuy2(std::uint8_t* dst, std::size_t dstCapacity,
                                      int& outWidth, int& outHeight, int& outStride,
                                      std::uint64_t nowMs, std::uint64_t staleAfterMs) {
    if (!dst || (!impl_->block && !open()))
        return false;
#ifdef _WIN32
    const auto* block = impl_->block;
    if (!block || block->magic != kSharedMagic || block->version != kSharedVersion)
        return false;

    const std::uint64_t hb = std::atomic_ref<const std::uint64_t>(block->heartbeatMs).load(std::memory_order_acquire);
    if (hb == 0 || (nowMs > hb && nowMs - hb > staleAfterMs)) {
        if (hb == 0)
            close();
        return false;
    }

    const std::uint32_t idx =
        std::atomic_ref<const std::uint32_t>(block->activeSlot).load(std::memory_order_acquire) % kSlotCount;
    HANDLE slotMutex = impl_->slotMutexes[idx];
    if (!acquireSlotWait(slotMutex, 5))
        return false;

    const bool ok = validateAndCopySlot(block->frameSlots[idx], dst, dstCapacity,
                                        outWidth, outHeight, outStride);
    ReleaseMutex(slotMutex);
    return ok;
#else
    const bool ok = readFromBlock(*impl_->block, dst, dstCapacity, outWidth, outHeight, outStride,
                                  nowMs, staleAfterMs);
    if (!ok && impl_->block
        && std::atomic_ref<const std::uint64_t>(impl_->block->heartbeatMs).load(std::memory_order_acquire) == 0) {
        close();
    }
    return ok;
#endif
}

bool VirtualCamReader::readFromBlock(const SharedVideoBlock& block,
                                     std::uint8_t* dst, std::size_t dstCapacity,
                                     int& outWidth, int& outHeight, int& outStride,
                                     std::uint64_t nowMs, std::uint64_t staleAfterMs) {
    if (!dst || block.magic != kSharedMagic || block.version != kSharedVersion)
        return false;

    const std::uint64_t hb = std::atomic_ref<const std::uint64_t>(block.heartbeatMs).load(std::memory_order_acquire);
    if (hb == 0 || (nowMs > hb && nowMs - hb > staleAfterMs))
        return false;

    const std::uint32_t idx =
        std::atomic_ref<const std::uint32_t>(block.activeSlot).load(std::memory_order_acquire) % kSlotCount;
    const auto& slot = block.frameSlots[idx];

    for (int attempt = 0; attempt < 3; ++attempt) {
        if (validateAndCopySlot(slot, dst, dstCapacity, outWidth, outHeight, outStride))
            return true;
    }
    return false;
}

} // namespace rejected::virtualcam
