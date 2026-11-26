#include "core/PluginManager.hpp"
#include "core/AppSettingsManager.hpp"
#include "core/JsonFile.hpp"
#include "plugin_api/IQuolPlugin.hpp"
#include "plugin_api/PluginConfig.hpp"
#include "plugin_api/QuolServices.hpp"
#include "ui/QuolWindow.hpp"
#include "ui/TransitionManager.hpp"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QMessageBox>
#include <QPluginLoader>

#include <exception>
#include <memory>
#include <utility>

namespace {
void removePluginFromSettings(AppSettingsManager *settings, const QString &pluginId) {
    QJsonArray filtered;
    for (const QJsonValue &value : settings->data().value(QStringLiteral("plugins")).toArray()) {
        const QString id = value.toString().trimmed();
        if (!id.isEmpty() && id != pluginId)
            filtered.append(id);
    }

    settings->setValue(QStringLiteral("plugins"), filtered);
    settings->save();
}
}  // namespace

PluginManager::PluginManager(QObject *parent) : QObject(parent) {
}

PluginManager::~PluginManager() {
    shutdownPlugins();
}

void PluginManager::shutdownPlugins() {
    // 1) Let plugins detach hotkeys/listeners while InputManager is still alive.
    for (const auto &entry : std::as_const(m_plugins))
        entry.plugin->shutdown();

    // 2) Destroy plugin-created widgets before unloading plugin DLLs.
    for (const auto &entry : std::as_const(m_plugins)) {
        if (m_transitions)
            m_transitions->removeWindow(entry.window);
        delete entry.window;
    }

    // 3) Unload plugin DLLs last.
    for (const auto &entry : std::as_const(m_plugins)) {
        entry.loader->unload();
        delete entry.loader;
    }

    m_plugins.clear();
}

std::expected<PluginManager::LoadedPlugin, QString> PluginManager::loadPlugin(
    const QDir &pluginsDir, const QString &id, AppSettingsManager *settings, QuolServices *services
) {
    const QString configPath = pluginsDir.filePath(id + QStringLiteral("/res/config.json"));
    const QJsonObject config = readJsonObjectFile(configPath);
    if (config.isEmpty())
        return std::unexpected(QStringLiteral("Cannot open plugin config: %1").arg(configPath));

    const PluginConfig pluginConfig(config, configPath);
    const QJsonObject meta = config.value(QStringLiteral("_")).toObject();
    const QJsonArray geometry = meta.value(QStringLiteral("default_geometry")).toArray();
    const QString title = meta.value(QStringLiteral("name")).toString().trimmed();

    auto loader = std::make_unique<QPluginLoader>(pluginsDir.filePath(id + QStringLiteral("/") + id));
    auto *plugin = qobject_cast<IQuolPlugin *>(loader->instance());
    if (!plugin) {
        const QString error = loader->errorString();
        loader->unload();
        return std::unexpected(QStringLiteral("Failed to load plugin library: %1 - %2").arg(loader->fileName(), error));
    }

    auto window = std::make_unique<QuolWindow>(
        title, settings, geometry.at(0).toInt(), geometry.at(1).toInt(), geometry.at(2).toInt(), geometry.at(3).toInt()
    );
    window->attachConfigWindow(configPath, title + QStringLiteral(" Config"));

    // initialize() before createWidget() so plugins have config + services available.
    plugin->initialize(pluginsDir.filePath(id), pluginConfig, services);
    window->setConfigSavedCallback([plugin, configPath](const QJsonObject &updatedConfig) {
        plugin->onUpdateConfig(PluginConfig(updatedConfig, configPath));
    });
    window->addContent(plugin->createWidget());

    m_transitions->addWindow(window.get());
    return LoadedPlugin{.window = window.release(), .loader = loader.release(), .plugin = plugin};
}

void PluginManager::loadPlugins(AppSettingsManager *settings, TransitionManager *transitions, QuolServices *services) {
    if (!settings)
        return;

    m_transitions = transitions;

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString pluginsDirSetting = settings->settingString(QStringLiteral("plugins_dir"), QStringLiteral("plugins"));
    const QDir pluginsDir(
        QDir::isRelativePath(pluginsDirSetting) ? QDir(appDir).filePath(pluginsDirSetting) : pluginsDirSetting
    );

    for (const QJsonValue &value : settings->data().value(QStringLiteral("plugins")).toArray()) {
        const QString id = value.toString().trimmed();
        qInfo() << "Loading plugin:" << id;

        QElapsedTimer timer;
        timer.start();

        auto fail = [settings, &id](const QString &message) {
            qWarning() << "Plugin failed to load:" << id;
            removePluginFromSettings(settings, id);
            QMessageBox::critical(nullptr, QStringLiteral("Plugin Load Error"), message);
        };

        try {
            auto loaded = loadPlugin(pluginsDir, id, settings, services);
            if (!loaded) {
                fail(loaded.error());
                continue;
            }

            m_plugins.append(*loaded);
            qInfo() << "Plugin loaded:" << id << "(" << timer.elapsed() << "ms )";
        } catch (const std::exception &e) {
            fail(QStringLiteral("Failed to load plugin '%1':\n%2").arg(id, QString::fromStdString(e.what())));
        } catch (...) {
            fail(QStringLiteral("Failed to load plugin '%1' with an unknown error.").arg(id));
        }
    }
}

QList<QuolWindow *> PluginManager::windows() const {
    QList<QuolWindow *> windows;
    windows.reserve(m_plugins.size());
    for (const auto &entry : m_plugins)
        windows.append(entry.window);
    return windows;
}
