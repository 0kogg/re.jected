#pragma once

#include <QDateTime>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVideoFrame>
#include <QVideoSink>

#include <qqmlregistration.h>

class QJsonObject;

namespace rejected::core {
class CaptureEngine;
}

/**
 * AppController — the single QML-facing facade for RE:jected.
 *
 * Design notes
 * ------------
 * The UI is intentionally decoupled from `rejected_core`.  The application
 * layer may attach a `rejected::core::CaptureEngine*` through
 * `attachCaptureEngine()`; only an opaque forward declaration is needed here,
 * so `rejected_ui` never links against the core library and can be built and
 * exercised on its own.
 *
 * Video frames are handed to the UI through `pushVideoFrame()` (thread-safe,
 * queued onto the GUI thread) and presented by QML via the `QVideoSink`
 * exposed as a property.  Audio levels are delivered through
 * `pushAudioLevels()` in dBFS.  Neither path blocks the USB/capture thread.
 *
 * With no engine attached the controller runs in a deterministic presentation
 * mode so every screen can be designed, reviewed and tested independently.
 */
class AppController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    // ── Devices ────────────────────────────────────────────────────────────
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int currentDeviceIndex READ currentDeviceIndex NOTIFY currentDeviceIndexChanged)
    Q_PROPERTY(QString activeDeviceName READ activeDeviceName NOTIFY activeDeviceChanged)
    Q_PROPERTY(bool deviceReady READ deviceReady NOTIFY deviceStateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY deviceStateChanged)
    Q_PROPERTY(bool signalLive READ signalLive NOTIFY signalStateChanged)
    Q_PROPERTY(bool captureRunning READ captureRunning NOTIFY captureStateChanged)
    Q_PROPERTY(bool captureBusy READ captureBusy NOTIFY captureStateChanged)

    // ── Video ──────────────────────────────────────────────────────────────
    Q_PROPERTY(QVideoSink *videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
    Q_PROPERTY(bool hasVideoFrames READ hasVideoFrames NOTIFY videoStateChanged)
    Q_PROPERTY(QString resolutionText READ resolutionText NOTIFY signalFormatChanged)
    Q_PROPERTY(QString frameRateText READ frameRateText NOTIFY signalFormatChanged)
    Q_PROPERTY(QString pixelFormatText READ pixelFormatText NOTIFY signalFormatChanged)
    Q_PROPERTY(QString colorSpaceText READ colorSpaceText NOTIFY signalFormatChanged)
    Q_PROPERTY(int droppedFrames READ droppedFrames NOTIFY droppedFramesChanged)

    // ── Audio ──────────────────────────────────────────────────────────────
    Q_PROPERTY(double audioLevelLeft READ audioLevelLeft NOTIFY audioLevelsChanged)
    Q_PROPERTY(double audioLevelRight READ audioLevelRight NOTIFY audioLevelsChanged)
    Q_PROPERTY(int audioSampleRate READ audioSampleRate NOTIFY audioStateChanged)
    Q_PROPERTY(bool audioMuted READ audioMuted NOTIFY audioMutedChanged)
    Q_PROPERTY(double monitorVolume READ monitorVolume NOTIFY monitorVolumeChanged)

    // ── Recording & Live Streaming ──────────────────────────────────────────
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(QString recordingTime READ recordingTime NOTIFY recordingTimeChanged)
    Q_PROPERTY(QString recordingSpace READ recordingSpace NOTIFY recordingSpaceChanged)
    Q_PROPERTY(QVariantList recordings READ recordings NOTIFY recordingsChanged)
    Q_PROPERTY(int recordingCount READ recordingCount NOTIFY recordingsChanged)
    Q_PROPERTY(bool streaming READ streaming NOTIFY streamingChanged)
    Q_PROPERTY(QString streamTime READ streamTime NOTIFY streamTimeChanged)
    Q_PROPERTY(QString streamUrl READ streamUrl NOTIFY streamUrlChanged)
    Q_PROPERTY(QString streamKey READ streamKey NOTIFY streamKeyChanged)
    Q_PROPERTY(int streamBitrateKbps READ streamBitrateKbps NOTIFY streamBitrateKbpsChanged)

    // ── Preferences ────────────────────────────────────────────────────────
    Q_PROPERTY(bool themeDark READ themeDark NOTIFY themeDarkChanged)
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled NOTIFY animationsEnabledChanged)
    Q_PROPERTY(QString releaseChannel READ releaseChannel NOTIFY releaseChannelChanged)
    Q_PROPERTY(QString previewScale READ previewScale NOTIFY previewScaleChanged)
    Q_PROPERTY(QString cv710Transport READ cv710Transport NOTIFY cv710TransportChanged)
    Q_PROPERTY(QString hardwareAccelText READ hardwareAccelText NOTIFY hardwareAccelChanged)
    Q_PROPERTY(QString recordingContainer READ recordingContainer NOTIFY recordingContainerChanged)
    Q_PROPERTY(QString encoder READ encoder NOTIFY encoderChanged)
    Q_PROPERTY(QString videoCodec READ videoCodec NOTIFY videoCodecChanged)
    Q_PROPERTY(int bitrateKbps READ bitrateKbps NOTIFY bitrateKbpsChanged)
    Q_PROPERTY(QString outputFolder READ outputFolder NOTIFY outputFolderChanged)
    Q_PROPERTY(bool crashResistant READ crashResistant NOTIFY crashResistantChanged)
    Q_PROPERTY(bool autoRemux READ autoRemux NOTIFY autoRemuxChanged)
    Q_PROPERTY(bool windowsPlatform READ windowsPlatform CONSTANT)
    Q_PROPERTY(QString windowsDriverStatus READ windowsDriverStatus NOTIFY windowsDriverStatusChanged)
    Q_PROPERTY(bool virtualCamEnabled READ virtualCamEnabled NOTIFY virtualCamEnabledChanged)
    Q_PROPERTY(bool virtualCamRegistered READ virtualCamRegistered NOTIFY virtualCamStatusChanged)
    Q_PROPERTY(QString virtualCamStatus READ virtualCamStatus NOTIFY virtualCamStatusChanged)

    // ── Diagnostics ────────────────────────────────────────────────────────
    Q_PROPERTY(QVariantList diagnostics READ diagnostics NOTIFY diagnosticsChanged)
    Q_PROPERTY(QVariantList compatibility READ compatibility NOTIFY compatibilityChanged)
    Q_PROPERTY(QVariantList authCounters READ authCounters NOTIFY authCountersChanged)
    Q_PROPERTY(QString authCounterStatus READ authCounterStatus NOTIFY authCountersChanged)
    Q_PROPERTY(bool authCountersRead READ authCountersRead NOTIFY authCountersChanged)

    // ── Misc ───────────────────────────────────────────────────────────────
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString usbStatusText READ usbStatusText NOTIFY deviceStateChanged)
    Q_PROPERTY(QString usbThroughputText READ usbThroughputText NOTIFY deviceStateChanged)
    Q_PROPERTY(bool fullscreen READ fullscreen NOTIFY fullscreenChanged)
    Q_PROPERTY(bool demoMode READ demoMode NOTIFY demoModeChanged)
    Q_PROPERTY(bool coreAttached READ coreAttached NOTIFY coreAttachedChanged)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    QVariantList devices() const { return m_devices; }
    int currentDeviceIndex() const { return m_currentDeviceIndex; }
    QString activeDeviceName() const { return m_activeDeviceName; }
    bool deviceReady() const { return m_deviceReady; }
    QString statusText() const { return m_statusText; }
    bool signalLive() const { return m_signalLive; }
    bool captureRunning() const { return m_captureRunning; }
    bool captureBusy() const { return m_captureBusy; }

    QVideoSink *videoSink() const { return m_videoSink; }
    void setVideoSink(QVideoSink *sink);
    bool hasVideoFrames() const { return m_hasVideoFrames; }
    QString resolutionText() const { return m_resolutionText; }
    QString frameRateText() const { return m_frameRateText; }
    QString pixelFormatText() const { return m_pixelFormatText; }
    QString colorSpaceText() const { return m_colorSpaceText; }
    int droppedFrames() const { return m_droppedFrames; }

    double audioLevelLeft() const { return m_audioLevelLeft; }
    double audioLevelRight() const { return m_audioLevelRight; }
    int audioSampleRate() const { return m_audioSampleRate; }
    bool audioMuted() const { return m_audioMuted; }
    double monitorVolume() const { return m_monitorVolume; }

    bool recording() const { return m_recording; }
    QString recordingTime() const { return m_recordingTime; }
    QString recordingSpace() const { return m_recordingSpace; }
    QVariantList recordings() const { return m_recordings; }
    int recordingCount() const { return static_cast<int>(m_recordings.size()); }
    bool streaming() const { return m_streaming; }
    QString streamTime() const { return m_streamTime; }
    QString streamUrl() const { return m_streamUrl; }
    QString streamKey() const { return m_streamKey; }
    int streamBitrateKbps() const { return m_streamBitrateKbps; }

    bool themeDark() const { return m_themeDark; }
    bool animationsEnabled() const { return m_animationsEnabled; }
    QString releaseChannel() const { return m_releaseChannel; }
    QString previewScale() const { return m_previewScale; }
    QSize previewTargetSize() const { return m_previewTargetSize; }
    QString cv710Transport() const { return m_cv710Transport; }
    QString hardwareAccelText() const { return m_hardwareAccelText; }
    QString recordingContainer() const { return m_recordingContainer; }
    QString encoder() const { return m_encoder; }
    QString videoCodec() const { return m_videoCodec; }
    int bitrateKbps() const { return m_bitrateKbps; }
    QString outputFolder() const { return m_outputFolder; }
    bool crashResistant() const { return m_crashResistant; }
    bool autoRemux() const { return m_autoRemux; }
