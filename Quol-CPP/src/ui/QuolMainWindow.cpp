#include "ui/QuolMainWindow.hpp"
#include "core/AppSettingsManager.hpp"
#include "core/JsonFile.hpp"
#include "core/PluginStoreManager.hpp"
#include "ui/MessageBoard.hpp"
#include "ui/QuolPopupWindow.hpp"
#include "ui/TransitionManager.hpp"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QProcess>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QSignalBlocker>
#include <QSize>
#include <QStyle>
#include <QTabWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <ranges>

namespace {
std::array<int, 4> readMainDefaultGeometry() {
    const QString path = QApplication::applicationDirPath() + QStringLiteral("/plugins/quol/res/config.json");
    const QJsonArray geometry = readJsonObjectFile(path)
                                    .value(QStringLiteral("_"))
                                    .toObject()
                                    .value(QStringLiteral("default_geometry"))
                                    .toArray();
    return {
        geometry.at(0).toInt(20),
        geometry.at(1).toInt(20),
        geometry.at(2).toInt(260),
        geometry.at(3).toInt(180),
    };
}

int mainDefaultGeometryValue(int index, int fallback) {
    static const std::array geometry = readMainDefaultGeometry();
    return index >= 0 && index < static_cast<int>(geometry.size()) ? geometry[index] : fallback;
}

// Returns the selected value of a config select field: either a plain scalar
// or an {options, index} array. Empty when the value is unparseable.
QString unwrapSelectValue(const QJsonValue &value) {
    // Plain values come straight from a line edit, which stores digit-only keys as numbers.
    if (!value.isArray())
        return value.toVariant().toString();

    const QJsonArray arr = value.toArray();
    if (arr.size() != 2 || !arr.at(0).isArray())
        return {};

    const QJsonArray options = arr.at(0).toArray();
    const int index = arr.at(1).toInt();
    return index >= 0 && index < options.size() ? options.at(index).toString() : QString();
}

struct StoreEntry {
    QString pluginName;
    int version;
    QString itemName;
};

QList<StoreEntry> parseStoreEntries(const QJsonArray &items) {
    QList<StoreEntry> entries;
    for (const QJsonValue &value : items) {
        const QString name = value.toObject().value(QStringLiteral("name")).toString();
        if (!name.endsWith(QStringLiteral(".zip")))
            continue;

        const QString base = name.chopped(4);
        const int sep = base.lastIndexOf(QStringLiteral("--v"));
        entries.append(
            sep == -1 ? StoreEntry{base, 0, base} : StoreEntry{base.left(sep), base.mid(sep + 3).toInt(), base}
        );
    }
    return entries;
}
}  // namespace

