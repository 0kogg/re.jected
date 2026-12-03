#include "AppController.hpp"
#include "CaptureSessionHost.hpp"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>

#include <cstdlib>

#ifdef REJECTED_STATIC_UI_PLUGIN
Q_IMPORT_QML_PLUGIN(REjected_UIPlugin)
#endif

namespace {

QString graphicsApiName(QSGRendererInterface::GraphicsApi api)
{
    switch (api) {
    case QSGRendererInterface::OpenGL:
        return QStringLiteral("OpenGL");
    case QSGRendererInterface::Vulkan:
        return QStringLiteral("Vulkan");
    case QSGRendererInterface::Direct3D11:
        return QStringLiteral("D3D11");
    case QSGRendererInterface::Direct3D12:
        return QStringLiteral("D3D12");
    case QSGRendererInterface::Metal:
        return QStringLiteral("Metal");
    case QSGRendererInterface::Software:
        return QStringLiteral("Software RHI");
    default:
        return QStringLiteral("GPU");
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("RE:jected"));
    app.setOrganizationName(QStringLiteral("REjected"));
    app.setApplicationVersion(QStringLiteral(REJECTED_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/rejected-icon.svg")));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QQmlApplicationEngine engine;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    engine.loadFromModule(QStringLiteral("REjected.UI"), QStringLiteral("Main"));
#else
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/REjected/UI/Main.qml")));
#endif
    if (engine.rootObjects().isEmpty())
        return EXIT_FAILURE;

    auto *rootObject = engine.rootObjects().constFirst();
    auto *controller = rootObject->property("appController").value<AppController *>();
    if (!controller) {
        qCritical("Main did not expose its AppController.");
        return EXIT_FAILURE;
    }

    const bool startInDemo = app.arguments().contains(QStringLiteral("--demo"))
        || qEnvironmentVariableIntValue("REJECTED_DEMO") == 1;
    CaptureSessionHost session(*controller, graphicsApiName(QQuickWindow::graphicsApi()), startInDemo);
    if (auto *window = qobject_cast<QQuickWindow *>(rootObject)) {
        QObject::connect(window, &QQuickWindow::sceneGraphInitialized, &session,
                         [window, &session]() {
                             if (auto *ri = window->rendererInterface())
                                 session.setRhiName(graphicsApiName(ri->graphicsApi()));
                         },
                         Qt::QueuedConnection);
    }
    return app.exec();
}
