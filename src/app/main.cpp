#include "AppController.hpp"
#include "CaptureSessionHost.hpp"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QQuickStyle>

#include <cstdlib>

#ifdef REJECTED_STATIC_UI_PLUGIN
Q_IMPORT_QML_PLUGIN(REjected_UIPlugin)
#endif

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

    auto *controller = engine.rootObjects().constFirst()
        ->property("appController").value<AppController *>();
    if (!controller) {
        qCritical("Main did not expose its AppController.");
        return EXIT_FAILURE;
    }

    CaptureSessionHost session(*controller);
    return app.exec();
}
