#pragma once

#if defined(_WIN32) || defined(__APPLE__)
#include "uvc/UvcBackend.hpp"
#else
#include "BackendState.hpp"
#include <memory>
#endif

namespace rejected::backends {

#if defined(_WIN32) || defined(__APPLE__)
class NativeBackend final : public UvcBackend {
public:
    static constexpr auto id = "native";
    NativeBackend();
};
#else
class NativeBackend final : public BackendState {
public:
    static constexpr auto id = "native";

    NativeBackend();
    ~NativeBackend() override;

    std::vector<core::DeviceDescriptor> enumerateDevices() override;
    bool open(const std::string& deviceId) override;
    bool start() override;
    void stop() override;
    void close() override;
    core::DeviceCapabilities capabilities() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
#endif

} // namespace rejected::backends
