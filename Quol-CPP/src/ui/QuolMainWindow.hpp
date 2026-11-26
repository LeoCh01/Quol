#pragma once

#include "ui/QuolWindow.hpp"

#include <QList>
#include <QMap>

class AppSettingsManager;
class QCheckBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTabWidget;
class MessageBoard;
class QuolPopupWindow;
class PluginStoreManager;

class QuolMainWindow : public QuolWindow {
    Q_OBJECT

public:
    explicit QuolMainWindow(AppSettingsManager *settings, QWidget *parent = nullptr);

    static void reloadApplication();

signals:
    void mainConfigApplied(const QString &toggleKey, bool resetPos, const QString &transitionType);

private:
    struct InstalledPluginMeta {
        QString title;
        int version;
    };

    void openManagePluginsDialog();
    void openMessageBoard();
    QWidget *buildInstalledTab(QWidget *popup);
    QWidget *buildStoreTab(QWidget *popup, QLabel *&storeStatusOut);
    QWidget *buildCustomTab(QWidget *popup, QLabel *&statusOut);
    QMap<QString, InstalledPluginMeta> discoverInstalledPlugins() const;
    void rebuildInstalledTab(QTabWidget *tabs, QWidget *popup);
    void addListRow(QListWidget *list, QWidget *rowWidget);
    static QPushButton *makeIconButton(const QString &iconName, const QString &tooltip);

    void copySettingsToMainConfig();
    void applyMainConfigToSettings(const QJsonObject &config);

    QuolPopupWindow *m_pluginManagerWindow = nullptr;
    MessageBoard *m_messageBoard = nullptr;
    PluginStoreManager *m_pluginStore = nullptr;
};
