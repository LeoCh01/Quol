#include "core/AppSettingsManager.hpp"
#include "core/JsonFile.hpp"

#include <utility>

AppSettingsManager::AppSettingsManager(QString settingsPath, QObject *parent)
    : QObject(parent), m_settingsPath(std::move(settingsPath)) {
}

bool AppSettingsManager::load() {
    m_data = readJsonObjectFile(m_settingsPath);
    return !m_data.isEmpty();
}

bool AppSettingsManager::save() const {
    return writeJsonObjectFile(m_settingsPath, m_data);
}

const QJsonObject &AppSettingsManager::data() const {
    return m_data;
}

void AppSettingsManager::setValue(const QString &key, const QJsonValue &value) {
    m_data.insert(key, value);
}

QString AppSettingsManager::settingString(const QString &key, const QString &defaultValue) const {
    const QString text = m_data.value(key).toString().trimmed();
    return text.isEmpty() ? defaultValue : text;
}
