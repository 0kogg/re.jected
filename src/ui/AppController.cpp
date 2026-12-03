#include "AppController.hpp"

#include <QClipboard>
#include <QColor>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMetaType>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>
#include <QVideoFrameFormat>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace {

constexpr double kMinDb = -60.0;

QString formatBytes(qint64 bytes)
{
    if (bytes < 1024)
        return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 0);
    if (bytes < 1024LL * 1024 * 1024)
        return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
    return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
}

QString formatClock(qint64 seconds)
{
    if (seconds < 0)
        seconds = 0;
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 secs = seconds % 60;
    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QVariantMap diagnosticRow(const QString &label, const QString &value,
                          const QString &tone = QStringLiteral("default"))
{
    QVariantMap row;
    row.insert(QStringLiteral("label"), label);
    row.insert(QStringLiteral("value"), value);
    row.insert(QStringLiteral("tone"), tone);
    return row;
}

QVariantMap diagnosticSection(const QString &title, const QString &icon,
                              const QVariantList &rows)
{
    QVariantMap section;
    section.insert(QStringLiteral("title"), title);
    section.insert(QStringLiteral("icon"), icon);
    section.insert(QStringLiteral("rows"), rows);
    return section;
}

QSettings appSettings()
{
    return QSettings(QStringLiteral("REjected"), QStringLiteral("REjected"));
}

} // namespace

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_videoSink(new QVideoSink(this))
    , m_version(QStringLiteral(REJECTED_VERSION))
{
    qRegisterMetaType<QVideoFrame>("QVideoFrame");

    // Bundle typography rather than depending on the host system.  These sit in
    // the same resource prefix as the icons (qrc:/fonts/...).
    const QStringList fontFiles = {
        QStringLiteral(":/fonts/Inter-Regular.ttf"),
        QStringLiteral(":/fonts/Inter-Medium.ttf"),
        QStringLiteral(":/fonts/Inter-SemiBold.ttf"),
        QStringLiteral(":/fonts/Inter-Bold.ttf"),
        QStringLiteral(":/fonts/JetBrainsMono-Regular.ttf"),
        QStringLiteral(":/fonts/JetBrainsMono-Medium.ttf"),
    };
    for (const QString &font : fontFiles)
        QFontDatabase::addApplicationFont(font);

    m_recordingTimer = new QTimer(this);
    m_recordingTimer->setInterval(500);
    connect(m_recordingTimer, &QTimer::timeout,
            this, &AppController::updateRecordingClock);

    m_streamTimer = new QTimer(this);
    m_streamTimer->setInterval(500);
    connect(m_streamTimer, &QTimer::timeout,
            this, &AppController::updateStreamClock);

    m_demoTimer = new QTimer(this);
    m_demoTimer->setInterval(33);
    connect(m_demoTimer, &QTimer::timeout,
            this, &AppController::tickDemoFeed);

    loadSettings();
    buildDevices();
    buildCompatibility();
    buildAuthCounters();
    buildDiagnostics();
    rebuildRecordings();

    // Presentation defaults: first supported device is "connected" so the
    // capture workspace is fully reviewable without hardware.
    if (!m_devices.isEmpty()) {
        const QVariantMap first = m_devices.first().toMap();
        m_activeDeviceName = first.value(QStringLiteral("name")).toString();
        m_deviceReady = first.value(QStringLiteral("present")).toBool();
        m_signalLive = m_deviceReady;
        m_statusText = m_deviceReady ? QStringLiteral("Ready") : QStringLiteral("Unavailable");
    }
    applyDeviceState();
}

AppController::~AppController() = default;

void AppController::attachCaptureEngine(rejected::core::CaptureEngine *engine)
{
    if (m_engine == engine)
        return;
    m_engine = engine;
    emit coreAttachedChanged();
    if (engine) {
        updateDemoTimerState();
        setLiveDevices({}, -1);
        const QString unavailable = QStringLiteral("—");
        setLiveStatus({false, false, QStringLiteral("Scanning for devices…"),
                       QStringLiteral("No link"), unavailable, unavailable,
                       unavailable, unavailable, 0, 0, false, true, {}});
        setLiveDiagnostics({});
        setLiveAuthCounters({}, QStringLiteral("Not queried"));
        pushAudioLevels(kMinDb, kMinDb);
    } else {
        m_captureRunning = false;
        m_captureBusy = false;
        m_usbThroughputText.clear();
        emit captureStateChanged();
        setLiveRecording(false);
        setLiveStreaming(false);
        m_authCountersRead = m_authReadCount > 0;
        m_authCounterStatus.clear();
        buildAuthCounters();
        buildDevices();
        rebuildRecordings();
        selectDevice(0);
        emit devicesChanged();
        emit recordingsChanged();
        emit authCountersChanged();
        updateDemoTimerState();
    }
}

void AppController::setLiveDevices(QVariantList devices, int selectedIndex)
{
    if (m_devices != devices) {
        m_devices = std::move(devices);
        emit devicesChanged();
    }
    if (m_currentDeviceIndex != selectedIndex) {
        m_currentDeviceIndex = selectedIndex;
        emit currentDeviceIndexChanged();
    }
    const QString name = m_devices.value(selectedIndex).toMap().value(QStringLiteral("name")).toString();
    if (m_activeDeviceName != name) {
        m_activeDeviceName = name;
        emit activeDeviceChanged();
    }
}

void AppController::setLiveStatus(const LiveStatus &status)
{
    if (m_captureRunning != status.running || m_captureBusy != status.busy) {
        m_captureRunning = status.running;
        m_captureBusy = status.busy;
        emit captureStateChanged();
    }
    if (m_deviceReady != status.ready || m_statusText != status.status
        || m_usbStatusText != status.usb || m_usbThroughputText != status.throughput) {
        m_deviceReady = status.ready;
        m_statusText = status.status;
        m_usbStatusText = status.usb;
        m_usbThroughputText = status.throughput;
        emit deviceStateChanged();
    }
    if (m_signalLive != status.signalLive) {
        m_signalLive = status.signalLive;
        emit signalStateChanged();
    }
    if (m_resolutionText != status.resolution || m_frameRateText != status.frameRate
        || m_pixelFormatText != status.pixelFormat || m_colorSpaceText != status.colorSpace) {
        m_resolutionText = status.resolution;
        m_frameRateText = status.frameRate;
        m_pixelFormatText = status.pixelFormat;
        m_colorSpaceText = status.colorSpace;
        emit signalFormatChanged();
    }
    if (m_audioSampleRate != status.sampleRate) {
        m_audioSampleRate = status.sampleRate;
        emit audioStateChanged();
    }
    setDroppedFrames(status.droppedFrames);
}

void AppController::setLiveDiagnostics(QVariantList sections)
{
    if (m_diagnostics == sections)
        return;
    m_diagnostics = std::move(sections);
    emit diagnosticsChanged();
}

void AppController::setLiveAuthCounters(QVariantList counters, const QString &status)
{
    m_authCountersRead = !counters.isEmpty();
    m_authCounters = std::move(counters);
    m_authCounterStatus = status;
    emit authCountersChanged();
}

void AppController::setLiveRecording(bool recording)
{
    if (m_recording == recording)
        return;
    if (recording) {
        m_recordingStarted = QDateTime::currentDateTime();
        m_recordingTime = QStringLiteral("00:00:00");
        m_recordingTimer->start();
        emit recordingTimeChanged();
    } else {
        updateRecordingClock();
        m_recordingTimer->stop();
        setRecordingSpace(-1);
    }
    m_recording = recording;
    emit recordingChanged();
}

void AppController::setLiveStreaming(bool streaming)
{
    if (m_streaming == streaming)
        return;
    if (streaming) {
        m_streamStarted = QDateTime::currentDateTime();
        m_streamTime = QStringLiteral("00:00:00");
        m_streamTimer->start();
        emit streamTimeChanged();
    } else {
        updateStreamClock();
        m_streamTimer->stop();
    }
    m_streaming = streaming;
    emit streamingChanged();
}

