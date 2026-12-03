#include "AvermediaLgxBackend.hpp"

#ifdef REJECTED_HAVE_LIBUSB
#include "AvermediaModels.hpp"
#include "BootstrapData.hpp"
#include "FrameParser.hpp"

#include <libusb.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <thread>
#endif

namespace rejected::backends {

using core::SignalState;

#ifdef REJECTED_HAVE_LIBUSB
namespace {

using avermedia::FrameParser;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr std::uint8_t controlOut = 0x01;
constexpr std::uint8_t controlIn = 0x81;
constexpr std::uint8_t streamIn = 0x83;
constexpr std::uint8_t fpgaMap = 16;
constexpr std::uint8_t fpgaModeRegister = 5;
constexpr std::uint8_t fpgaWorkBit = 1u << 1;
constexpr std::uint8_t receiverIoMap = 0x20;
constexpr std::uint8_t receiverHdmiMap = 0x34;
constexpr int pipelineDepth = 7;
constexpr int transferBytes = 0x1fc000;
constexpr int controlTimeoutMs = 500;
constexpr std::array audioRates{0, 32000, 44100, 48000, 88200, 96000, 176400, 192000};

std::string deviceId(libusb_device* device)
{
    return std::to_string(libusb_get_bus_number(device)) + ':' +
           std::to_string(libusb_get_device_address(device));
}

std::string usbSpeed(int speed)
{
    switch (speed) {
    case LIBUSB_SPEED_LOW: return "Low Speed";
    case LIBUSB_SPEED_FULL: return "Full Speed";
    case LIBUSB_SPEED_HIGH: return "High Speed";
    case LIBUSB_SPEED_SUPER: return "SuperSpeed";
    default: return speed > LIBUSB_SPEED_SUPER ? "SuperSpeed+" : "Unknown";
    }
}

std::string revisionString(std::uint16_t revision)
{
    std::array<char, 7> text{};
    std::snprintf(text.data(), text.size(), "0x%04x", static_cast<unsigned>(revision));
    return text.data();
}

struct DeviceList {
    explicit DeviceList(libusb_context* context)
    {
        if (context) {
            const auto count = libusb_get_device_list(context, &devices);
            if (count >= 0)
                size = static_cast<std::size_t>(count);
        }
    }
    ~DeviceList()
    {
        if (devices)
            libusb_free_device_list(devices, 1);
    }
    DeviceList(const DeviceList&) = delete;
    DeviceList& operator=(const DeviceList&) = delete;

    libusb_device** devices{};
    std::size_t size{};
};

struct ReceiverStatus {
    SignalState signal{SignalState::Initializing};
    FrameParser::VideoMode mode;
    int audioRate{};
    double fps{};

    bool operator==(const ReceiverStatus& other) const
    {
        return signal == other.signal && mode == other.mode && audioRate == other.audioRate &&
               std::abs(fps - other.fps) < 0.5;
    }
};

} // namespace

struct AvermediaLgxBackend::Impl {
    struct Transfer {
        Impl* owner{};
        libusb_transfer* request{};
        std::vector<std::uint8_t> buffer;
        std::uint64_t ordinal{};
        bool submitted{};
        bool completed{};
    };

    explicit Impl(AvermediaLgxBackend& backend) : backend(backend)
    {
        if (libusb_init(&context) != LIBUSB_SUCCESS)
            context = nullptr;
    }
    ~Impl()
    {
        if (context)
            libusb_exit(context);
    }

    static void LIBUSB_CALL transferDone(libusb_transfer* request)
    {
        auto& transfer = *static_cast<Transfer*>(request->user_data);
        std::lock_guard lock(transfer.owner->transferMutex);
        transfer.submitted = false;
        transfer.completed = true;
    }

