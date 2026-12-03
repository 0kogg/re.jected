#include "NativeBackend.hpp"

#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#if defined(REJECTED_HAVE_ALSA)
#include <alsa/asoundlib.h>
#endif
#endif

namespace rejected::backends {

#if defined(_WIN32) || defined(__APPLE__)
NativeBackend::NativeBackend() : UvcBackend(true) {}
#else
using core::SignalState;

#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

int videoIoctl(int fd, unsigned long request, void* argument)
{
    int rc;
    do {
        rc = ioctl(fd, request, argument);
    } while (rc < 0 && errno == EINTR);
    return rc;
}

bool isKernelCv710(int fd)
{
    v4l2_capability caps{};
    return videoIoctl(fd, VIDIOC_QUERYCAP, &caps) == 0 &&
           std::strncmp(reinterpret_cast<const char*>(caps.driver), "avmcv710", sizeof(caps.driver)) == 0 &&
           (caps.device_caps & (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING)) ==
               (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING);
}

bool isVideoNode(std::string_view name)
{
    return name.starts_with("video") && name.size() > 5 &&
           name.substr(5).find_first_not_of("1234567890") == std::string_view::npos;
}

fs::path sysfsUsbDeviceDir(const fs::path& videoNode)
{
    std::error_code error;
    auto usb = fs::canonical(fs::path("/sys/class/video4linux") / videoNode.filename() / "device", error);
    if (error)
        return {};
    while (usb != usb.root_path() && !fs::exists(usb / "idVendor", error))
        usb = usb.parent_path();
    return usb == usb.root_path() ? fs::path{} : usb;
}

std::string readSysfsLine(const fs::path& filePath)
{
    std::ifstream in(filePath);
    std::string line;
    if (!std::getline(in, line))
        return {};
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' '))
        line.pop_back();
    return line;
}

std::string readUsbSpeed(const fs::path& usbDir)
{
    if (usbDir.empty())
        return {};
    const auto raw = readSysfsLine(usbDir / "speed");
    if (raw.empty())
        return {};
    try {
        const auto mbps = std::stoi(raw);
        if (mbps >= 10000)
            return "USB 3.1";
        if (mbps >= 5000)
            return "USB 3.0";
        if (mbps >= 480)
            return "USB 2.0";
        return "USB 1.x";
    } catch (...) {
        return {};
    }
}

std::string readBcdDevice(const fs::path& usbDir)
{
    if (usbDir.empty())
        return {};
    const auto raw = readSysfsLine(usbDir / "bcdDevice");
    if (raw.size() != 4)
        return raw;
    try {
        const auto value = static_cast<unsigned>(std::stoul(raw, nullptr, 16));
        return std::to_string((value >> 8) & 0xff) + "." +
               ((value & 0xff) < 16 ? "0" : "") + std::to_string(value & 0xff);
    } catch (...) {
        return raw;
    }
}

std::string driverVersionString(const v4l2_capability& caps)
{
    const auto major = (caps.version >> 16) & 0xffu;
    const auto minor = (caps.version >> 8) & 0xffu;
    const auto patch = caps.version & 0xffu;
    return "avmcv710 " + std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
}

#if defined(REJECTED_HAVE_ALSA)
std::string matchingPcm(const fs::path& videoNode)
{
    const auto usb = sysfsUsbDeviceDir(videoNode);
    if (usb.empty())
        return {};

    std::error_code error;
    fs::directory_iterator sounds("/sys/class/sound", error);
    while (!error && sounds != fs::directory_iterator{}) {
        const auto name = sounds->path().filename().string();
        if (name.starts_with("card") && name.size() > 4 &&
            name.substr(4).find_first_not_of("1234567890") == std::string::npos) {
            std::error_code lookupError;
            if (fs::canonical(sounds->path() / "device", lookupError) == usb)
                return "plughw:" + name.substr(4) + ",0";
        }
        sounds.increment(error);
    }
    return {};
}
#endif

} // namespace

struct NativeBackend::Impl {
    struct VideoBuffer {
        void* address{MAP_FAILED};
        std::size_t length{};
    };

