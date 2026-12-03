#include "CaptureSessionHost.hpp"

#include "AppController.hpp"
#include "BackendRegistry.hpp"

#include <QAudioDevice>
#include <QAudioSink>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaDevices>
#include <QVideoFrameFormat>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstring>
#include <functional>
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
    if (device.model == "GC550" || device.model == "C875" || device.model == "GL310"
        || (device.usbVid == 0x07ca && (device.usbPid == 0x4710 || device.usbPid == 0x0550
            || device.usbPid == 0xc875 || device.usbPid == 0x0875 || device.usbPid == 0xc835))) {
        return QStringLiteral("product-gc550");
    }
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

QSize resolvePreviewTarget(int srcW, int srcH, const QString &mode, const QSize &viewportSize)
{
    if (srcW < 2 || srcH < 2 || mode == QStringLiteral("Native"))
        return {srcW, srcH};

    int targetH = srcH;
    if (mode == QStringLiteral("720p"))
        targetH = 720;
    else if (mode == QStringLiteral("540p") || mode == QStringLiteral("Half"))
        targetH = 540;
    else if (mode == QStringLiteral("360p") || mode == QStringLiteral("Quarter"))
        targetH = 360;
    else if (viewportSize.height() >= 180)
        targetH = viewportSize.height();

    if (targetH >= (srcH * 92) / 100)
        return {srcW, srcH};

    const int dstH = std::clamp(targetH & ~1, 2, srcH & ~1);
    const int dstW = std::clamp(
        static_cast<int>(std::llround(static_cast<double>(srcW) * dstH / srcH)) & ~1,
        2, srcW & ~1);
    return {dstW, dstH};
}

bool isCv710(const DeviceDescriptor &device)
{
    return (device.usbVid == 0x07ca && device.usbPid == 0x0710) || device.model == "CV710";
}

} // namespace

QVideoFrame CaptureSessionHost::videoForPreview(const VideoFrame &source,
                                                const QString &scaleMode,
                                                const QSize &viewportSize)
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

    const QSize target = resolvePreviewTarget(source.width, source.height,
                                              scaleMode, viewportSize);
    if (target.width() < source.width || target.height() < source.height) {
        QVideoFrame scaledFrame(Format(target, Format::Format_BGRA8888));
        if (scaledFrame.map(QVideoFrame::WriteOnly)) {
            const bool scaledOk = m_previewScaler.scaleToBgra(
                source, target.width(), target.height(),
                scaledFrame.bits(0), scaledFrame.bytesPerLine(0));
            scaledFrame.unmap();
            if (scaledOk) {
                scaledFrame.setStartTime(static_cast<qint64>(source.ptsNs / 1000));
                return scaledFrame;
            }
        }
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

CaptureSessionHost::CaptureSessionHost(AppController &controller, QString rhiName, bool startInDemo)
    : m_controller(&controller)
    , m_backendContext(new QObject)
    , m_rhiName(std::move(rhiName))
    , m_previewScalePref(controller.previewScale())
    , m_previewTargetPref(controller.previewTargetSize())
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
    connect(&controller, &AppController::streamingStartRequested, this, &CaptureSessionHost::startStreaming);
    connect(&controller, &AppController::streamingStopRequested, this, &CaptureSessionHost::stopStreaming);
    connect(&controller, &AppController::diagnosticRefreshRequested, this, [this] {
        refreshDiagnostics(true);
    });
    connect(&controller, &AppController::diagnosticExportRequested, this, &CaptureSessionHost::exportDiagnostics);
    connect(&controller, &AppController::authCounterReadRequested, this, &CaptureSessionHost::readAuthCounters);
    connect(&controller, &AppController::windowsDriverInstallRequested,
            this, &CaptureSessionHost::installWindowsDriver);
    connect(&controller, &AppController::virtualCamInstallRequested,
            this, &CaptureSessionHost::installVirtualCamera);
    connect(&controller, &AppController::virtualCamUninstallRequested,
            this, &CaptureSessionHost::uninstallVirtualCamera);
    connect(&controller, &AppController::virtualCamEnabledChanged, this, [this] {
        const bool enabled = m_controller && m_controller->virtualCamEnabled();
        m_virtualCamActive.store(enabled, std::memory_order_release);
        m_engine.setVirtualCamEnabled(enabled);
        refreshVirtualCamStatus();
    });
    connect(&controller, &AppController::cv710TransportChanged, this, [this] {
        const std::string prevBackend =
            (m_selectedIndex >= 0 && static_cast<size_t>(m_selectedIndex) < m_devices.size())
            ? m_devices.at(m_selectedIndex).backendId
            : std::string{};
        const bool prevSelectedIsCv710 =
            (m_selectedIndex >= 0 && static_cast<size_t>(m_selectedIndex) < m_devices.size())
            && isCv710(m_devices.at(m_selectedIndex));

        applyTransportGrouping();
        publishDevices();
        publishDiagnostics();

        if (prevSelectedIsCv710 && m_selectedIndex >= 0
            && static_cast<size_t>(m_selectedIndex) < m_devices.size()
            && m_devices.at(m_selectedIndex).backendId != prevBackend
            && !m_recordingThread && !m_streamThread && !m_captureBusy) {
            openSelectedDevice();
        }
    });
    connect(&controller, &AppController::previewScaleChanged, this, [this] {
        QString mode;
        QSize viewport;
        {
            QMutexLocker lock(&m_previewPrefMutex);
            m_previewScalePref = m_controller->previewScale();
            m_previewTargetPref = m_controller->previewTargetSize();
            mode = m_previewScalePref;
            viewport = m_previewTargetPref;
        }
        if (m_lastFrame && m_diagnostics.signalState == SignalState::Locked) {
            auto video = videoForPreview(*m_lastFrame, mode, viewport);
            if (video.isValid())
                m_controller->pushVideoFrame(video);
        }
        publishDiagnostics();
    });
    connect(&controller, &AppController::previewTargetSizeChanged, this, [this] {
        QMutexLocker lock(&m_previewPrefMutex);
        m_previewTargetPref = m_controller->previewTargetSize();
    });
    connect(&controller, &AppController::hardwareAccelChanged, this, &CaptureSessionHost::publishDiagnostics);
    connect(&controller, &AppController::remuxRequested, this, &CaptureSessionHost::remuxRecording);
    connect(&controller, &AppController::trashRecordingRequested, this, [this](const QString &path) {
        if (m_recordingThread || m_remuxThread) {
            emit m_controller->messageRequested(QStringLiteral("Finish the recording or remux before moving files to Trash."),
                                                QStringLiteral("warning"));
            return;
        }
        const QFileInfo file(path);
        if (!file.isFile() || !QFile::moveToTrash(path)) {
            emit m_controller->messageRequested(QStringLiteral("Could not move %1 to Trash.").arg(file.fileName()),
                                                QStringLiteral("error"));
        } else {
            emit m_controller->messageRequested(QStringLiteral("Moved %1 to Trash.").arg(file.fileName()),
                                                QStringLiteral("success"));
        }
        m_controller->refreshRecordings();
    });
    connect(&controller, &AppController::audioMutedChanged, this, &CaptureSessionHost::updateMonitorVolume);
    connect(&controller, &AppController::monitorVolumeChanged, this, &CaptureSessionHost::updateMonitorVolume);
    connect(&controller, &AppController::demoModeChanged, this, [this] {
        if (m_controller)
            setDemoMode(m_controller->demoMode());
    });

    const bool vcamEnabled = controller.virtualCamEnabled();
    m_virtualCamActive.store(vcamEnabled, std::memory_order_release);
    m_engine.setVirtualCamEnabled(vcamEnabled);

    m_previewWorker = std::jthread([this](std::stop_token stop) { runPreviewWorker(stop); });
    m_virtualCamWorker = std::jthread([this](std::stop_token stop) { runVirtualCamWorker(stop); });
    connect(&m_previewTimer, &QTimer::timeout, this, &CaptureSessionHost::pumpPreview);
    m_previewTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_diagnosticsTimer, &QTimer::timeout, this, [this] { refreshDiagnostics(); });
    updateHardwareAccelText();
    probeHardwareAcceleration();
    refreshVirtualCamStatus();
    if (startInDemo) {
        controller.setDemoMode(true);
    } else {
        m_previewTimer.start(16);
        m_diagnosticsTimer.start(500);
        controller.attachCaptureEngine(&m_engine);
        refreshDevices();
    }
}

