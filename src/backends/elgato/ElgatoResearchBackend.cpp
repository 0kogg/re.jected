#include "ElgatoResearchBackend.hpp"

#ifdef REJECTED_HAVE_LIBUSB
#include <libusb.h>
#include <array>
#include <memory>
#include <string_view>
#endif

namespace rejected::backends {
namespace {

constexpr auto researchMessage = "Proprietary Elgato capture requires a hardware-verified bootstrap/protocol implementation";
#ifdef REJECTED_HAVE_LIBUSB
constexpr std::uint16_t elgatoVid = 0x0fd9;

struct ElgatoModelEntry {
    std::uint16_t pid;
    std::string_view name;
    std::string_view model;
};

constexpr std::array elgatoProprietaryModels{
    ElgatoModelEntry{0x0044, "Elgato Game Capture HD", "GCHD"},
    ElgatoModelEntry{0x004e, "Elgato Game Capture HD", "GCHD"},
    ElgatoModelEntry{0x0051, "Elgato Game Capture HD", "GCHD"},
    ElgatoModelEntry{0x005d, "Elgato Game Capture HD", "GCHD"},
    ElgatoModelEntry{0x005c, "Elgato Game Capture HD60", "HD60"},
    ElgatoModelEntry{0x004f, "Elgato Game Capture HD60 S", "HD60 S"},
    ElgatoModelEntry{0x0055, "Elgato Game Capture HD60 S", "HD60 S"},
    ElgatoModelEntry{0x005e, "Elgato Game Capture HD60 S", "HD60 S"},
};

const ElgatoModelEntry* identifyElgatoProprietary(std::uint16_t pid)
{
    for (const auto& entry : elgatoProprietaryModels) {
        if (entry.pid == pid)
            return &entry;
    }
    return nullptr;
}
#endif

} // namespace

std::vector<core::DeviceDescriptor> ElgatoResearchBackend::enumerateDevices()
{
    std::vector<core::DeviceDescriptor> devices;
#ifdef REJECTED_HAVE_LIBUSB
    libusb_context* rawContext{};
    if (libusb_init(&rawContext) != LIBUSB_SUCCESS)
        return devices;
    const std::unique_ptr<libusb_context, decltype(&libusb_exit)> context(rawContext, libusb_exit);
    libusb_device** rawList{};
    const auto count = libusb_get_device_list(context.get(), &rawList);
    if (count < 0)
        return devices;
    const auto freeList = [](libusb_device** devices) { libusb_free_device_list(devices, 1); };
    const std::unique_ptr<libusb_device*, decltype(freeList)> list(rawList, freeList);
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        auto* device = list.get()[i];
        libusb_device_descriptor descriptor{};
        if (libusb_get_device_descriptor(device, &descriptor) != LIBUSB_SUCCESS ||
            descriptor.idVendor != elgatoVid)
            continue;
        const auto* entry = identifyElgatoProprietary(descriptor.idProduct);
        if (!entry)
            continue;
        const auto address = std::to_string(libusb_get_bus_number(device)) + ':' +
                             std::to_string(libusb_get_device_address(device));
        devices.push_back({id, address, std::string(entry->name), "Elgato", std::string(entry->model),
                           elgatoVid, descriptor.idProduct, "", "USB", core::DeviceCompatibilityStatus::Research});
    }
#endif
    return devices;
}

bool ElgatoResearchBackend::open(const std::string&)
{
    report(core::SignalState::Disconnected, researchMessage);
    return false;
}

bool ElgatoResearchBackend::start()
{
    report(core::SignalState::Disconnected, researchMessage);
    return false;
}

void ElgatoResearchBackend::stop() {}

void ElgatoResearchBackend::close()
{
    updateDiagnostics([](auto& snapshot) { snapshot = {}; });
}

core::DeviceCapabilities ElgatoResearchBackend::capabilities() const { return {}; }

} // namespace rejected::backends
