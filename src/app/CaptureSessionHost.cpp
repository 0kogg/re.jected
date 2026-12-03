#include "CaptureSessionHost.hpp"

#include "AppController.hpp"
#include "BackendRegistry.hpp"

#include <QAudioDevice>
#include <QAudioSink>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaDevices>
#include <QVideoFrameFormat>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <limits>
#include <thread>
#include <utility>

namespace {

using namespace rejected::core;
namespace recording = rejected::recording;
using namespace std::chrono_literals;

const QString unavailable = QStringLiteral("—");

QString pixelFormatName(PixelFormat format)
{
    switch (format) {
    case PixelFormat::YUY2: return QStringLiteral("YUY2");
    case PixelFormat::BGRA: return QStringLiteral("BGRA");
    case PixelFormat::NV12: return QStringLiteral("NV12");
    case PixelFormat::RGBA: return QStringLiteral("RGBA");
    case PixelFormat::Unknown: return unavailable;
    }
    return unavailable;
}

QString signalName(SignalState state)
{
    switch (state) {
    case SignalState::Disconnected: return QStringLiteral("Disconnected");
    case SignalState::Initializing: return QStringLiteral("Initializing");
    case SignalState::NoCable: return QStringLiteral("No input cable");
    case SignalState::NoSignal: return QStringLiteral("No signal");
    case SignalState::OutOfRange: return QStringLiteral("Input out of range");
    case SignalState::Locked: return QStringLiteral("Signal locked");
    }
    return unavailable;
}

QString usbId(uint16_t vendor, uint16_t product)
{
    if (!vendor && !product)
        return unavailable;
    return QStringLiteral("%1:%2").arg(vendor, 4, 16, QLatin1Char('0'))
        .arg(product, 4, 16, QLatin1Char('0')).toUpper();
}

QString textOrDash(const std::string &value)
{
    return value.empty() ? unavailable : QString::fromStdString(value);
}

bool canCapture(const DeviceDescriptor &device)
{
    const auto status = device.compatibilityStatus;
    return status == DeviceCompatibilityStatus::Tested
        || status == DeviceCompatibilityStatus::Experimental;
}

QString productIconForDevice(const DeviceDescriptor &device)
{
    if (device.model == "CV710" || (device.usbVid == 0x07ca && device.usbPid == 0x0710))
        return QStringLiteral("product-cv710");
    if (device.model == "GC550" || (device.usbVid == 0x07ca && (device.usbPid == 0x4710 || device.usbPid == 0x0550)))
        return QStringLiteral("product-gc550");
    if (device.model == "GC551" || (device.usbVid == 0x07ca && device.usbPid == 0x0551))
        return QStringLiteral("product-gc551");
    if ((device.usbVid == 0x0fd9 && device.usbPid == 0x0066)
        || device.displayName.find("Cam Link") != std::string::npos) {
        return QStringLiteral("product-camlink");
    }
    if (device.usbVid == 0x0fd9 || device.displayName.find("HD60") != std::string::npos
        || device.displayName.find("Elgato") != std::string::npos) {
        return QStringLiteral("product-elgato-box");
    }
    return QStringLiteral("product-uvc");
}

QString backendTagForDevice(const DeviceDescriptor &device)
{
    if (device.backendId == "native") {
#ifdef Q_OS_LINUX
        return QStringLiteral("Kernel V4L2");
#else
        return QStringLiteral("Native");
#endif
    }
    if (device.backendId == "avermedia-lgx")
        return QStringLiteral("Direct USB");
    if (device.backendId == "uvc")
        return QStringLiteral("UVC");
    if (device.backendId == "elgato-research")
        return QStringLiteral("Research");
    return QString::fromStdString(device.backendId);
}

QVariantMap diagnosticRow(const QString &label, const QString &value,
                          const QString &tone = QStringLiteral("default"))
{
    return {{QStringLiteral("label"), label}, {QStringLiteral("value"), value},
            {QStringLiteral("tone"), tone}};
}

QVariantMap diagnosticSection(const QString &title, const QString &icon, const QVariantList &rows)
{
    return {{QStringLiteral("title"), title}, {QStringLiteral("icon"), icon},
            {QStringLiteral("rows"), rows}};
}

std::filesystem::path fileSystemPath(const QString &path)
{
#ifdef Q_OS_WIN
    return path.toStdWString();
#else
    return path.toStdString();
#endif
}

bool copyPlane(QVideoFrame &frame, int plane, const std::uint8_t *data,
               size_t stride, size_t rowBytes, size_t rows)
{
    if (frame.bytesPerLine(plane) <= 0 || frame.mappedBytes(plane) <= 0)
        return false;
    const auto destinationStride = static_cast<size_t>(frame.bytesPerLine(plane));
    const auto destinationSize = static_cast<size_t>(frame.mappedBytes(plane));
    if (!frame.bits(plane) || destinationStride < rowBytes
        || rows - 1 > destinationSize / destinationStride
        || rowBytes > destinationSize - (rows - 1) * destinationStride) {
        return false;
    }
    auto *destination = frame.bits(plane);
    for (size_t row = 0; row < rows; ++row)
        std::memcpy(destination + row * destinationStride, data + row * stride, rowBytes);
    return true;
}

QVideoFrame videoForPreview(const VideoFrame &source)
{
    if (source.width <= 0 || source.height <= 0 || source.stride <= 0)
        return {};

    using Format = QVideoFrameFormat;
    Format::PixelFormat pixelFormat;
    const auto width = static_cast<size_t>(source.width);
    const auto height = static_cast<size_t>(source.height);
    const auto stride = static_cast<size_t>(source.stride);
    size_t rowBytes = width;
    size_t chromaRows = 0;

    switch (source.format) {
    case PixelFormat::YUY2:
        if (width % 2 != 0)
            return {};
        pixelFormat = Format::Format_YUYV;
        rowBytes *= 2;
        break;
    case PixelFormat::BGRA:
        pixelFormat = Format::Format_BGRA8888;
        rowBytes *= 4;
        break;
    case PixelFormat::RGBA:
        pixelFormat = Format::Format_RGBA8888;
        rowBytes *= 4;
        break;
    case PixelFormat::NV12:
        pixelFormat = Format::Format_NV12;
        chromaRows = (height + 1) / 2;
        break;
    default:
        return {};
    }

    const auto chromaBytes = width + width % 2;
    if (stride < rowBytes || (chromaRows && stride < chromaBytes)
        || source.payload.size() / stride < height + chromaRows) {
        return {};
    }

    QVideoFrame frame(Format(QSize(source.width, source.height), pixelFormat));
    if (!frame.map(QVideoFrame::WriteOnly))
        return {};
    const auto *data = source.payload.data();
    const bool copied = copyPlane(frame, 0, data, stride, rowBytes, height)
        && (!chromaRows || (frame.planeCount() > 1
            && copyPlane(frame, 1, data + stride * height, stride, chromaBytes, chromaRows)));
    frame.unmap();
    if (!copied)
        return {};
    frame.setStartTime(static_cast<qint64>(source.ptsNs / 1000));
    return frame;
}

} // namespace