#ifdef Q_OS_WIN
    bool windowsPlatform() const { return true; }
#else
    bool windowsPlatform() const { return false; }
#endif
    QString windowsDriverStatus() const { return m_windowsDriverStatus; }
    bool virtualCamEnabled() const { return m_virtualCamEnabled; }
    bool virtualCamRegistered() const { return m_virtualCamRegistered; }
    QString virtualCamStatus() const { return m_virtualCamStatus; }

    QVariantList diagnostics() const { return m_diagnostics; }
    QVariantList compatibility() const { return m_compatibility; }
    QVariantList authCounters() const { return m_authCounters; }
    QString authCounterStatus() const { return m_authCounterStatus; }
    bool authCountersRead() const { return m_authCountersRead; }

    QString version() const { return m_version; }
    QString usbStatusText() const { return m_usbStatusText; }
    QString usbThroughputText() const { return m_usbThroughputText; }
    bool fullscreen() const { return m_fullscreen; }
    bool demoMode() const { return m_demoMode; }
    bool coreAttached() const { return m_engine != nullptr; }

    /**
     * Application-owned capture engine.  `AppController` never deletes it.
     * Defined out-of-line so no core header is required in this translation
     * unit; the pointer is only used as an opaque integration handle.
     */
    void attachCaptureEngine(rejected::core::CaptureEngine *engine);

    struct LiveStatus {
        bool ready{};
        bool signalLive{};
        QString status;
        QString usb;
        QString resolution;
        QString frameRate;
        QString pixelFormat;
        QString colorSpace;
        int sampleRate{};
        int droppedFrames{};
        bool running{};
        bool busy{};
        QString throughput;
    };

    void setLiveDevices(QVariantList devices, int selectedIndex);
    void setLiveStatus(const LiveStatus &status);
    void setLiveDiagnostics(QVariantList sections);
    void setLiveAuthCounters(QVariantList counters, const QString &status);
    void setLiveRecording(bool recording);
    void setLiveStreaming(bool streaming);
    void setRecordingSpace(qint64 bytes);
    void setHardwareAccelText(const QString &text);
    void setWindowsDriverStatus(const QString &status);
    void setVirtualCamStatus(bool registered, const QString &status);
    void writeLiveDiagnosticsReport(const QJsonObject &snapshot);

