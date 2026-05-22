#include "AppConstants.h"
#include "ControlPanel.h"
#include "SettingsManager.h"
#include "SingleInstance.h"
#include "TrayController.h"
#include "WallpaperLibrary.h"
#include "WallpaperManager.h"

#include <QApplication>
#include <QIcon>
#include <QSystemTrayIcon>

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    QCoreApplication::setOrganizationName(AppConstants::OrganizationName);
    QCoreApplication::setApplicationName(AppConstants::DisplayName);
    QCoreApplication::setApplicationVersion(AppConstants::Version);
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/assets/appicon.svg")));

    SingleInstance singleInstance(QStringLiteral("VhuksWE.SingleInstance"));
    if (singleInstance.notifyRunningInstance(QStringLiteral("show"))) {
        return 0;
    }
    singleInstance.startServer();

    SettingsManager settings;
    WallpaperLibrary library(&settings);
    WallpaperManager manager(&settings, &library);
    ControlPanel panel(&settings, &library, &manager);
    TrayController tray(&panel, &manager, &settings);

    QObject::connect(&singleInstance, &SingleInstance::messageReceived, &panel, [&panel](const QString &message) {
        if (message.trimmed() == QStringLiteral("show")) {
            panel.showPanel();
        }
    });

    manager.initialize();

    const QStringList arguments = app.arguments();
    const bool launchHidden = arguments.contains(QStringLiteral("--minimized"))
        || arguments.contains(QStringLiteral("/minimized"))
        || settings.settings().startMinimized;

    if (!launchHidden || !QSystemTrayIcon::isSystemTrayAvailable()) {
        panel.showPanel();
    }

    return app.exec();
}