    explicit Impl(NativeBackend& backend) : backend(backend) {}

    bool prepareVideo()
    {
        v4l2_format format{};
        format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        if (videoIoctl(fd, VIDIOC_G_FMT, &format) != 0)
            return false;
        if (format.fmt.pix.pixelformat != V4L2_PIX_FMT_YUYV) {
            format.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
            if (videoIoctl(fd, VIDIOC_S_FMT, &format) != 0)
                return false;
        }
        pixel = format.fmt.pix;
        if (pixel.pixelformat != V4L2_PIX_FMT_YUYV || pixel.width == 0 || pixel.width % 2 != 0 || pixel.height == 0 ||
            pixel.width > 4096 || pixel.height > 2048 || pixel.bytesperline < pixel.width * 2 ||
            pixel.sizeimage < static_cast<std::uint64_t>(pixel.bytesperline) * pixel.height)
            return false;

        v4l2_requestbuffers request{};
        request.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        request.memory = V4L2_MEMORY_MMAP;
        request.count = static_cast<unsigned>(buffers.size());
        if (videoIoctl(fd, VIDIOC_REQBUFS, &request) != 0)
            return false;
        requested = true;
        if (request.count > buffers.size() || request.count < 2)
            return false;
        for (unsigned i = 0; i < request.count; ++i) {
            v4l2_buffer buffer{};
            buffer.index = i;
            buffer.type = request.type;
            buffer.memory = request.memory;
            if (videoIoctl(fd, VIDIOC_QUERYBUF, &buffer) != 0)
                return false;
            auto* address = mmap(nullptr, buffer.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buffer.m.offset);
            if (address == MAP_FAILED)
                return false;
            buffers[i] = {address, buffer.length};
            if (videoIoctl(fd, VIDIOC_QBUF, &buffer) != 0)
                return false;
        }
        v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        started = videoIoctl(fd, VIDIOC_STREAMON, &type) == 0;
        return started;
    }

    void releaseVideo()
    {
        if (started) {
            v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            videoIoctl(fd, VIDIOC_STREAMOFF, &type);
            started = false;
        }
        for (auto& buffer : buffers) {
            if (buffer.address != MAP_FAILED)
                munmap(buffer.address, buffer.length);
            buffer = {};
        }
        if (requested) {
            v4l2_requestbuffers request{};
            request.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            request.memory = V4L2_MEMORY_MMAP;
            videoIoctl(fd, VIDIOC_REQBUFS, &request);
            requested = false;
        }
    }

    bool dequeueVideo()
    {
        v4l2_buffer frame{};
        frame.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        frame.memory = V4L2_MEMORY_MMAP;
        if (videoIoctl(fd, VIDIOC_DQBUF, &frame) != 0)
            return errno == EAGAIN;
        const auto bytes = static_cast<std::size_t>(pixel.bytesperline) * pixel.height;
        if (frame.index >= buffers.size() || buffers[frame.index].address == MAP_FAILED)
            return false;
        if (!(frame.flags & V4L2_BUF_FLAG_ERROR) && bytes <= buffers[frame.index].length && frame.bytesused >= bytes) {
            const auto* data = static_cast<const std::uint8_t*>(buffers[frame.index].address);
            auto timestamp = pts();
            if ((frame.flags & V4L2_BUF_FLAG_TIMESTAMP_MASK) == V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC) {
                const auto clockAtFrame = std::chrono::seconds(frame.timestamp.tv_sec) +
                                          std::chrono::microseconds(frame.timestamp.tv_usec);
                const auto candidate = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    clockAtFrame - epoch.time_since_epoch()).count();
                if (candidate >= 0 && static_cast<std::uint64_t>(candidate) <= timestamp)
                    timestamp = static_cast<std::uint64_t>(candidate);
            }
            lastVideo = Clock::now();
            const auto sequence = ++videoCount;
            backend.updateDiagnostics([&](auto& snapshot) {
                snapshot.signalState = SignalState::Locked;
                snapshot.hdmiWidth = static_cast<int>(pixel.width);
                snapshot.hdmiHeight = static_cast<int>(pixel.height);
                snapshot.hdmiInterlaced = pixel.field == V4L2_FIELD_INTERLACED;
                snapshot.colorFormat = core::PixelFormat::YUY2;
            });
            backend.emitVideo({static_cast<int>(pixel.width), static_cast<int>(pixel.height),
                               static_cast<int>(pixel.bytesperline), core::PixelFormat::YUY2,
                               timestamp, sequence, {data, data + bytes}});
        } else {
            backend.updateDiagnostics([](auto& snapshot) { ++snapshot.droppedFrames; });
        }
        return videoIoctl(fd, VIDIOC_QBUF, &frame) == 0;
    }

    bool rebuildVideo()
    {
        v4l2_event event{};
        bool changed = false;
        while (videoIoctl(fd, VIDIOC_DQEVENT, &event) == 0)
            changed |= event.type == V4L2_EVENT_SOURCE_CHANGE &&
                       (event.u.src_change.changes & V4L2_EVENT_SRC_CH_RESOLUTION);
        if (!changed)
            return true;

        releaseVideo();
        backend.report(SignalState::Initializing, "V4L2 signal format changed");
        return prepareVideo();
    }

    std::uint64_t pts() const
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - epoch).count();
    }