    bool bulk(std::uint8_t endpoint, std::span<std::uint8_t> data, int timeout = controlTimeoutMs)
    {
        int received{};
        const auto size = static_cast<int>(data.size());
        return libusb_bulk_transfer(handle, endpoint, data.data(), size, &received, timeout) == LIBUSB_SUCCESS &&
               received == size;
    }

    bool send(std::span<const std::uint8_t> data, int timeout = controlTimeoutMs)
    {
        std::array<std::uint8_t, 512> packet{};
        if (data.size() > packet.size())
            return false;
        std::copy(data.begin(), data.end(), packet.begin());
        return bulk(controlOut, std::span(packet).first(data.size()), timeout);
    }

    bool readReply(std::span<std::uint8_t> data, int timeout = controlTimeoutMs)
    {
        std::array<std::uint8_t, 512> reply{};
        int received{};
        const auto rc = libusb_bulk_transfer(handle, controlIn, reply.data(), static_cast<int>(reply.size()),
                                             &received, timeout);
        if (rc == LIBUSB_ERROR_TIMEOUT || rc == LIBUSB_ERROR_OVERFLOW) {
            // A delayed EP1 reply must not be consumed by the next request.
            for (int i = 0; i < 4; ++i) {
                if (libusb_bulk_transfer(handle, controlIn, reply.data(), static_cast<int>(reply.size()),
                                         &received, 10) != LIBUSB_SUCCESS || received == 0)
                    break;
            }
        }
        if (rc != LIBUSB_SUCCESS || received != static_cast<int>(data.size()))
            return false;
        std::copy_n(reply.begin(), data.size(), data.begin());
        return true;
    }

    bool readRegister(std::uint8_t address, std::uint8_t reg, std::span<std::uint8_t> data)
    {
        const std::array request{std::uint8_t{0x02}, address, std::uint8_t{1},
                                 static_cast<std::uint8_t>(data.size()), reg};
        return send(request) && readReply(data);
    }

    bool setFpgaWork(bool work)
    {
        std::array<std::uint8_t, 1> mode{};
        if (!readRegister(fpgaMap, fpgaModeRegister, mode))
            return false;
        const auto bits = static_cast<std::uint8_t>(work ? mode[0] | fpgaWorkBit : mode[0] & ~fpgaWorkBit);
        const std::array request{std::uint8_t{0x01}, fpgaMap, std::uint8_t{1}, fpgaModeRegister, bits};
        return send(request);
    }

    bool resetDma()
    {
        constexpr std::array<std::uint8_t, 1> request{0x14};
        return send(request);
    }

    bool runBootstrap(const std::vector<avermedia::BootstrapTransfer>& sequence)
    {
        std::array<std::uint8_t, 512> reply{};
        if (!setFpgaWork(false) || !resetDma())
            return false;
        for (const auto& transfer : sequence) {
            if (!(transfer.command.empty()
                    ? readReply(std::span(reply).first(transfer.replyBytes), 2000)
                    : send(transfer.command, 2000)))
                return false;
        }
        return setFpgaWork(false) && resetDma();
    }

