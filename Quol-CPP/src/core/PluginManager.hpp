#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <expected>

class AppSettingsManager;
class IQuolPlugin;
class QDir;
class QPluginLoader;
class QuolServices;
class QuolWindow;
class TransitionManager;

class PluginManager : public QObject {
    Q_OBJECT

public:
    explicit PluginManager(QObject *parent = nullptr);
    ~PluginManager() override;

    void shutdownPlugins();
    void loadPlugins(AppSettingsManager *settings, TransitionManager *transitions, QuolServices *services);
    QList<QuolWindow *> windows() const;

private:
    struct LoadedPlugin {
        QuolWindow *window = nullptr;
        QPluginLoader *loader = nullptr;
        IQuolPlugin *plugin = nullptr;
    };

    std::expected<LoadedPlugin, QString> loadPlugin(
        const QDir &pluginsDir, const QString &id, AppSettingsManager *settings, QuolServices *services
    );

    QList<LoadedPlugin> m_plugins;
    TransitionManager *m_transitions = nullptr;
};