#if defined(REJECTED_HAVE_ALSA)
    static constexpr unsigned sampleRate = 48000;
    void startAudio()
    {
        if (pcmName.empty())
            return;
        if (snd_pcm_open(&pcm, pcmName.c_str(), SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK) < 0) {
            pcm = nullptr;
            return;
        }
        if (snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2,
                               sampleRate, 1, 50'000) < 0 || snd_pcm_start(pcm) < 0) {
            closeAudio();
            return;
        }
        backend.updateDiagnostics([](auto& snapshot) { snapshot.audioSampleRate = sampleRate; });
    }

    void closeAudio()
    {
        if (!pcm)
            return;
        snd_pcm_drop(pcm);
        snd_pcm_close(pcm);
        pcm = nullptr;
        backend.updateDiagnostics([](auto& snapshot) { snapshot.audioSampleRate = 0; });
    }

    void readAudio()
    {
        if (!pcm)
            return;
        std::array<std::int16_t, 4096> samples{};
        const auto frames = snd_pcm_readi(pcm, samples.data(), samples.size() / 2);
        if (frames > 0) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            for (int i = 0; i < frames * 2; ++i) {
                const auto sample = static_cast<std::uint16_t>(samples[i]);
                samples[i] = static_cast<std::int16_t>((sample >> 8) | (sample << 8));
            }
#endif
            const auto end = pts();
            const auto duration = static_cast<std::uint64_t>(frames) * 1'000'000'000 / sampleRate;
            backend.emitAudio({sampleRate, 2, end > duration ? end - duration : 0,
                               {samples.begin(), samples.begin() + frames * 2}});
        } else if (frames != -EAGAIN) {
            const int recovered = snd_pcm_recover(pcm, static_cast<int>(frames), 1);
            if (recovered < 0 || (snd_pcm_state(pcm) == SND_PCM_STATE_PREPARED && snd_pcm_start(pcm) < 0))
                closeAudio();
        }
    }
