#include "UvcBackend.hpp"

#ifdef REJECTED_HAVE_QT_MULTIMEDIA
#include <QtCore/QCoreApplication>
#include <QtCore/QIODevice>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtMultimedia/QAudioDevice>
#include <QtMultimedia/QAudioSource>
#include <QtMultimedia/QCamera>
#include <QtMultimedia/QMediaCaptureSession>
#include <QtMultimedia/QMediaDevices>
#include <QtMultimedia/QVideoFrame>
#include <QtMultimedia/QVideoSink>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#endif

namespace rejected::backends {

using core::SignalState;

#ifdef REJECTED_HAVE_QT_MULTIMEDIA
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

bool isNativeCv710(const QCameraDevice& camera)
{
    const auto description = camera.description().toLower();
    return description.contains("cv710") || description.contains("extremecap u3") ||
           description.contains("avermedia u3");
}

QString elgatoModel(const QString& description)
{
    const auto name = description.toLower();
    if (name.contains("cam link 4k"))
        return QStringLiteral("Cam Link 4K");
    if (name.contains("hd60 s+") || name.contains("hd60 s plus"))
        return QStringLiteral("HD60 S+");
    if (name.contains("hd60 x"))
        return QStringLiteral("HD60 X");
    return {};
}

bool isResearchHd60S(const QCameraDevice& camera)
{
    const auto name = camera.description().toLower();
    return name.contains("hd60 s") && elgatoModel(name).isEmpty();
}

std::string cameraId(const QCameraDevice& camera)
{
    return camera.id().toHex().toStdString();
}

std::string platform()
{
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "Qt Multimedia";
#endif
}

QAudioDevice matchingInput(const QCameraDevice& camera)
{
    QAudioDevice match;
    const auto name = camera.description().toLower();
    const auto model = elgatoModel(name).toLower();
    for (const auto& input : QMediaDevices::audioInputs()) {
        const auto description = input.description().toLower();
        const bool native = isNativeCv710(camera) &&
                            (description.contains("extremecap u3") || description.contains("cv710") ||
                             description.contains("avermedia u3"));
        const bool sameModel = !model.isEmpty() && description.contains(model);
        const bool sameName = name.size() >= 6 && description.contains(name);
        if (native || sameModel || sameName) {
            if (!match.isNull())
                return {};
            match = input;
        }
    }
    return match;
}

int formatRank(QVideoFrameFormat::PixelFormat format)
{
    if (format == QVideoFrameFormat::Format_YUYV)
        return 2;
    if (format == QVideoFrameFormat::Format_NV12)
        return 1;
    return 0;
}

QCameraFormat preferredFormat(const QCameraDevice& camera)
{
    QCameraFormat preferred;
    for (const auto& format : camera.videoFormats()) {
        const auto size = format.resolution();
        if (size.width() < 1 || size.height() < 1 || size.width() > 1920 || size.height() > 1080)
            continue;
        const auto chosen = preferred.resolution();
        const auto pixels = size.width() * size.height();
        const auto chosenPixels = chosen.width() * chosen.height();
        if (preferred.isNull() || pixels > chosenPixels ||
            (pixels == chosenPixels && format.maxFrameRate() > preferred.maxFrameRate()) ||
            (pixels == chosenPixels && format.maxFrameRate() == preferred.maxFrameRate() &&
             formatRank(format.pixelFormat()) > formatRank(preferred.pixelFormat())))
            preferred = format;
    }
    return preferred;
}

bool copyPlane(const QVideoFrame& frame, int plane, int rowBytes, int rows, std::uint8_t* output)
{
    if (plane >= frame.planeCount() || frame.bytesPerLine(plane) < rowBytes || rows <= 0)
        return false;
    const auto stride = static_cast<std::size_t>(frame.bytesPerLine(plane));
    const auto needed = stride * (rows - 1) + rowBytes;
    const auto mapped = frame.mappedBytes(plane);
    if (!frame.bits(plane) || mapped < 0 || static_cast<std::size_t>(mapped) < needed)
        return false;
    const auto* source = frame.bits(plane);
    for (int row = 0; row < rows; ++row)
        std::memcpy(output + static_cast<std::size_t>(row) * rowBytes, source + row * stride, rowBytes);
    return true;
}

std::optional<core::VideoFrame> copyFrame(QVideoFrame frame)
{
    if (!frame.isValid() || frame.width() <= 0 || frame.height() <= 0 ||
        frame.width() > 4096 || frame.height() > 4096)
        return std::nullopt;

    core::VideoFrame result;
    result.width = frame.width();
    result.height = frame.height();
    const int pixels = result.width * result.height;
    const auto format = frame.pixelFormat();
    if (format == QVideoFrameFormat::Format_YUYV || format == QVideoFrameFormat::Format_NV12) {
        if (!frame.map(QVideoFrame::ReadOnly))
            return std::nullopt;
        bool copied = false;
        if (format == QVideoFrameFormat::Format_YUYV && result.width % 2 == 0) {
            result.format = core::PixelFormat::YUY2;
            result.stride = result.width * 2;
            result.payload.resize(pixels * 2);
            copied = copyPlane(frame, 0, result.stride, result.height, result.payload.data());
        } else if (result.width % 2 == 0 && result.height % 2 == 0) {
            result.format = core::PixelFormat::NV12;
            result.stride = result.width;
            result.payload.resize(pixels + pixels / 2);
            copied = copyPlane(frame, 0, result.stride, result.height, result.payload.data()) &&
                     copyPlane(frame, 1, result.stride, result.height / 2, result.payload.data() + pixels);
        }
        frame.unmap();
        if (copied)
            return result;
    }
    const auto image = frame.toImage().convertToFormat(QImage::Format_RGBA8888);
    if (image.isNull())
        return std::nullopt;
    result.width = image.width();
    result.height = image.height();
    result.format = core::PixelFormat::RGBA;
    result.stride = image.bytesPerLine();
    result.payload.assign(image.constBits(), image.constBits() + image.sizeInBytes());
    return result;
}

} // namespace