public slots:
    /** Thread-safe ingestion point used by the capture pipeline. */
    void pushVideoFrame(const QVideoFrame &frame);
    void pushAudioLevels(double leftDb, double rightDb);
    void setDroppedFrames(int count);

public:
    // ── Devices ────────────────────────────────────────────────────────────
    Q_INVOKABLE void selectDevice(int index);
    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void startCapture();
    Q_INVOKABLE void stopCapture();

    // ── Capture actions ────────────────────────────────────────────────────
    Q_INVOKABLE void startRecording();
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE void toggleRecording();
    Q_INVOKABLE void startStreaming();
    Q_INVOKABLE void stopStreaming();
    Q_INVOKABLE void toggleStreaming();
    Q_INVOKABLE void setStreamUrl(const QString &url);
    Q_INVOKABLE void setStreamKey(const QString &key);
    Q_INVOKABLE void setStreamBitrateKbps(int kbps);
    Q_INVOKABLE void takeScreenshot();

    // ── Audio ──────────────────────────────────────────────────────────────
    Q_INVOKABLE void setAudioMuted(bool muted);
    Q_INVOKABLE void toggleAudioMuted();
    Q_INVOKABLE void setMonitorVolume(double volume);

    // ── Preview ────────────────────────────────────────────────────────────
    Q_INVOKABLE void setFullscreen(bool fullscreen);
    Q_INVOKABLE void toggleFullscreen();

    // ── Recordings ─────────────────────────────────────────────────────────
    Q_INVOKABLE void refreshRecordings();
    Q_INVOKABLE void openRecordingsFolder();
    Q_INVOKABLE void playRecording(int index);
    Q_INVOKABLE void revealRecording(int index);
    Q_INVOKABLE void remuxRecording(int index);
    Q_INVOKABLE void trashRecording(const QString &listedPath);

    // ── Diagnostics ────────────────────────────────────────────────────────
    Q_INVOKABLE void refreshDiagnostics();
    Q_INVOKABLE void readAuthCounters();
    Q_INVOKABLE void exportSanitizedReport();

    // ── Preferences ────────────────────────────────────────────────────────
    Q_INVOKABLE void setThemeDark(bool dark);
    Q_INVOKABLE void setAnimationsEnabled(bool enabled);
    Q_INVOKABLE void setDemoMode(bool enabled);
    Q_INVOKABLE void setPreviewScale(const QString &scale);
    Q_INVOKABLE void setPreviewTargetSize(int width, int height);
    Q_INVOKABLE void setCv710Transport(const QString &mode);
    Q_INVOKABLE void setRecordingContainer(const QString &container);
    Q_INVOKABLE void setEncoder(const QString &encoder);
    Q_INVOKABLE void setVideoCodec(const QString &codec);
    Q_INVOKABLE void setBitrateKbps(int kbps);
    Q_INVOKABLE void setOutputFolder(const QString &folder);
    Q_INVOKABLE void setCrashResistant(bool enabled);
    Q_INVOKABLE void setAutoRemux(bool enabled);
    Q_INVOKABLE void installWindowsDriver();
    Q_INVOKABLE void setVirtualCamEnabled(bool enabled);
    Q_INVOKABLE void installVirtualCamera();
    Q_INVOKABLE void uninstallVirtualCamera();
    Q_INVOKABLE void restoreDefaults();

    // ── Utilities ──────────────────────────────────────────────────────────
    Q_INVOKABLE void openUrl(const QString &url);
    Q_INVOKABLE void copyToClipboard(const QString &text);