#endif

    void releaseCapture()
    {
#if defined(REJECTED_HAVE_ALSA)
        closeAudio();
#endif
        releaseVideo();
    }

    void run(std::stop_token stop)
    {
        auto fpsEpoch = epoch;
        std::uint64_t lastVideoCount = 0;
        const char* failure = nullptr;
        while (!stop.stop_requested()) {
            pollfd video{fd, POLLIN | POLLPRI, 0};
            const auto ready = poll(&video, 1, 20);
            if (ready < 0 && errno == EINTR)
                continue;
            if (ready < 0 || (video.revents & (POLLERR | POLLHUP | POLLNVAL))) {
                failure = "V4L2 capture device stopped responding";
                break;
            }
            if ((video.revents & POLLPRI) && !rebuildVideo()) {
                failure = "Could not renegotiate the V4L2 capture format";
                break;
            }
            if ((video.revents & POLLIN) && !(video.revents & POLLPRI) && !dequeueVideo()) {
                failure = "V4L2 capture frame read failed";
                break;
            }
#if defined(REJECTED_HAVE_ALSA)
            readAudio();
#endif
            const auto now = Clock::now();
            if (now - fpsEpoch > 1s) {
                v4l2_streamparm parameters{};
                parameters.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
                double deviceFps = 0;
                if (videoIoctl(fd, VIDIOC_G_PARM, &parameters) == 0) {
                    const auto period = parameters.parm.capture.timeperframe;
                    if (period.numerator != 0)
                        deviceFps = static_cast<double>(period.denominator) / period.numerator;
                }
                const double elapsed = std::chrono::duration<double>(now - fpsEpoch).count();
                const double deliveredFps = (videoCount - lastVideoCount) / elapsed;
                const double mbps = (static_cast<double>(pixel.bytesperline) * pixel.height * deliveredFps * 8.0) / 1'000'000.0;
                backend.updateDiagnostics([&](auto& snapshot) {
                    snapshot.hdmiFps = deviceFps;
                    snapshot.videoFpsDelivered = deliveredFps;
                    snapshot.throughputMbps = mbps;
                    if (now - lastVideo > 1s)
                        snapshot.signalState = SignalState::NoSignal;
                });
                fpsEpoch = now;
                lastVideoCount = videoCount;
            }
        }

        releaseCapture();
        if (failure)
            backend.report(SignalState::Disconnected, failure);
    }

    void stopCapture()
    {
        if (worker.joinable()) {
            worker.request_stop();
            worker.join();
        }
    }

    void closeCapture()
    {
        stopCapture();
        if (fd >= 0)
            ::close(fd);
        fd = -1;
    }

    NativeBackend& backend;
    mutable std::mutex lifecycleMutex;
    int fd{-1};
    std::jthread worker;
    std::array<VideoBuffer, 4> buffers;
    v4l2_pix_format pixel{};
    bool requested{};
    bool started{};
    Clock::time_point epoch;
    Clock::time_point lastVideo;
    std::uint64_t videoCount{};
#if defined(REJECTED_HAVE_ALSA)
    std::string pcmName;
    snd_pcm_t* pcm{};
#endif
};
#else
struct NativeBackend::Impl {};
#endif

NativeBackend::NativeBackend()
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    : impl_(std::make_unique<Impl>(*this))
#endif
{
}

NativeBackend::~NativeBackend()
{
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    impl_->closeCapture();
#endif
}

std::vector<core::DeviceDescriptor> NativeBackend::enumerateDevices()
{
    std::vector<core::DeviceDescriptor> devices;
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    std::error_code error;
    fs::directory_iterator nodes("/dev", error);
    while (!error && nodes != fs::directory_iterator{}) {
        const auto path = nodes->path();
        if (isVideoNode(path.filename().string())) {
            const auto fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
            if (fd >= 0) {
                if (isKernelCv710(fd)) {
                    const auto usbDir = sysfsUsbDeviceDir(path);
                    devices.push_back({id, path.string(), "AVerMedia ExtremeCap U3 (Kernel V4L2)", "AVerMedia",
                                       "CV710", 0x07ca, 0x0710, readUsbSpeed(usbDir), "Linux",
                                       core::DeviceCompatibilityStatus::Experimental});
                }
                ::close(fd);
            }
        }
        nodes.increment(error);
    }
#endif
    return devices;
}

