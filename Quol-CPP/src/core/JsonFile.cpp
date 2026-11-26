#include "core/JsonFile.hpp"

#include <QFile>
#include <QJsonDocument>

QJsonObject readJsonObjectFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool writeJsonObjectFile(const QString &path, const QJsonObject &obj, bool compact) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;
    return file.write(QJsonDocument(obj).toJson(compact ? QJsonDocument::Compact : QJsonDocument::Indented)) >= 0;
}