signals:
    void deviceSelectionRequested(int index);
    void deviceRefreshRequested();
    void captureStartRequested();
    void captureStopRequested();
    void recordingStartRequested();
    void recordingStopRequested();
    void streamingStartRequested();
    void streamingStopRequested();
    void diagnosticRefreshRequested();
    void diagnosticExportRequested();
    void authCounterReadRequested();

    void devicesChanged();
    void currentDeviceIndexChanged();
    void activeDeviceChanged();
    void deviceStateChanged();
    void signalStateChanged();
    void captureStateChanged();
    void signalFormatChanged();
    void videoSinkChanged();
    void videoStateChanged();
    void droppedFramesChanged();
    void audioLevelsChanged();
    void audioStateChanged();
    void audioMutedChanged();
    void monitorVolumeChanged();
    void recordingChanged();
    void recordingTimeChanged();
    void recordingSpaceChanged();
    void recordingsChanged();
    void streamingChanged();
    void streamTimeChanged();
    void streamUrlChanged();
    void streamKeyChanged();
    void streamBitrateKbpsChanged();
    void themeDarkChanged();
    void animationsEnabledChanged();
    void releaseChannelChanged();
    void previewScaleChanged();
    void previewTargetSizeChanged();
    void cv710TransportChanged();
    void hardwareAccelChanged();
    void recordingContainerChanged();
    void encoderChanged();
    void videoCodecChanged();
    void bitrateKbpsChanged();
    void outputFolderChanged();
    void crashResistantChanged();
    void autoRemuxChanged();
    void windowsDriverStatusChanged();
    void windowsDriverInstallRequested();
    void virtualCamEnabledChanged();
    void virtualCamStatusChanged();
    void virtualCamInstallRequested();
    void virtualCamUninstallRequested();
    void diagnosticsChanged();
    void compatibilityChanged();
    void authCountersChanged();
    void fullscreenChanged();
    void demoModeChanged();
    void coreAttachedChanged();

    /** Toast / inline notification for the shell. tone: info|success|warning|error */
    void messageRequested(const QString &message, const QString &tone);
    /** Raised for the recording subsystem; the UI itself never remuxes. */
    void remuxRequested(const QString &path);
    void trashRecordingRequested(const QString &path);