    int readAudioRate()
    {
        std::array<std::uint8_t, 1> pll{}, packets{}, info{}, acrPresent{}, tolerance{}, mhz{}, repeatMhz{}, fraction{};
        std::array<std::uint8_t, 3> header{}, payload{}, repeatCts{};
        std::array<std::uint8_t, 5> acr{};
        if (!readRegister(receiverHdmiMap, 4, pll) || !readRegister(receiverHdmiMap, 0x18, packets) ||
            !(pll[0] & packets[0] & 1))
            return 0;
        if (readRegister(receiverIoMap, 0x60, info) && (info[0] & 2) &&
            readRegister(model->infoFrameMap, 0xe3, header) &&
            header == std::array<std::uint8_t, 3>{0x84, 1, 10} &&
            readRegister(model->infoFrameMap, 0x1c, payload)) {
            if (const auto rate = audioRates[(payload[2] >> 2) & 7])
                return rate;
        }
        if (!readRegister(receiverIoMap, 0x65, acrPresent) || !(acrPresent[0] & 2) ||
            !readRegister(receiverHdmiMap, 0x5b, acr) || !readRegister(receiverHdmiMap, 0x5b, repeatCts) ||
            !readRegister(receiverHdmiMap, 16, tolerance))
            return 0;

        const auto ctsValue = [](auto bytes) { return (bytes[0] << 12) | (bytes[1] << 4) | (bytes[2] >> 4); };
        const int cts = ctsValue(acr);
        const int n = ((acr[2] & 15) << 16) | (acr[3] << 8) | acr[4];
        if (!cts || !n || std::abs(cts - ctsValue(repeatCts)) > (tolerance[0] & 63) ||
            !readRegister(receiverHdmiMap, 6, mhz) || !mhz[0] ||
            !readRegister(receiverHdmiMap, 6, repeatMhz) || std::abs(mhz[0] - repeatMhz[0]) > 1 ||
            !readRegister(receiverHdmiMap, 0x3b, fraction))
            return 0;
        const double tmdsHz = (mhz[0] * 1000 + ((fraction[0] >> 4) & 3) * 320) * 1000.0;
        const double measured = tmdsHz * n / (128 * cts);
        int closestRate = 0;
        double closestError = 5000;
        for (const auto rate : audioRates) {
            const double error = std::abs(measured - rate);
            if (rate != 0 && error < closestError) {
                closestRate = rate;
                closestError = error;
            }
        }
        return closestRate;
    }

    double readFrameRate(FrameParser::VideoMode mode)
    {
        std::array<std::uint8_t, 1> clock{}, fraction{}, deepColor{}, hdmiMode{};
        if (!readRegister(receiverHdmiMap, 6, clock) || !clock[0] ||
            !readRegister(receiverHdmiMap, 0x3b, fraction) ||
            !readRegister(receiverHdmiMap, 5, hdmiMode) ||
            !readRegister(receiverHdmiMap, 0x0b, deepColor))
            return 0;
        int totalWidth = mode.width;
        double totalHeight = mode.height;
        constexpr std::array<std::uint8_t, 6> registers{0x20, 0x22, 0x24, 0x2a, 0x2e, 0x32};
        for (std::size_t i = 0; i < registers.size(); ++i) {
            std::array<std::uint8_t, 2> porch{};
            if (!readRegister(receiverHdmiMap, registers[i], porch))
                return 0;
            const int value = (porch[0] << 8) | porch[1];
            if (i < 3)
                totalWidth += value & 0x3ff;
            else
                totalHeight += (value & 0x1fff) / 2.0;
        }
        double pixelHz = (clock[0] + ((fraction[0] >> 4) & 3) * 0.25) * 1'000'000;
        if (hdmiMode[0] & 0x80) {
            const auto bitsPerComponent = ((deepColor[0] & 0x60) >> 4) + 8;
            const auto pixelRepeat = (hdmiMode[0] & 15) + 1;
            pixelHz *= 8.0 / bitsPerComponent / pixelRepeat;
        }
        const auto fps = pixelHz / (totalWidth * totalHeight);
        return fps >= 10 && fps <= 240 ? fps : 0;
    }

