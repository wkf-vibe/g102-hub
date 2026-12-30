#include "core/AppController.h"
#include "ui/TrayManager.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QWindow>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("g102-hub"));
    app.setApplicationDisplayName(QStringLiteral("G102 Hub"));
    app.setOrganizationName(QStringLiteral("g102-hub"));
    app.setQuitOnLastWindowClosed(false); // Stay resident in KDE system tray

    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption minimizedOpt(QStringLiteral("minimized"),
                                    QStringLiteral("启动后直接最小化到系统托盘"));
    parser.addOption(minimizedOpt);
    parser.process(app);

    // Follow KDE Plasma Breeze styling when available; gracefully fallback to Fusion.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("Fusion"));
    }

    g102::core::AppController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appController"), &controller);
    engine.loadFromModule(QStringLiteral("G102Hub"), QStringLiteral("Main"));

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    auto* mainWindow = qobject_cast<QWindow*>(engine.rootObjects().first());
    g102::ui::TrayManager tray(&controller, mainWindow);

    if (mainWindow) {
        if (parser.isSet(minimizedOpt)) {
            mainWindow->hide();
        } else {
            mainWindow->show();
        }
    }

    return app.exec();
}
