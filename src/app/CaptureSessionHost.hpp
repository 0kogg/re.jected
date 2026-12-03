#pragma once

#include "rejected/core/CaptureEngine.hpp"
#include "rejected/core/DeviceRegistry.hpp"
#include "rejected/recording/Recorder.hpp"

#include <QObject>
#include <QPointer>
#include <QThread>
#include <QTimer>

#include <memory>

class AppController;
class QAudioSink;
class QIODevice;

class CaptureSessionHost final : public QObject
{
public:
    explicit CaptureSessionHost(AppController &controller);
    ~CaptureSessionHost() override;

private:
    void refreshDevices(bool requested = false);
    void publishDevices();
    void selectDevice(int index);
    void startCapture();
    void openSelectedDevice();
    void stopCapture();
    void clearPreview();
    void pumpPreview();
    void monitorAudio(const rejected::core::AudioChunk &chunk);
    void updateMonitorVolume();

    void refreshDiagnostics(bool requested = false);
    void publishDiagnostics();
    void exportDiagnostics();
    void readAuthCounters();

    void startRecording();
    void stopRecording();
    void publishRecordingSpace();
    QString consumeRecording(const rejected::recording::RecordingOptions &options);
    void remuxRecording(const QString &path);

    QPointer<AppController> m_controller;
    rejected::core::DeviceRegistry m_registry;
    rejected::core::CaptureEngine m_engine;
    rejected::recording::Recorder m_recorder;
    QThread m_backendThread;
    QObject *m_backendContext;
    QTimer m_previewTimer;
    QTimer m_diagnosticsTimer;
    std::unique_ptr<QThread> m_recordingThread;
    std::unique_ptr<QThread> m_remuxThread;
    std::unique_ptr<QAudioSink> m_audioSink;
    QIODevice *m_audioOutput{};
    std::vector<rejected::core::DeviceDescriptor> m_devices;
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
    bool m_stopAfterRecording{};
};
