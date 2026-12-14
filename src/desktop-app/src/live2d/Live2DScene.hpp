#pragma once

#include <QElapsedTimer>
#include <QString>
#include <QJsonObject>

#include <memory>

class PetCubismModel;

class Live2DScene final
{
public:
    Live2DScene();
    ~Live2DScene();

    bool initialize(
        const QString& assetDirectory,
        const QString& modelName,
        int width,
        int height);
    void render(int width, int height);
    void resize(int width, int height);
    void setPointer(float x, float y);
    void setActivity(const QString& activity);
    void reloadExpressions();
    void previewExpressions(const QJsonArray& selected, bool enabled);
    void setFaceTracking(const QJsonObject& values, bool active);
    void setSpeaking(bool speaking);

private:
    std::unique_ptr<PetCubismModel> model_;
    QElapsedTimer frameTimer_;
    bool runtimeAcquired_ = false;
};