CaptureSessionHost::CaptureSessionHost(AppController &controller)
    : m_controller(&controller)
    , m_backendContext(new QObject)
{
    rejected::backends::registerBackends(m_registry);
    m_backendContext->moveToThread(&m_backendThread);
    connect(&m_backendThread, &QThread::finished, m_backendContext, &QObject::deleteLater);
    m_backendThread.start();

    connect(&controller, &AppController::deviceSelectionRequested, this, &CaptureSessionHost::selectDevice);
    connect(&controller, &AppController::deviceRefreshRequested, this, [this] {
        refreshDevices(true);
    });
    connect(&controller, &AppController::captureStartRequested, this, &CaptureSessionHost::startCapture);
    connect(&controller, &AppController::captureStopRequested, this, &CaptureSessionHost::stopCapture);
    connect(&controller, &AppController::recordingStartRequested, this, &CaptureSessionHost::startRecording);
    connect(&controller, &AppController::recordingStopRequested, this, &CaptureSessionHost::stopRecording);
    connect(&controller, &AppController::diagnosticRefreshRequested, this, [this] {
        refreshDiagnostics(true);
    });
    connect(&controller, &AppController::diagnosticExportRequested, this, &CaptureSessionHost::exportDiagnostics);
    connect(&controller, &AppController::authCounterReadRequested, this, &CaptureSessionHost::readAuthCounters);
    connect(&controller, &AppController::remuxRequested, this, &CaptureSessionHost::remuxRecording);
    connect(&controller, &AppController::audioMutedChanged, this, &CaptureSessionHost::updateMonitorVolume);
    connect(&controller, &AppController::monitorVolumeChanged, this, &CaptureSessionHost::updateMonitorVolume);

    connect(&m_previewTimer, &QTimer::timeout, this, &CaptureSessionHost::pumpPreview);
    m_previewTimer.setTimerType(Qt::PreciseTimer);
    m_previewTimer.start(12);
    connect(&m_diagnosticsTimer, &QTimer::timeout, this, [this] { refreshDiagnostics(); });
    m_diagnosticsTimer.start(500);
    controller.attachCaptureEngine(&m_engine);
    refreshDevices();
}