struct UvcBackend::Impl {
    Impl(UvcBackend& backend, bool nativeOnly) : backend(backend), nativeOnly(nativeOnly) {}
    ~Impl()
    {
        if (thread.isRunning()) {
            thread.quit();
            thread.wait();
        }
    }

    bool accepts(const QCameraDevice& camera) const
    {
        return !isResearchHd60S(camera) && isNativeCv710(camera) == nativeOnly;
    }

    bool invoke(const std::function<void()>& fn)
    {
        if (!QCoreApplication::instance())
            return false;
        if (!context) {
            context = new QObject;
            context->moveToThread(&thread);
            QObject::connect(&thread, &QThread::finished, context, &QObject::deleteLater);
            thread.start();
        }
        if (QThread::currentThread() == &thread) {
            fn();
            return true;
        }
        return QMetaObject::invokeMethod(context, fn, Qt::BlockingQueuedConnection);
    }

    void publishFrame(const QVideoFrame& video)
    {
        if (!streaming)
            return;
        auto frame = copyFrame(video);
        if (!frame)
            return;
        lastVideo = Clock::now();
        frame->ptsNs = pts();
        frame->sequence = ++videoSequence;
        const double elapsed = std::chrono::duration<double>(lastVideo - fpsEpoch).count();
        if (elapsed >= 1) {
            deliveredFps = (videoSequence - fpsSequence) / elapsed;
            fpsEpoch = lastVideo;
            fpsSequence = videoSequence;
        }
        backend.updateDiagnostics([&](auto& snapshot) {
            snapshot.signalState = SignalState::Locked;
            snapshot.hdmiWidth = frame->width;
            snapshot.hdmiHeight = frame->height;
            snapshot.colorFormat = frame->format;
            snapshot.videoFpsDelivered = deliveredFps;
        });
        backend.emitVideo(std::move(*frame));
    }

    void publishAudio()
    {
        if (!streaming || !audioDevice || !audio)
            return;
        audioRemainder.append(audioDevice->readAll());
        const auto format = audio->format();
        const auto bytesPerFrame = format.bytesPerFrame();
        if (bytesPerFrame <= 0)
            return;
        const auto bytes = audioRemainder.size() - audioRemainder.size() % bytesPerFrame;
        if (bytes == 0)
            return;
        core::AudioChunk chunk{format.sampleRate(), format.channelCount(), pts(), {}};
        chunk.samples.resize(static_cast<std::size_t>(bytes) / sizeof(std::int16_t));
        std::memcpy(chunk.samples.data(), audioRemainder.constData(), static_cast<std::size_t>(bytes));
        audioRemainder.remove(0, bytes);
        backend.emitAudio(std::move(chunk));
    }

