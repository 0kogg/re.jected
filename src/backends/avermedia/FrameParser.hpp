#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace rejected::backends::avermedia {

class FrameParser {
public:
    enum class DmaOrder { Unknown, Normal, Swapped };
    struct VideoMode {
        int width{};
        int height{};
        bool interlaced{};
        bool operator==(const VideoMode&) const = default;
    };

    // Payload views are valid for the duration of the callback.
    using VideoCallback = std::function<void(VideoMode, std::span<const std::uint8_t>)>;
    using AudioCallback = std::function<void(std::span<const std::int16_t>)>;

    explicit FrameParser(bool detectSwappedDma = false);
    void setVideoMode(VideoMode mode);
    void setCallbacks(VideoCallback video, AudioCallback audio);
    void feed(std::span<const std::uint8_t> bytes);
    void resetForGap();

    DmaOrder dmaOrder() const { return order_; }
    std::uint64_t droppedFrames() const { return droppedFrames_; }

private:
    struct Observation {
        std::size_t offset;
        DmaOrder order;
    };

    void parse(std::span<const std::uint8_t> bytes);
    void startFrame(const std::uint8_t* header);
    void finishFrame(const std::uint8_t* trailer);
    void resetDecoder();
    void scanDmaOrder();
    bool applyDmaObservation(Observation observation);
    void emitDma();

    bool detectSwappedDma_;
    VideoMode mode_;
    std::size_t expectedVideoBytes_{};
    VideoCallback onVideo_;
    AudioCallback onAudio_;
    std::vector<std::uint8_t> input_;
    std::vector<std::uint8_t> video_;
    std::vector<std::uint8_t> fields_;
    std::vector<std::uint8_t> audio_;
    std::vector<std::int16_t> samples_;
    std::size_t audioRemaining_{};
    std::uint8_t sequence_{};
    std::uint8_t fieldFlags_{};
    unsigned fieldMask_{};
    unsigned cleanFrames_{};
    bool inVideo_{};
    bool audioAllowed_{};
    std::uint64_t droppedFrames_{};

    std::vector<std::uint8_t> dma_;
    std::size_t dmaScan_{};
    std::optional<std::size_t> dmaSav_;
    std::uint8_t dmaSequence_{};
    std::deque<Observation> dmaObservations_;
    DmaOrder order_;
    std::size_t dmaPhase_{};
    std::optional<Observation> dmaCandidate_;
};

} // namespace rejected::backends::avermedia