void AppController::setRecordingSpace(qint64 bytes)
{
    const QString space = bytes >= 0 ? QStringLiteral("%1 free").arg(formatBytes(bytes)) : QString{};
    if (m_recordingSpace != space) {
        m_recordingSpace = space;
        emit recordingSpaceChanged();
    }
}

void AppController::setHardwareAccelText(const QString &text)
{
    const QString normalized = text.trimmed();
    if (m_hardwareAccelText == normalized)
        return;
    m_hardwareAccelText = normalized;
    emit hardwareAccelChanged();
}

void AppController::setWindowsDriverStatus(const QString &status)
{
    const QString normalized = status.trimmed();
    if (m_windowsDriverStatus == normalized)
        return;
    m_windowsDriverStatus = normalized;
    emit windowsDriverStatusChanged();
}

void AppController::setVirtualCamStatus(bool registered, const QString &status)
{
    const QString normalized = status.trimmed();
    if (m_virtualCamRegistered == registered && m_virtualCamStatus == normalized)
        return;
    m_virtualCamRegistered = registered;
    m_virtualCamStatus = normalized;
    emit virtualCamStatusChanged();
}

// ── Ingestion ───────────────────────────────────────────────────────────────

void AppController::setVideoSink(QVideoSink *sink)
{
    if (m_videoSink == sink)
        return;

    m_videoSink = sink;

    // An adopted sink may already hold a frame (for example when QML rebuilds
    // its VideoOutput); reflect that instead of waiting for the next delivery.
    if (m_videoSink) {
        const bool hasFrames = m_videoSink->videoFrame().isValid();
        if (m_hasVideoFrames != hasFrames) {
            m_hasVideoFrames = hasFrames;
            emit videoStateChanged();
        }
    }

    emit videoSinkChanged();
}

void AppController::pushVideoFrame(const QVideoFrame &frame)
{
    // Never block the capture thread on the GUI.  Only the newest frame is kept
    // and at most one delivery is queued; intermediate frames are dropped by
    // the UI layer rather than by the USB transfer loop.
    bool schedule = false;
    {
        QMutexLocker locker(&m_frameMutex);
        m_pendingFrame = frame;
        if (!m_frameDeliveryScheduled) {
            m_frameDeliveryScheduled = true;
            schedule = true;
        }
    }
    if (schedule) {
        QMetaObject::invokeMethod(this, [this]() { deliverPendingFrame(); },
                                  Qt::QueuedConnection);
    }
}

void AppController::deliverPendingFrame()
{
    QVideoFrame frame;
    {
        QMutexLocker locker(&m_frameMutex);
        frame = m_pendingFrame;
        m_pendingFrame = QVideoFrame();
        m_frameDeliveryScheduled = false;
    }

    if (!m_videoSink)
        return;

    m_videoSink->setVideoFrame(frame);
    const bool hasFrames = frame.isValid();
    if (m_hasVideoFrames != hasFrames) {
        m_hasVideoFrames = hasFrames;
        emit videoStateChanged();
    }
}

void AppController::pushAudioLevels(double leftDb, double rightDb)
{
    QMetaObject::invokeMethod(this, [this, leftDb, rightDb]() {
        const double left = std::clamp(leftDb, kMinDb, 0.0);
        const double right = std::clamp(rightDb, kMinDb, 0.0);
        if (qFuzzyCompare(left, m_audioLevelLeft)
            && qFuzzyCompare(right, m_audioLevelRight)) {
            return;
        }
        m_audioLevelLeft = left;
        m_audioLevelRight = right;
        emit audioLevelsChanged();
    }, Qt::QueuedConnection);
}

void AppController::setDroppedFrames(int count)
{
    const int clamped = std::max(0, count);
    if (m_droppedFrames == clamped)
        return;
    m_droppedFrames = clamped;
    emit droppedFramesChanged();
    if (!m_engine) {
        buildDiagnostics();
        emit diagnosticsChanged();
    }
}

// ── Devices ─────────────────────────────────────────────────────────────────

void AppController::selectDevice(int index)
{
    if (m_engine) {
        emit deviceSelectionRequested(index);
        return;
    }

    if (index < 0 || index >= m_devices.size())
        return;

    const QVariantMap device = m_devices.at(index).toMap();
    m_currentDeviceIndex = index;
    m_activeDeviceName = device.value(QStringLiteral("name")).toString();
    m_deviceReady = device.value(QStringLiteral("present")).toBool();
    m_hasVideoFrames = false;

    applyDeviceState();
    buildDiagnostics();
    updateDemoTimerState();

    emit currentDeviceIndexChanged();
    emit activeDeviceChanged();
    emit diagnosticsChanged();
    emit videoStateChanged();

    if (m_deviceReady) {
        emit messageRequested(
            QStringLiteral("%1 initialized using the verified read-only path.")
                .arg(m_activeDeviceName),
            QStringLiteral("success"));
    } else {
        emit messageRequested(
            QStringLiteral("%1 is not connected.").arg(m_activeDeviceName),
            QStringLiteral("warning"));
    }
}

void AppController::refreshDevices()
{
    if (m_engine) {
        emit deviceRefreshRequested();
        return;
    }

    int present = 0;
    for (const QVariant &entry : m_devices) {
        if (entry.toMap().value(QStringLiteral("present")).toBool())
            ++present;
    }
    emit devicesChanged();
    emit messageRequested(
        QStringLiteral("Scan complete — %1 compatible device%2 detected.")
            .arg(present)
            .arg(present == 1 ? QString() : QStringLiteral("s")),
        QStringLiteral("info"));
}

void AppController::startCapture()
{
    if (m_engine) {
        emit captureStartRequested();
        return;
    }

    if (!m_deviceReady)
        return;
    if (m_signalLive)
        return;
    m_signalLive = true;
    emit signalStateChanged();
    emit deviceStateChanged();
    buildDiagnostics();
    emit diagnosticsChanged();
    updateDemoTimerState();
}

void AppController::stopCapture()
{
    if (m_engine) {
        emit captureStopRequested();
        return;
    }

    if (!m_signalLive)
        return;
    m_signalLive = false;
    emit signalStateChanged();
    emit deviceStateChanged();
    buildDiagnostics();
    emit diagnosticsChanged();
    updateDemoTimerState();
}

void AppController::applyDeviceState()
{
    if (m_deviceReady) {
        m_statusText = QStringLiteral("Ready");
        m_signalLive = true;
        m_resolutionText = QStringLiteral("1920 × 1080");
        m_frameRateText = QStringLiteral("60 FPS");
        m_pixelFormatText = QStringLiteral("YUY2");
        m_colorSpaceText = QStringLiteral("SDR");
        m_audioSampleRate = 48000;
        m_usbStatusText = QStringLiteral("USB 3.0");
    } else {
        m_statusText = QStringLiteral("Unavailable");
        m_signalLive = false;
        m_resolutionText = QStringLiteral("—");
        m_frameRateText = QStringLiteral("—");
        m_pixelFormatText = QStringLiteral("—");
        m_colorSpaceText = QStringLiteral("—");
        m_audioSampleRate = 0;
        m_usbStatusText = QStringLiteral("No link");
    }

    emit deviceStateChanged();
    emit signalStateChanged();
    emit signalFormatChanged();
    emit audioStateChanged();
}

// ── Recording ───────────────────────────────────────────────────────────────