    void startAudio()
    {
        if (input.isNull())
            return;
        QAudioFormat format;
        format.setChannelCount(2);
        format.setSampleRate(48000);
        format.setSampleFormat(QAudioFormat::Int16);
        if (!input.isFormatSupported(format)) {
            format = input.preferredFormat();
            format.setSampleFormat(QAudioFormat::Int16);
            if (!input.isFormatSupported(format))
                return;
        }
        audio = std::make_unique<QAudioSource>(input, format);
        audioDevice = audio->start();
        if (!audioDevice) {
            audio.reset();
            return;
        }
        QObject::connect(audioDevice, &QIODevice::readyRead, context, [this] { publishAudio(); });
        backend.updateDiagnostics([&](auto& snapshot) { snapshot.audioSampleRate = format.sampleRate(); });
    }

    void stopCapture()
    {
        streaming = false;
        watchdog.reset();
        if (audio) {
            audio->stop();
            audioDevice = nullptr;
            audio.reset();
        }
        audioRemainder.clear();
        if (camera)
            camera->stop();
    }

    void closeCapture()
    {
        stopCapture();
        if (session) {
            session->setCamera(nullptr);
            session->setVideoSink(nullptr);
        }
        sink.reset();
        camera.reset();
        session.reset();
        input = {};
    }

    std::uint64_t pts() const
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - epoch).count();
    }

    UvcBackend& backend;
    bool nativeOnly;
    mutable std::mutex lifecycleMutex;
    QThread thread;
    QObject* context{};
    std::unique_ptr<QCamera> camera;
    std::unique_ptr<QVideoSink> sink;
    std::unique_ptr<QMediaCaptureSession> session;
    std::unique_ptr<QTimer> watchdog;
    QAudioDevice input;
    std::unique_ptr<QAudioSource> audio;
    QIODevice* audioDevice{};
    QByteArray audioRemainder;
    bool streaming{};
    Clock::time_point epoch;
    Clock::time_point lastVideo;
    Clock::time_point fpsEpoch;
    std::uint64_t videoSequence{};
    std::uint64_t fpsSequence{};
    double deliveredFps{};
};
#else
struct UvcBackend::Impl {};
#endif

UvcBackend::UvcBackend() : UvcBackend(false) {}

UvcBackend::UvcBackend(bool nativeOnly)
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    : impl_(std::make_unique<Impl>(*this, nativeOnly))
#endif
{
#ifndef REJECTED_HAVE_QT_MULTIMEDIA
    (void)nativeOnly;
#endif
}

UvcBackend::~UvcBackend()
{
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    if (impl_->context)
        impl_->invoke([this] { impl_->closeCapture(); });
#endif
}

std::vector<core::DeviceDescriptor> UvcBackend::enumerateDevices()
{
    std::vector<core::DeviceDescriptor> devices;
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    if (!QCoreApplication::instance())
        return devices;
    for (const auto& camera : QMediaDevices::videoInputs()) {
        if (!impl_->accepts(camera))
            continue;
        const auto model = elgatoModel(camera.description()).toStdString();
        const auto manufacturer = impl_->nativeOnly ? "AVerMedia" : (model.empty() ? "" : "Elgato");
        devices.push_back({impl_->nativeOnly ? "native" : id, cameraId(camera), camera.description().toStdString(),
                           manufacturer, impl_->nativeOnly ? "CV710" : model, 0, 0, "", platform(),
                           core::DeviceCompatibilityStatus::Experimental});
    }
#endif
    return devices;
}

