#include "BackendRegistry.hpp"

#include "avermedia/AvermediaLgxBackend.hpp"
#include "elgato/ElgatoResearchBackend.hpp"
#include "native/NativeBackend.hpp"
#include "rejected/core/DeviceRegistry.hpp"
#include "uvc/UvcBackend.hpp"

#include <memory>

namespace rejected::backends {

void registerBackends(core::DeviceRegistry& registry)
{
    registry.registerBackend(AvermediaLgxBackend::id, [] { return std::make_unique<AvermediaLgxBackend>(); });
    registry.registerBackend(UvcBackend::id, [] { return std::make_unique<UvcBackend>(); });
    registry.registerBackend(NativeBackend::id, [] { return std::make_unique<NativeBackend>(); });
    registry.registerBackend(ElgatoResearchBackend::id, [] { return std::make_unique<ElgatoResearchBackend>(); });
}

} // namespace rejected::backends