void AppController::startRecording()
{
    if (m_engine) {
        emit recordingStartRequested();
        return;
    }

    if (m_recording)
        return;
    if (!m_deviceReady) {
        emit messageRequested(QStringLiteral("No capture device is ready to record."),
                              QStringLiteral("warning"));
        return;
    }

    m_recording = true;
    m_recordingStarted = QDateTime::currentDateTime();
    m_recordingTime = QStringLiteral("00:00:00");
    m_recordingTimer->start();

    emit recordingChanged();
    emit recordingTimeChanged();
    emit messageRequested(
        QStringLiteral("Recording started — %1 container, %2 Mbps target.")
            .arg(m_recordingContainer)
            .arg(m_bitrateKbps / 1000),
        QStringLiteral("success"));
}

void AppController::stopRecording()
{
    if (m_engine) {
        emit recordingStopRequested();
        return;
    }

    if (!m_recording)
        return;

    m_recording = false;
    m_recordingTimer->stop();
    updateRecordingClock();
    refreshRecordings();

    emit recordingChanged();
    emit messageRequested(
        QStringLiteral("Recording stopped after %1. File indexed in %2.")
            .arg(m_recordingTime, QDir(m_outputFolder).dirName()),
        QStringLiteral("success"));
}

void AppController::toggleRecording()
{
    if (m_recording)
        stopRecording();
    else
        startRecording();
}

void AppController::updateRecordingClock()
{
    if (!m_recording)
        return;
    const qint64 seconds = m_recordingStarted.secsTo(QDateTime::currentDateTime());
    const QString clock = formatClock(seconds);
    if (m_recordingTime == clock)
        return;
    m_recordingTime = clock;
    emit recordingTimeChanged();
}

void AppController::updateStreamClock()
{
    if (!m_streaming)
        return;
    const qint64 seconds = m_streamStarted.secsTo(QDateTime::currentDateTime());
    const QString clock = formatClock(seconds);
    if (m_streamTime == clock)
        return;
    m_streamTime = clock;
    emit streamTimeChanged();
}

void AppController::startStreaming()
{
    if (m_engine) {
        emit streamingStartRequested();
        return;
    }

    if (m_streaming)
        return;
    if (!m_deviceReady) {
        emit messageRequested(QStringLiteral("No ready capture device."), QStringLiteral("warning"));
        return;
    }
    if (m_streamUrl.trimmed().isEmpty()) {
        emit messageRequested(QStringLiteral("Set a stream URL first."), QStringLiteral("warning"));
        return;
    }

    m_streaming = true;
    m_streamStarted = QDateTime::currentDateTime();
    m_streamTime = QStringLiteral("00:00:00");
    m_streamTimer->start();
    emit streamingChanged();
    emit streamTimeChanged();
    emit messageRequested(QStringLiteral("Live stream started."), QStringLiteral("success"));
}

void AppController::stopStreaming()
{
    if (m_engine) {
        emit streamingStopRequested();
        return;
    }
    if (!m_streaming)
        return;
    m_streaming = false;
    m_streamTimer->stop();
    updateStreamClock();
    emit streamingChanged();
    emit messageRequested(QStringLiteral("Stream stopped."), QStringLiteral("info"));
}

void AppController::toggleStreaming()
{
    if (m_streaming)
        stopStreaming();
    else
        startStreaming();
}

void AppController::setStreamUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    if (m_streamUrl == trimmed)
        return;
    m_streamUrl = trimmed;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("stream/url"), m_streamUrl);
    emit streamUrlChanged();
}

void AppController::setStreamKey(const QString &key)
{
    const QString trimmed = key.trimmed();
    if (m_streamKey == trimmed)
        return;
    m_streamKey = trimmed;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("stream/key"), m_streamKey);
    emit streamKeyChanged();
}

void AppController::setStreamBitrateKbps(int kbps)
{
    const int clamped = std::clamp(kbps, 1000, 20000);
    if (m_streamBitrateKbps == clamped)
        return;
    m_streamBitrateKbps = clamped;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("stream/bitrateKbps"), m_streamBitrateKbps);
    emit streamBitrateKbpsChanged();
}

void AppController::takeScreenshot()
{
    QImage image;
    if (m_videoSink && m_videoSink->videoFrame().isValid())
        image = m_videoSink->videoFrame().toImage();

    if (image.isNull()) {
        emit messageRequested(
            QStringLiteral("Screenshot unavailable — no decoded frame has arrived yet."),
            QStringLiteral("warning"));
        return;
    }

    const QString folder = m_outputFolder + QStringLiteral("/screenshots");
    if (!QDir().mkpath(folder)) {
        emit messageRequested(QStringLiteral("Could not create the screenshots folder."),
                              QStringLiteral("error"));
        return;
    }

    const QString name = QStringLiteral("rejected-%1.png")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    const QString path = folder + QLatin1Char('/') + name;

    if (!image.save(path, "PNG")) {
        emit messageRequested(QStringLiteral("Screenshot could not be written to disk."),
                              QStringLiteral("error"));
        return;
    }

    emit messageRequested(QStringLiteral("Screenshot saved — %1").arg(name),
                          QStringLiteral("success"));
}

// ── Audio ───────────────────────────────────────────────────────────────────

void AppController::setAudioMuted(bool muted)
{
    if (m_audioMuted == muted)
        return;
    m_audioMuted = muted;
    emit audioMutedChanged();
    emit messageRequested(muted ? QStringLiteral("Audio monitor muted.")
                                : QStringLiteral("Audio monitor unmuted."),
                          QStringLiteral("info"));
}

void AppController::toggleAudioMuted()
{
    setAudioMuted(!m_audioMuted);
}

void AppController::setMonitorVolume(double volume)
{
    const double clamped = std::clamp(volume, 0.0, 1.0);
    if (qFuzzyCompare(clamped, m_monitorVolume))
        return;
    m_monitorVolume = clamped;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("audio/monitorVolume"), m_monitorVolume);
    emit monitorVolumeChanged();
}

// ── Preview ─────────────────────────────────────────────────────────────────

void AppController::setFullscreen(bool fullscreen)
{
    if (m_fullscreen == fullscreen)
        return;
    m_fullscreen = fullscreen;
    emit fullscreenChanged();
}

void AppController::toggleFullscreen()
{
    setFullscreen(!m_fullscreen);
}

// ── Recordings ──────────────────────────────────────────────────────────────

void AppController::refreshRecordings()
{
    rebuildRecordings();
    emit recordingsChanged();
}

void AppController::rebuildRecordings()
{
    QVariantList list;
    QDir dir(m_outputFolder);
    if (dir.exists()) {
        const QFileInfoList files = dir.entryInfoList(
            { QStringLiteral("*.mkv"), QStringLiteral("*.mp4") },
            QDir::Files | QDir::Readable, QDir::Time);
        for (const QFileInfo &info : files) {
            if (list.size() >= 200)
                break;
            QVariantMap entry;
            entry.insert(QStringLiteral("name"), info.fileName());
            entry.insert(QStringLiteral("path"), info.absoluteFilePath());
            entry.insert(QStringLiteral("folder"), info.absolutePath());
            entry.insert(QStringLiteral("container"), info.suffix().toUpper());
            entry.insert(QStringLiteral("sizeText"), formatBytes(info.size()));
            entry.insert(QStringLiteral("sizeBytes"), static_cast<qint64>(info.size()));
            entry.insert(QStringLiteral("modifiedText"),
                         info.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
            entry.insert(QStringLiteral("durationText"), QStringLiteral("—"));
            entry.insert(QStringLiteral("remuxAvailable"),
                         info.suffix().compare(QStringLiteral("mkv"), Qt::CaseInsensitive) == 0);
            list.append(entry);
        }
    }
    if (m_demoMode && !m_engine && list.isEmpty()) {
        auto makeDemoClip = [](const QString &name, const QString &container,
                               const QString &sizeText, qint64 sizeBytes,
                               const QString &duration, bool remux) {
            QVariantMap entry;
            entry.insert(QStringLiteral("name"), name);
            entry.insert(QStringLiteral("path"), name);
            entry.insert(QStringLiteral("folder"), QStringLiteral("Demo workspace"));
            entry.insert(QStringLiteral("container"), container);
            entry.insert(QStringLiteral("sizeText"), sizeText);
            entry.insert(QStringLiteral("sizeBytes"), sizeBytes);
            entry.insert(QStringLiteral("modifiedText"), QStringLiteral("Demo sample"));
            entry.insert(QStringLiteral("durationText"), duration);
            entry.insert(QStringLiteral("remuxAvailable"), remux);
            entry.insert(QStringLiteral("demo"), true);
            return entry;
        };
        list.append(makeDemoClip(QStringLiteral("cv710-1080p60-demo.mkv"), QStringLiteral("MKV"),
                                 QStringLiteral("412.6 MB"), 432642457, QStringLiteral("01:24"), true));
        list.append(makeDemoClip(QStringLiteral("capture-clip-h264.mp4"), QStringLiteral("MP4"),
                                 QStringLiteral("128.4 MB"), 134637158, QStringLiteral("00:26"), false));
    }
    m_recordings = list;
}

void AppController::openRecordingsFolder()
{
    if (!QDir().mkpath(m_outputFolder)) {
        emit messageRequested(QStringLiteral("The recordings folder could not be created."),
                              QStringLiteral("error"));
        return;
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(m_outputFolder))) {
        emit messageRequested(QStringLiteral("Could not open %1").arg(m_outputFolder),
                              QStringLiteral("warning"));
    }
}

