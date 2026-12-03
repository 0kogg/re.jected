#pragma once

#include "rejected/core/CaptureEngine.hpp"
#include "rejected/core/DeviceRegistry.hpp"
#include "rejected/recording/Recorder.hpp"
#ifdef REJECTED_HAS_VIRTUALCAM
#include "SharedVideoBuffer.hpp"
#endif

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QVideoFrame>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

class AppController;
class QAudioSink;
class QIODevice;

class CaptureSessionHost final : public QObject
{
public:
    explicit CaptureSessionHost(AppController &controller,
                                QString rhiName = QStringLiteral("GPU"),
                                bool startInDemo = false);
    ~CaptureSessionHost() override;

    void setRhiName(const QString &rhiName);
    void setDemoMode(bool enabled);

private:
    void probeHardwareAcceleration();
    void updateHardwareAccelText();
    void refreshDevices(bool requested = false);
    void applyTransportGrouping();
    void publishDevices();
    void selectDevice(int index);
    void startCapture();
    void openSelectedDevice();
    void stopCapture();
    void clearPreview();
    QVideoFrame videoForPreview(const rejected::core::VideoFrame &source,
                                const QString &scaleMode,
                                const QSize &viewportSize);
    void runPreviewWorker(std::stop_token stop);
    void pumpPreview();
    void monitorAudio(const rejected::core::AudioChunk &chunk);
    void updateMonitorVolume();

    void refreshDiagnostics(bool requested = false);
    void publishDiagnostics();
    void exportDiagnostics();
    void readAuthCounters();
    void installWindowsDriver();
    void installVirtualCamera();
    void uninstallVirtualCamera();
    void runVirtualCamReg(bool registerFilter);
    void launchElevatedTask(const QString &exeFile, const QString &params,
                            const QString &cancelledMessage,
                            std::function<void(bool ok, unsigned long exitCode)> onComplete);
    void refreshVirtualCamStatus();
    void runVirtualCamWorker(std::stop_token stop);

    void startRecording();
    void stopRecording();
    void startStreaming();
    void stopStreaming();
    std::optional<rejected::recording::RecordingOptions> buildMediaOptions(bool streaming, QString *error) const;
    void publishRecordingSpace();
    QString consumeOutput(rejected::recording::Recorder &target,
                          const rejected::recording::RecordingOptions &options,
                          bool streaming);
    void remuxRecording(const QString &path);

    QPointer<AppController> m_controller;
    rejected::core::DeviceRegistry m_registry;
    rejected::core::CaptureEngine m_engine;
    rejected::recording::Recorder m_recorder;
    rejected::recording::Recorder m_streamer;
    rejected::recording::PreviewScaler m_previewScaler;
    QThread m_backendThread;
    QObject *m_backendContext;
    QTimer m_previewTimer;
    QTimer m_diagnosticsTimer;
    std::unique_ptr<QThread> m_recordingThread;
    std::unique_ptr<QThread> m_streamThread;
    std::unique_ptr<QThread> m_remuxThread;
    std::unique_ptr<QThread> m_elevationThread;
    std::unique_ptr<QAudioSink> m_audioSink;
    QIODevice *m_audioOutput{};
    std::vector<rejected::core::DeviceDescriptor> m_rawDevices;
    std::vector<rejected::core::DeviceDescriptor> m_devices;
    std::vector<std::optional<rejected::core::DeviceDescriptor>> m_fallbacks;
    QStringList m_slotTags;
    QString m_rhiName{QStringLiteral("GPU")};
    QStringList m_hwEncoders;
    QMutex m_previewPrefMutex;
    QString m_previewScalePref{QStringLiteral("Fit")};
    QSize m_previewTargetPref;
    std::atomic<bool> m_previewActive{};
    std::atomic<bool> m_virtualCamActive{};
    std::atomic<bool> m_needLastFrame{true};
    std::jthread m_previewWorker;
    std::jthread m_virtualCamWorker;
#ifdef REJECTED_HAS_VIRTUALCAM
    rejected::virtualcam::VirtualCamWriter m_virtualCamWriter;
#endif
    rejected::core::CaptureEngine::VideoFramePtr m_lastFrame;
    rejected::core::DiagnosticsSnapshot m_diagnostics;
    int m_selectedIndex{-1};
    int m_audioChannels{};
    int m_audioSampleRate{};
    bool m_captureBusy{};
    bool m_captureFailed{};
    bool m_autoSelectFallback{};
    bool m_scanPending{};
    bool m_diagnosticsPending{};
    bool m_authReadPending{};
    bool m_elevationBusy{};
    bool m_stopAfterRecording{};
};