QuolMainWindow::QuolMainWindow(AppSettingsManager *settings, QWidget *parent)
    : QuolWindow(
          QStringLiteral("Quol"),
          settings,
          mainDefaultGeometryValue(0, 20),
          mainDefaultGeometryValue(1, 20),
          mainDefaultGeometryValue(2, 260),
          mainDefaultGeometryValue(3, 180),
          parent
      )
    , m_pluginStore(new PluginStoreManager(this)) {
    copySettingsToMainConfig();
    attachConfigWindow(
        QApplication::applicationDirPath() + QStringLiteral("/plugins/quol/res/config.json"),
        QStringLiteral("Quol Config")
    );
    setConfigSavedCallback([this](const QJsonObject &config) { applyMainConfigToSettings(config); });

    auto *grid = new QGridLayout;
    grid->setSpacing(6);

    auto *managePluginsBtn = new QPushButton(QStringLiteral("Manage Plugins"));
    managePluginsBtn->setToolTip(QStringLiteral("Enable or disable installed plugins"));
    connect(managePluginsBtn, &QPushButton::clicked, this, &QuolMainWindow::openManagePluginsDialog);
    grid->addWidget(managePluginsBtn, 0, 0, 1, 3);

    auto *versionBtn = makeIconButton(QStringLiteral("code.svg"), QStringLiteral("Check version on GitHub"));
    connect(versionBtn, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/LeoCh01/quol")));
    });
    grid->addWidget(versionBtn, 1, 0);

    auto *msgBoardBtn = makeIconButton(QStringLiteral("news.svg"), QStringLiteral("View message board"));
    connect(msgBoardBtn, &QPushButton::clicked, this, &QuolMainWindow::openMessageBoard);
    grid->addWidget(msgBoardBtn, 1, 1);

    auto *openPluginsBtn = makeIconButton(QStringLiteral("folder.svg"), QStringLiteral("Open plugins folder"));
    connect(openPluginsBtn, &QPushButton::clicked, this, []() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QApplication::applicationDirPath() + QStringLiteral("/plugins")));
    });
    grid->addWidget(openPluginsBtn, 1, 2);

    auto *reloadBtn = makeIconButton(QStringLiteral("reload.svg"), QStringLiteral("Reload application"));
    connect(reloadBtn, &QPushButton::clicked, this, &QuolMainWindow::reloadApplication);
    grid->addWidget(reloadBtn, 2, 0);

    auto *quitBtn = new QPushButton(QStringLiteral("Quit"));
    quitBtn->setObjectName(QStringLiteral("btn-danger"));
    connect(quitBtn, &QPushButton::clicked, this, []() { QApplication::quit(); });
    grid->addWidget(quitBtn, 2, 1, 1, 2);

    addContent(grid);
}

QPushButton *QuolMainWindow::makeIconButton(const QString &iconName, const QString &tooltip) {
    auto *button = new QPushButton;
    button->setIcon(QIcon(QApplication::applicationDirPath() + QStringLiteral("/plugins/quol/res/img/") + iconName));
    button->setIconSize(QSize(16, 16));
    button->setToolTip(tooltip);
    return button;
}

QMap<QString, QuolMainWindow::InstalledPluginMeta> QuolMainWindow::discoverInstalledPlugins() const {
    QMap<QString, InstalledPluginMeta> plugins;
    const QDir pluginsDir(QApplication::applicationDirPath() + QStringLiteral("/plugins"));

    for (const QString &id : pluginsDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (id.compare(QLatin1String("quol"), Qt::CaseInsensitive) == 0)
            continue;

        const QString root = pluginsDir.filePath(id);
        const QString configPath = root + QStringLiteral("/res/config.json");
        const QString dllPath = root + QStringLiteral("/") + id + QStringLiteral(".dll");
        if (!QFileInfo::exists(configPath) || !QFileInfo::exists(dllPath))
            continue;

        const QJsonObject underscore = readJsonObjectFile(configPath).value(QStringLiteral("_")).toObject();
        const QString title = underscore.value(QStringLiteral("name")).toString().trimmed();
        plugins.insert(
            id,
            {
                .title = title.isEmpty() ? id : title,
                .version = underscore.value(QStringLiteral("version")).toInt(),
            }
        );
    }

    return plugins;
}

void QuolMainWindow::reloadApplication() {
    QProcess::startDetached(QCoreApplication::applicationFilePath());
    QCoreApplication::quit();
}

void QuolMainWindow::addListRow(QListWidget *list, QWidget *rowWidget) {
    auto *item = new QListWidgetItem(list);
    item->setSizeHint(QSize(0, 34));
    list->addItem(item);
    list->setItemWidget(item, rowWidget);
}

void QuolMainWindow::rebuildInstalledTab(QTabWidget *tabs, QWidget *popup) {
    QWidget *oldInstalled = tabs->widget(0);
    tabs->removeTab(0);
    delete oldInstalled;

    tabs->insertTab(0, buildInstalledTab(popup), QStringLiteral("Installed"));
}

