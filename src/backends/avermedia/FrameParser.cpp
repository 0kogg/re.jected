#include "FrameParser.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>

namespace rejected::backends::avermedia {
namespace {

constexpr std::size_t maxPixels = 2'304'000;
constexpr std::size_t maxAudioBytes = 32 * 1024;
constexpr std::size_t dmaBlock = 16 * 1024;
constexpr std::size_t dmaPair = 2 * dmaBlock;
constexpr std::size_t dmaLookahead = dmaPair + 12;
constexpr std::uint8_t videoStart = 0xc0;
constexpr std::uint8_t videoEnd = 0xc1;
constexpr std::uint8_t audioStart = 0x58;
constexpr std::uint8_t clockRecovering = 1u << 4;

bool marker(const std::uint8_t* p)
{
    return p[0] == 0 && p[1] == 0xff && p[2] == 0xff;
}

bool validHeader(const std::uint8_t* p, bool gc)
{
    return p[0] != 0 && (gc || p[1] == 1) &&
           p[3] == static_cast<std::uint8_t>(p[0] + p[1] + p[2] - 0x40);
}

bool validTrailer(const std::uint8_t* p)
{
    return p[4] == static_cast<std::uint8_t>(p[0] + p[1] + p[2] + p[3] - 0x3f);
}

} // namespace

FrameParser::FrameParser(bool detectSwappedDma)
    : detectSwappedDma_(detectSwappedDma),
      order_(detectSwappedDma ? DmaOrder::Unknown : DmaOrder::Normal)
{
}

void FrameParser::setCallbacks(VideoCallback video, AudioCallback audio)
{
    onVideo_ = std::move(video);
    onAudio_ = std::move(audio);
}

void FrameParser::setVideoMode(VideoMode mode)
{
    if (mode_ == mode)
        return;
    mode_ = mode;
    resetDecoder();

    expectedVideoBytes_ = 0;
    if (mode.width <= 0 || mode.height <= 0 || mode.width % 2 != 0 ||
        (mode.interlaced && mode.height % 2 != 0) ||
        static_cast<std::size_t>(mode.width) > maxPixels / mode.height)
        return;
    const auto bytes = static_cast<std::size_t>(mode.width) * mode.height * 2;
    expectedVideoBytes_ = mode.interlaced ? bytes / 2 : bytes;
    video_.reserve(expectedVideoBytes_);
    if (mode.interlaced)
        fields_.resize(bytes);
}

void FrameParser::resetDecoder()
{
    input_.clear();
    video_.clear();
    audio_.clear();
    audioRemaining_ = 0;
    sequence_ = 0;
    fieldMask_ = 0;
    cleanFrames_ = 0;
    inVideo_ = false;
    audioAllowed_ = false;
}

void FrameParser::resetForGap()
{
    if (inVideo_ || fieldMask_ != 0)
        ++droppedFrames_;
    resetDecoder();
    dma_.clear();
    dmaScan_ = 0;
    dmaSav_.reset();
    dmaPhase_ = 0;
    dmaObservations_.clear();
    dmaCandidate_.reset();
    order_ = detectSwappedDma_ ? DmaOrder::Unknown : DmaOrder::Normal;
}

void FrameParser::startFrame(const std::uint8_t* header)
{
    const auto next = sequence_ == 0xff ? 1 : sequence_ + 1;
    if (inVideo_ || (sequence_ != 0 && header[0] != next)) {
        ++droppedFrames_;
        fieldMask_ = 0;
        cleanFrames_ = 0;
    }
    sequence_ = header[0];
    fieldFlags_ = header[2];
    video_.clear();
    inVideo_ = true;
    audioAllowed_ = false;
}

void FrameParser::finishFrame(const std::uint8_t* trailer)
{
    inVideo_ = false;
    const bool recovering = !detectSwappedDma_ && (trailer[2] & clockRecovering) != 0;
    if (trailer[0] != sequence_ || recovering || expectedVideoBytes_ == 0 ||
        video_.size() != expectedVideoBytes_) {
        ++droppedFrames_;
        cleanFrames_ = 0;
        fieldMask_ = 0;
        return;
    }

    cleanFrames_ = std::min(cleanFrames_ + 1, 2u);
    audioAllowed_ = cleanFrames_ >= 2;
    if (!mode_.interlaced) {
        if (onVideo_)
            onVideo_(mode_, video_);
        return;
    }

    const unsigned parity = fieldFlags_ & 1;
    const auto stride = static_cast<std::size_t>(mode_.width) * 2;
    for (std::size_t i = 0; i < static_cast<std::size_t>(mode_.height) / 2; ++i)
        std::memcpy(fields_.data() + (i * 2 + parity) * stride, video_.data() + i * stride, stride);
    const auto field = 1u << parity;
    if (fieldMask_ & field)
        ++droppedFrames_;
    fieldMask_ |= field;
    if (fieldMask_ == 3) {
        fieldMask_ = 0;
        if (onVideo_)
            onVideo_(mode_, fields_);
    }
}

void FrameParser::parse(std::span<const std::uint8_t> bytes)
{
    input_.insert(input_.end(), bytes.begin(), bytes.end());
    std::size_t pos = 0;
    std::size_t videoStartPos = 0;
    const auto appendVideo = [&](std::size_t end) {
        if (!inVideo_)
            return;
        if (end - videoStartPos > expectedVideoBytes_ - video_.size()) {
            ++droppedFrames_;
            inVideo_ = false;
            fieldMask_ = 0;
            cleanFrames_ = 0;
            return;
        }
        video_.insert(video_.end(), input_.begin() + videoStartPos, input_.begin() + end);
    };

    while (pos < input_.size()) {
        if (audioRemaining_ != 0) {
            const auto count = std::min(audioRemaining_, input_.size() - pos);
            if (audioAllowed_)
                audio_.insert(audio_.end(), input_.begin() + pos, input_.begin() + pos + count);
            pos += count;
            audioRemaining_ -= count;
            if (audioRemaining_ == 0 && audioAllowed_ && onAudio_) {
                samples_.resize(audio_.size() / 2);
                for (std::size_t i = 0; i < samples_.size(); ++i) {
                    const auto word = static_cast<std::uint16_t>(audio_[i * 2] | (audio_[i * 2 + 1] << 8));
                    samples_[i] = std::bit_cast<std::int16_t>(word);
                }
                onAudio_(samples_);
            }
            continue;
        }

        if (input_.size() - pos < 4)
            break;
        const auto* p = input_.data() + pos;
        if (marker(p)) {
            if (p[3] == videoStart) {
                if (input_.size() - pos < 8)
                    break;
                if (validHeader(p + 4, detectSwappedDma_)) {
                    startFrame(p + 4);
                    pos += 8;
                    videoStartPos = pos;
                    continue;
                }
            } else if (p[3] == videoEnd && inVideo_) {
                if (input_.size() - pos < 12)
                    break;
                if (validTrailer(p + 4)) {
                    appendVideo(pos);
                    if (inVideo_)
                        finishFrame(p + 4);
                    pos += 12;
                    continue;
                }
            } else if (p[3] == audioStart && !inVideo_) {
                if (input_.size() - pos < 8)
                    break;
                const auto size = (static_cast<std::size_t>(p[4]) << 24) |
                                  (static_cast<std::size_t>(p[5]) << 16) |
                                  (static_cast<std::size_t>(p[6]) << 8) | p[7];
                if (size != 0 && size <= maxAudioBytes && size % 4 == 0) {
                    audio_.clear();
                    audioRemaining_ = size;
                    pos += 8;
                    continue;
                }
            }
        }
        // Video payload is word aligned to its last valid start marker.
        pos += inVideo_ ? 4 : 1;
    }

    appendVideo(pos);
    input_.erase(input_.begin(), input_.begin() + pos);
}

void FrameParser::scanDmaOrder()
{
    // A valid trailer for a different frame immediately after a start marker
    // identifies the swapped ping-pong phase. See lgx2userspace PROTOCOL.md.
    while (dmaScan_ + 12 <= dma_.size()) {
        if (dmaSav_ && dmaScan_ - *dmaSav_ >= dmaPair) {
            dmaObservations_.push_back({*dmaSav_, DmaOrder::Normal});
            dmaSav_.reset();
        }
        const auto offset = dmaScan_++;
        const auto* p = dma_.data() + offset;
        if (!marker(p))
            continue;
        if (p[3] == videoStart && validHeader(p + 4, true)) {
            if (dmaSav_)
                dmaObservations_.push_back({*dmaSav_, DmaOrder::Normal});
            dmaSav_ = offset;
            dmaSequence_ = p[4];
        } else if (dmaSav_ && p[3] == videoEnd && validTrailer(p + 4)) {
            dmaObservations_.push_back({*dmaSav_, p[4] == dmaSequence_ ? DmaOrder::Normal : DmaOrder::Swapped});
            dmaSav_.reset();
        }
    }
}

bool FrameParser::applyDmaObservation(Observation observation)
{
    const auto phase = observation.offset % dmaPair;
    if (observation.order == order_ && (order_ != DmaOrder::Swapped || phase == dmaPhase_)) {
        dmaCandidate_.reset();
        return false;
    }
    if (order_ != DmaOrder::Unknown &&
        (!dmaCandidate_ || dmaCandidate_->order != observation.order ||
         (observation.order == DmaOrder::Swapped && dmaCandidate_->offset != phase))) {
        dmaCandidate_ = Observation{phase, observation.order};
        return false;
    }

    if (inVideo_ || fieldMask_ != 0)
        ++droppedFrames_;
    resetDecoder();
    order_ = observation.order;
    dmaPhase_ = phase;
    dmaCandidate_.reset();
    return true;
}

void FrameParser::emitDma()
{
    if (dma_.size() <= dmaLookahead)
        return;
    const auto limit = dma_.size() - dmaLookahead;
    std::size_t pos = 0;
    while (pos < limit) {
        const auto next = dmaObservations_.empty() ? dma_.size() : dmaObservations_.front().offset;
        if (next == pos) {
            applyDmaObservation(dmaObservations_.front());
            dmaObservations_.pop_front();
            continue;
        }
        if (order_ == DmaOrder::Swapped) {
            if (limit - pos < dmaPair)
                break;
            if (next - pos < dmaPair) {
                if (applyDmaObservation(dmaObservations_.front()))
                    pos = next;
                dmaObservations_.pop_front();
                continue;
            }
            parse(std::span(dma_).subspan(pos + dmaBlock, dmaBlock));
            parse(std::span(dma_).subspan(pos, dmaBlock));
            pos += dmaPair;
        } else {
            const auto end = std::min(next, limit);
            if (order_ == DmaOrder::Normal)
                parse(std::span(dma_).subspan(pos, end - pos));
            pos = end;
        }
    }

    dma_.erase(dma_.begin(), dma_.begin() + pos);
    dmaScan_ -= pos;
    dmaPhase_ = (dmaPhase_ + dmaPair - pos % dmaPair) % dmaPair;
    if (dmaCandidate_)
        dmaCandidate_->offset = (dmaCandidate_->offset + dmaPair - pos % dmaPair) % dmaPair;
    if (dmaSav_)
        *dmaSav_ -= pos;
    for (auto& observation : dmaObservations_)
        observation.offset -= pos;
}

void FrameParser::feed(std::span<const std::uint8_t> bytes)
{
    if (detectSwappedDma_) {
        dma_.insert(dma_.end(), bytes.begin(), bytes.end());
        scanDmaOrder();
        emitDma();
    } else if (!bytes.empty()) {
        parse(bytes);
    }
}

} // namespace rejected::backends::avermedia
