#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rejected::backends::avermedia {

struct BootstrapTransfer {
    std::vector<std::uint8_t> command;
    std::size_t replyBytes{};
};

extern const std::string_view cv710FastBootstrap;

bool auditBootstrapSequence(std::string_view cmds);
std::optional<std::vector<BootstrapTransfer>> bootstrapForDevice(
    std::uint16_t vid, std::uint16_t pid, std::uint16_t revision, std::string& error);

} // namespace rejected::backends::avermedia