void AppController::playRecording(int index)
{
    if (index < 0 || index >= m_recordings.size())
        return;
    const QVariantMap entry = m_recordings.at(index).toMap();
    if (entry.value(QStringLiteral("demo")).toBool()) {
        emit messageRequested(QStringLiteral("Demo recording item — real playback activates with recorded files."),
                              QStringLiteral("info"));
        return;
    }
    const QString path = entry.value(QStringLiteral("path")).toString();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        emit messageRequested(QStringLiteral("No application could open %1")
                                  .arg(entry.value(QStringLiteral("name")).toString()),
                              QStringLiteral("warning"));
    }
}

void AppController::revealRecording(int index)
{
    if (index < 0 || index >= m_recordings.size())
        return;
    const QVariantMap entry = m_recordings.at(index).toMap();
    if (entry.value(QStringLiteral("demo")).toBool()) {
        emit messageRequested(QStringLiteral("Demo recording item — no backing file on disk."),
                              QStringLiteral("info"));
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(entry.value(QStringLiteral("folder")).toString()));
}

void AppController::remuxRecording(int index)
{
    if (index < 0 || index >= m_recordings.size())
        return;
    const QVariantMap entry = m_recordings.at(index).toMap();
    if (!entry.value(QStringLiteral("remuxAvailable")).toBool()) {
        emit messageRequested(QStringLiteral("This file is already MP4."),
                              QStringLiteral("info"));
        return;
    }
    if (entry.value(QStringLiteral("demo")).toBool()) {
        emit messageRequested(QStringLiteral("Demo MKV -> MP4 remux simulated."),
                              QStringLiteral("success"));
        return;
    }
    const QString path = entry.value(QStringLiteral("path")).toString();
    emit remuxRequested(path);
    if (m_engine)
        return;
    emit messageRequested(
        QStringLiteral("Remux queued — %1 (MKV → MP4).")
            .arg(entry.value(QStringLiteral("name")).toString()),
        QStringLiteral("info"));
}

void AppController::trashRecording(const QString &listedPath)
{
    // Resolve the confirmed path again in case the library refreshed while
    // the dialog was open. A row index can now identify a different clip.
    for (qsizetype i = 0; i < m_recordings.size(); ++i) {
        const auto entry = m_recordings.at(i).toMap();
        if (entry.value(QStringLiteral("path")).toString() != listedPath)
            continue;
        if (entry.value(QStringLiteral("demo")).toBool()) {
            m_recordings.removeAt(i);
            emit recordingsChanged();
        } else {
            emit trashRecordingRequested(listedPath);
        }
        return;
    }
    emit messageRequested(QStringLiteral("This recording is no longer in the library."),
                          QStringLiteral("warning"));
}

// ── Diagnostics ─────────────────────────────────────────────────────────────

void AppController::refreshDiagnostics()
{
    if (m_engine) {
        emit diagnosticRefreshRequested();
        return;
    }

    buildDiagnostics();
    emit diagnosticsChanged();
    emit messageRequested(QStringLiteral("Diagnostics snapshot refreshed."),
                          QStringLiteral("info"));
}

void AppController::readAuthCounters()
{
    if (m_engine) {
        emit authCounterReadRequested();
        return;
    }

    // Read-only diagnostics by contract.  This never opens a write path and
    // never consumes an authentication attempt; capture continues regardless.
    ++m_authReadCount;
    m_authCountersRead = true;
    m_lastAuthRead = QDateTime::currentDateTime();

    buildAuthCounters();
    m_authCounterStatus = QStringLiteral("%1 read(s)").arg(m_authReadCount);

    emit authCountersChanged();
    emit messageRequested(
        QStringLiteral("AT88SC counters read."),
        QStringLiteral("success"));
}

void AppController::exportSanitizedReport()
{
    if (m_engine) {
        emit diagnosticExportRequested();
        return;
    }

    QJsonObject root = diagnosticsReportHeader();
    QJsonObject device;
    device.insert(QStringLiteral("name"), m_activeDeviceName);
    device.insert(QStringLiteral("ready"), m_deviceReady);
    device.insert(QStringLiteral("resolution"), m_resolutionText);
    device.insert(QStringLiteral("frameRate"), m_frameRateText);
    device.insert(QStringLiteral("pixelFormat"), m_pixelFormatText);
    device.insert(QStringLiteral("colorSpace"), m_colorSpaceText);
    root.insert(QStringLiteral("device"), device);

    QJsonArray sections;
    for (const QVariant &sectionValue : m_diagnostics) {
        const QVariantMap section = sectionValue.toMap();
        QJsonObject sectionObject;
        sectionObject.insert(QStringLiteral("title"),
                             section.value(QStringLiteral("title")).toString());
        QJsonArray rows;
        for (const QVariant &rowValue : section.value(QStringLiteral("rows")).toList()) {
            const QVariantMap row = rowValue.toMap();
            QJsonObject rowObject;
            rowObject.insert(QStringLiteral("label"),
                             row.value(QStringLiteral("label")).toString());
            rowObject.insert(QStringLiteral("value"),
                             row.value(QStringLiteral("value")).toString());
            rows.append(rowObject);
        }
        sectionObject.insert(QStringLiteral("rows"), rows);
        sections.append(sectionObject);
    }
    root.insert(QStringLiteral("diagnostics"), sections);

    QJsonObject auth;
    auth.insert(QStringLiteral("readOnly"), true);
    auth.insert(QStringLiteral("status"), m_authCounterStatus);
    auth.insert(QStringLiteral("readsThisSession"), m_authReadCount);
    QJsonArray counters;
    for (const QVariant &counterValue : m_authCounters) {
        const QVariantMap counter = counterValue.toMap();
        QJsonObject counterObject;
        counterObject.insert(QStringLiteral("label"),
                             counter.value(QStringLiteral("label")).toString());
        counterObject.insert(QStringLiteral("value"),
                             counter.value(QStringLiteral("value")).toString());
        counters.append(counterObject);
    }
    auth.insert(QStringLiteral("counters"), counters);
    root.insert(QStringLiteral("authentication"), auth);

    writeDiagnosticsReport(root);
}

QJsonObject AppController::diagnosticsReportHeader() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schema"), QStringLiteral("rejected.diagnostics.v1"));
    root.insert(QStringLiteral("application"), QStringLiteral("RE:jected"));
    root.insert(QStringLiteral("version"), m_version);
    root.insert(QStringLiteral("releaseChannel"), m_releaseChannel);
    root.insert(QStringLiteral("exportedAt"),
                QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    root.insert(QStringLiteral("platform"), QSysInfo::prettyProductName());
    root.insert(QStringLiteral("sanitized"), true);
    return root;
}