void QuolMainWindow::openManagePluginsDialog() {
    if (m_pluginManagerWindow) {
        m_pluginManagerWindow->raise();
        m_pluginManagerWindow->activateWindow();
        return;
    }

    auto *popup = new QuolPopupWindow(QStringLiteral("Manage Plugins"), this);
    m_pluginManagerWindow = popup;
    connect(popup, &QObject::destroyed, this, [this]() { m_pluginManagerWindow = nullptr; });
    popup->resize(420, 420);

    auto *tabs = new QTabWidget;
    tabs->addTab(buildInstalledTab(popup), QStringLiteral("Installed"));

    QLabel *storeStatus = nullptr;
    tabs->addTab(buildStoreTab(popup, storeStatus), QStringLiteral("Store"));

    QLabel *customStatus = nullptr;
    tabs->addTab(buildCustomTab(popup, customStatus), QStringLiteral("Custom"));

    connect(
        m_pluginStore,
        &PluginStoreManager::localPluginInstallFinished,
        popup,
        [this, popup, tabs, customStatus](const QString &pluginName, bool success) {
            if (success) {
                customStatus->setText(
                    QStringLiteral("<span style='color: #4CAF50;'>\"%1\" installed successfully!</span>")
                        .arg(pluginName)
                );
                rebuildInstalledTab(tabs, popup);
            } else {
                customStatus->setText(
                    QStringLiteral(
                        "<span style='color: #f44336;'>Failed to install \"%1\". The ZIP may be invalid, or a "
                        "plugin with that name already exists.</span>"
                    )
                        .arg(pluginName)
                );
            }
        }
    );

    popup->addContent(tabs);

    connect(m_pluginStore, &PluginStoreManager::storeItemsFetchFailed, popup, [storeStatus](const QString &error) {
        storeStatus->setText(QStringLiteral("Failed to fetch store: ") + error);
    });
    connect(
        m_pluginStore,
        &PluginStoreManager::pluginDownloadFinished,
        popup,
        [this, popup, tabs, storeStatus](
            const QString &pluginName, bool success, const QString &errorMessage, bool restartRequired
        ) {
            if (success && restartRequired) {
                storeStatus->setText(QStringLiteral("\"%1\" updated. Restarting...").arg(pluginName));
                reloadApplication();
                return;
            }
            if (success) {
                storeStatus->setText(QStringLiteral("\"%1\" installed.").arg(pluginName));
                rebuildInstalledTab(tabs, popup);
                m_pluginStore->fetchStoreItems();
                return;
            }
            storeStatus->setText(
                errorMessage.isEmpty() ? QStringLiteral("Failed to download \"%1\". Please try again.").arg(pluginName)
                                       : errorMessage
            );
            m_pluginStore->fetchStoreItems();
        }
    );

    popup->show();
    popup->raise();
    popup->activateWindow();
    m_pluginStore->fetchStoreItems();
}

