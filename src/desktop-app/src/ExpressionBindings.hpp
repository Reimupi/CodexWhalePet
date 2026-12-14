#pragma once

#include "PlatformPaths.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

// Per-model overrides live outside the program/build directory.
class ExpressionBindings final
{
public:
    static QString overridePath(const QString& modelName)
    {
        const QString safeName = QFileInfo(modelName).fileName();
        return QDir(PlatformPaths::stateDirectory()).filePath(
            QStringLiteral("models/") + safeName + QStringLiteral("/expression-bindings.json"));
    }

    static QJsonObject load(const QString& modelDir, const QString& modelName)
    {
        QFile defaults(QDir(modelDir).filePath(QStringLiteral("expression-bindings.json")));
        QJsonObject result;
        if (defaults.open(QIODevice::ReadOnly)) result = QJsonDocument::fromJson(defaults.readAll()).object();
        QFile overrides(overridePath(modelName));
        if (overrides.open(QIODevice::ReadOnly))
        {
            const QJsonDocument document = QJsonDocument::fromJson(overrides.readAll());
            if (document.isObject())
            {
                const QJsonObject saved = document.object();
                for (auto it = saved.begin(), end = saved.end(); it != end; ++it)
                    result.insert(it.key(), it.value());
            }
        }
        return result;
    }

    static bool save(const QString& modelName, const QJsonObject& bindings, QString* error)
    {
        const QString path = overridePath(modelName);
        if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        {
            if (error) *error = QStringLiteral("无法创建配置目录");
            return false;
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) { if (error) *error = file.errorString(); return false; }
        const QByteArray json = QJsonDocument(bindings).toJson(QJsonDocument::Indented);
        if (file.write(json) != json.size() || !file.commit()) { if (error) *error = file.errorString(); return false; }
        return true;
    }
};
