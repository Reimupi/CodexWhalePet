#pragma once

#include <Model/CubismUserModel.hpp>
#include <Id/CubismId.hpp>
#include "live2d/StateExpressions.hpp"
#include "live2d/FaceBodyTracking.hpp"

#include <QByteArray>
#include <QString>
#include <QJsonObject>

#include <vector>

namespace Live2D::Cubism::Framework
{
class CubismModelSettingJson;
}

class PetCubismModel final : public Csm::CubismUserModel
{
public:
    PetCubismModel();
    ~PetCubismModel() override;

    bool load(const QString& assetDirectory, const QString& modelName, int width, int height);
    void update(float deltaSeconds);
    void draw(int width, int height);
    void resize(int width, int height);
    void setPointer(float x, float y);
    void setActivity(const QString& activity);
    void reloadExpressions();
    void previewExpressions(const QJsonArray& selected, bool enabled);
    void setFaceTracking(const QJsonObject& values, bool active);
    void setSpeaking(bool speaking);

private:
    QByteArray readAsset(const QString& relativePath) const;
    bool loadTextures();
    void updateIdleAnimation(float deltaSeconds);
    void updateActivityMotion(float deltaSeconds);
    void releaseOwnedResources();

    QString assetDirectory_;
    QString modelName_;
    Csm::CubismModelSettingJson* modelSetting_ = nullptr;
    std::vector<unsigned int> textureIds_;
    Csm::CubismIdHandle leftEyeOpenParameterId_ = nullptr;
    Csm::CubismIdHandle rightEyeOpenParameterId_ = nullptr;
    float idleAnimationTime_ = 0.0F;
    float nextBlinkTime_ = 1.0F;
    QJsonObject motionBindings_;
    StateExpressions expressions_;
    QString desiredPose_ = QStringLiteral("idle");
    QString currentPose_ = QStringLiteral("idle");
    QString transitionTarget_;
    QJsonObject faceValues_;
    bool faceActive_ = false;
    bool speaking_ = false;
    float speakingTime_ = 0.0F;
    FaceBodyTracking faceBody_;
};
