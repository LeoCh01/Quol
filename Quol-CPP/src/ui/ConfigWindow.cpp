#include "ui/ConfigWindow.hpp"

#include "core/AppSettingsManager.hpp"
#include "core/JsonFile.hpp"
#include "ui/QuolWindowLayout.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonValue>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
void clearLayoutRecursively(QLayout *layout) {
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            delete widget;
        else if (QLayout *childLayout = item->layout()) {
            clearLayoutRecursively(childLayout);
            delete childLayout;
        }

        delete item;
    }
}

QString displayKey(const QString &key) {
    QString display = key;
    display.replace(QLatin1Char('_'), QLatin1Char(' '));
    return display;
}

QHBoxLayout *makeRow(const QString &key) {
    auto *row = new QHBoxLayout;
    auto *label = new QLabel(displayKey(key));
    label->setProperty("configKey", key);
    row->addWidget(label);
    return row;
}

QString widgetKey(const QWidget *widget, const QString &fallback) {
    const QString key = widget->property("configKey").toString();
    return key.isEmpty() ? fallback : key;
}
}  // namespace

ConfigWindow::ConfigWindow(
    const QString &title, AppSettingsManager *settings, const QString &configPath, QWidget *parent
)
    : QuolWindow(title, settings, 500, 300, 400, 240, parent), m_configPath(configPath) {
    setGeometryPersistence(false);
    buildUi();
    reloadFromDisk();
}

void ConfigWindow::reloadFromDisk() {
    m_config = readJsonObjectFile(m_configPath);
    clearDynamicUi();
    generateSettings();
}

void ConfigWindow::saveConfig() {
    QJsonObject updated = extractFromLayout(m_configLayout);

    // `_` carries runtime metadata (geometry) written after this window loaded its own copy.
    const QJsonObject onDisk = readJsonObjectFile(m_configPath);
    const QJsonObject source = onDisk.isEmpty() ? m_config : onDisk;
    updated.insert(QStringLiteral("_"), source.value(QStringLiteral("_")).toObject());

    writeJsonObjectFile(m_configPath, updated);

    m_config = updated;
    emit configSaved(updated);
    hide();
}

void ConfigWindow::buildUi() {
    const auto makeColumn = [] {
        auto *layout = new QVBoxLayout;
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(6);
        return layout;
    };

    m_rootContentLayout = makeColumn();
    m_configLayout = makeColumn();
    m_rootContentLayout->addLayout(m_configLayout);

    auto *buttonLayout = new QHBoxLayout;
    auto *cancelButton = new QPushButton(QStringLiteral("Cancel"));
    auto *saveButton = new QPushButton(QStringLiteral("Save"));

    connect(cancelButton, &QPushButton::clicked, this, &QWidget::hide);
    connect(saveButton, &QPushButton::clicked, this, &ConfigWindow::saveConfig);

    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(saveButton);
    m_rootContentLayout->addLayout(buttonLayout);

    addContent(m_rootContentLayout);
    quolCenterOnScreen(this);
}

void ConfigWindow::clearDynamicUi() {
    clearLayoutRecursively(m_configLayout);
}

void ConfigWindow::generateSettings() {
    for (auto it = m_config.begin(); it != m_config.end(); ++it) {
        if (it.key() != QLatin1String("_"))
            m_configLayout->addLayout(createItem(it.key(), it.value()));
    }

    m_configLayout->invalidate();
    constexpr int kButtonAreaHeight = 52;
    resize(width(), m_configLayout->sizeHint().height() + kButtonAreaHeight);
}

QLayout *ConfigWindow::createItem(const QString &key, const QJsonValue &value) {
    if (value.isObject()) {
        auto *group = new QGroupBox(displayKey(key));
        group->setProperty("configKey", key);
        auto *groupLayout = new QVBoxLayout(group);

        const QJsonObject object = value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (it.key() != QLatin1String("_"))
                groupLayout->addLayout(createItem(it.key(), it.value()));
        }

        auto *wrapper = new QVBoxLayout;
        wrapper->addWidget(group);
        return wrapper;
    }

    auto *row = makeRow(key);

    if (value.isBool()) {
        auto *checkbox = new QCheckBox;
        checkbox->setChecked(value.toBool());
        row->addWidget(checkbox);
        return row;
    }

    const QJsonArray arr = value.toArray();
    if (arr.size() == 2 && arr.at(0).isArray() && arr.at(1).isDouble()) {
        const QJsonArray options = arr.at(0).toArray();
        const int index = arr.at(1).toInt();

        if (key == QLatin1String("toggle_key")) {
            auto *edit = new QLineEdit;
            if (index >= 0 && index < options.size())
                edit->setText(options.at(index).toString());
            row->addWidget(edit, 1);
            return row;
        }

        auto *combo = new QComboBox;
        for (const QJsonValue &option : options)
            combo->addItem(option.toVariant().toString());
        if (index >= 0 && index < combo->count())
            combo->setCurrentIndex(index);
        row->addWidget(combo, 1);
        return row;
    }

    auto *lineEdit = new QLineEdit;
    lineEdit->setText(value.toVariant().toString());
    row->addWidget(lineEdit, 1);
    return row;
}

QJsonObject ConfigWindow::extractFromLayout(QLayout *layout) const {
    QJsonObject result;

    for (int i = 0; i < layout->count(); ++i) {
        QLayoutItem *item = layout->itemAt(i);
        QWidget *widget = item->widget();
        QLayout *subLayout = item->layout();

        auto *group = qobject_cast<QGroupBox *>(widget);
        if (!group && subLayout && subLayout->count() == 1)
            group = qobject_cast<QGroupBox *>(subLayout->itemAt(0)->widget());

        if (group) {
            result.insert(widgetKey(group, group->title()), extractFromLayout(group->layout()));
            continue;
        }

        if (!subLayout)
            continue;

        if (auto *hbox = qobject_cast<QHBoxLayout *>(subLayout)) {
            auto *label = qobject_cast<QLabel *>(hbox->itemAt(0)->widget());
            QWidget *valueWidget = hbox->itemAt(1)->widget();
            const QString key = widgetKey(label, label->text());

            if (auto *checkbox = qobject_cast<QCheckBox *>(valueWidget)) {
                result.insert(key, checkbox->isChecked());
            } else if (auto *lineEdit = qobject_cast<QLineEdit *>(valueWidget)) {
                result.insert(key, parseLineEditValue(lineEdit->text()));
            } else if (auto *combo = qobject_cast<QComboBox *>(valueWidget)) {
                QJsonArray options;
                for (int j = 0; j < combo->count(); ++j)
                    options.append(combo->itemText(j));
                result.insert(key, QJsonArray{options, combo->currentIndex()});
            }
        }
    }

    return result;
}

QJsonValue ConfigWindow::parseLineEditValue(const QString &text) {
    bool intOk = false;
    if (const int intValue = text.toInt(&intOk); intOk)
        return intValue;

    bool doubleOk = false;
    if (const double doubleValue = text.toDouble(&doubleOk); doubleOk)
        return doubleValue;

    return text;
}
