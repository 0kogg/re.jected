#pragma once

namespace rejected::core {
class DeviceRegistry;
}

namespace rejected::backends {

void registerBackends(core::DeviceRegistry& registry);

} // namespace rejected::backends