CaptureSessionHost::~CaptureSessionHost()
{
    m_previewActive.store(false, std::memory_order_release);
    m_virtualCamActive.store(false, std::memory_order_release);
    m_previewTimer.stop();
    m_diagnosticsTimer.stop();
    if (m_previewWorker.joinable()) {
        m_previewWorker.request_stop();
        m_previewWorker.join();
    }
    if (m_virtualCamWorker.joinable()) {
        m_virtualCamWorker.request_stop();
        m_virtualCamWorker.join();
    }
    if (m_elevationThread) {
        m_elevationThread->wait();
        m_elevationThread.reset();
    }
    if (m_recordingThread) {
        m_recordingThread->requestInterruption();
        m_recordingThread->wait();
    }
    if (m_streamThread) {
        m_streamThread->requestInterruption();
        m_streamThread->wait();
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

void CaptureSessionHost::setRhiName(const QString &rhiName)
{
    if (rhiName.isEmpty() || m_rhiName == rhiName)
        return;
    m_rhiName = rhiName;
    updateHardwareAccelText();
}

void CaptureSessionHost::setDemoMode(bool enabled)
{
    if (!m_controller)
        return;

    if (enabled) {
        if (m_controller->coreAttached()) {
            if (m_recordingThread)
                stopRecording();
            if (m_streamThread)
                stopStreaming();
            m_previewActive.store(false, std::memory_order_release);
            m_virtualCamActive.store(false, std::memory_order_release);
            m_previewTimer.stop();
            m_diagnosticsTimer.stop();
            clearPreview();
            m_diagnostics = {};
            m_captureBusy = false;
            QMetaObject::invokeMethod(m_backendContext, [this] { m_engine.close(); },
                                      Qt::QueuedConnection);
            m_controller->attachCaptureEngine(nullptr);
        }
        return;
    }

    if (!m_controller->coreAttached()) {
        m_controller->attachCaptureEngine(&m_engine);
        m_previewTimer.start(16);
        m_diagnosticsTimer.start(500);
        refreshDevices(true);
    }
}

void CaptureSessionHost::probeHardwareAcceleration()
{
    QMetaObject::invokeMethod(m_backendContext, [this] {
        const auto encoders = recording::Recorder::probeHardwareEncoders();
        QStringList names;
        names.reserve(static_cast<qsizetype>(encoders.size()));
        for (const auto &enc : encoders)
            names.append(QString::fromStdString(enc));
        QMetaObject::invokeMethod(this, [this, names = std::move(names)]() mutable {
            m_hwEncoders = std::move(names);
            updateHardwareAccelText();
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::updateHardwareAccelText()
{
    QString text;
    if (m_hwEncoders.isEmpty()) {
        text = QStringLiteral("%1 preview · SW encode").arg(m_rhiName);
    } else {
        text = QStringLiteral("%1 · %2").arg(m_rhiName, m_hwEncoders.join(QStringLiteral(", ")));
    }
    m_controller->setHardwareAccelText(text);
}

void CaptureSessionHost::applyTransportGrouping()
{
    std::vector<DeviceDescriptor> nativeCv710;
    std::vector<DeviceDescriptor> usbCv710;
    std::vector<DeviceDescriptor> others;

    for (const auto &device : m_rawDevices) {
        if (isCv710(device)) {
            if (device.backendId == "native")
                nativeCv710.push_back(device);
            else
                usbCv710.push_back(device);
        } else {
            others.push_back(device);
        }
    }

    const std::optional<DeviceDescriptor> prevSelected =
        (m_selectedIndex >= 0 && static_cast<size_t>(m_selectedIndex) < m_devices.size())
        ? std::optional<DeviceDescriptor>(m_devices.at(m_selectedIndex))
        : std::nullopt;

    m_devices.clear();
    m_fallbacks.clear();
    m_slotTags.clear();

    const QString transportPref = m_controller->cv710Transport();
    const size_t cv710Count = std::max(nativeCv710.size(), usbCv710.size());
    for (size_t i = 0; i < cv710Count; ++i) {
        const bool hasNative = i < nativeCv710.size();
        const bool hasUsb = i < usbCv710.size();
        DeviceDescriptor chosen;
        std::optional<DeviceDescriptor> fallback;
        QString tag;

        if (transportPref == QStringLiteral("Direct USB")) {
            chosen = hasUsb ? usbCv710[i] : nativeCv710[i];
            tag = chosen.backendId == "native"
                ? QStringLiteral("Kernel V4L2")
                : QStringLiteral("Direct USB");
        } else if (transportPref == QStringLiteral("Kernel V4L2")) {
            chosen = hasNative ? nativeCv710[i] : usbCv710[i];
            tag = chosen.backendId == "native"
                ? QStringLiteral("Kernel V4L2")
                : QStringLiteral("Direct USB · V4L2 missing");
        } else {
            // Auto (V4L2 first): use Kernel V4L2 whenever detected, fall back to Direct USB.
            if (hasNative) {
                chosen = nativeCv710[i];
                if (hasUsb) {
                    fallback = usbCv710[i];
                    tag = QStringLiteral("Kernel V4L2 · Auto");
                } else {
                    tag = QStringLiteral("Kernel V4L2");
                }
            } else {
                chosen = usbCv710[i];
                tag = QStringLiteral("Direct USB");
            }
        }
        chosen.displayName = "AVerMedia ExtremeCap U3";
        m_devices.push_back(std::move(chosen));
        m_fallbacks.push_back(std::move(fallback));
        m_slotTags.append(std::move(tag));
    }

    for (auto &device : others) {
        m_slotTags.append(backendTagForDevice(device));
        m_devices.push_back(device);
        m_fallbacks.push_back(std::nullopt);
    }

    if (!prevSelected.has_value()) {
        m_selectedIndex = -1;
        return;
    }

    int updatedIndex = -1;
    if (isCv710(*prevSelected)) {
        for (size_t i = 0; i < m_devices.size(); ++i) {
            if (isCv710(m_devices[i])) {
                updatedIndex = static_cast<int>(i);
                break;
            }
        }
    } else {
        for (size_t i = 0; i < m_devices.size(); ++i) {
            if (m_devices[i].backendId == prevSelected->backendId
                && m_devices[i].deviceId == prevSelected->deviceId) {
                updatedIndex = static_cast<int>(i);
                break;
            }
        }
    }
    m_selectedIndex = updatedIndex;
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
            const bool hadSelection = m_selectedIndex >= 0;
            m_rawDevices = std::move(devices);
            applyTransportGrouping();

            const bool removed = hadSelection && m_selectedIndex < 0;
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
                    QStringLiteral("Scan done. %1 device(s) ready.").arg(m_devices.size()),
                    QStringLiteral("info"));
            }
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void CaptureSessionHost::publishDevices()
{
    QVariantList rows;
    for (size_t i = 0; i < m_devices.size(); ++i) {
        const auto &device = m_devices[i];
        const auto vidpid = usbId(device.usbVid, device.usbPid);
        const auto model = textOrDash(device.model);
        const auto subtitle = vidpid == unavailable
            ? model
            : (model == unavailable ? vidpid : QStringLiteral("%1 · %2").arg(model, vidpid));
        const QString tag = static_cast<qsizetype>(i) < m_slotTags.size()
            ? m_slotTags.at(static_cast<qsizetype>(i))
            : backendTagForDevice(device);
        rows.append(QVariantMap{
            {QStringLiteral("name"), QString::fromStdString(device.displayName)},
            {QStringLiteral("model"), model},
            {QStringLiteral("vidpid"), vidpid},
            {QStringLiteral("subtitle"), subtitle},
            {QStringLiteral("backend"), QString::fromStdString(device.backendId)},
            {QStringLiteral("backendTag"), tag},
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
    if (m_recordingThread || m_streamThread) {
        emit m_controller->messageRequested(QStringLiteral("Stop recording/stream before changing devices."),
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
    if (m_captureBusy || m_selectedIndex < 0 || m_recordingThread || m_streamThread)
        return;

    const auto selected = m_devices.at(m_selectedIndex);
    m_previewActive.store(false, std::memory_order_release);
    m_virtualCamActive.store(false, std::memory_order_release);
    m_captureBusy = true;
    m_captureFailed = false;
    m_diagnostics = {};
    clearPreview();
    m_controller->setLiveAuthCounters({}, QStringLiteral("Not queried"));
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
            if (started) {
#ifdef Q_OS_WIN
                if (m_selectedIndex >= 0 && static_cast<size_t>(m_selectedIndex) < m_devices.size()
                    && m_devices[m_selectedIndex].backendId == "avermedia-lgx") {
                    m_controller->setWindowsDriverStatus(QStringLiteral("WinUSB active"));
                }
#endif
            } else {
#ifdef Q_OS_WIN
                if (m_selectedIndex >= 0 && static_cast<size_t>(m_selectedIndex) < m_devices.size()
                    && m_devices[m_selectedIndex].backendId == "avermedia-lgx") {
                    m_controller->setWindowsDriverStatus(QStringLiteral("WinUSB setup required"));
                }
#endif
            }
            if (!started && std::exchange(m_autoSelectFallback, false)) {
                if (static_cast<size_t>(m_selectedIndex) < m_fallbacks.size()
                    && m_fallbacks[m_selectedIndex].has_value()
                    && canCapture(*m_fallbacks[m_selectedIndex])) {
                    m_devices[m_selectedIndex] = *m_fallbacks[m_selectedIndex];
                    m_devices[m_selectedIndex].displayName = "AVerMedia ExtremeCap U3";
                    m_fallbacks[m_selectedIndex].reset();
                    if (m_selectedIndex < m_slotTags.size())
                        m_slotTags[m_selectedIndex] = backendTagForDevice(m_devices[m_selectedIndex]);
                    publishDevices();
                    openSelectedDevice();
                    return;
                }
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
    if (m_recordingThread || m_streamThread) {
        m_stopAfterRecording = true;
        stopRecording();
        stopStreaming();
        return;
    }

    m_previewActive.store(false, std::memory_order_release);
    m_virtualCamActive.store(false, std::memory_order_release);
    m_captureBusy = true;
    m_captureFailed = false;
    clearPreview();
    m_controller->setLiveAuthCounters({}, QStringLiteral("Not queried"));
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
    m_needLastFrame.store(true, std::memory_order_release);
    m_lastFrame.reset();
    m_audioSink.reset();
    m_audioOutput = nullptr;
    m_audioSampleRate = 0;
    m_audioChannels = 0;
    m_controller->pushVideoFrame({});
    m_controller->pushAudioLevels(-96.0, -96.0);
}

void CaptureSessionHost::runPreviewWorker(std::stop_token stop)
{
    int lastW = 0;
    int lastH = 0;
    PixelFormat lastFmt = PixelFormat::Unknown;

    while (!stop.stop_requested()) {
        if (!m_previewActive.load(std::memory_order_acquire)
            || m_engine.signalState() != SignalState::Locked) {
            std::this_thread::sleep_for(10ms);
            continue;
        }

        CaptureEngine::VideoFramePtr newest;
        for (int i = 0; i < 8; ++i) {
            auto frame = m_engine.tryPopPreviewFrame();
            if (!frame)
                break;
            newest = std::move(frame);
        }
        if (!newest) {
            std::this_thread::sleep_for(3ms);
            continue;
        }

        QString mode;
        QSize viewport;
        {
            QMutexLocker lock(&m_previewPrefMutex);
            mode = m_previewScalePref;
            viewport = m_previewTargetPref;
        }
        auto video = videoForPreview(*newest, mode, viewport);
        if (!video.isValid() || !m_previewActive.load(std::memory_order_acquire))
            continue;

        m_controller->pushVideoFrame(video);
        const bool needNotify = m_needLastFrame.exchange(false, std::memory_order_acq_rel)
            || newest->width != lastW || newest->height != lastH || newest->format != lastFmt;
        if (needNotify) {
            lastW = newest->width;
            lastH = newest->height;
            lastFmt = newest->format;
            QMetaObject::invokeMethod(this, [this, newest = std::move(newest)]() mutable {
                if (m_captureBusy || !m_engine.isRunning())
                    return;
                m_lastFrame = std::move(newest);
                publishDiagnostics();
            }, Qt::QueuedConnection);
        }
    }
}

void CaptureSessionHost::runVirtualCamWorker(std::stop_token stop)
{
#ifdef REJECTED_HAS_VIRTUALCAM
    while (!stop.stop_requested()) {
        const bool enabled = m_virtualCamActive.load(std::memory_order_acquire)
            && m_engine.isRunning()
            && m_engine.signalState() == SignalState::Locked;
        if (!enabled) {
            if (m_virtualCamWriter.isOpen())
                m_virtualCamWriter.clearSignal();
            std::this_thread::sleep_for(25ms);
            continue;
        }

        if (!m_virtualCamWriter.isOpen() && !m_virtualCamWriter.open()) {
            std::this_thread::sleep_for(100ms);
            continue;
        }

        auto frame = m_engine.tryTakeVirtualCamFrame();
        if (!frame) {
            std::this_thread::sleep_for(2ms);
            continue;
        }

        const auto nowMs = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
        m_virtualCamWriter.publishFrame(*frame, nowMs);
    }
    m_virtualCamWriter.close();
#else
    (void)stop;
#endif
}

void CaptureSessionHost::pumpPreview()
{
    const bool active = !m_captureBusy && m_engine.isRunning();
    m_previewActive.store(active, std::memory_order_release);
    if (m_controller)
        m_virtualCamActive.store(active && m_controller->virtualCamEnabled(), std::memory_order_release);
    if (!active)
        return;

    const auto state = m_engine.signalState();
    if (state == SignalState::Disconnected && (m_recordingThread || m_streamThread))
        stopCapture();

    if (state != m_diagnostics.signalState) {
        m_diagnostics.signalState = state;
        if (state != SignalState::Locked)
            clearPreview();
        publishDiagnostics();
    }

    for (int i = 0; i < 32; ++i) {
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
    // Asynchronous hardware capability probes can finish after entering demo.
    if (!m_controller->coreAttached())
        return;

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
            diagnosticRow(QStringLiteral("Preview scale"), m_controller->previewScale()),
            diagnosticRow(QStringLiteral("Hardware accel"), m_controller->hardwareAccelText(),
                          m_hwEncoders.isEmpty() ? QStringLiteral("muted") : QStringLiteral("success")),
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

#ifdef Q_OS_WIN
namespace {

QString windowsSystemExe(const wchar_t *name)
{
    wchar_t sysDir[MAX_PATH]{};
    const UINT len = GetSystemDirectoryW(sysDir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return QString::fromWCharArray(name);
    return QDir::toNativeSeparators(QString::fromWCharArray(sysDir, static_cast<int>(len))
                                    + QLatin1Char('\\') + QString::fromWCharArray(name));
}

QString windowsWow64Exe(const wchar_t *name)
{
    wchar_t sysDir[MAX_PATH]{};
    const UINT len = GetSystemWow64DirectoryW(sysDir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH)
        return {};
    return QDir::toNativeSeparators(QString::fromWCharArray(sysDir, static_cast<int>(len))
                                    + QLatin1Char('\\') + QString::fromWCharArray(name));
}

bool isVirtualCamComRegistered()
{
    HKEY key = nullptr;
    const LONG openRc = RegOpenKeyExW(
        HKEY_CLASSES_ROOT,
        L"CLSID\\{9B6C4E12-7F3A-4E2B-8D9A-5E107CA00711}\\InprocServer32",
        0, KEY_READ, &key);
    if (openRc != ERROR_SUCCESS)
        return false;

    wchar_t path[1024]{};
    DWORD type = 0;
    DWORD bytes = sizeof(path) - sizeof(wchar_t);
    const LONG queryRc = RegQueryValueExW(key, nullptr, nullptr, &type,
                                          reinterpret_cast<BYTE *>(path), &bytes);
    RegCloseKey(key);
    if (queryRc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
        return false;

    const QString registeredPath = QString::fromWCharArray(path).trimmed();
    return !registeredPath.isEmpty() && QFileInfo::exists(registeredPath);
}

} // namespace
#endif

void CaptureSessionHost::refreshVirtualCamStatus()
{
#ifdef Q_OS_WIN
    const bool registered = isVirtualCamComRegistered();
    QString status = registered ? QStringLiteral("Registered") : QStringLiteral("Not registered");
    if (registered && m_controller && m_controller->virtualCamEnabled())
        status = QStringLiteral("Enabled (DirectShow)");
    if (m_controller)
        m_controller->setVirtualCamStatus(registered, status);
#else
    if (m_controller)
        m_controller->setVirtualCamStatus(false, QStringLiteral("Windows only"));
#endif
}

void CaptureSessionHost::launchElevatedTask(
    const QString &exeFile, const QString &params, const QString &cancelledMessage,
    std::function<void(bool ok, unsigned long exitCode)> onComplete)
{
#ifdef Q_OS_WIN
    if (m_elevationBusy) {
        emit m_controller->messageRequested(
            QStringLiteral("Another administrator task is already running."),
            QStringLiteral("info"));
        return;
    }

    const std::wstring wExe = exeFile.toStdWString();
    const std::wstring wParams = params.toStdWString();
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = wExe.c_str();
    sei.lpParameters = wParams.c_str();
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei) || !sei.hProcess) {
        const DWORD launchErr = GetLastError();
        emit m_controller->messageRequested(
            launchErr == ERROR_CANCELLED
                ? cancelledMessage
                : QStringLiteral("Could not start elevated helper (error %1).").arg(launchErr),
            QStringLiteral("warning"));
        onComplete(false, launchErr);
        return;
    }

    if (m_elevationThread) {
        m_elevationThread->wait();
        m_elevationThread.reset();
    }
    m_elevationBusy = true;
    m_elevationThread.reset(QThread::create([this, proc = sei.hProcess, cb = std::move(onComplete)]() mutable {
        const DWORD waitRc = WaitForSingleObject(proc, INFINITE);
        DWORD exitCode = 1;
        if (waitRc == WAIT_OBJECT_0)
            GetExitCodeProcess(proc, &exitCode);
        CloseHandle(proc);
        const bool ok = (waitRc == WAIT_OBJECT_0);
        QMetaObject::invokeMethod(this, [this, ok, exitCode, cb = std::move(cb)]() mutable {
            m_elevationBusy = false;
            cb(ok, static_cast<unsigned long>(exitCode));
        }, Qt::QueuedConnection);
    }));
    m_elevationThread->start();
#else
    (void)exeFile;
    (void)params;
    (void)cancelledMessage;
    (void)onComplete;
#endif
}

void CaptureSessionHost::installWindowsDriver()
{
#ifdef Q_OS_WIN
    if (m_elevationBusy) {
        emit m_controller->messageRequested(
            QStringLiteral("Another administrator task is already running."),
            QStringLiteral("info"));
        return;
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString wdiTool = appDir + QStringLiteral("/drivers/wdi-simple.exe");
    const QString infPrimary = appDir + QStringLiteral("/drivers/rejected-winusb.inf");
    const QString infFallback = appDir + QStringLiteral("/rejected-winusb.inf");
    const QString catPrimary = appDir + QStringLiteral("/drivers/rejected-winusb.cat");

    QString infPath;
    if (QFileInfo::exists(infPrimary))
        infPath = QDir::toNativeSeparators(infPrimary);
    else if (QFileInfo::exists(infFallback))
        infPath = QDir::toNativeSeparators(infFallback);

    QString exeFile;
    QString params;
    if (!infPath.isEmpty() && QFileInfo::exists(catPrimary)) {
        exeFile = windowsSystemExe(L"pnputil.exe");
        params = QStringLiteral("/add-driver \"%1\" /install").arg(infPath);
    } else if (QFileInfo::exists(wdiTool)) {
        exeFile = QDir::toNativeSeparators(wdiTool);
        params = QStringLiteral("--vid 0x07ca --pid 0x0710 --type 0 --name \"AVerMedia ExtremeCap U3 CV710 (RE:jected WinUSB)\"");
    } else if (!infPath.isEmpty()) {
        exeFile = windowsSystemExe(L"pnputil.exe");
        params = QStringLiteral("/add-driver \"%1\" /install").arg(infPath);
    } else {
        m_controller->setWindowsDriverStatus(QStringLiteral("INF missing next to app"));
        emit m_controller->messageRequested(
            QStringLiteral("rejected-winusb.inf not found in install folder."),
            QStringLiteral("error"));
        return;
    }

    m_controller->setWindowsDriverStatus(QStringLiteral("Installing WinUSB driver…"));
    launchElevatedTask(
        exeFile, params, QStringLiteral("Administrator approval was cancelled."),
        [this](bool ok, unsigned long exitCode) {
            if (ok && exitCode == 0) {
                m_controller->setWindowsDriverStatus(QStringLiteral("WinUSB driver installed"));
                emit m_controller->messageRequested(
                    QStringLiteral("WinUSB installed. Rescanning devices."),
                    QStringLiteral("success"));
                refreshDevices(true);
            } else if (ok && exitCode == ERROR_SUCCESS_REBOOT_REQUIRED) {
                m_controller->setWindowsDriverStatus(QStringLiteral("Reboot required to bind WinUSB"));
                emit m_controller->messageRequested(
                    QStringLiteral("WinUSB staged — reboot Windows before opening CV710."),
                    QStringLiteral("warning"));
            } else if (!ok && exitCode == ERROR_CANCELLED) {
                m_controller->setWindowsDriverStatus(QStringLiteral("UAC cancelled"));
            } else {
                m_controller->setWindowsDriverStatus(
                    QStringLiteral("Install failed (code %1)").arg(exitCode));
                emit m_controller->messageRequested(
                    QStringLiteral("WinUSB install returned code %1 (signed catalog, wdi-simple, or test mode required).").arg(exitCode),
                    QStringLiteral("error"));
            }
        });
#else
    emit m_controller->messageRequested(
        QStringLiteral("WinUSB installer is only needed on Windows."),
        QStringLiteral("info"));
#endif
}

void CaptureSessionHost::runVirtualCamReg(bool registerFilter)
{
#ifdef Q_OS_WIN
    if (m_elevationBusy) {
        emit m_controller->messageRequested(
            QStringLiteral("Another administrator task is already running."),
            QStringLiteral("info"));
        return;
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString vcamDll = appDir + QStringLiteral("/rejected_vcam.dll");
    if (!QFileInfo::exists(vcamDll)) {
        m_controller->setVirtualCamStatus(false, QStringLiteral("rejected_vcam.dll missing"));
        emit m_controller->messageRequested(
            QStringLiteral("rejected_vcam.dll not found next to rejected.exe."),
            QStringLiteral("error"));
        return;
    }

    const QString regsvr64 = windowsSystemExe(L"regsvr32.exe");
    const QString vcamDll32 = appDir + QStringLiteral("/x86/rejected_vcam.dll");
    const QString regsvr32Wow = windowsWow64Exe(L"regsvr32.exe");
    const QString flags = registerFilter ? QStringLiteral("/s") : QStringLiteral("/u /s");
    const QString joinOp = registerFilter ? QStringLiteral("&&") : QStringLiteral("&");

    QString exeFile = regsvr64;
    QString params = QStringLiteral("%1 \"%2\"").arg(flags, QDir::toNativeSeparators(vcamDll));
    if (QFileInfo::exists(vcamDll32) && !regsvr32Wow.isEmpty()) {
        exeFile = windowsSystemExe(L"cmd.exe");
        params = QStringLiteral("/d /s /c \"\"%1\" %2 \"%3\" %4 \"%5\" %2 \"%6\"\"")
            .arg(regsvr64, flags, QDir::toNativeSeparators(vcamDll),
                 joinOp, regsvr32Wow, QDir::toNativeSeparators(vcamDll32));
    }

    if (registerFilter) {
        m_controller->setVirtualCamStatus(m_controller->virtualCamRegistered(),
                                          QStringLiteral("Registering…"));
    }

    launchElevatedTask(
        exeFile, params,
        registerFilter ? QStringLiteral("Virtual camera registration cancelled.")
                       : QStringLiteral("Virtual camera uninstall cancelled."),
        [this, registerFilter](bool ok, unsigned long exitCode) {
            refreshVirtualCamStatus();
            if (registerFilter) {
                if (ok && exitCode == 0 && m_controller->virtualCamRegistered()) {
                    m_controller->setVirtualCamEnabled(true);
                    emit m_controller->messageRequested(
                        QStringLiteral("RE:jected Virtual Camera registered for DirectShow apps."),
                        QStringLiteral("success"));
                } else if (ok || exitCode != ERROR_CANCELLED) {
                    emit m_controller->messageRequested(
                        QStringLiteral("Virtual camera registration failed (code %1).").arg(exitCode),
                        QStringLiteral("error"));
                }
            } else {
                m_controller->setVirtualCamEnabled(false);
                if (ok && exitCode == 0) {
                    emit m_controller->messageRequested(
                        QStringLiteral("RE:jected Virtual Camera unregistered."),
                        QStringLiteral("info"));
                } else if (ok || exitCode != ERROR_CANCELLED) {
                    emit m_controller->messageRequested(
                        QStringLiteral("Virtual camera unregister returned code %1.").arg(exitCode),
                        QStringLiteral("warning"));
                }
            }
        });
#else
    (void)registerFilter;
    emit m_controller->messageRequested(
        QStringLiteral("DirectShow virtual camera registration is Windows-only."),
        QStringLiteral("info"));
#endif
}

void CaptureSessionHost::installVirtualCamera()
{
    runVirtualCamReg(true);
}

void CaptureSessionHost::uninstallVirtualCamera()
{
    runVirtualCamReg(false);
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
                const auto message = counters ? QStringLiteral("AT88SC query failed")
                    : QStringLiteral("Unavailable for active device");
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
            }, QStringLiteral("Read-only"));
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

std::optional<recording::RecordingOptions> CaptureSessionHost::buildMediaOptions(bool streaming, QString *error) const
{
    if (!m_lastFrame || m_captureBusy || m_engine.signalState() != SignalState::Locked) {
        if (error)
            *error = QStringLiteral("Wait for a locked video signal first.");
        return std::nullopt;
    }
    if (!recording::Recorder::isAvailable()) {
        if (error)
            *error = QStringLiteral("FFmpeg support is missing in this build.");
        return std::nullopt;
    }

    recording::RecordingOptions options;
    options.preferHardware = m_controller->encoder() != QStringLiteral("Software");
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

    if (streaming) {
        QString endpoint = m_controller->streamUrl().trimmed();
        const QString key = m_controller->streamKey().trimmed();
        if (endpoint.isEmpty()) {
            if (error)
                *error = QStringLiteral("Set a stream URL first.");
            return std::nullopt;
        }
        if (!key.isEmpty()) {
            if (!endpoint.startsWith(QStringLiteral("srt://"), Qt::CaseInsensitive)
                && !endpoint.endsWith(QLatin1Char('/'))) {
                endpoint += QLatin1Char('/');
            }
            endpoint += key;
        }
        options.streamUrl = endpoint.toStdString();
        const bool isSrt = endpoint.startsWith(QStringLiteral("srt://"), Qt::CaseInsensitive);
        options.codec = (isSrt && m_controller->videoCodec() == QStringLiteral("HEVC"))
            ? recording::VideoCodec::HEVC : recording::VideoCodec::H264;
        options.bitrateKbps = m_controller->streamBitrateKbps();
        options.audioChannels = std::min(options.audioChannels, 2);
    } else {
        options.outputDirectory = fileSystemPath(m_controller->outputFolder());
        options.crashResistantMatroska = m_controller->crashResistant();
        options.container = m_controller->recordingContainer() == QStringLiteral("MP4")
            ? recording::Container::MP4 : recording::Container::MKV;
        options.remuxToMp4OnStop = options.container == recording::Container::MKV && m_controller->autoRemux();
        options.codec = m_controller->videoCodec() == QStringLiteral("HEVC")
            ? recording::VideoCodec::HEVC : recording::VideoCodec::H264;
        options.bitrateKbps = m_controller->bitrateKbps();
    }
    return options;
}

void CaptureSessionHost::startRecording()
{
    if (m_recordingThread)
        return;
    QString err;
    const auto options = buildMediaOptions(false, &err);
    if (!options) {
        emit m_controller->messageRequested(err, QStringLiteral("warning"));
        return;
    }

    auto error = std::make_shared<QString>();
    m_recordingThread.reset(QThread::create([this, opt = *options, error] {
        *error = consumeOutput(m_recorder, opt, false);
    }));
    connect(m_recordingThread.get(), &QThread::finished, this, [this, error] {
        m_recordingThread->wait();
        m_recordingThread.reset();
        m_controller->setLiveRecording(false);
        m_controller->refreshRecordings();
        if (error->isEmpty())
            emit m_controller->messageRequested(QStringLiteral("Recording saved."), QStringLiteral("success"));
        else
            emit m_controller->messageRequested(*error, QStringLiteral("error"));
        if (!m_streamThread && std::exchange(m_stopAfterRecording, false))
            stopCapture();
    });
    m_recordingThread->start();
}

void CaptureSessionHost::stopRecording()
{
    if (m_recordingThread)
        m_recordingThread->requestInterruption();
}

void CaptureSessionHost::startStreaming()
{
    if (m_streamThread)
        return;
    QString err;
    const auto options = buildMediaOptions(true, &err);
    if (!options) {
        emit m_controller->messageRequested(err, QStringLiteral("warning"));
        return;
    }

    auto error = std::make_shared<QString>();
    m_streamThread.reset(QThread::create([this, opt = *options, error] {
        *error = consumeOutput(m_streamer, opt, true);
    }));
    connect(m_streamThread.get(), &QThread::finished, this, [this, error] {
        m_streamThread->wait();
        m_streamThread.reset();
        m_controller->setLiveStreaming(false);
        if (error->isEmpty())
            emit m_controller->messageRequested(QStringLiteral("Stream ended."), QStringLiteral("info"));
        else
            emit m_controller->messageRequested(*error, QStringLiteral("error"));
        if (!m_recordingThread && std::exchange(m_stopAfterRecording, false))
            stopCapture();
    });
    m_streamThread->start();
}

void CaptureSessionHost::stopStreaming()
{
    if (m_streamThread)
        m_streamThread->requestInterruption();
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

QString CaptureSessionHost::consumeOutput(recording::Recorder &target,
                                          const recording::RecordingOptions &options,
                                          bool streaming)
{
    if (!target.start(options))
        return QString::fromStdString(target.lastError());

    auto *thread = QThread::currentThread();
    auto nextSpaceCheck = std::chrono::steady_clock::now() + 5s;
    if (!streaming) {
        publishRecordingSpace();
        m_engine.setRecordingEnabled(true);
    } else {
        m_engine.setStreamingEnabled(true);
    }
    QMetaObject::invokeMethod(this, [this, streaming] {
        if (streaming) {
            m_controller->setLiveStreaming(true);
            emit m_controller->messageRequested(QStringLiteral("Live!"), QStringLiteral("success"));
        } else {
            m_controller->setLiveRecording(true);
            emit m_controller->messageRequested(QStringLiteral("Recording started."), QStringLiteral("success"));
        }
    }, Qt::QueuedConnection);

    QString error;
    while (!thread->isInterruptionRequested()) {
        const auto video = streaming ? m_engine.tryPopStreamingFrame() : m_engine.tryPopRecordingFrame();
        const auto audio = streaming ? m_engine.tryPopStreamingAudio() : m_engine.tryPopRecordingAudio();
        if ((video && !target.writeVideo(*video)) || (audio && !target.writeAudio(*audio))) {
            error = QString::fromStdString(target.lastError());
            break;
        }
        if (!video && !audio) {
            if (!streaming) {
                const auto now = std::chrono::steady_clock::now();
                if (now >= nextSpaceCheck) {
                    publishRecordingSpace();
                    nextSpaceCheck = now + 5s;
                }
            }
            std::this_thread::sleep_for(2ms);
        }
    }
    std::vector<CaptureEngine::VideoFramePtr> pendingVideo;
    std::vector<CaptureEngine::AudioChunkPtr> pendingAudio;
    const size_t videoCap = streaming ? CaptureEngine::QueueCapacities{}.streamingVideo
                                      : CaptureEngine::QueueCapacities{}.recordingVideo;
    const size_t audioCap = streaming ? CaptureEngine::QueueCapacities{}.streamingAudio
                                      : CaptureEngine::QueueCapacities{}.recordingAudio;
    if (error.isEmpty()) {
        for (size_t i = 0; i < videoCap; ++i) {
            auto frame = streaming ? m_engine.tryPopStreamingFrame() : m_engine.tryPopRecordingFrame();
            if (!frame)
                break;
            pendingVideo.push_back(std::move(frame));
        }
        for (size_t i = 0; i < audioCap; ++i) {
            auto chunk = streaming ? m_engine.tryPopStreamingAudio() : m_engine.tryPopRecordingAudio();
            if (!chunk)
                break;
            pendingAudio.push_back(std::move(chunk));
        }
    }
    if (streaming)
        m_engine.setStreamingEnabled(false);
    else
        m_engine.setRecordingEnabled(false);

    for (const auto &frame : pendingVideo) {
        if (!target.writeVideo(*frame)) {
            error = QString::fromStdString(target.lastError());
            break;
        }
    }
    for (const auto &chunk : pendingAudio) {
        if (!error.isEmpty())
            break;
        if (!target.writeAudio(*chunk))
            error = QString::fromStdString(target.lastError());
    }
    if (!target.stop() && error.isEmpty())
        error = QString::fromStdString(target.lastError());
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
