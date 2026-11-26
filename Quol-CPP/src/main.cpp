#include <QApplication>
#include <QFile>
#include <QIcon>

#include "core/AppSettingsManager.hpp"
#include "core/LogManager.hpp"
#include "core/PluginStoreManager.hpp"
#include "core/QuolApplication.hpp"
#include "ui/SplashScreen.hpp"
#include "ui/UpdateNotifier.hpp"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    const QString baseDir = QApplication::applicationDirPath();
    LogManager logManager(baseDir + QStringLiteral("/logs/quol.log"));
    app.setWindowIcon(QIcon(baseDir + QStringLiteral("/res/icons/icon.ico")));

    AppSettingsManager settings(baseDir + QStringLiteral("/settings.json"));
    settings.load();

    const QString style = settings.settingString(QStringLiteral("style"), QStringLiteral("dark"));
    const QString qssPath = baseDir + QStringLiteral("/res/styles/") + style + QStringLiteral("/styles.qss");
    if (QFile qss(qssPath); qss.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));

    // Block startup until update prompt is handled.
    UpdateNotifier updater(&settings);
    if (!updater.checkForUpdateBlocking())
        return 0;

    SplashScreen splash(baseDir + QStringLiteral("/res/icons/splash.png"));
    splash.show();
    app.processEvents();

    // Loaded DLLs cannot be deleted, so staged updates are swapped in before plugins load.
    PluginStoreManager::applyPendingUpdates();

    QuolApplication quolApp(&settings);
    quolApp.start();
    splash.close();

    return app.exec();
}
