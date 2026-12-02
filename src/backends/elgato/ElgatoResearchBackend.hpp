#pragma once

#include "BackendState.hpp"

namespace rejected::backends {

class ElgatoResearchBackend final : public BackendState {
public:
    static constexpr auto id = "elgato-research";

    std::vector<core::DeviceDescriptor> enumerateDevices() override;
    bool open(const std::string& deviceId) override;
    bool start() override;
    void stop() override;
    void close() override;
    core::DeviceCapabilities capabilities() const override;
};

} // namespace rejected::backends