bool UvcBackend::open(const std::string& deviceId)
{
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    std::lock_guard lock(impl_->lifecycleMutex);
    bool opened = false;
    if (impl_->invoke([&] {
        impl_->closeCapture();
        updateDiagnostics([](auto& snapshot) { snapshot = {}; });
        for (const auto& device : QMediaDevices::videoInputs()) {
            if (!impl_->accepts(device) || cameraId(device) != deviceId)
                continue;
            impl_->camera = std::make_unique<QCamera>(device);
            const auto format = preferredFormat(device);
            if (!format.isNull())
                impl_->camera->setCameraFormat(format);
            impl_->sink = std::make_unique<QVideoSink>();
            impl_->session = std::make_unique<QMediaCaptureSession>();
            impl_->session->setCamera(impl_->camera.get());
            impl_->session->setVideoSink(impl_->sink.get());
            impl_->input = matchingInput(device);
            QObject::connect(impl_->sink.get(), &QVideoSink::videoFrameChanged, impl_->context,
                             [this](const auto& frame) { impl_->publishFrame(frame); });
            QObject::connect(impl_->camera.get(), &QCamera::errorOccurred, impl_->context,
                             [this](QCamera::Error error, const QString& message) {
                if (error != QCamera::NoError) {
                    impl_->stopCapture();
                    report(SignalState::Disconnected, message.toStdString());
                }
            });
            report(SignalState::Initializing, "Camera ready");
            opened = true;
            return;
        }
        report(SignalState::Disconnected, "Capture camera is unavailable");
    }))
        return opened;
    report(SignalState::Disconnected, "Qt Multimedia capture requires a Qt application");
#else
    (void)deviceId;
    report(SignalState::Disconnected, "Camera capture requires Qt Multimedia support");
#endif
    return false;
}

bool UvcBackend::start()
{
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    std::lock_guard lock(impl_->lifecycleMutex);
    bool started = false;
    impl_->invoke([&] {
        if (!impl_->camera)
            return;
        if (impl_->streaming) {
            started = true;
            return;
        }
        impl_->epoch = impl_->lastVideo = impl_->fpsEpoch = Clock::now();
        impl_->videoSequence = impl_->fpsSequence = 0;
        impl_->deliveredFps = 0;
        impl_->streaming = true;
        impl_->watchdog = std::make_unique<QTimer>();
        QObject::connect(impl_->watchdog.get(), &QTimer::timeout, impl_->context, [this] {
            if (impl_->streaming && Clock::now() - impl_->lastVideo > 1s) {
                updateDiagnostics([](auto& snapshot) {
                    snapshot.signalState = SignalState::NoSignal;
                    snapshot.videoFpsDelivered = 0;
                });
            }
        });
        impl_->watchdog->start(250);
        report(SignalState::Initializing, "Starting camera capture");
        impl_->camera->start();
        if (impl_->streaming)
            impl_->startAudio();
        started = impl_->streaming;
    });
    return started;
#else
    report(SignalState::Disconnected, "Camera capture requires Qt Multimedia support");
    return false;
#endif
}

void UvcBackend::stop()
{
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    std::lock_guard lock(impl_->lifecycleMutex);
    if (impl_->context) {
        impl_->invoke([&] {
            impl_->stopCapture();
            if (impl_->camera && pollStatus() != SignalState::Disconnected)
                report(SignalState::Initializing, "Camera capture stopped");
        });
    }
#endif
}

void UvcBackend::close()
{
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    std::lock_guard lock(impl_->lifecycleMutex);
    if (impl_->context)
        impl_->invoke([&] { impl_->closeCapture(); });
#endif
    updateDiagnostics([](auto& snapshot) { snapshot = {}; });
}

core::DeviceCapabilities UvcBackend::capabilities() const
{
#ifdef REJECTED_HAVE_QT_MULTIMEDIA
    std::lock_guard lock(impl_->lifecycleMutex);
    bool hasAudio = false;
    int width = 0;
    int height = 0;
    double fps = 0;
    if (impl_->context) {
        impl_->invoke([&] {
            if (!impl_->camera)
                return;
            hasAudio = !impl_->input.isNull();
            for (const auto& format : impl_->camera->cameraDevice().videoFormats()) {
                const auto size = format.resolution();
                if (size.width() * size.height() > width * height) {
                    width = size.width();
                    height = size.height();
                }
                fps = std::max(fps, static_cast<double>(format.maxFrameRate()));
            }
        });
    }
    return {{"Video"}, hasAudio, false, false, width, height, fps};
#else
    return {};
#endif
}

} // namespace rejected::backends
