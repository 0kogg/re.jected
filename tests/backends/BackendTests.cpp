#include "avermedia/AvermediaModels.hpp"
#include "avermedia/BootstrapData.hpp"
#include "avermedia/FrameParser.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace rejected::backends::avermedia;

namespace {

void require(bool condition, const char* message)
{
    if (!condition) {
        std::cerr << "FAIL " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void testBootstrap()
{
    require(auditBootstrapSequence(cv710FastBootstrap), "stripped CV710 bootstrap should pass");
    for (auto opcode : {0x05, 0x06, 0x07, 0x08, 0x09, 0x0d, 0x0f, 0x10}) {
        std::ostringstream injected;
        injected << cv710FastBootstrap << "\n\t>" << std::hex << std::setw(2) << std::setfill('0') << opcode << "B6005001";
        require(!auditBootstrapSequence(injected.str()), "every forbidden first-byte opcode should fail");
    }
    require(auditBootstrapSequence(" \t>0105060708090D0f10\n<512"), "safe opcode with matching payload bytes should pass");
    for (const auto* malformed : {"", ">0", ">0x10", ">01>0500", ">+1", ">GG", ">01 <0",
                                  ">01 <513", ">01 <1x", ">01 >", "<512"})
        require(!auditBootstrapSequence(malformed), "malformed bootstrap should fail");

    std::string error;
    const auto transfers = bootstrapForDevice(0x07ca, 0x0710, 0x0205, error);
    require(transfers && error.empty(), "verified CV710 should get an audited table");
    require(transfers->size() > 2 && (*transfers)[1].replyBytes == 512, "bootstrap should preserve the EP1 response");
    require(!bootstrapForDevice(0x07ca, 0x0550, 0x0205, error) && !error.empty(),
            "unverified model should have a bootstrap error");
}

void testModels()
{
    const auto* cv710 = verifiedModel(0x07ca, 0x0710, 0x0205);
    require(cv710 && cv710->model == Model::CV710 && cv710->hasCvx8897 && cv710->infoFrameMap == 0x3e,
            "CV710 reference revision should be recognized");
    require(!verifiedModel(0x07ca, 0x0710, 0x0206), "unknown CV710 revision should fail");
    require(!verifiedModel(0x07ca, 0xffff, 0x0205), "unknown PID should fail");
    require(!verifiedModel(0xffff, 0x0710, 0x0205), "unknown VID should fail");
    for (const auto pid : {0x4710, 0x0550, 0x0551}) {
        const auto* model = identifyModel(0x07ca, pid);
        require(model && !model->hardwareVerified && model->infoFrameMap == 0x46, "research models should be listed");
        require(!verifiedModel(0x07ca, pid, 0x0205), "research models should be gated");
    }
}

using Bytes = std::vector<std::uint8_t>;

void appendFrame(Bytes& bytes, std::uint8_t seq, const Bytes& payload, std::uint8_t flags = 0,
                 std::uint8_t trailerFlags = 4)
{
    bytes.insert(bytes.end(), {0, 0xff, 0xff, 0xc0, seq, 1, flags,
                              static_cast<std::uint8_t>(seq + 1 + flags - 0x40)});
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    bytes.insert(bytes.end(), {0, 0xff, 0xff, 0xc1, seq, 2, trailerFlags, 0x38,
                              static_cast<std::uint8_t>(seq + 2 + trailerFlags + 0x38 - 0x3f), 0, 0, 0});
}

void testFrameParser()
{
    FrameParser parser;
    parser.setVideoMode({4, 2, false});
    const Bytes pixels{1, 2, 3, 4, 0, 0xff, 0xff, 0xc0, 9, 10, 11, 12, 13, 14, 15, 16};
    const Bytes pcm{0, 0xff, 0xff, 0x58, 0, 0x80, 0xff, 0x7f};
    Bytes stream{0, 5, 1};
    appendFrame(stream, 0xff, pixels);
    appendFrame(stream, 1, pixels);
    stream.insert(stream.end(), {0, 0xff, 0xff, 0x58, 0, 0, 0, 8});
    stream.insert(stream.end(), pcm.begin(), pcm.end());
    stream.insert(stream.end(), {0xaa, 0x55, 0x55, 0xaa});
    appendFrame(stream, 3, pixels, 0, 0x14);
    appendFrame(stream, 4, pixels);

    int frameCount = 0;
    int audioCount = 0;
    parser.setCallbacks([&](auto mode, auto data) {
        require(mode == FrameParser::VideoMode{4, 2, false}, "YUY2 video geometry");
        require(std::ranges::equal(data, pixels), "video payload across transfer boundaries");
        ++frameCount;
    }, [&](auto samples) {
        constexpr std::array<std::int16_t, 4> expected{-256, 22783, -32768, 32767};
        require(std::ranges::equal(samples, expected), "PCM should be interleaved signed S16LE");
        ++audioCount;
    });

    for (const auto& byte : stream)
        parser.feed(std::span(&byte, 1));

    require(frameCount == 3, "CV710 parser should emit only complete and stable frames");
    require(audioCount == 1, "PCM decoder should treat a marker inside audio as data");
    require(parser.droppedFrames() == 2, "count one sequence discontinuity and one recovery frame");
}

void testInterlacedFields()
{
    FrameParser parser;
    parser.setVideoMode({2, 4, true});
    const Bytes even{1, 1, 1, 1, 3, 3, 3, 3};
    const Bytes odd{2, 2, 2, 2, 4, 4, 4, 4};
    const Bytes expected{1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4};
    int frames = 0;
    parser.setCallbacks([&](auto, auto data) {
        require(std::ranges::equal(data, expected), "interlaced lines should be woven by field parity");
        ++frames;
    }, {});
    Bytes stream;
    appendFrame(stream, 1, even, 0x80);
    appendFrame(stream, 2, odd, 0x81);
    parser.feed(stream);
    require(frames == 1, "two interlaced fields should emit one frame");
}

void testSwappedDma()
{
    constexpr std::size_t block = 16 * 1024;
    constexpr FrameParser::VideoMode mode{384, 64, false};
    constexpr std::size_t frameBytes = mode.width * mode.height * 2;
    Bytes normal;
    for (std::uint8_t seq = 1; seq <= 5; ++seq) {
        appendFrame(normal, seq, Bytes(frameBytes, seq));
        normal.resize(static_cast<std::size_t>(seq) * 4 * block, 0xaa);
    }

    auto dmaSource = normal;
    // Supply the remaining half of the final pair beyond the recorded frames.
    dmaSource.resize(dmaSource.size() + block, 0xaa);
    Bytes swapped;
    for (std::size_t offset = block; offset + block * 2 <= dmaSource.size(); offset += block * 2) {
        swapped.insert(swapped.end(), dmaSource.begin() + offset + block, dmaSource.begin() + offset + block * 2);
        swapped.insert(swapped.end(), dmaSource.begin() + offset, dmaSource.begin() + offset + block);
    }

    const auto feed = [](FrameParser& parser, const Bytes& input) {
        for (std::size_t offset = 0; offset < input.size(); offset += 4139)
            parser.feed(std::span(input).subspan(offset, std::min<std::size_t>(4139, input.size() - offset)));
    };
    FrameParser parser(true);
    parser.setVideoMode(mode);
    std::vector<std::uint8_t> observed;
    parser.setCallbacks([&](auto, auto bytes) {
        const auto seq = bytes.front();
        require(bytes.size() == frameBytes && std::ranges::all_of(bytes, [=](auto byte) { return byte == seq; }),
                "reordered FX3 frame should preserve all video bytes");
        observed.push_back(seq);
    }, {});

    feed(parser, swapped);
    require(parser.dmaOrder() == FrameParser::DmaOrder::Swapped, "GC550 pair-swapped DMA order should be detected");
    require(observed == Bytes{2, 3, 4}, "GC550 parser should recover complete swapped frames");

    parser.resetForGap();
    observed.clear();
    feed(parser, normal);
    require(parser.dmaOrder() == FrameParser::DmaOrder::Normal, "gap should clear GC550 DMA pair order");
    require(observed == Bytes{1, 2, 3, 4}, "normal GC550 DMA order should deliver untouched frames");
}

} // namespace

int main()
{
    testBootstrap();
    testModels();
    testFrameParser();
    testInterlacedFields();
    testSwappedDma();
    std::cout << "PASS 5 backend test groups\n";
}
