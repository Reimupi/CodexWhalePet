#pragma once
#include <QString>
#include <QJsonArray>
#include <functional>
class QWidget;

// Returns true only after an atomic save succeeds.
bool editExpressionBindings(QWidget* parent, const QString& modelDir, const QString& modelName,
                            const std::function<void(const QJsonArray&, bool)>& preview = {});
