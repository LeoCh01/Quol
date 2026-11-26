#include "ui/QuolWindow.hpp"
#include "core/AppSettingsManager.hpp"
#include "core/JsonFile.hpp"
#include "ui/ConfigWindow.hpp"
#include "ui/QuolWindowLayout.hpp"
#include "ui/TitleBar.hpp"

#include <QCloseEvent>
#include <QJsonArray>
#include <QJsonObject>
#include <QResizeEvent>
#include <QShowEvent>
#include <QVBoxLayout>

namespace {
constexpr int kSnapGrid = 10;

int snapped(int value) {
    return qRound(static_cast<double>(value) / kSnapGrid) * kSnapGrid;
}
}  // namespace

QuolWindow::QuolWindow(
    const QString &title,
    AppSettingsManager *settings,
    int defaultX,
    int defaultY,
    int defaultW,
    int defaultH,
    QWidget *parent
)
    : QWidget(parent), m_titleText(title), m_settings(settings) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    quolInitBaseLayout(this, title, m_titleBar, m_bodyLayout);
    m_titleBar->setDragReleaseAction([this]() { snapToGrid(); });
    setGeometry(defaultX, defaultY, defaultW, defaultH);
    quolApplyRoundedMask(this);
}

void QuolWindow::addContent(QWidget *widget) {
    m_bodyLayout->addWidget(widget);
}

void QuolWindow::addContent(QLayout *layout) {
    m_bodyLayout->addLayout(layout);
}

void QuolWindow::attachConfigWindow(const QString &configPath, const QString &configTitle) {
    m_pluginConfigPath = configPath;

    if (m_configWindow)
        m_configWindow->deleteLater();

    m_configWindow = new ConfigWindow(
        configTitle.isEmpty() ? m_titleText + QStringLiteral(" Config") : configTitle, m_settings, configPath, this
    );

    connect(m_configWindow, &ConfigWindow::configSaved, this, [this](const QJsonObject &config) {
        if (m_onConfigSaved)
            m_onConfigSaved(config);

        const QJsonArray geometry =
            config.value(QStringLiteral("_")).toObject().value(QStringLiteral("geometry")).toArray();
        if (geometry.size() >= 4)
            applyGeometryArray(geometry);
    });

    m_titleBar->setConfigAction([this]() {
        quolCenterOnScreen(m_configWindow);
        m_configWindow->show();
        m_configWindow->raise();
        m_configWindow->activateWindow();
    });

    if (!loadGeometryFromPluginConfig())
        saveGeometryToPluginConfig();
}

void QuolWindow::setConfigSavedCallback(const std::function<void(const QJsonObject &)> &callback) {
    m_onConfigSaved = callback;
}

void QuolWindow::setGeometryPersistence(bool enabled) {
    m_persistGeometry = enabled;
}

void QuolWindow::applyGeometryFromConfig() {
    loadGeometryFromPluginConfig();
}

void QuolWindow::snapToGrid() {
    move(snapped(pos().x()), snapped(pos().y()));
    persistGeometry();
}

void QuolWindow::applyGeometryArray(const QJsonArray &geometry) {
    const int gx = geometry.at(0).toInt(x());
    const int gy = geometry.at(1).toInt(y());
    const int gw = geometry.at(2).toInt(width());
    const int gh = geometry.at(3).toInt(height());

    m_autoHeightRequested = gh <= 0;
    setGeometry(gx, gy, gw, m_autoHeightRequested ? autoHeightFromContent() : gh);
}

void QuolWindow::persistGeometry() {
    if (m_persistGeometry)
        saveGeometryToPluginConfig();
}

void QuolWindow::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    quolApplyRoundedMask(this);
}

void QuolWindow::closeEvent(QCloseEvent *event) {
    if (m_configWindow)
        m_configWindow->close();
    QWidget::closeEvent(event);
}

void QuolWindow::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);

    if (m_autoHeightRequested) {
        m_autoHeightRequested = false;
        resize(width(), autoHeightFromContent());
        persistGeometry();
    }
}

bool QuolWindow::loadGeometryFromPluginConfig() {
    if (m_pluginConfigPath.isEmpty())
        return false;

    QJsonObject root = readJsonObjectFile(m_pluginConfigPath);
    if (root.isEmpty())
        return false;

    QJsonObject underscore = root.value(QStringLiteral("_")).toObject();
    const QJsonArray defaultGeometry = underscore.value(QStringLiteral("default_geometry")).toArray();
    const bool useDefaultPos = m_settings->data().value(QStringLiteral("is_default_pos")).toBool(false);
    QJsonArray geometry = underscore.value(QStringLiteral("geometry")).toArray();

    bool configChanged = false;
    if ((geometry.size() < 4 || useDefaultPos) && defaultGeometry.size() >= 4) {
        geometry = defaultGeometry;
        underscore.insert(QStringLiteral("geometry"), geometry);
        root.insert(QStringLiteral("_"), underscore);
        configChanged = true;
    }

    applyGeometryArray(geometry);

    if (configChanged)
        writeJsonObjectFile(m_pluginConfigPath, root);
    if (defaultGeometry.size() < 4)
        saveGeometryToPluginConfig();

    return true;
}

bool QuolWindow::saveGeometryToPluginConfig() const {
    if (m_pluginConfigPath.isEmpty())
        return false;

    QJsonObject root = readJsonObjectFile(m_pluginConfigPath);
    QJsonObject underscore = root.value(QStringLiteral("_")).toObject();
    if (underscore.value(QStringLiteral("default_geometry")).toArray().size() < 4)
        underscore.insert(QStringLiteral("default_geometry"), QJsonArray{x(), y(), width(), 0});
    underscore.insert(QStringLiteral("geometry"), QJsonArray{x(), y(), width(), height()});
    root.insert(QStringLiteral("_"), underscore);

    return writeJsonObjectFile(m_pluginConfigPath, root);
}

int QuolWindow::autoHeightFromContent() const {
    const int preferred = qMax(sizeHint().height(), minimumSizeHint().height());
    return preferred > 0 ? preferred : qMax(1, height());
}