bool NativeBackend::open(const std::string& deviceId)
{
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    std::lock_guard lock(impl_->lifecycleMutex);
    impl_->closeCapture();
    updateDiagnostics([](auto& snapshot) { snapshot = {}; });
    const fs::path path = deviceId;
    if (path.parent_path() == "/dev" && isVideoNode(path.filename().string())) {
        const auto fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0 && isKernelCv710(fd)) {
            v4l2_capability caps{};
            videoIoctl(fd, VIDIOC_QUERYCAP, &caps);
            const auto usbDir = sysfsUsbDeviceDir(path);
            const auto speed = readUsbSpeed(usbDir);
            const auto hwRev = readBcdDevice(usbDir);
            const auto fwRev = driverVersionString(caps);
            impl_->fd = fd;
            v4l2_event_subscription subscription{};
            subscription.type = V4L2_EVENT_SOURCE_CHANGE;
            videoIoctl(fd, VIDIOC_SUBSCRIBE_EVENT, &subscription);
            std::string statusMsg = "avmcv710 kernel V4L2 ready";
#if defined(REJECTED_HAVE_ALSA)
            impl_->pcmName = matchingPcm(path);
            if (!impl_->pcmName.empty())
                statusMsg = "avmcv710 kernel V4L2 + ALSA (" + impl_->pcmName + ")";
            else
                statusMsg = "avmcv710 kernel V4L2 (ALSA card not found)";
#endif
            updateDiagnostics([&](auto& snapshot) {
                snapshot.usbVid = 0x07ca;
                snapshot.usbPid = 0x0710;
                snapshot.usbSpeed = speed;
                snapshot.hardwareRevision = hwRev;
                snapshot.firmwareRevision = fwRev;
                snapshot.signalState = SignalState::Initializing;
                snapshot.initStatus = std::move(statusMsg);
            });
            return true;
        }
        const int openErr = fd < 0 ? errno : 0;
        if (fd >= 0)
            ::close(fd);
        if (openErr == EACCES || openErr == EPERM) {
            report(SignalState::Disconnected,
                   "Permission denied opening " + deviceId + " (add user to the video group)");
            return false;
        }
    }
    report(SignalState::Disconnected, "Could not open the avmcv710 V4L2 device");
#else
    (void)deviceId;
    report(SignalState::Disconnected, "Native capture requires V4L2 or Qt Multimedia support");
#endif
    return false;
}

bool NativeBackend::start()
{
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    std::lock_guard lock(impl_->lifecycleMutex);
    if (impl_->fd < 0)
        return false;
    if (impl_->worker.joinable()) {
        if (pollStatus() != SignalState::Disconnected)
            return true;
        impl_->stopCapture();
    }
    if (impl_->prepareVideo()) {
        try {
            impl_->epoch = impl_->lastVideo = Clock::now();
            impl_->videoCount = 0;
            updateDiagnostics([](auto& snapshot) {
                snapshot.signalState = SignalState::Initializing;
                snapshot.initStatus = "Starting V4L2 capture";
                snapshot.droppedFrames = 0;
                snapshot.videoFpsDelivered = 0;
            });
#if defined(REJECTED_HAVE_ALSA)
            impl_->startAudio();
#endif
            impl_->worker = std::jthread([this](std::stop_token stop) {
                try {
                    impl_->run(stop);
                } catch (const std::exception&) {
                    impl_->releaseCapture();
                    report(SignalState::Disconnected, "V4L2 capture processing failed");
                }
            });
            return true;
        } catch (const std::exception&) {
            // Release the pipeline below if the capture worker cannot start.
        }
    }
    impl_->releaseCapture();
    report(SignalState::Disconnected, "Could not start avmcv710 V4L2 capture");
#endif
    return false;
}

void NativeBackend::stop()
{
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    std::lock_guard lock(impl_->lifecycleMutex);
    const bool capturing = impl_->worker.joinable();
    impl_->stopCapture();
    if (capturing && pollStatus() != SignalState::Disconnected)
        report(SignalState::Initializing, "V4L2 capture stopped");
#endif
}

void NativeBackend::close()
{
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    std::lock_guard lock(impl_->lifecycleMutex);
    impl_->closeCapture();
#endif
    updateDiagnostics([](auto& snapshot) { snapshot = {}; });
}

core::DeviceCapabilities NativeBackend::capabilities() const
{
#if defined(REJECTED_HAVE_V4L2) && defined(__linux__)
    std::lock_guard lock(impl_->lifecycleMutex);
#if defined(REJECTED_HAVE_ALSA)
    const bool hasAudio = impl_->fd >= 0 && !impl_->pcmName.empty();
#else
    const bool hasAudio = false;
#endif
    return {{"HDMI"}, hasAudio, false, false, 1920, 1080, 60};
#else
    return {};
#endif
}
#endif

} // namespace rejected::backends
