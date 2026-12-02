#include "rejected/core/DeviceRegistry.hpp"

#include <algorithm>
#include <array>

namespace rejected::core {

bool DeviceRegistry::registerBackend(std::string backendId, BackendFactory factory) {
    if (backendId.empty() || !factory ||
        std::ranges::any_of(factories_, [&](const auto& entry) { return entry.first == backendId; })) {
        return false;
    }
    factories_.emplace_back(std::move(backendId), std::move(factory));
    return true;
}

std::unique_ptr<ICaptureBackend> DeviceRegistry::createBackend(std::string_view backendId) const {
    for (const auto& [id, factory] : factories_) {
        if (id == backendId) {
            return factory();
        }
    }
    return {};
}

std::vector<DeviceDescriptor> DeviceRegistry::enumerateDevices() const {
    std::vector<DeviceDescriptor> devices;
    for (const auto& [id, factory] : factories_) {
        if (auto backend = factory()) {
            for (auto& device : backend->enumerateDevices()) {
                device.backendId = id;
                devices.push_back(std::move(device));
            }
        }
    }
    return devices;
}

std::span<const CompatibilityEntry> DeviceRegistry::compatibilityMatrix() noexcept {
    using Status = DeviceCompatibilityStatus;
    static constexpr std::array entries{
        CompatibilityEntry{"AVerMedia ExtremeCap U3", "CV710", "P0", Status::Experimental},
        CompatibilityEntry{"AVerMedia Live Gamer Extreme", "GC550", "P1", Status::Research},
        CompatibilityEntry{"AVerMedia Live Gamer Extreme 2", "GC551", "P1", Status::Research},
        CompatibilityEntry{"Elgato HD60 S", "Model-specific backend", "Research", Status::Research},
        CompatibilityEntry{"Elgato HD60 S+ / HD60 X", "UVC where supported", "P2", Status::Experimental},
        CompatibilityEntry{"Elgato Cam Link 4K", "UVC", "P2", Status::Experimental},
        CompatibilityEntry{"Generic capture devices", "UVC", "P2", Status::Experimental},
    };
    return entries;
}

} // namespace rejected::core
