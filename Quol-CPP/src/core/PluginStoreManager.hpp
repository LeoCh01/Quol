#pragma once

#include <QJsonArray>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

class QByteArray;
class QNetworkAccessManager;

class PluginStoreManager : public QObject {
    Q_OBJECT

public:
    explicit PluginStoreManager(QObject *parent = nullptr);

    void fetchStoreItems();
    // itemName is the zip base name without extension, e.g. "example--v2"
    void downloadPlugin(const QString &itemName, bool isUpdate, const QString &appVersion = QString());
    void installLocalPlugin(const QString &zipFilePath);

    static void applyPendingUpdates();

    static QString artifactPluginName(const QString &itemName);

    static int compareVersions(const QString &a, const QString &b);

signals:
    void storeItemsFetched(const QJsonArray &items);
    void storeItemsFetchFailed(const QString &error);
    // restartRequired: the update was staged and applies after an app restart
    void pluginDownloadFinished(
        const QString &pluginName, bool success, const QString &errorMessage, bool restartRequired
    );
    void localPluginInstallFinished(const QString &pluginName, bool success);

private:
    void extractZipAsync(
        const QString &zipPath, const QString &pluginDir, const QString &pluginName, std::function<void(bool)> onDone
    );

    std::optional<QString> createTempPluginZip(const QByteArray &data) const;

    // empty when the plugin's required Quol version is satisfied
    QString dependencyError(const QString &pluginDir, const QString &appVersion) const;

    QNetworkAccessManager *m_network;
};
