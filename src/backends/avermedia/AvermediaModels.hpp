#pragma once

#include "rejected/core/Types.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace rejected::backends::avermedia {

enum class Model { CV710, GC550, GC551, C875, C835 };

struct ModelInfo {
    Model model;
    std::uint16_t vid;
    std::uint16_t pid;
    std::string_view name;
    std::string_view product;
    std::uint8_t infoFrameMap;
    std::optional<std::uint8_t> passthroughMap;
    std::optional<std::uint8_t> audioCodecMap;
    bool hasCvx8897;
    bool hardwareVerified;
    std::optional<std::uint16_t> verifiedRevision;
    core::DeviceCompatibilityStatus status;
    std::string_view priority;
};

inline constexpr std::array models{
    // bcdDevice 2.05 from the USB descriptor of the CV710 reference unit.
    ModelInfo{Model::CV710, 0x07ca, 0x0710, "CV710", "ExtremeCap U3",
              0x3e, {}, {}, true, true, 0x0205, core::DeviceCompatibilityStatus::Experimental, "P0"},
    ModelInfo{Model::GC550, 0x07ca, 0x4710, "GC550", "Live Gamer Extreme",
              0x46, 0x3d, 0x18, false, false, {}, core::DeviceCompatibilityStatus::Research, "P1"},
    ModelInfo{Model::GC550, 0x07ca, 0x0550, "GC550", "Live Gamer Extreme",
              0x46, 0x3d, 0x18, false, false, {}, core::DeviceCompatibilityStatus::Research, "P1"},
    ModelInfo{Model::GC551, 0x07ca, 0x0551, "GC551", "Live Gamer Extreme 2",
              0x46, {}, {}, false, false, {}, core::DeviceCompatibilityStatus::Research, "P1"},
    ModelInfo{Model::C875, 0x07ca, 0xc875, "C875", "Live Gamer Portable",
              0x00, {}, {}, false, false, {}, core::DeviceCompatibilityStatus::Research, "Research"},
    ModelInfo{Model::C875, 0x07ca, 0x0875, "C875", "Live Gamer Portable",
              0x00, {}, {}, false, false, {}, core::DeviceCompatibilityStatus::Research, "Research"},
    ModelInfo{Model::C835, 0x07ca, 0xc835, "GL310", "Live Gamer Portable Lite",
              0x00, {}, {}, false, false, {}, core::DeviceCompatibilityStatus::Research, "Research"},
};

constexpr const ModelInfo* identifyModel(std::uint16_t vid, std::uint16_t pid)
{
    for (const auto& model : models) {
        if (model.vid == vid && model.pid == pid)
            return &model;
    }
    return nullptr;
}

constexpr const ModelInfo* verifiedModel(std::uint16_t vid, std::uint16_t pid, std::uint16_t revision)
{
    const auto* model = identifyModel(vid, pid);
    return model && model->hardwareVerified && model->verifiedRevision == revision ? model : nullptr;
}

} // namespace rejected::backends::avermedia
