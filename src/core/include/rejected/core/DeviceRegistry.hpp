#pragma once

#include "rejected/core/ICaptureBackend.hpp"

#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

namespace rejected::core {

struct CompatibilityEntry {
    std::string_view device;
    std::string_view model;
    std::string_view priority;
    DeviceCompatibilityStatus status;
};

class DeviceRegistry {
public:
    using BackendFactory = std::function<std::unique_ptr<ICaptureBackend>()>;

    bool registerBackend(std::string backendId, BackendFactory factory);
    std::unique_ptr<ICaptureBackend> createBackend(std::string_view backendId) const;
    std::vector<DeviceDescriptor> enumerateDevices() const;
    static std::span<const CompatibilityEntry> compatibilityMatrix() noexcept;

private:
    std::vector<std::pair<std::string, BackendFactory>> factories_;
};

} // namespace rejected::core