private:
    void loadSettings();
    void buildDevices();
    void buildCompatibility();
    void buildDiagnostics();
    void buildAuthCounters();
    void updateRecordingClock();
    void updateStreamClock();
    void updateDemoTimerState();
    void tickDemoFeed();
    void applyDeviceState();
    void deliverPendingFrame();
    QString defaultOutputFolder() const;
    void rebuildRecordings();
    QJsonObject diagnosticsReportHeader() const;
    void writeDiagnosticsReport(const QJsonObject &report);

    // Device state
    QVariantList m_devices;
    int m_currentDeviceIndex = 0;
    QString m_activeDeviceName;
    bool m_deviceReady = false;
    QString m_statusText = QStringLiteral("Not connected");
    bool m_signalLive = false;
    bool m_captureRunning = false;
    bool m_captureBusy = false;
    QString m_usbThroughputText;
    QString m_usbStatusText = QStringLiteral("USB 3.0");

    // Video
    QPointer<QVideoSink> m_videoSink;
    bool m_hasVideoFrames = false;
    QString m_resolutionText = QStringLiteral("1920 × 1080");
    QString m_frameRateText = QStringLiteral("60 FPS");
    QString m_pixelFormatText = QStringLiteral("YUY2");
    QString m_colorSpaceText = QStringLiteral("SDR");
    int m_droppedFrames = 0;

    // Latest-frame mailbox: only one queued delivery is outstanding at a time,
    // so a slow GUI thread can never accumulate an unbounded frame backlog.
    QMutex m_frameMutex;
    QVideoFrame m_pendingFrame;
    bool m_frameDeliveryScheduled = false;

    // Audio
    double m_audioLevelLeft = -12.0;
    double m_audioLevelRight = -14.0;
    int m_audioSampleRate = 48000;
    bool m_audioMuted = false;
    double m_monitorVolume = 0.72;

    // Recording
    bool m_recording = false;
    QString m_recordingTime = QStringLiteral("00:00:00");
    QString m_recordingSpace;
    QDateTime m_recordingStarted;
    QTimer *m_recordingTimer = nullptr;
    QVariantList m_recordings;

    // Live Streaming
    bool m_streaming = false;
    QString m_streamTime = QStringLiteral("00:00:00");
    QDateTime m_streamStarted;
    QTimer *m_streamTimer = nullptr;
    QString m_streamUrl = QStringLiteral("rtmp://live.twitch.tv/app/");
    QString m_streamKey;
    int m_streamBitrateKbps = 6000;

    // Preferences
    bool m_themeDark = true;
    bool m_animationsEnabled = true;
    QString m_releaseChannel = QStringLiteral("INSIDER");
    QString m_previewScale = QStringLiteral("Fit");
    QSize m_previewTargetSize;
    QString m_cv710Transport = QStringLiteral("Auto (V4L2 first)");
    QString m_hardwareAccelText = QStringLiteral("GPU preview");
    QString m_recordingContainer = QStringLiteral("MKV");
    QString m_encoder = QStringLiteral("Auto");
    QString m_videoCodec = QStringLiteral("H.264");
    int m_bitrateKbps = 40000;
    QString m_outputFolder;
    bool m_crashResistant = true;
    bool m_autoRemux = true;
    QString m_windowsDriverStatus = QStringLiteral("Bundled WinUSB driver ready");
    bool m_virtualCamEnabled = false;
    bool m_virtualCamRegistered = false;
    QString m_virtualCamStatus = QStringLiteral("Not registered");

    // Diagnostics
    QVariantList m_diagnostics;
    QVariantList m_compatibility;
    QVariantList m_authCounters;
    QString m_authCounterStatus;
    bool m_authCountersRead = false;
    int m_authReadCount = 0;
    QDateTime m_lastAuthRead;

    QString m_version;
    bool m_fullscreen = false;
    bool m_demoMode = false;
    int m_demoTick = 0;
    QTimer *m_demoTimer = nullptr;
    rejected::core::CaptureEngine *m_engine = nullptr;
};