QWidget *QuolMainWindow::buildInstalledTab(QWidget *popup) {
    auto *tab = new QWidget;
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);
    layout->setAlignment(Qt::AlignTop);

    QList<QCheckBox *> pluginChecks;

    auto *topRow = new QHBoxLayout;
    auto *selectAllCheck = new QCheckBox(QStringLiteral("Select All"));
    topRow->addWidget(selectAllCheck);
    topRow->addStretch(1);
    auto *applyBtn = new QPushButton(QStringLiteral("Apply"));
    applyBtn->setToolTip(QStringLiteral("Save and reload"));
    topRow->addWidget(applyBtn);
    layout->addLayout(topRow);

    QSet<QString> enabledIds;
    for (const QJsonValue &value : m_settings->data().value(QStringLiteral("plugins")).toArray())
        enabledIds.insert(value.toString().trimmed());

    const auto plugins = discoverInstalledPlugins();
    if (!plugins.isEmpty()) {
        auto *listWidget = new QListWidget;
        listWidget->setSelectionMode(QAbstractItemView::NoSelection);

        for (const auto &[id, meta] : plugins.asKeyValueRange()) {
            const bool enabled = enabledIds.contains(id);

            auto *itemWidget = new QWidget;
            auto *row = new QHBoxLayout(itemWidget);
            row->setContentsMargins(6, 2, 6, 2);

            auto *nameLabel = new QLabel(meta.title);
            auto *statusLabel = new QLabel(enabled ? QStringLiteral("Active") : QStringLiteral("Inactive"));
            statusLabel->setObjectName(enabled ? QStringLiteral("status-active") : QStringLiteral("status-inactive"));

            auto *check = new QCheckBox;
            check->setProperty("pluginId", id);
            check->setChecked(enabled);

            connect(check, &QCheckBox::checkStateChanged, popup, [statusLabel](Qt::CheckState state) {
                const bool on = state == Qt::Checked;
                statusLabel->setText(on ? QStringLiteral("Active") : QStringLiteral("Inactive"));
                statusLabel->setObjectName(on ? QStringLiteral("status-active") : QStringLiteral("status-inactive"));
                statusLabel->style()->unpolish(statusLabel);
                statusLabel->style()->polish(statusLabel);
            });

            row->addWidget(nameLabel);
            row->addStretch(1);
            row->addWidget(statusLabel);
            row->addWidget(check);

            addListRow(listWidget, itemWidget);
            pluginChecks.append(check);
        }

        layout->addWidget(listWidget);

        selectAllCheck->setChecked(std::ranges::all_of(pluginChecks, &QCheckBox::isChecked));

        connect(selectAllCheck, &QCheckBox::checkStateChanged, popup, [pluginChecks](Qt::CheckState state) {
            const bool on = state == Qt::Checked;
            for (QCheckBox *check : pluginChecks)
                check->setChecked(on);
        });

        for (QCheckBox *check : pluginChecks) {
            connect(check, &QCheckBox::checkStateChanged, popup, [pluginChecks, selectAllCheck]() {
                const QSignalBlocker blocker(selectAllCheck);
                selectAllCheck->setChecked(std::ranges::all_of(pluginChecks, &QCheckBox::isChecked));
            });
        }
    }

    connect(applyBtn, &QPushButton::clicked, popup, [this, popup, pluginChecks]() {
        QJsonArray selected;
        for (QCheckBox *check : pluginChecks) {
            if (check->isChecked())
                selected.append(check->property("pluginId").toString());
        }
        m_settings->setValue(QStringLiteral("plugins"), selected);
        m_settings->save();
        copySettingsToMainConfig();
        popup->close();
        reloadApplication();
    });

    return tab;
}

QWidget *QuolMainWindow::buildStoreTab(QWidget *popup, QLabel *&storeStatusOut) {
    auto *tab = new QWidget;
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    auto *storeStatusLabel = new QLabel(QStringLiteral("Loading..."));
    storeStatusLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(storeStatusLabel);

    auto *storeListWidget = new QListWidget;
    storeListWidget->setSelectionMode(QAbstractItemView::NoSelection);
    layout->addWidget(storeListWidget);
    storeStatusOut = storeStatusLabel;

    connect(
        m_pluginStore,
        &PluginStoreManager::storeItemsFetched,
        popup,
        [this, popup, storeListWidget, storeStatusLabel](const QJsonArray &items) {
            storeListWidget->clear();
            const auto installedPlugins = discoverInstalledPlugins();

            QList<StoreEntry> entries = parseStoreEntries(items);
            std::ranges::sort(entries, {}, &StoreEntry::pluginName);

            if (entries.isEmpty()) {
                storeStatusLabel->setText(QStringLiteral("No plugins available in the store."));
                return;
            }
            if (storeStatusLabel->text() == QStringLiteral("Loading..."))
                storeStatusLabel->clear();

            const QString appVersion = m_settings->data().value(QStringLiteral("version")).toString();
            for (const StoreEntry &entry : entries) {
                const auto installed = installedPlugins.constFind(entry.pluginName);
                const bool isInstalled = installed != installedPlugins.cend();
                const bool isCurrent = isInstalled && installed->version == entry.version;
                const QString displayName = entry.version > 0
                                                ? QStringLiteral("%1 (v%2)").arg(entry.pluginName).arg(entry.version)
                                                : entry.pluginName;

                auto *itemWidget = new QWidget;
                auto *row = new QHBoxLayout(itemWidget);
                row->setContentsMargins(6, 2, 6, 2);
                row->addWidget(new QLabel(displayName));
                row->addStretch(1);

                if (isCurrent) {
                    auto *label = new QLabel(QStringLiteral("Installed"));
                    label->setObjectName(QStringLiteral("status-active"));
                    label->setStyleSheet(QStringLiteral(
                        "padding: 4px 10px; border: 1px solid #2e7d32; border-radius: 6px; color: #2e7d32;"
                    ));
                    row->addWidget(label);
                } else {
                    const bool isUpdate = isInstalled;
                    const QString label = isUpdate ? QStringLiteral("Update") : QStringLiteral("Install");
                    const QString busyText = isUpdate ? QStringLiteral("Updating...") : QStringLiteral("Installing...");
                    const QString color = isUpdate ? QStringLiteral("#b58900") : QStringLiteral("#2d6cdf");

                    auto *button = new QPushButton(label);
                    button->setFixedWidth(80);
                    button->setStyleSheet(
                        QStringLiteral("padding: 5px 10px; border: 1px solid %1; border-radius: 6px; color: %1;")
                            .arg(color)
                    );

                    const QString itemName = entry.itemName;
                    connect(
                        button,
                        &QPushButton::clicked,
                        popup,
                        [this, button, itemName, appVersion, busyText, isUpdate]() {
                            button->setEnabled(false);
                            button->setText(busyText);
                            m_pluginStore->downloadPlugin(itemName, isUpdate, appVersion);
                        }
                    );
                    row->addWidget(button);
                }

                addListRow(storeListWidget, itemWidget);
            }
        }
    );

    return tab;
}