void AppController::writeLiveDiagnosticsReport(const QJsonObject &snapshot)
{
    QJsonObject report = diagnosticsReportHeader();
    report.insert(QStringLiteral("capture"), snapshot);
    writeDiagnosticsReport(report);
}

void AppController::writeDiagnosticsReport(const QJsonObject &report)
{
    if (!QDir().mkpath(m_outputFolder)) {
        emit messageRequested(QStringLiteral("Could not create the output folder."),
                              QStringLiteral("error"));
        return;
    }

    const QString name = QStringLiteral("rejected-diagnostics-%1.json")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    const QString path = m_outputFolder + QLatin1Char('/') + name;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit messageRequested(QStringLiteral("Could not write the diagnostics report."),
                              QStringLiteral("error"));
        return;
    }
    file.write(QJsonDocument(report).toJson(QJsonDocument::Indented));
    file.close();

    // The report intentionally contains no absolute paths, serial numbers or
    // usernames — only the sanitized values shown in Diagnostics.
    emit messageRequested(QStringLiteral("Sanitized report exported — %1").arg(name),
                          QStringLiteral("success"));
}

void AppController::buildDevices()
{
    auto makeDevice = [](const QString &name, const QString &model, const QString &vidpid,
                         const QString &backend, const QString &backendTag,
                         const QString &productIcon, bool present, const QString &status) {
        QVariantMap device;
        device.insert(QStringLiteral("name"), name);
        device.insert(QStringLiteral("model"), model);
        device.insert(QStringLiteral("vidpid"), vidpid);
        device.insert(QStringLiteral("subtitle"),
                      vidpid == QStringLiteral("—") ? model : QStringLiteral("%1 · %2").arg(model, vidpid));
        device.insert(QStringLiteral("backend"), backend);
        device.insert(QStringLiteral("backendTag"), backendTag);
        device.insert(QStringLiteral("productIcon"), productIcon);
        device.insert(QStringLiteral("present"), present);
        device.insert(QStringLiteral("status"), status);
        return device;
    };

    m_devices = {
        makeDevice(QStringLiteral("ExtremeCap U3"), QStringLiteral("CV710"),
                   QStringLiteral("07CA:0710"), QStringLiteral("native"),
                   QStringLiteral("Kernel V4L2 · Direct USB fallback"), QStringLiteral("product-cv710"), true,
                   QStringLiteral("Connected")),
        makeDevice(QStringLiteral("Live Gamer Extreme"), QStringLiteral("GC550"),
                   QStringLiteral("07CA:4710"), QStringLiteral("avermedia-lgx"),
                   QStringLiteral("Direct USB"), QStringLiteral("product-gc550"), false,
                   QStringLiteral("Research / unverified")),
        makeDevice(QStringLiteral("Live Gamer Extreme 2"), QStringLiteral("GC551"),
                   QStringLiteral("07CA:0551"), QStringLiteral("avermedia-lgx"),
                   QStringLiteral("Direct USB"), QStringLiteral("product-gc551"), false,
                   QStringLiteral("Research / unverified")),
        makeDevice(QStringLiteral("Live Gamer Portable"), QStringLiteral("C875"),
                   QStringLiteral("07CA:C875"), QStringLiteral("avermedia-lgx"),
                   QStringLiteral("Research"), QStringLiteral("product-gc550"), false,
                   QStringLiteral("Research only")),
        makeDevice(QStringLiteral("Live Gamer Portable Lite"), QStringLiteral("GL310"),
                   QStringLiteral("07CA:C835"), QStringLiteral("avermedia-lgx"),
                   QStringLiteral("Research"), QStringLiteral("product-gc550"), false,
                   QStringLiteral("Research only")),
        makeDevice(QStringLiteral("Elgato Game Capture HD"), QStringLiteral("GCHD"),
                   QStringLiteral("0FD9:0044"), QStringLiteral("elgato-research"),
                   QStringLiteral("Research"), QStringLiteral("product-elgato-box"), false,
                   QStringLiteral("Research only")),
        makeDevice(QStringLiteral("Elgato HD60"), QStringLiteral("HD60"),
                   QStringLiteral("0FD9:005C"), QStringLiteral("elgato-research"),
                   QStringLiteral("Research"), QStringLiteral("product-elgato-box"), false,
                   QStringLiteral("Research only")),
        makeDevice(QStringLiteral("Elgato HD60 S"), QStringLiteral("HD60 S"),
                   QStringLiteral("0FD9:004F"), QStringLiteral("elgato-research"),
                   QStringLiteral("Research"), QStringLiteral("product-elgato-box"), false,
                   QStringLiteral("Research only")),
    };
}