CaptureSessionHost::~CaptureSessionHost()
{
    m_previewTimer.stop();
    m_diagnosticsTimer.stop();
    if (m_recordingThread) {
        m_recordingThread->requestInterruption();
        m_recordingThread->wait();
    }
    if (m_remuxThread)
        m_remuxThread->wait();

    QMetaObject::invokeMethod(m_backendContext, [this] { m_engine.close(); },
                              Qt::BlockingQueuedConnection);
    m_backendThread.quit();
    m_backendThread.wait();
    if (m_controller)
        m_controller->attachCaptureEngine(nullptr);
}

void CaptureSessionHost::refreshDevices(bool requested)
{
    if (m_scanPending)
        return;
    m_scanPending = true;
    QMetaObject::invokeMethod(m_backendContext, [this, requested] {
        auto devices = m_registry.enumerateDevices();
        QMetaObject::invokeMethod(this, [this, devices = std::move(devices), requested]() mutable {
            m_scanPending = false;
            int selectedIndex = -1;
            if (m_selectedIndex >= 0) {
                const auto &selected = m_devices.at(m_selectedIndex);
                const auto match = std::ranges::find_if(devices, [&](const auto &device) {
                    return device.backendId == selected.backendId && device.deviceId == selected.deviceId;
                });
                if (match != devices.end())
                    selectedIndex = static_cast<int>(match - devices.begin());
            }

            const bool removed = m_selectedIndex >= 0 && selectedIndex < 0;
            m_devices = std::move(devices);
            m_selectedIndex = selectedIndex;
            if (removed)
                stopCapture();
            else if (m_selectedIndex < 0) {
                auto preferred = std::ranges::find_if(m_devices, [](const auto &device) {
                    return canCapture(device) && device.backendId == "native";
                });
                if (preferred == m_devices.end())
                    preferred = std::ranges::find_if(m_devices, canCapture);
                if (preferred != m_devices.end()) {
                    selectDevice(static_cast<int>(preferred - m_devices.begin()));
                    m_autoSelectFallback = true;
                }
            }
            publishDevices();
            publishDiagnostics();
            if (requested) {
                emit m_controller->messageRequested(
                    QStringLiteral("Device scan complete. %1 detected.").arg(m_devices.size()),
                    QStringLiteral("info"));
            }
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::publishDevices()
{
    QVariantList rows;
    for (const auto &device : m_devices) {
        const auto vidpid = usbId(device.usbVid, device.usbPid);
        const auto model = textOrDash(device.model);
        const auto subtitle = vidpid == unavailable
            ? model
            : (model == unavailable ? vidpid : QStringLiteral("%1 · %2").arg(model, vidpid));
        rows.append(QVariantMap{
            {QStringLiteral("name"), QString::fromStdString(device.displayName)},
            {QStringLiteral("model"), model},
            {QStringLiteral("vidpid"), vidpid},
            {QStringLiteral("subtitle"), subtitle},
            {QStringLiteral("backend"), QString::fromStdString(device.backendId)},
            {QStringLiteral("backendTag"), backendTagForDevice(device)},
            {QStringLiteral("productIcon"), productIconForDevice(device)},
            {QStringLiteral("present"), true},
            {QStringLiteral("status"), canCapture(device) ? QStringLiteral("Connected")
                                                          : QStringLiteral("Capture unavailable")},
        });
    }
    m_controller->setLiveDevices(std::move(rows), m_selectedIndex);
}

void CaptureSessionHost::selectDevice(int index)
{
    if (index < 0 || static_cast<size_t>(index) >= m_devices.size() || m_captureBusy)
        return;
    if (m_recordingThread) {
        emit m_controller->messageRequested(QStringLiteral("Stop the recording before changing devices."),
                                            QStringLiteral("warning"));
        return;
    }

    m_autoSelectFallback = false;
    const bool changed = m_selectedIndex != index;
    m_selectedIndex = index;
    publishDevices();
    if (changed || !m_engine.isRunning())
        openSelectedDevice();
}

void CaptureSessionHost::startCapture()
{
    if (!m_engine.isRunning())
        openSelectedDevice();
}

void CaptureSessionHost::openSelectedDevice()
{
    if (m_captureBusy || m_selectedIndex < 0 || m_recordingThread)
        return;

    const auto selected = m_devices.at(m_selectedIndex);
    m_captureBusy = true;
    m_captureFailed = false;
    m_diagnostics = {};
    clearPreview();
    m_controller->setLiveAuthCounters({}, QStringLiteral("Read-only counters have not been queried."));
    publishDiagnostics();
    QMetaObject::invokeMethod(m_backendContext, [this, selected] {
        m_engine.close();
        const bool started = canCapture(selected)
            && m_engine.open(m_registry.createBackend(selected.backendId), selected.deviceId)
            && m_engine.start();
        if (!started)
            m_engine.close();

        QMetaObject::invokeMethod(this, [this, started] {
            m_captureBusy = false;
            m_captureFailed = !started;
            if (m_selectedIndex < 0) {
                m_autoSelectFallback = false;
                stopCapture();
                return;
            }
            if (!started && std::exchange(m_autoSelectFallback, false)) {
                for (size_t i = 0; i < m_devices.size(); ++i) {
                    if (static_cast<int>(i) != m_selectedIndex && canCapture(m_devices[i])) {
                        m_selectedIndex = static_cast<int>(i);
                        publishDevices();
                        openSelectedDevice();
                        return;
                    }
                }
            }
            m_autoSelectFallback = false;
            publishDiagnostics();
            refreshDiagnostics();
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::stopCapture()
{
    if (m_captureBusy)
        return;
    if (m_recordingThread) {
        m_stopAfterRecording = true;
        stopRecording();
        return;
    }

    m_captureBusy = true;
    m_captureFailed = false;
    clearPreview();
    m_controller->setLiveAuthCounters({}, QStringLiteral("Read-only counters have not been queried."));
    publishDiagnostics();
    QMetaObject::invokeMethod(m_backendContext, [this] {
        m_engine.close();
        QMetaObject::invokeMethod(this, [this] {
            m_captureBusy = false;
            m_diagnostics = {};
            publishDiagnostics();
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::clearPreview()
{
    m_lastFrame.reset();
    m_audioSink.reset();
    m_audioOutput = nullptr;
    m_audioSampleRate = 0;
    m_audioChannels = 0;
    m_controller->pushVideoFrame({});
    m_controller->pushAudioLevels(-96.0, -96.0);
}

void CaptureSessionHost::pumpPreview()
{
    if (m_captureBusy || !m_engine.isRunning())
        return;

    const auto state = m_engine.signalState();
    if (state == SignalState::Disconnected && m_recordingThread)
        stopCapture();

    if (state != m_diagnostics.signalState) {
        m_diagnostics.signalState = state;
        if (state != SignalState::Locked)
            clearPreview();
        publishDiagnostics();
    }

    CaptureEngine::VideoFramePtr newest;
    for (int i = 0; i < 3; ++i) {
        auto frame = m_engine.tryPopPreviewFrame();
        if (!frame)
            break;
        newest = std::move(frame);
    }
    if (newest && state == SignalState::Locked) {
        auto video = videoForPreview(*newest);
        if (video.isValid()) {
            const bool changed = !m_lastFrame || newest->width != m_lastFrame->width
                || newest->height != m_lastFrame->height || newest->format != m_lastFrame->format;
            m_lastFrame = std::move(newest);
            m_controller->pushVideoFrame(video);
            if (changed)
                publishDiagnostics();
        }
    }

    for (int i = 0; i < 16; ++i) {
        const auto chunk = m_engine.tryPopPreviewAudio();
        if (!chunk)
            break;
        monitorAudio(*chunk);
    }
    const auto levels = m_engine.audioLevels();
    m_controller->pushAudioLevels(levels.leftDbfs, levels.rightDbfs);
}

void CaptureSessionHost::monitorAudio(const AudioChunk &chunk)
{
    if (chunk.channels <= 0 || chunk.sampleRate <= 0 || chunk.samples.empty())
        return;

    if (chunk.sampleRate != m_audioSampleRate || chunk.channels != m_audioChannels) {
        m_audioSink.reset();
        m_audioOutput = nullptr;
        m_audioSampleRate = chunk.sampleRate;
        m_audioChannels = chunk.channels;

        QAudioFormat format;
        format.setSampleFormat(QAudioFormat::Int16);
        format.setSampleRate(chunk.sampleRate);
        format.setChannelCount(chunk.channels);
        const auto device = QMediaDevices::defaultAudioOutput();
        if (!device.isNull() && device.isFormatSupported(format)) {
            m_audioSink = std::make_unique<QAudioSink>(device, format);
            m_audioSink->setBufferSize(format.bytesForDuration(100'000));
            updateMonitorVolume();
            m_audioOutput = m_audioSink->start();
        }
    }

    if (!m_audioOutput || m_audioSink->state() == QAudio::StoppedState)
        return;

    const auto available = m_audioSink->bytesFree();
    const auto frameBytes = chunk.channels * static_cast<qsizetype>(sizeof(std::int16_t));
    const auto bytes = std::min(static_cast<qsizetype>(chunk.samples.size() * sizeof(std::int16_t)),
                                static_cast<qsizetype>(available));
    const auto aligned = bytes - bytes % frameBytes;
    if (aligned > 0)
        m_audioOutput->write(reinterpret_cast<const char *>(chunk.samples.data()), aligned);
}

void CaptureSessionHost::updateMonitorVolume()
{
    if (m_audioSink)
        m_audioSink->setVolume(m_controller->audioMuted() ? 0.0 : m_controller->monitorVolume());
}

void CaptureSessionHost::refreshDiagnostics(bool requested)
{
    if (m_diagnosticsPending || m_captureBusy)
        return;
    m_diagnosticsPending = true;
    QMetaObject::invokeMethod(m_backendContext, [this, requested] {
        if (m_engine.isRunning())
            m_engine.pollStatus();
        auto snapshot = m_engine.diagnostics();
        QMetaObject::invokeMethod(this, [this, snapshot = std::move(snapshot), requested]() mutable {
            m_diagnosticsPending = false;
            if (m_captureBusy)
                return;
            snapshot.signalState = m_engine.signalState();
            if (snapshot.signalState != SignalState::Locked && m_lastFrame)
                clearPreview();
            m_diagnostics = std::move(snapshot);
            publishDiagnostics();
            if (requested)
                emit m_controller->messageRequested(QStringLiteral("Diagnostics snapshot refreshed."),
                                                    QStringLiteral("info"));
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::publishDiagnostics()
{
    const auto &details = m_diagnostics;
    const auto *device = m_selectedIndex < 0 ? nullptr : &m_devices.at(m_selectedIndex);
    const bool running = !m_captureBusy && m_engine.isRunning();
    const bool locked = running && details.signalState == SignalState::Locked;
    const auto signal = signalName(details.signalState);
    QString status;
    if (m_captureBusy)
        status = QStringLiteral("Updating capture…");
    else if (running)
        status = signal;
    else if (m_captureFailed)
        status = QStringLiteral("Capture unavailable");
    else if (device)
        status = QStringLiteral("Capture stopped");
    else
        status = m_scanPending ? QStringLiteral("Scanning for devices…")
                               : QStringLiteral("No capture device");

    const auto &speed = details.usbSpeed.empty() && device ? device->usbSpeed : details.usbSpeed;
    const QString usb = !device ? QStringLiteral("No link") : textOrDash(speed);
    const int width = m_lastFrame ? m_lastFrame->width : details.hdmiWidth;
    const int height = m_lastFrame ? m_lastFrame->height : details.hdmiHeight;
    const auto format = m_lastFrame ? m_lastFrame->format : details.colorFormat;
    const QString resolution = locked && width > 0 && height > 0
        ? QStringLiteral("%1 × %2").arg(width).arg(height) : unavailable;
    const auto fps = details.hdmiFps > 0 ? details.hdmiFps : details.videoFpsDelivered;
    const QString frameRate = locked && fps > 0
        ? QStringLiteral("%1 FPS").arg(fps, 0, 'f', 2) : unavailable;
    // Core frames carry pixel layout only. The input color space is unknown.
    const QString throughput = details.throughputMbps > 0
        ? QStringLiteral("%1 Mbps").arg(details.throughputMbps, 0, 'f', 1) : unavailable;
    const int audioRate = !running ? 0 : (m_audioSampleRate > 0 ? m_audioSampleRate : details.audioSampleRate);

    m_controller->setLiveStatus({running && details.signalState != SignalState::Disconnected,
                                 locked, status, usb, resolution, frameRate,
                                 locked ? pixelFormatName(format) : unavailable, unavailable,
                                 audioRate, static_cast<int>(std::min<std::uint64_t>(
                                     details.droppedFrames, std::numeric_limits<int>::max())),
                                 running, m_captureBusy, details.throughputMbps > 0 ? throughput : QString{}});
    m_controller->setLiveDiagnostics({
        diagnosticSection(QStringLiteral("USB transport"), QStringLiteral("devices"), {
            diagnosticRow(QStringLiteral("Device"), device ? QString::fromStdString(device->displayName) : unavailable),
            diagnosticRow(QStringLiteral("USB VID:PID"), device ? usbId(device->usbVid, device->usbPid) : unavailable),
            diagnosticRow(QStringLiteral("USB speed"), usb),
            diagnosticRow(QStringLiteral("Throughput"), throughput),
            diagnosticRow(QStringLiteral("Hardware revision"), textOrDash(details.hardwareRevision)),
            diagnosticRow(QStringLiteral("Firmware revision"), textOrDash(details.firmwareRevision)),
        }),
        diagnosticSection(QStringLiteral("Video pipeline"), QStringLiteral("capture"), {
            diagnosticRow(QStringLiteral("Signal"), status, locked ? QStringLiteral("success") : QStringLiteral("muted")),
            diagnosticRow(QStringLiteral("Resolution"), resolution),
            diagnosticRow(QStringLiteral("Pixel format"), m_controller->pixelFormatText()),
            diagnosticRow(QStringLiteral("Delivered FPS"), details.videoFpsDelivered > 0
                              ? QString::number(details.videoFpsDelivered, 'f', 2) : unavailable),
            diagnosticRow(QStringLiteral("Dropped frames"), QString::number(details.droppedFrames)),
            diagnosticRow(QStringLiteral("Buffer overruns"), QString::number(details.bufferOverruns)),
        }),
        diagnosticSection(QStringLiteral("Audio"), QStringLiteral("volume"), {
            diagnosticRow(QStringLiteral("Sample rate"), audioRate > 0
                              ? QStringLiteral("%1 Hz").arg(audioRate) : unavailable),
        }),
        diagnosticSection(QStringLiteral("Runtime & safety"), QStringLiteral("shield"), {
            diagnosticRow(QStringLiteral("Backend"), device ? QString::fromStdString(device->backendId) : unavailable),
            diagnosticRow(QStringLiteral("USB transfer errors"), QString::number(details.usbTransferErrors)),
            diagnosticRow(QStringLiteral("Backend status"), textOrDash(details.initStatus)),
        }),
    });
}

void CaptureSessionHost::exportDiagnostics()
{
    QMetaObject::invokeMethod(m_backendContext, [this] {
        const auto json = QByteArray::fromStdString(m_engine.exportSanitizedDiagnosticsJson());
        const auto snapshot = QJsonDocument::fromJson(json).object();
        QMetaObject::invokeMethod(this, [this, snapshot] {
            m_controller->writeLiveDiagnosticsReport(snapshot);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::readAuthCounters()
{
    if (m_authReadPending || m_captureBusy)
        return;
    m_authReadPending = true;
    QMetaObject::invokeMethod(m_backendContext, [this] {
        const auto counters = m_engine.readAuthCountersReadOnly();
        QMetaObject::invokeMethod(this, [this, counters] {
            m_authReadPending = false;
            if (m_captureBusy)
                return;
            if (!counters || !counters->readable) {
                const auto message = counters ? QStringLiteral("The read-only counter query failed.")
                    : QStringLiteral("Read-only counters are unavailable for the active device.");
                m_controller->setLiveAuthCounters({}, message);
                return;
            }
            m_controller->setLiveAuthCounters({
                diagnosticRow(QStringLiteral("Key set 0"), QString::number(counters->keySet0)),
                diagnosticRow(QStringLiteral("Key set 1"), QString::number(counters->keySet1)),
                diagnosticRow(QStringLiteral("Key set 2"), QString::number(counters->keySet2)),
                diagnosticRow(QStringLiteral("Password set 0"), QString::number(counters->pwSet0)),
                diagnosticRow(QStringLiteral("Password set 1"), QString::number(counters->pwSet1)),
                diagnosticRow(QStringLiteral("Password set 2"), QString::number(counters->pwSet2)),
                diagnosticRow(QStringLiteral("Password set 4"), QString::number(counters->pwSet4)),
            }, QStringLiteral("Read-only counter query complete."));
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::startRecording()
{
    if (m_recordingThread)
        return;
    if (!m_lastFrame || m_captureBusy || m_engine.signalState() != SignalState::Locked) {
        emit m_controller->messageRequested(QStringLiteral("Wait for a live video frame before recording."),
                                            QStringLiteral("warning"));
        return;
    }
    if (!recording::Recorder::isAvailable()) {
        emit m_controller->messageRequested(QStringLiteral("This build has no FFmpeg recording support."),
                                            QStringLiteral("error"));
        return;
    }

    recording::RecordingOptions options;
    options.outputDirectory = fileSystemPath(m_controller->outputFolder());
    options.crashResistantMatroska = m_controller->crashResistant();
    options.container = m_controller->recordingContainer() == QStringLiteral("MP4")
        ? recording::Container::MP4 : recording::Container::MKV;
    options.remuxToMp4OnStop = options.container == recording::Container::MKV && m_controller->autoRemux();
    options.codec = m_controller->videoCodec() == QStringLiteral("HEVC")
        ? recording::VideoCodec::HEVC : recording::VideoCodec::H264;
    options.preferHardware = m_controller->encoder() != QStringLiteral("Software");
    options.bitrateKbps = m_controller->bitrateKbps();
    options.width = m_lastFrame->width;
    options.height = m_lastFrame->height;
    options.pixelFormat = m_lastFrame->format;
    if (m_diagnostics.hdmiFps > 0)
        options.fps = m_diagnostics.hdmiFps;
    else if (m_diagnostics.videoFpsDelivered > 0)
        options.fps = m_diagnostics.videoFpsDelivered;
    options.audioSampleRate = m_audioSampleRate > 0 ? m_audioSampleRate
        : (m_diagnostics.audioSampleRate > 0 ? m_diagnostics.audioSampleRate : options.audioSampleRate);
    options.audioChannels = m_audioChannels > 0 ? std::min(m_audioChannels, 8) : options.audioChannels;

    auto error = std::make_shared<QString>();
    m_recordingThread.reset(QThread::create([this, options, error] { *error = consumeRecording(options); }));
    connect(m_recordingThread.get(), &QThread::finished, this, [this, error] {
        m_recordingThread->wait();
        m_recordingThread.reset();
        m_controller->setLiveRecording(false);
        m_controller->refreshRecordings();
        if (error->isEmpty())
            emit m_controller->messageRequested(QStringLiteral("Recording finalized."), QStringLiteral("success"));
        else
            emit m_controller->messageRequested(*error, QStringLiteral("error"));
        if (std::exchange(m_stopAfterRecording, false))
            stopCapture();
    });
    m_recordingThread->start();
}

void CaptureSessionHost::stopRecording()
{
    if (m_recordingThread)
        m_recordingThread->requestInterruption();
}

void CaptureSessionHost::publishRecordingSpace()
{
    const auto space = m_recorder.availableDiskSpace();
    const qint64 bytes = space
        ? static_cast<qint64>(std::min<std::uintmax_t>(*space, std::numeric_limits<qint64>::max()))
        : -1;
    QMetaObject::invokeMethod(this, [this, bytes] {
        m_controller->setRecordingSpace(bytes);
    }, Qt::QueuedConnection);
}

QString CaptureSessionHost::consumeRecording(const recording::RecordingOptions &options)
{
    if (!m_recorder.start(options))
        return QString::fromStdString(m_recorder.lastError());

    auto *thread = QThread::currentThread();
    publishRecordingSpace();
    auto nextSpaceCheck = std::chrono::steady_clock::now() + 5s;
    m_engine.setRecordingEnabled(true);
    QMetaObject::invokeMethod(this, [this] {
        m_controller->setLiveRecording(true);
        emit m_controller->messageRequested(QStringLiteral("Recording started."), QStringLiteral("success"));
    }, Qt::QueuedConnection);

    QString error;
    while (!thread->isInterruptionRequested()) {
        const auto video = m_engine.tryPopRecordingFrame();
        const auto audio = m_engine.tryPopRecordingAudio();
        if ((video && !m_recorder.writeVideo(*video)) || (audio && !m_recorder.writeAudio(*audio))) {
            error = QString::fromStdString(m_recorder.lastError());
            break;
        }
        if (!video && !audio) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextSpaceCheck) {
                publishRecordingSpace();
                nextSpaceCheck = now + 5s;
            }
            std::this_thread::sleep_for(2ms);
        }
    }
    // Take the bounded tail before disabling the queues, which discards items still in them.
    std::vector<CaptureEngine::VideoFramePtr> pendingVideo;
    std::vector<CaptureEngine::AudioChunkPtr> pendingAudio;
    if (error.isEmpty()) {
        for (size_t i = 0; i < CaptureEngine::QueueCapacities{}.recordingVideo; ++i) {
            auto frame = m_engine.tryPopRecordingFrame();
            if (!frame)
                break;
            pendingVideo.push_back(std::move(frame));
        }
        for (size_t i = 0; i < CaptureEngine::QueueCapacities{}.recordingAudio; ++i) {
            auto chunk = m_engine.tryPopRecordingAudio();
            if (!chunk)
                break;
            pendingAudio.push_back(std::move(chunk));
        }
    }
    m_engine.setRecordingEnabled(false);
    for (const auto &frame : pendingVideo) {
        if (!m_recorder.writeVideo(*frame)) {
            error = QString::fromStdString(m_recorder.lastError());
            break;
        }
    }
    for (const auto &chunk : pendingAudio) {
        if (!error.isEmpty())
            break;
        if (!m_recorder.writeAudio(*chunk))
            error = QString::fromStdString(m_recorder.lastError());
    }
    if (!m_recorder.stop() && error.isEmpty())
        error = QString::fromStdString(m_recorder.lastError());
    return error;
}

void CaptureSessionHost::remuxRecording(const QString &path)
{
    if (m_remuxThread || m_recordingThread) {
        emit m_controller->messageRequested(QStringLiteral("Finish the current recording or remux first."),
                                            QStringLiteral("warning"));
        return;
    }

    auto result = std::make_shared<QString>();
    m_remuxThread.reset(QThread::create([path, result] {
        const auto source = fileSystemPath(path);
        auto destination = source;
        destination.replace_extension(".mp4");
        std::string error;
        if (!recording::Recorder::remux(source, destination, recording::Container::MP4, &error))
            *result = QString::fromStdString(error);
    }));
    connect(m_remuxThread.get(), &QThread::finished, this, [this, result] {
        m_remuxThread->wait();
        m_remuxThread.reset();
        m_controller->refreshRecordings();
        if (result->isEmpty())
            emit m_controller->messageRequested(QStringLiteral("MP4 remux complete."), QStringLiteral("success"));
        else
            emit m_controller->messageRequested(*result, QStringLiteral("error"));
    });
    m_remuxThread->start();
}
