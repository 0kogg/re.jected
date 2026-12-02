#pragma once

#include "BackendState.hpp"

#include <memory>

namespace rejected::backends {

class UvcBackend : public BackendState {
public:
    static constexpr auto id = "uvc";

    UvcBackend();
    ~UvcBackend() override;

    std::vector<core::DeviceDescriptor> enumerateDevices() override;
    bool open(const std::string& deviceId) override;
    bool start() override;
    void stop() override;
    void close() override;
    core::DeviceCapabilities capabilities() const override;

protected:
    // Used by the native-driver adapter on platforms where Qt supplies the driver API.
    explicit UvcBackend(bool nativeOnly);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rejected::backends