void AppController::buildCompatibility()
{
    auto row = [](const QString &device, const QString &model, const QString &priority,
                  const QString &backend, const QString &windows, const QString &macos,
                  const QString &linux, const QString &note) {
        QVariantMap entry;
        entry.insert(QStringLiteral("device"), device);
        entry.insert(QStringLiteral("model"), model);
        entry.insert(QStringLiteral("priority"), priority);
        entry.insert(QStringLiteral("backend"), backend);
        entry.insert(QStringLiteral("windows"), windows);
        entry.insert(QStringLiteral("macos"), macos);
        entry.insert(QStringLiteral("linux"), linux);
        entry.insert(QStringLiteral("note"), note);
        return entry;
    };

    m_compatibility = {
        row(QStringLiteral("ExtremeCap U3"), QStringLiteral("CV710"), QStringLiteral("P0"),
            QStringLiteral("native"), QStringLiteral("Experimental"),
            QStringLiteral("Experimental"), QStringLiteral("Tested"),
            QStringLiteral("Kernel V4L2 + AT88-free Direct USB.")),
        row(QStringLiteral("Live Gamer Extreme"), QStringLiteral("GC550"), QStringLiteral("P1"),
            QStringLiteral("avermedia-lgx"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Uncompressed LGX USB 3.0 protocol (07CA:4710 / 0550).")),
        row(QStringLiteral("Live Gamer Extreme 2"), QStringLiteral("GC551"), QStringLiteral("P1"),
            QStringLiteral("avermedia-lgx"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Uncompressed LGX2 USB 3.1 protocol (07CA:0551).")),
        row(QStringLiteral("Live Gamer Portable"), QStringLiteral("C875"), QStringLiteral("Research"),
            QStringLiteral("avermedia-lgx"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Proprietary USB H.264 stream (07CA:C875 / 0875).")),
        row(QStringLiteral("Live Gamer Portable Lite"), QStringLiteral("GL310"), QStringLiteral("Research"),
            QStringLiteral("avermedia-lgx"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Proprietary USB H.264 stream (07CA:C835).")),
        row(QStringLiteral("Elgato Game Capture HD"), QStringLiteral("GCHD"), QStringLiteral("Research"),
            QStringLiteral("elgato-research"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Proprietary USB H.264 stream (0FD9:0044 / 004E / 0051 / 005D).")),
        row(QStringLiteral("Elgato HD60"), QStringLiteral("HD60"), QStringLiteral("Research"),
            QStringLiteral("elgato-research"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Proprietary USB H.264 stream (0FD9:005C).")),
        row(QStringLiteral("Elgato HD60 S"), QStringLiteral("HD60 S"), QStringLiteral("Research"),
            QStringLiteral("elgato-research"), QStringLiteral("Research"),
            QStringLiteral("Research"), QStringLiteral("Research"),
            QStringLiteral("Proprietary USB 3.0 uncompressed stream (0FD9:004F / 0055 / 005E).")),
    };
}

void AppController::buildDiagnostics()
{
    const QString yes = QStringLiteral("—");
    const QString deviceName = m_activeDeviceName.isEmpty()
        ? QStringLiteral("No device") : m_activeDeviceName;
    const QVariantMap currentDevice = m_devices.value(m_currentDeviceIndex).toMap();
    const QString vidpid = m_deviceReady
        ? currentDevice.value(QStringLiteral("vidpid"), QStringLiteral("—")).toString()
        : yes;
    const QString initStatus = m_deviceReady
        ? QStringLiteral("Complete · audited read-only") : QStringLiteral("Idle");
    const QString auth = m_authCountersRead
        ? QStringLiteral("Read-only · %1 read(s)").arg(m_authReadCount)
        : QStringLiteral("Not queried · read-only");

    QVariantList usbRows = {
        diagnosticRow(QStringLiteral("Device"), deviceName),
        diagnosticRow(QStringLiteral("USB VID:PID"), vidpid,
                      m_deviceReady ? QStringLiteral("default") : QStringLiteral("muted")),
        diagnosticRow(QStringLiteral("USB speed"), m_usbStatusText,
                      m_deviceReady ? QStringLiteral("success") : QStringLiteral("muted")),
        diagnosticRow(QStringLiteral("Hardware revision"),
                      m_deviceReady ? QStringLiteral("REV 01") : yes),
        diagnosticRow(QStringLiteral("Firmware revision"),
                      m_deviceReady ? QStringLiteral("1.0.4") : yes),
        diagnosticRow(QStringLiteral("Initialization"), initStatus,
                      m_deviceReady ? QStringLiteral("success") : QStringLiteral("muted")),
    };

    QVariantList videoRows = {
        diagnosticRow(QStringLiteral("HDMI mode"),
                      m_deviceReady ? QStringLiteral("1080p60") : yes),
        diagnosticRow(QStringLiteral("Color format"),
                      m_deviceReady ? QStringLiteral("YUY2 · SDR") : yes),
        diagnosticRow(QStringLiteral("Delivered FPS"), m_frameRateText,
                      m_deviceReady ? QStringLiteral("success") : QStringLiteral("muted")),
        diagnosticRow(QStringLiteral("Dropped frames"), QString::number(m_droppedFrames),
                      m_droppedFrames == 0 ? QStringLiteral("success") : QStringLiteral("warning")),
        diagnosticRow(QStringLiteral("Buffer overruns"), QStringLiteral("0"),
                      QStringLiteral("success")),
        diagnosticRow(QStringLiteral("Preview route"),
                      QStringLiteral("%1 · %2").arg(m_previewScale, m_hardwareAccelText)),
    };

    QVariantList audioRows = {
        diagnosticRow(QStringLiteral("Sample rate"),
                      m_deviceReady ? QStringLiteral("48 kHz") : yes),
        diagnosticRow(QStringLiteral("Audio format"),
                      m_deviceReady ? QStringLiteral("PCM S16LE · 2 ch") : yes),
        diagnosticRow(QStringLiteral("Audio level"),
                      QStringLiteral("%1 / %2 dB")
                          .arg(m_audioLevelLeft, 0, 'f', 0)
                          .arg(m_audioLevelRight, 0, 'f', 0)),
        diagnosticRow(QStringLiteral("Monitor"),
                      m_audioMuted ? QStringLiteral("Muted")
                                   : QStringLiteral("%1%").arg(qRound(m_monitorVolume * 100))),
        diagnosticRow(QStringLiteral("A/V sync"), QStringLiteral("Locked · 0 ms")),
    };

    QVariantList runtimeRows = {
        diagnosticRow(QStringLiteral("Backend"),
                      m_deviceReady ? QStringLiteral("avermedia-lgx") : QStringLiteral("—")),
        diagnosticRow(QStringLiteral("USB transfer errors"), QStringLiteral("0"),
                      QStringLiteral("success")),
        diagnosticRow(QStringLiteral("Resync events"), QStringLiteral("0"),
                      QStringLiteral("success")),
        diagnosticRow(QStringLiteral("AT88SC counters"), auth,
                      m_authCountersRead ? QStringLiteral("success") : QStringLiteral("muted")),
        diagnosticRow(QStringLiteral("Capture engine"),
                      m_engine ? QStringLiteral("Attached") : QStringLiteral("UI preview mode")),
    };

    m_diagnostics = {
        diagnosticSection(QStringLiteral("USB transport"), QStringLiteral("devices"), usbRows),
        diagnosticSection(QStringLiteral("Video pipeline"), QStringLiteral("capture"), videoRows),
        diagnosticSection(QStringLiteral("Audio"), QStringLiteral("volume"), audioRows),
        diagnosticSection(QStringLiteral("Runtime & safety"), QStringLiteral("shield"), runtimeRows),
    };
}

void AppController::buildAuthCounters()
{
    const QString lastRead = m_lastAuthRead.isValid()
        ? m_lastAuthRead.toString(QStringLiteral("HH:mm:ss"))
        : QStringLiteral("Never");

    auto counter = [](const QString &label, const QString &value, const QString &tone) {
        QVariantMap item;
        item.insert(QStringLiteral("label"), label);
        item.insert(QStringLiteral("value"), value);
        item.insert(QStringLiteral("tone"), tone);
        return item;
    };

    m_authCounters = {
        counter(QStringLiteral("AT88SC config zone"), QStringLiteral("Readable"),
                QStringLiteral("success")),
        counter(QStringLiteral("Counter reads"), QString::number(m_authReadCount),
                QStringLiteral("default")),
        counter(QStringLiteral("Authentication attempts consumed"), QStringLiteral("0"),
                QStringLiteral("success")),
        counter(QStringLiteral("Write / erase operations"), QStringLiteral("0"),
                QStringLiteral("success")),
        counter(QStringLiteral("Last read"), lastRead, QStringLiteral("muted")),
        counter(QStringLiteral("Raw counter image"), QStringLiteral("Not retained"),
                QStringLiteral("muted")),
    };

    if (m_authCounterStatus.isEmpty()) {
        m_authCounterStatus = QStringLiteral("Not queried");
    }
}

// ── Preferences ─────────────────────────────────────────────────────────────

void AppController::setThemeDark(bool dark)
{
    if (m_themeDark == dark)
        return;
    m_themeDark = dark;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("appearance/dark"), m_themeDark);
    emit themeDarkChanged();
}

void AppController::setAnimationsEnabled(bool enabled)
{
    if (m_animationsEnabled == enabled)
        return;
    m_animationsEnabled = enabled;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("appearance/animations"), m_animationsEnabled);
    emit animationsEnabledChanged();
}

void AppController::setDemoMode(bool enabled)
{
    if (m_demoMode == enabled)
        return;
    m_demoMode = enabled;
    emit demoModeChanged();

    if (!m_engine) {
        rebuildRecordings();
        emit recordingsChanged();
        if (enabled && !m_devices.isEmpty()) {
            const int target = m_currentDeviceIndex >= 0 && m_currentDeviceIndex < m_devices.size()
                ? m_currentDeviceIndex : 0;
            selectDevice(target);
        } else {
            updateDemoTimerState();
        }
    }
    emit messageRequested(
        enabled ? QStringLiteral("UI demo mode enabled — synthetic 1080p60 feed & sample hardware active.")
                : QStringLiteral("UI demo mode disabled — returning to live hardware."),
        QStringLiteral("info"));
}

void AppController::updateDemoTimerState()
{
    if (!m_demoTimer)
        return;
    const bool shouldRun = m_demoMode && !m_engine && m_deviceReady && m_signalLive;
    if (shouldRun) {
        if (!m_demoTimer->isActive()) {
            tickDemoFeed();
            m_demoTimer->start();
        }
    } else {
        m_demoTimer->stop();
        if (!m_engine && m_hasVideoFrames) {
            pushVideoFrame({});
            pushAudioLevels(kMinDb, kMinDb);
        }
    }
}

void AppController::tickDemoFeed()
{
    if (!m_demoMode || m_engine)
        return;

    constexpr int w = 960;
    constexpr int h = 540;
    static const QImage backdrop = [] {
        QImage img(w, h, QImage::Format_RGBA8888);
        img.fill(QColor(21, 21, 27));
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);

        // A reference grid, registration circle, colour bars, grayscale ramp
        // and line pairs make scaling or cropping visible in the demo output.
        p.setPen(QPen(QColor(55, 55, 65), 1));
        for (int x = 0; x < w; x += 30)
            p.drawLine(x, 0, x, h);
        for (int y = 0; y < h; y += 30)
            p.drawLine(0, y, w, y);
        p.setPen(QPen(QColor(125, 124, 140), 1));
        p.drawRect(QRect(30, 30, w - 60, h - 60));
        for (const int x : {90, w - 90}) {
            for (const int y : {90, h - 90}) {
                p.drawLine(x - 12, y, x + 12, y);
                p.drawLine(x, y - 12, x, y + 12);
                p.drawEllipse(QPoint(x, y), 7, 7);
            }
        }

        const QRect chart(180, 90, 600, 360);
        p.fillRect(chart, QColor(35, 35, 43));
        constexpr std::array<QRgb, 7> bars{
            0xffe9e9eb, 0xffe4ca78, 0xff75c6cc, 0xff83b995,
            0xffb18ec8, 0xffdc7b80, 0xff737eca
        };
        for (int i = 0; i < static_cast<int>(bars.size()); ++i) {
            const int left = i * chart.width() / 7;
            const int right = (i + 1) * chart.width() / 7;
            p.fillRect(chart.left() + left, 122, right - left, 112, QColor::fromRgb(bars[i]));
        }

        for (int i = 0; i < 12; ++i) {
            const int gray = 18 + i * 20;
            p.fillRect(180 + i * 50, 312, 50, 38, QColor(gray, gray, gray));
        }
        p.fillRect(180, 350, 600, 64, QColor(215, 215, 218));
        for (int band = 0; band < 5; ++band) {
            const int thickness = 1 << band;
            for (int x = 0; x < 120; x += 2 * thickness)
                p.fillRect(180 + band * 120 + x, 350, std::min(thickness, 120 - x), 64,
                           QColor(30, 30, 36));
        }

        p.setPen(QPen(QColor(233, 233, 235, 155), 1.5));
        p.drawEllipse(QPoint(w / 2, h / 2), 200, 200);
        p.fillRect(180, 234, 600, 78, QColor(16, 15, 15));
        p.setPen(QColor(233, 233, 235));
        p.setFont(QFont(QStringLiteral("Inter"), 26, QFont::Bold));
        p.drawText(QRect(180, 234, 600, 78), Qt::AlignCenter, QStringLiteral("RE:jected"));
        p.setFont(QFont(QStringLiteral("JetBrains Mono"), 10));
        p.setPen(QColor(200, 199, 210));
        p.drawText(QRect(192, 90, 576, 32), Qt::AlignVCenter, QStringLiteral("DEMO INPUT"));
        p.drawText(QRect(192, 90, 576, 32), Qt::AlignRight | Qt::AlignVCenter,
                   QStringLiteral("16:9"));
        return img;
    }();

    QImage canvas = backdrop.copy();
    {
        QPainter p(&canvas);
        p.setRenderHint(QPainter::Antialiasing, true);
        // A moving cursor makes frame delivery visible even on a silent input.
        p.fillRect(192, 429, 576, 3, QColor(82, 81, 94));
        const int cursor = 192 + (m_demoTick * 6) % 560;
        p.fillRect(cursor, 425, 16, 11, QColor(255, 69, 69));
    }

    QVideoFrame frame(QVideoFrameFormat(QSize(w, h), QVideoFrameFormat::Format_RGBA8888));
    if (frame.map(QVideoFrame::WriteOnly)) {
        const int dstStride = frame.bytesPerLine(0);
        const int rowBytes = w * 4;
        for (int y = 0; y < h; ++y)
            std::memcpy(frame.bits(0) + y * dstStride, canvas.constScanLine(y), static_cast<std::size_t>(rowBytes));
        frame.unmap();
        pushVideoFrame(frame);
    }

    const double phase = static_cast<double>(m_demoTick) * 0.12;
    const double leftDb = -16.0 + 9.0 * std::sin(phase) + 2.5 * std::cos(phase * 2.3);
    const double rightDb = -16.5 + 8.5 * std::sin(phase + 0.7) + 2.5 * std::cos(phase * 1.9);
    pushAudioLevels(leftDb, rightDb);
    ++m_demoTick;
}

void AppController::setPreviewScale(const QString &scale)
{
    QString normalized = scale.trimmed();
    if (normalized == QStringLiteral("Half"))
        normalized = QStringLiteral("540p");
    else if (normalized == QStringLiteral("Quarter"))
        normalized = QStringLiteral("360p");

    if (normalized != QStringLiteral("Fit") && normalized != QStringLiteral("Native")
        && normalized != QStringLiteral("720p") && normalized != QStringLiteral("540p")
        && normalized != QStringLiteral("360p")) {
        return;
    }
    if (m_previewScale == normalized)
        return;
    m_previewScale = normalized;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("preview/scale"), m_previewScale);
    emit previewScaleChanged();
}

void AppController::setPreviewTargetSize(int width, int height)
{
    const QSize clamped(std::max(0, width), std::max(0, height));
    if (m_previewTargetSize == clamped)
        return;
    m_previewTargetSize = clamped;
    emit previewTargetSizeChanged();
}

void AppController::setCv710Transport(const QString &mode)
{
    const QString normalized = mode.trimmed();
    if (normalized != QStringLiteral("Auto (V4L2 first)")
        && normalized != QStringLiteral("Kernel V4L2")
        && normalized != QStringLiteral("Direct USB")) {
        return;
    }
    if (m_cv710Transport == normalized)
        return;
    m_cv710Transport = normalized;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("capture/cv710Transport"), m_cv710Transport);
    emit cv710TransportChanged();
}

void AppController::setRecordingContainer(const QString &container)
{
    const QString normalized = container.trimmed().toUpper();
    if (normalized != QStringLiteral("MKV") && normalized != QStringLiteral("MP4"))
        return;
    if (m_recordingContainer == normalized)
        return;
    m_recordingContainer = normalized;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/container"), m_recordingContainer);
    emit recordingContainerChanged();
}

void AppController::setEncoder(const QString &encoder)
{
    const QString normalized = encoder.trimmed();
    if (normalized != QStringLiteral("Auto") && normalized != QStringLiteral("Hardware")
        && normalized != QStringLiteral("Software")) {
        return;
    }
    if (m_encoder == normalized)
        return;
    m_encoder = normalized;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/encoder"), m_encoder);
    emit encoderChanged();
}

void AppController::setVideoCodec(const QString &codec)
{
    if (m_videoCodec == codec || (codec != QStringLiteral("H.264") && codec != QStringLiteral("HEVC")))
        return;

    m_videoCodec = codec;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/codec"), m_videoCodec);
    emit videoCodecChanged();
}

void AppController::setBitrateKbps(int kbps)
{
    const int clamped = std::clamp(kbps, 2000, 80000);
    if (m_bitrateKbps == clamped)
        return;
    m_bitrateKbps = clamped;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/bitrateKbps"), m_bitrateKbps);
    emit bitrateKbpsChanged();
}

void AppController::setOutputFolder(const QString &folder)
{
    QString path = folder.trimmed();
    if (path.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive))
        path = QUrl(path).toLocalFile();
    if (path.isEmpty())
        return;
    path = QDir::cleanPath(path);
    if (m_outputFolder == path)
        return;
    m_outputFolder = path;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/outputFolder"), m_outputFolder);
    emit outputFolderChanged();
    refreshRecordings();
}

void AppController::setCrashResistant(bool enabled)
{
    if (m_crashResistant == enabled)
        return;
    m_crashResistant = enabled;
    if (m_crashResistant && m_recordingContainer == QStringLiteral("MP4"))
        setRecordingContainer(QStringLiteral("MKV"));
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/crashResistant"), m_crashResistant);
    emit crashResistantChanged();
}

void AppController::setAutoRemux(bool enabled)
{
    if (m_autoRemux == enabled)
        return;
    m_autoRemux = enabled;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("recording/autoRemux"), m_autoRemux);
    emit autoRemuxChanged();
}

void AppController::installWindowsDriver()
{
    if (m_engine) {
        emit windowsDriverInstallRequested();
        return;
    }
#ifdef Q_OS_WIN
    emit windowsDriverInstallRequested();
#else
    emit messageRequested(
        QStringLiteral("WinUSB driver setup is Windows-only. On Linux, V4L2 or libusb works directly."),
        QStringLiteral("info"));
#endif
}

void AppController::setVirtualCamEnabled(bool enabled)
{
    if (m_virtualCamEnabled == enabled)
        return;
    m_virtualCamEnabled = enabled;
    QSettings settings = appSettings();
    settings.setValue(QStringLiteral("virtualCam/enabled"), m_virtualCamEnabled);
    emit virtualCamEnabledChanged();
}

void AppController::installVirtualCamera()
{
#ifdef Q_OS_WIN
    emit virtualCamInstallRequested();
#else
    emit messageRequested(
        QStringLiteral("DirectShow virtual camera registration is Windows-only."),
        QStringLiteral("info"));
#endif
}

void AppController::uninstallVirtualCamera()
{
#ifdef Q_OS_WIN
    emit virtualCamUninstallRequested();
#else
    emit messageRequested(
        QStringLiteral("DirectShow virtual camera registration is Windows-only."),
        QStringLiteral("info"));
#endif
}

void AppController::restoreDefaults()
{
    setThemeDark(true);
    setAnimationsEnabled(true);
    setPreviewScale(QStringLiteral("Fit"));
    setCv710Transport(QStringLiteral("Auto (V4L2 first)"));
    setRecordingContainer(QStringLiteral("MKV"));
    setEncoder(QStringLiteral("Auto"));
    setVideoCodec(QStringLiteral("H.264"));
    setBitrateKbps(40000);
    setOutputFolder(defaultOutputFolder());
    setCrashResistant(true);
    setAutoRemux(true);
    setVirtualCamEnabled(false);
    setStreamUrl(QStringLiteral("rtmp://live.twitch.tv/app/"));
    setStreamBitrateKbps(6000);
    emit messageRequested(QStringLiteral("Defaults restored."),
                          QStringLiteral("info"));
}

// ── Utilities ───────────────────────────────────────────────────────────────

void AppController::openUrl(const QString &url)
{
    const QUrl target(url);
    if (target.scheme() != QStringLiteral("https")
        && target.scheme() != QStringLiteral("http")) {
        emit messageRequested(QStringLiteral("Blocked a non-web link."),
                              QStringLiteral("warning"));
        return;
    }
    if (!QDesktopServices::openUrl(target)) {
        emit messageRequested(QStringLiteral("The system could not open the link."),
                              QStringLiteral("warning"));
    }
}

void AppController::copyToClipboard(const QString &text)
{
    if (QClipboard *clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(text);
        emit messageRequested(QStringLiteral("Copied to clipboard."),
                              QStringLiteral("success"));
    }
}

// ── Setup helpers ───────────────────────────────────────────────────────────

void AppController::loadSettings()
{
    QSettings settings = appSettings();

    m_themeDark = settings.value(QStringLiteral("appearance/dark"), true).toBool();
    m_animationsEnabled = settings.value(QStringLiteral("appearance/animations"), true).toBool();
    m_previewScale = settings.value(QStringLiteral("preview/scale"), QStringLiteral("Fit")).toString();
    if (m_previewScale == QStringLiteral("Half"))
        m_previewScale = QStringLiteral("540p");
    else if (m_previewScale == QStringLiteral("Quarter"))
        m_previewScale = QStringLiteral("360p");
    if (m_previewScale != QStringLiteral("Fit") && m_previewScale != QStringLiteral("Native")
        && m_previewScale != QStringLiteral("720p") && m_previewScale != QStringLiteral("540p")
        && m_previewScale != QStringLiteral("360p")) {
        m_previewScale = QStringLiteral("Fit");
    }
    m_cv710Transport = settings.value(QStringLiteral("capture/cv710Transport"),
                                      QStringLiteral("Auto (V4L2 first)")).toString();
    if (m_cv710Transport != QStringLiteral("Auto (V4L2 first)")
        && m_cv710Transport != QStringLiteral("Kernel V4L2")
        && m_cv710Transport != QStringLiteral("Direct USB")) {
        m_cv710Transport = QStringLiteral("Auto (V4L2 first)");
    }
    m_monitorVolume = std::clamp(
        settings.value(QStringLiteral("audio/monitorVolume"), 0.72).toDouble(), 0.0, 1.0);

    m_recordingContainer =
        settings.value(QStringLiteral("recording/container"), QStringLiteral("MKV"))
            .toString().toUpper();
    if (m_recordingContainer != QStringLiteral("MKV")
        && m_recordingContainer != QStringLiteral("MP4")) {
        m_recordingContainer = QStringLiteral("MKV");
    }

    m_encoder = settings.value(QStringLiteral("recording/encoder"),
                               QStringLiteral("Auto")).toString();
    if (m_encoder != QStringLiteral("Auto") && m_encoder != QStringLiteral("Hardware")
        && m_encoder != QStringLiteral("Software")) {
        m_encoder = QStringLiteral("Auto");
    }

    m_videoCodec = settings.value(QStringLiteral("recording/codec")).toString() == QStringLiteral("HEVC")
        ? QStringLiteral("HEVC") : QStringLiteral("H.264");

    m_bitrateKbps = std::clamp(
        settings.value(QStringLiteral("recording/bitrateKbps"), 40000).toInt(), 2000, 80000);
    m_crashResistant =
        settings.value(QStringLiteral("recording/crashResistant"), true).toBool();
    m_autoRemux = settings.value(QStringLiteral("recording/autoRemux"), true).toBool();
    m_virtualCamEnabled = settings.value(QStringLiteral("virtualCam/enabled"), false).toBool();

    m_outputFolder = settings.value(QStringLiteral("recording/outputFolder"),
                                    defaultOutputFolder()).toString();
    if (m_outputFolder.trimmed().isEmpty())
        m_outputFolder = defaultOutputFolder();

    m_streamUrl = settings.value(QStringLiteral("stream/url"),
                                 QStringLiteral("rtmp://live.twitch.tv/app/")).toString().trimmed();
    m_streamKey = settings.value(QStringLiteral("stream/key")).toString().trimmed();
    m_streamBitrateKbps = std::clamp(
        settings.value(QStringLiteral("stream/bitrateKbps"), 6000).toInt(), 1000, 20000);

    QString channel;
#ifdef REJECTED_CHANNEL
    channel = QString::fromUtf8(REJECTED_CHANNEL).trimmed().toUpper();
#endif
    if (channel.isEmpty())
        channel = qEnvironmentVariable("REJECTED_CHANNEL").trimmed().toUpper();
    if (channel == QStringLiteral("STABLE") || channel == QStringLiteral("DEV")
        || channel == QStringLiteral("INSIDER")) {
        m_releaseChannel = channel;
    } else {
        m_releaseChannel = QStringLiteral("INSIDER");
    }
}

QString AppController::defaultOutputFolder() const
{
    QString movies = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (movies.isEmpty())
        movies = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    if (movies.isEmpty())
        movies = QDir::homePath();
    return movies + QStringLiteral("/REjected");
}
