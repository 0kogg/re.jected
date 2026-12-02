#pragma once

#include "BackendState.hpp"

#include <memory>

namespace rejected::backends {

class AvermediaLgxBackend final : public BackendState {
public:
    static constexpr auto id = "avermedia-lgx";

    AvermediaLgxBackend();
    ~AvermediaLgxBackend() override;

    std::vector<core::DeviceDescriptor> enumerateDevices() override;
    bool open(const std::string& deviceId) override;
    bool start() override;
    void stop() override;
    void close() override;
    std::optional<core::AuthCounterInfo> readAuthCountersReadOnly() override;
    core::DeviceCapabilities capabilities() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rejected::backends
