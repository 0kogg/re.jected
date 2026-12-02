#include "ElgatoResearchBackend.hpp"

#ifdef REJECTED_HAVE_LIBUSB
#include <libusb.h>
#include <memory>
#endif

namespace rejected::backends {
namespace {

constexpr auto researchMessage = "Elgato HD60 S capture requires a hardware-verified, AT88-free bootstrap table";
#ifdef REJECTED_HAVE_LIBUSB
constexpr std::uint16_t elgatoVid = 0x0fd9;
constexpr std::uint16_t hd60sPid = 0x0055;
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
            descriptor.idVendor != elgatoVid || descriptor.idProduct != hd60sPid)
            continue;
        const auto address = std::to_string(libusb_get_bus_number(device)) + ':' +
                             std::to_string(libusb_get_device_address(device));
        devices.push_back({id, address, "Elgato HD60 S", "Elgato", "HD60 S", elgatoVid, hd60sPid,
                           "", "USB", core::DeviceCompatibilityStatus::Research});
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