QWidget *QuolMainWindow::buildCustomTab(QWidget *popup, QLabel *&statusOut) {
    auto *tab = new QWidget;
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);
    layout->setAlignment(Qt::AlignTop);

    auto *descLabel = new QLabel(QStringLiteral("Select a plugin ZIP file to install a custom plugin."));
    descLabel->setWordWrap(true);
    layout->addWidget(descLabel);

    auto *statusLabel = new QLabel;
    statusLabel->setWordWrap(true);
    statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusLabel->setTextFormat(Qt::RichText);
    layout->addWidget(statusLabel);

    auto *selectBtn = new QPushButton(QStringLiteral("Select ZIP..."));
    selectBtn->setToolTip(QStringLiteral("Browse for a plugin ZIP file"));
    layout->addWidget(selectBtn);

    layout->addStretch(1);

    connect(selectBtn, &QPushButton::clicked, popup, [this, popup, statusLabel]() {
        const QString zipPath = QFileDialog::getOpenFileName(
            popup, QStringLiteral("Select Plugin ZIP"), QString(), QStringLiteral("ZIP files (*.zip)")
        );
        if (zipPath.isEmpty())
            return;

        const QString pluginName = PluginStoreManager::artifactPluginName(QFileInfo(zipPath).completeBaseName());
        const QString pluginDir = QCoreApplication::applicationDirPath() + QStringLiteral("/plugins/") + pluginName;
        if (QDir(pluginDir).exists()) {
            statusLabel->setText(
                QStringLiteral(
                    "<span style='color: #f44336;'>\"%1\" is already installed. Enable it in the Installed tab.</span>"
                )
                    .arg(pluginName)
            );
            return;
        }

        statusLabel->setText(QStringLiteral("<span style='color: #888;'>Installing...</span>"));
        m_pluginStore->installLocalPlugin(zipPath);
    });

    statusOut = statusLabel;
    return tab;
}

void QuolMainWindow::openMessageBoard() {
    if (m_messageBoard) {
        m_messageBoard->raise();
        m_messageBoard->activateWindow();
        return;
    }

    const QString adminKey = m_settings->data().value(QStringLiteral("admin_key")).toString();
    auto *board = new MessageBoard(adminKey, this);
    m_messageBoard = board;
    connect(board, &QObject::destroyed, this, [this]() { m_messageBoard = nullptr; });
    board->show();
    board->raise();
    board->activateWindow();
}