    std::optional<ReceiverStatus> queryReceiver()
    {
        std::lock_guard lock(controlMutex);
        std::array<std::uint8_t, 1> ioLock{}, cable{}, flags{};
        if (!readRegister(receiverIoMap, 0x6a, ioLock))
            return std::nullopt;
        ReceiverStatus result;
        if ((ioLock[0] & 0xf0) != 0xf0) {
            if (!readRegister(receiverIoMap, 0x6f, cable))
                return std::nullopt;
            result.signal = cable[0] & 1 ? SignalState::NoSignal : SignalState::NoCable;
            return result;
        }

        std::array<std::uint8_t, 2> width{}, height{};
        if (!readRegister(receiverIoMap, 0x12, flags) ||
            !readRegister(receiverHdmiMap, 7, width) || !readRegister(receiverHdmiMap, 9, height))
            return std::nullopt;
        result.mode = {(width[0] & 15) * 256 + width[1], (height[0] & 15) * 256 + height[1],
                       (flags[0] & (1u << 4)) != 0};
        if (result.mode.interlaced && result.mode.height <= 700)
            result.mode.height *= 2;
        const auto [w, h, interlaced] = result.mode;
        if (w < 320 || w % 2 != 0 || h < 120 || h > 2048 || (interlaced && h % 2 != 0) ||
            w * h > 2'304'000) {
            result.signal = SignalState::OutOfRange;
            return result;
        }

        result.signal = SignalState::Locked;
        result.audioRate = readAudioRate();
        result.fps = readFrameRate(result.mode);
        return result;
    }

    void updateReceiver()
    {
        const auto sampled = queryReceiver();
        if (!sampled) {
            pendingStatus.reset();
            if (++statusFailures < 3)
                return;
            status = {};
        } else {
            statusFailures = 0;
            if (status.signal != SignalState::Initializing && *sampled != status &&
                (!pendingStatus || *sampled != *pendingStatus)) {
                pendingStatus = sampled;
                return;
            }
            status = *sampled;
            pendingStatus.reset();
        }

        parser->setVideoMode(status.signal == SignalState::Locked ? status.mode : FrameParser::VideoMode{});
        backend.updateDiagnostics([&](auto& snapshot) {
            snapshot.signalState = status.signal;
            snapshot.hdmiWidth = status.mode.width;
            snapshot.hdmiHeight = status.mode.height;
            snapshot.hdmiInterlaced = status.mode.interlaced;
            snapshot.hdmiFps = status.fps;
            snapshot.audioSampleRate = status.audioRate;
        });
    }

    bool queueTransfer(Transfer& slot)
    {
        std::lock_guard lock(transferMutex);
        slot.ordinal = nextSubmission++;
        slot.completed = false;
        slot.submitted = libusb_submit_transfer(slot.request) == LIBUSB_SUCCESS;
        return slot.submitted;
    }

    Transfer* nextCompleted()
    {
        std::lock_guard lock(transferMutex);
        for (auto& slot : transfers) {
            if (slot.completed && slot.ordinal == nextCompletion) {
                ++nextCompletion;
                slot.completed = false;
                return &slot;
            }
        }
        return nullptr;
    }

    bool prepareTransfers()
    {
        nextSubmission = 0;
        nextCompletion = 0;
        for (auto& slot : transfers) {
            slot.owner = this;
            slot.buffer.resize(transferBytes);
            slot.request = libusb_alloc_transfer(0);
            if (!slot.request)
                return false;
            libusb_fill_bulk_transfer(slot.request, handle, streamIn, slot.buffer.data(),
                                      transferBytes, transferDone, &slot, 1000);
        }
        return true;
    }

    void freeTransfers()
    {
        for (auto& slot : transfers) {
            if (slot.request)
                libusb_free_transfer(slot.request);
            slot = {};
        }
    }

    void cancelTransfers()
    {
        {
            std::lock_guard lock(transferMutex);
            for (auto& slot : transfers) {
                if (slot.submitted)
                    libusb_cancel_transfer(slot.request);
            }
        }
        while (true) {
            {
                std::lock_guard lock(transferMutex);
                if (std::none_of(transfers.begin(), transfers.end(), [](const auto& slot) { return slot.submitted; }))
                    return;
            }
            timeval timeout{0, 20'000};
            libusb_handle_events_timeout(context, &timeout);
        }
    }

    std::uint64_t pts() const
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - epoch).count();
    }

