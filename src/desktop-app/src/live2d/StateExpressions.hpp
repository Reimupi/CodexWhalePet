#pragma once

#include <Motion/CubismExpressionMotion.hpp>
#include "ExpressionBindings.hpp"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QDebug>
#include <algorithm>

// Each exp3 is applied independently so multiple expressions can coexist.
// Weights are applied after restoring the model's saved motion parameters.
class StateExpressions final
{
public:
    ~StateExpressions()
    {
        for (auto& entry : entries_) Csm::ACubismMotion::Delete(entry.motion);
    }
    StateExpressions() = default;
    StateExpressions(const StateExpressions&) = delete;
    StateExpressions& operator=(const StateExpressions&) = delete;

    void load(const QString& directory, const QString& modelName)
    {
        for (auto& entry : entries_) Csm::ACubismMotion::Delete(entry.motion);
        entries_.clear();
        directory_ = directory;
        bindings_ = ExpressionBindings::load(directory, modelName);
        for (auto it = bindings_.begin(); it != bindings_.end(); ++it)
        {
            for (const auto& item : it.value().toArray())
            {
                const QString path = item.toString();
                loadExpression(path);
            }
        }
        setActivity(currentActivity_);
    }

    void setActivity(const QString& activity)
    {
        currentActivity_ = activity;
        if (previewActive_) return;
        applyTargets(bindings_.value(activity).toArray());
    }

    void setPreview(const QJsonArray& selected, bool enabled)
    {
        previewActive_ = enabled;
        applyTargets(enabled ? selected : bindings_.value(currentActivity_).toArray());
    }

private:
    void applyTargets(const QJsonArray& selected)
    {
        targets_.clear();
        for (const auto& item : selected) {
            const QString path = item.toString();
            if (loadExpression(path)) targets_.insert(path);
        }
    }

public:
    void update(Csm::CubismModel& model, float deltaSeconds)
    {
        const float step = std::clamp(deltaSeconds / 0.35F, 0.0F, 1.0F);
        bool fadingOut = false;
        for (auto it = entries_.begin(); it != entries_.end(); ++it)
        {
            if (!targets_.contains(it.key()))
            {
                it->weight = std::max(0.0F, it->weight - step);
                fadingOut |= it->weight > 0.0F;
            }
        }
        for (auto it = entries_.begin(); it != entries_.end(); ++it)
        {
            if (targets_.contains(it.key()) && !fadingOut)
                it->weight = std::min(1.0F, it->weight + step);
            if (it->weight > 0.0F)
                it->motion->DoUpdateParameters(&model, 0.0F, it->weight, nullptr);
        }
    }

private:
    struct Entry { Csm::CubismExpressionMotion* motion; float weight; };
    bool loadExpression(const QString& path)
    {
        if (entries_.contains(path)) return true;
        if (!path.startsWith(QStringLiteral("Exp3/")) || path.contains(QStringLiteral(".."))
            || !path.endsWith(QStringLiteral(".exp3.json"))) return false;
        QFile file(QDir(directory_).filePath(path));
        if (!file.open(QIODevice::ReadOnly)) return false;
        const QByteArray data = file.readAll();
        auto* motion = Csm::CubismExpressionMotion::Create(
            reinterpret_cast<const Csm::csmByte*>(data.constData()), static_cast<Csm::csmSizeInt>(data.size()));
        if (!motion) return false;
        entries_.insert(path, {motion, 0.0F});
        return true;
    }
    QJsonObject bindings_;
    QMap<QString, Entry> entries_;
    QSet<QString> targets_;
    QString currentActivity_ = QStringLiteral("idle");
    QString directory_;
    bool previewActive_ = false;
};