void QuolMainWindow::copySettingsToMainConfig() {
    const QString configPath = QApplication::applicationDirPath() + QStringLiteral("/plugins/quol/res/config.json");
    QJsonObject config = readJsonObjectFile(configPath);
    const QJsonObject &settings = m_settings->data();

    config.insert(QStringLiteral("startup"), settings.value(QStringLiteral("startup")).toBool(false));
    config.insert(QStringLiteral("reset_pos"), settings.value(QStringLiteral("is_default_pos")).toBool(false));
    config.insert(
        QStringLiteral("toggle_key"),
        settings.value(QStringLiteral("toggle_key")).toString(QStringLiteral("backtick")).toLower()
    );
    config.insert(QStringLiteral("hide_on_startup"), settings.value(QStringLiteral("hide_on_startup")).toBool(false));
    config.insert(QStringLiteral("show_updates"), settings.value(QStringLiteral("show_updates")).toBool(true));
    config.insert(QStringLiteral("admin_key"), settings.value(QStringLiteral("admin_key")).toString());

    const QString transition = settings.value(QStringLiteral("transition")).toString(QStringLiteral("none")).toLower();
    const QStringList &options = TransitionManager::names();
    const int transitionIndex = std::max(0, static_cast<int>(options.indexOf(transition)));
    config.insert(QStringLiteral("transition"), QJsonArray{QJsonArray::fromStringList(options), transitionIndex});

    QJsonObject underscore = config.value(QStringLiteral("_")).toObject();
    underscore.insert(QStringLiteral("name"), settings.value(QStringLiteral("name")).toString(QStringLiteral("Quol")));
    underscore.insert(QStringLiteral("plugins"), settings.value(QStringLiteral("plugins")).toArray());
    config.insert(QStringLiteral("_"), underscore);

    writeJsonObjectFile(configPath, config);
}

void QuolMainWindow::applyMainConfigToSettings(const QJsonObject &config) {
    const bool startup = config.value(QStringLiteral("startup")).toBool();
    m_settings->setValue(QStringLiteral("startup"), startup);

    QSettings runSettings(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"), QSettings::NativeFormat
    );
    const QString appName = m_settings->data().value(QStringLiteral("name")).toString(QStringLiteral("Quol"));
    if (startup) {
        runSettings.setValue(
            appName, QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()))
        );
    } else {
        runSettings.remove(appName);
    }

    m_settings->setValue(QStringLiteral("is_default_pos"), config.value(QStringLiteral("reset_pos")).toBool());
    m_settings->setValue(
        QStringLiteral("hide_on_startup"), config.value(QStringLiteral("hide_on_startup")).toBool(false)
    );
    m_settings->setValue(QStringLiteral("show_updates"), config.value(QStringLiteral("show_updates")).toBool(true));
    if (const QJsonValue adminKey = config.value(QStringLiteral("admin_key")); !adminKey.isUndefined())
        m_settings->setValue(QStringLiteral("admin_key"), adminKey.toVariant().toString());

    if (const QString toggle = unwrapSelectValue(config.value(QStringLiteral("toggle_key"))); !toggle.isEmpty())
        m_settings->setValue(QStringLiteral("toggle_key"), toggle.trimmed().toLower());

    if (const QString transition = unwrapSelectValue(config.value(QStringLiteral("transition"))); !transition.isEmpty())
        m_settings->setValue(QStringLiteral("transition"), transition.trimmed().toLower());

    if (const QJsonValue plugins = config.value(QStringLiteral("_")).toObject().value(QStringLiteral("plugins"));
        plugins.isArray())
        m_settings->setValue(QStringLiteral("plugins"), plugins);

    const QString updatedToggleKey = m_settings->data().value(QStringLiteral("toggle_key")).toString();
    const bool updatedResetPos = m_settings->data().value(QStringLiteral("is_default_pos")).toBool();
    const QString updatedTransition = m_settings->data().value(QStringLiteral("transition")).toString().toLower();
    m_settings->save();
    emit mainConfigApplied(updatedToggleKey, updatedResetPos, updatedTransition);
}