    void run()
    {
        auto nextStatus = Clock::now();
        auto rateEpoch = nextStatus;
        std::uint64_t readBytes = 0;
        std::uint64_t videoCount = 0;
        std::uint64_t lastVideoCount = 0;
        std::uint64_t transferErrors = 0;
        unsigned consecutiveErrors = 0;
        const char* failure = nullptr;

        parser->setCallbacks(
            [&](auto mode, auto bytes) {
                if (stopRequested)
                    return;
                backend.emitVideo({mode.width, mode.height, mode.width * 2, core::PixelFormat::YUY2,
                                   pts(), ++videoCount, {bytes.begin(), bytes.end()}});
            },
            [&](auto samples) {
                if (stopRequested || status.audioRate == 0)
                    return;
                backend.emitAudio({status.audioRate, 2, pts(), {samples.begin(), samples.end()}});
            });

        while (!stopRequested && !failure) {
            const auto now = Clock::now();
            if (now >= nextStatus) {
                updateReceiver();
                nextStatus = Clock::now() + 200ms;
            }

            timeval timeout{0, 20'000};
            const auto rc = libusb_handle_events_timeout(context, &timeout);
            if (rc != LIBUSB_SUCCESS && rc != LIBUSB_ERROR_INTERRUPTED) {
                ++transferErrors;
                failure = "AVerMedia USB event handling failed";
                break;
            }

            while (!stopRequested) {
                auto* slot = nextCompleted();
                if (!slot)
                    break;
                const auto* request = slot->request;
                if (request->status == LIBUSB_TRANSFER_COMPLETED || request->status == LIBUSB_TRANSFER_TIMED_OUT) {
                    consecutiveErrors = 0;
                    if (request->actual_length > 0) {
                        const auto length = static_cast<std::size_t>(request->actual_length);
                        readBytes += length;
                        parser->feed(std::span(slot->buffer).first(length));
                    }
                } else {
                    ++transferErrors;
                    parser->resetForGap();
                    if (request->status == LIBUSB_TRANSFER_NO_DEVICE)
                        failure = "AVerMedia USB device disconnected";
                    else if (request->status == LIBUSB_TRANSFER_STALL || ++consecutiveErrors >= 8)
                        failure = "AVerMedia USB stream transfer failed";
                    if (failure)
                        break;
                }
                if (!queueTransfer(*slot)) {
                    ++transferErrors;
                    failure = "Could not resubmit AVerMedia USB stream transfer";
                    break;
                }
            }

            if (now - rateEpoch >= 1s) {
                const double elapsed = std::chrono::duration<double>(now - rateEpoch).count();
                backend.updateDiagnostics([&](auto& snapshot) {
                    snapshot.droppedFrames = parser->droppedFrames();
                    snapshot.usbTransferErrors = transferErrors;
                    snapshot.throughputMbps = readBytes * 8 / (elapsed * 1'000'000);
                    snapshot.videoFpsDelivered = (videoCount - lastVideoCount) / elapsed;
                });
                rateEpoch = now;
                readBytes = 0;
                lastVideoCount = videoCount;
            }
        }

        quiesceTransfers();
        backend.updateDiagnostics([&](auto& snapshot) {
            snapshot.droppedFrames = parser->droppedFrames();
            snapshot.usbTransferErrors = transferErrors;
            if (failure) {
                snapshot.signalState = SignalState::Disconnected;
                snapshot.initStatus = failure;
            }
        });
    }

    bool openDevice(libusb_device* device)
    {
        lastOpenError = LIBUSB_SUCCESS;
        lastOpenError = libusb_open(device, &handle);
        if (lastOpenError != LIBUSB_SUCCESS)
            return false;
#ifdef __linux__
        libusb_set_auto_detach_kernel_driver(handle, 1);
#endif
        int configuration{};
        const int cfgRc = libusb_get_configuration(handle, &configuration);
        if (cfgRc != LIBUSB_SUCCESS) {
            lastOpenError = cfgRc;
            return false;
        }
        if (configuration != 1) {
            const int setRc = libusb_set_configuration(handle, 1);
#ifdef _WIN32
            if (setRc != LIBUSB_SUCCESS && setRc != LIBUSB_ERROR_NOT_SUPPORTED) {
                lastOpenError = setRc;
                return false;
            }
#else
            if (setRc != LIBUSB_SUCCESS) {
                lastOpenError = setRc;
                return false;
            }
#endif
        }
        const int claimRc = libusb_claim_interface(handle, 0);
        claimed = (claimRc == LIBUSB_SUCCESS);
        if (!claimed)
            lastOpenError = claimRc;
        return claimed;
    }

    void quiesceTransfers()
    {
        {
            std::lock_guard lock(controlMutex);
            setFpgaWork(false);
            resetDma();
        }
        cancelTransfers();
    }

    void stopStream()
    {
        if (!worker.joinable())
            return;
        stopRequested = true;
        worker.join();
        freeTransfers();
        parser.reset();
    }

    void closeDevice()
    {
        stopStream();
        if (claimed)
            libusb_release_interface(handle, 0);
        if (handle)
            libusb_close(handle);
        handle = nullptr;
        claimed = false;
        model = nullptr;
    }

    // Only called by readAuthCountersReadOnly, with the control mutex held.
    bool readConfigCounter(std::uint8_t address, std::uint8_t& value)
    {
        constexpr auto cryptoCommand = core::HardwareSafetyPolicy::firstAT88AuthOpcode;
        constexpr std::uint8_t cryptoRead = 6;
        constexpr std::uint8_t readConfigZone = 0xb6;
        const std::array request{cryptoCommand, readConfigZone, std::uint8_t{0}, address, std::uint8_t{1}};
        constexpr std::array readRequest{cryptoRead, std::uint8_t{1}};
        return send(request) && send(readRequest) && readReply(std::span(&value, 1));
    }

    AvermediaLgxBackend& backend;
    libusb_context* context{};
    libusb_device_handle* handle{};
    const avermedia::ModelInfo* model{};
    bool claimed{};
    int lastOpenError{LIBUSB_SUCCESS};
    mutable std::mutex lifecycleMutex;
    std::mutex controlMutex;
    std::mutex transferMutex;
    std::atomic<bool> stopRequested{};
    std::thread worker;
    std::array<Transfer, pipelineDepth> transfers;
    std::uint64_t nextSubmission{};
    std::uint64_t nextCompletion{};
    Clock::time_point epoch;
    std::optional<FrameParser> parser;
    ReceiverStatus status;
    std::optional<ReceiverStatus> pendingStatus;
    unsigned statusFailures{};
};
#else
struct AvermediaLgxBackend::Impl {};
#endif

AvermediaLgxBackend::AvermediaLgxBackend()
#ifdef REJECTED_HAVE_LIBUSB
    : impl_(std::make_unique<Impl>(*this))
#endif
{
}

AvermediaLgxBackend::~AvermediaLgxBackend()
{
#ifdef REJECTED_HAVE_LIBUSB
    impl_->closeDevice();
#endif
}

std::vector<core::DeviceDescriptor> AvermediaLgxBackend::enumerateDevices()
{
    std::vector<core::DeviceDescriptor> devices;
#ifdef REJECTED_HAVE_LIBUSB
    DeviceList list(impl_->context);
    for (std::size_t i = 0; i < list.size; ++i) {
        auto* device = list.devices[i];
        libusb_device_descriptor desc{};
        if (libusb_get_device_descriptor(device, &desc) != LIBUSB_SUCCESS)
            continue;
        const auto* model = avermedia::identifyModel(desc.idVendor, desc.idProduct);
        if (!model)
            continue;
        const int speed = libusb_get_device_speed(device);
        const auto status = !avermedia::verifiedModel(desc.idVendor, desc.idProduct, desc.bcdDevice)
                                ? core::DeviceCompatibilityStatus::Research
                                : (speed < LIBUSB_SPEED_SUPER ? core::DeviceCompatibilityStatus::Partial : model->status);
        devices.push_back({id, deviceId(device), "AVerMedia " + std::string(model->product),
                           "AVerMedia", std::string(model->name), desc.idVendor, desc.idProduct,
                           usbSpeed(speed), "USB", status});
    }
#endif
    return devices;
}

bool AvermediaLgxBackend::open(const std::string& target)
{
#ifdef REJECTED_HAVE_LIBUSB
    std::lock_guard lock(impl_->lifecycleMutex);
    impl_->closeDevice();
    updateDiagnostics([](auto& snapshot) { snapshot = {}; });
    if (!impl_->context) {
        report(SignalState::Disconnected, "Could not initialize libusb");
        return false;
    }

    DeviceList list(impl_->context);
    for (std::size_t i = 0; i < list.size; ++i) {
        auto* device = list.devices[i];
        libusb_device_descriptor desc{};
        if (deviceId(device) != target || libusb_get_device_descriptor(device, &desc) != LIBUSB_SUCCESS)
            continue;
        const int speed = libusb_get_device_speed(device);
        updateDiagnostics([&](auto& snapshot) {
            snapshot.usbVid = desc.idVendor;
            snapshot.usbPid = desc.idProduct;
            snapshot.usbSpeed = usbSpeed(speed);
            snapshot.hardwareRevision = revisionString(desc.bcdDevice);
        });
        std::string error;
        const auto bootstrap = avermedia::bootstrapForDevice(desc.idVendor, desc.idProduct, desc.bcdDevice, error);
        if (!bootstrap) {
            report(SignalState::Disconnected, std::move(error));
            return false;
        }
        if (speed < LIBUSB_SPEED_SUPER) {
            report(SignalState::Disconnected, "AVerMedia raw capture requires a negotiated USB 3 SuperSpeed link");
            return false;
        }
        report(SignalState::Initializing, "Initializing AVerMedia capture");
        if (!impl_->openDevice(device) || !impl_->runBootstrap(*bootstrap)) {
            const int usbErr = impl_->lastOpenError;
            impl_->closeDevice();
            std::string reason = (usbErr == LIBUSB_SUCCESS)
                ? "AVerMedia bootstrap handshake failed"
                : "Could not claim the AVerMedia USB interface";
            if (usbErr == LIBUSB_ERROR_NOT_SUPPORTED) {
#ifdef _WIN32
                reason = "WinUSB driver not bound — open Devices and click Install WinUSB driver";
#else
                reason = "Unsupported USB driver binding for AVerMedia device";
#endif
            } else if (usbErr == LIBUSB_ERROR_ACCESS) {
                reason = "USB permission denied — close other capture apps or run driver/udev setup";
            } else if (usbErr == LIBUSB_ERROR_BUSY) {
                reason = "AVerMedia USB device is busy in another application";
            }
            report(SignalState::Disconnected, std::move(reason));
            return false;
        }
        impl_->model = avermedia::verifiedModel(desc.idVendor, desc.idProduct, desc.bcdDevice);
        report(SignalState::Initializing, "AVerMedia bootstrap complete");
        return true;
    }
    report(SignalState::Disconnected, "AVerMedia USB device is unavailable");
#else
    (void)target;
    report(SignalState::Disconnected, "AVerMedia USB capture requires libusb-1.0 support");
#endif
    return false;
}

bool AvermediaLgxBackend::start()
{
#ifdef REJECTED_HAVE_LIBUSB
    std::lock_guard lock(impl_->lifecycleMutex);
    if (!impl_->handle)
        return false;
    if (impl_->worker.joinable()) {
        if (pollStatus() != SignalState::Disconnected)
            return true;
        impl_->stopStream();
    }

    impl_->stopRequested = false;
    impl_->status = {};
    impl_->pendingStatus.reset();
    impl_->statusFailures = 0;
    impl_->parser.emplace(impl_->model->model != avermedia::Model::CV710);
    bool prepared = false;
    try {
        prepared = impl_->prepareTransfers() &&
                   std::all_of(impl_->transfers.begin(), impl_->transfers.end(),
                               [this](auto& slot) { return impl_->queueTransfer(slot); }) &&
                   impl_->resetDma() && impl_->setFpgaWork(true);
        if (prepared) {
            impl_->epoch = Clock::now();
            updateDiagnostics([](auto& snapshot) {
                snapshot.colorFormat = core::PixelFormat::YUY2;
                snapshot.signalState = SignalState::Initializing;
                snapshot.initStatus = "Receiving AVerMedia USB stream";
                snapshot.droppedFrames = snapshot.usbTransferErrors = 0;
                snapshot.videoFpsDelivered = snapshot.throughputMbps = 0;
            });
            impl_->worker = std::thread([this] {
                try {
                    impl_->run();
                } catch (const std::exception&) {
                    impl_->quiesceTransfers();
                    report(SignalState::Disconnected, "AVerMedia USB capture processing failed");
                }
            });
            return true;
        }
    } catch (const std::exception&) {
        // Release any partially allocated transfer pipeline below.
    }
    impl_->quiesceTransfers();
    impl_->freeTransfers();
    impl_->parser.reset();
    report(SignalState::Disconnected, "Could not start AVerMedia USB capture");
#else
    report(SignalState::Disconnected, "AVerMedia USB capture requires libusb-1.0 support");
#endif
    return false;
}

void AvermediaLgxBackend::stop()
{
#ifdef REJECTED_HAVE_LIBUSB
    std::lock_guard lock(impl_->lifecycleMutex);
    const bool started = impl_->worker.joinable();
    impl_->stopStream();
    if (started && pollStatus() != SignalState::Disconnected)
        report(SignalState::Initializing, "AVerMedia capture stopped");
#endif
}

void AvermediaLgxBackend::close()
{
#ifdef REJECTED_HAVE_LIBUSB
    std::lock_guard lock(impl_->lifecycleMutex);
    impl_->closeDevice();
#endif
    updateDiagnostics([](auto& snapshot) { snapshot = {}; });
}

core::DeviceCapabilities AvermediaLgxBackend::capabilities() const
{
#ifdef REJECTED_HAVE_LIBUSB
    std::lock_guard lock(impl_->lifecycleMutex);
    const auto* model = impl_->model;
    return {{"HDMI"}, true, model && model->model == avermedia::Model::CV710,
            model && model->passthroughMap.has_value(), 1920, 1080, 60};
#else
    return {};
#endif
}

std::optional<core::AuthCounterInfo> AvermediaLgxBackend::readAuthCountersReadOnly()
{
#ifdef REJECTED_HAVE_LIBUSB
    std::lock_guard lifecycleLock(impl_->lifecycleMutex);
    if (!impl_->model || impl_->model->model != avermedia::Model::CV710)
        return std::nullopt;

    // B8 here is the password-set 1 register address within ReadConfigZone.
    constexpr std::array<std::uint8_t, 7> addresses{0x50, 0x60, 0x70, 0xb0, 0xb8, 0xc0, 0xd0};
    std::array<std::uint8_t, addresses.size()> values{};
    core::AuthCounterInfo result;
    {
        std::lock_guard controlLock(impl_->controlMutex);
        const bool readable = [&] {
            for (std::size_t i = 0; i < addresses.size(); ++i) {
                if (!impl_->readConfigCounter(addresses[i], values[i]))
                    return false;
            }
            return true;
        }();
        if (readable) {
            result = {true, values[0], values[1], values[2], values[3], values[4], values[5], values[6],
                      "Raw AT88SC attempt counter bytes"};
        } else {
            result.note = "AT88SC read-only counter query failed";
        }
    }
    updateDiagnostics([&](auto& snapshot) { snapshot.authCounters = result; });
    return result;
#else
    return std::nullopt;
#endif
}

} // namespace rejected::backends
