#include <GL/glew.h>

#include "live2d/PetCubismModel.hpp"
#include "live2d/MaskBufferSizing.hpp"
#include "live2d/IdleMovement.hpp"
#include "live2d/PointerTracking.hpp"
#include "live2d/FaceEyeMapping.hpp"

#include <CubismDefaultParameterId.hpp>
#include <CubismFramework.hpp>
#include <CubismModelSettingJson.hpp>
#include <Effect/CubismLook.hpp>
#include <Id/CubismIdManager.hpp>
#include <Math/CubismMatrix44.hpp>
#include <Motion/CubismLookUpdater.hpp>
#include <Motion/CubismPhysicsUpdater.hpp>
#include <Motion/CubismPoseUpdater.hpp>
#include <Motion/CubismMotionManager.hpp>
#include <Physics/CubismPhysics.hpp>
#include <Rendering/OpenGL/CubismRenderer_OpenGLES2.hpp>

#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

namespace
{
constexpr Csm::csmFloat32 MaximumFrameDelta = 0.1F;
constexpr float BlinkClosingSeconds = 0.10F;
constexpr float BlinkClosedSeconds = 0.06F;
constexpr float BlinkOpeningSeconds = 0.16F;
}

PetCubismModel::PetCubismModel() = default;

PetCubismModel::~PetCubismModel()
{
    releaseOwnedResources();
}

QByteArray PetCubismModel::readAsset(const QString& relativePath) const
{
    if (relativePath.isEmpty())
    {
        return {};
    }

    QFile file(QDir(assetDirectory_).filePath(relativePath));
    if (!file.open(QIODevice::ReadOnly))
    {
        qWarning().noquote() << "Live2D asset could not be read:" << file.fileName();
        return {};
    }
    return file.readAll();
}

bool PetCubismModel::load(
    const QString& assetDirectory,
    const QString& modelName,
    const int width,
    const int height)
{
    assetDirectory_ = QDir(assetDirectory).absolutePath();
    modelName_ = modelName;
    _updating = true;
    _initialized = false;

    const QByteArray settingBytes = readAsset(modelName_ + QStringLiteral(".model3.json"));
    if (settingBytes.isEmpty())
    {
        return false;
    }

    modelSetting_ = new Csm::CubismModelSettingJson(
        reinterpret_cast<const Csm::csmByte*>(settingBytes.constData()),
        static_cast<Csm::csmSizeInt>(settingBytes.size()));

    const QByteArray mocBytes = readAsset(QString::fromUtf8(modelSetting_->GetModelFileName()));
    if (mocBytes.isEmpty())
    {
        return false;
    }
    LoadModel(
        reinterpret_cast<const Csm::csmByte*>(mocBytes.constData()),
        static_cast<Csm::csmSizeInt>(mocBytes.size()));
    if (!_model)
    {
        return false;
    }

    const QByteArray poseBytes = readAsset(QString::fromUtf8(modelSetting_->GetPoseFileName()));
    if (!poseBytes.isEmpty())
    {
        LoadPose(
            reinterpret_cast<const Csm::csmByte*>(poseBytes.constData()),
            static_cast<Csm::csmSizeInt>(poseBytes.size()));
        if (_pose)
        {
            _updateScheduler.AddUpdatableList(CSM_NEW Csm::CubismPoseUpdater(*_pose));
        }
    }

    const QByteArray physicsBytes = readAsset(QString::fromUtf8(modelSetting_->GetPhysicsFileName()));
    if (!physicsBytes.isEmpty())
    {
        LoadPhysics(
            reinterpret_cast<const Csm::csmByte*>(physicsBytes.constData()),
            static_cast<Csm::csmSizeInt>(physicsBytes.size()));
        if (_physics)
        {
            _updateScheduler.AddUpdatableList(CSM_NEW Csm::CubismPhysicsUpdater(*_physics));
        }
    }

    const QByteArray userDataBytes = readAsset(QString::fromUtf8(modelSetting_->GetUserDataFile()));
    if (!userDataBytes.isEmpty())
    {
        LoadUserData(
            reinterpret_cast<const Csm::csmByte*>(userDataBytes.constData()),
            static_cast<Csm::csmSizeInt>(userDataBytes.size()));
    }

    auto* idManager = Csm::CubismFramework::GetIdManager();
    leftEyeOpenParameterId_ = idManager->GetId(Csm::DefaultParameterId::ParamEyeLOpen);
    rightEyeOpenParameterId_ = idManager->GetId(Csm::DefaultParameterId::ParamEyeROpen);

    _look = Csm::CubismLook::Create();
    configurePointerTracking(*_look);
    _updateScheduler.AddUpdatableList(CSM_NEW Csm::CubismLookUpdater(*_look, *_dragManager));

    _updateScheduler.SortUpdatableList();

    Csm::csmMap<Csm::csmString, Csm::csmFloat32> layout;
    modelSetting_->GetLayoutMap(layout);
    _modelMatrix->SetupFromLayout(layout);
    _model->SaveParameters();
    motionBindings_ = QJsonDocument::fromJson(readAsset(QStringLiteral("motion-bindings.json"))).object();
    expressions_.load(assetDirectory_, modelName_);

    const int maskBuffers = maskBufferCount(
        _model->GetDrawableCount(), _model->GetDrawableMaskCounts(), _model->GetDrawableMasks());
    qInfo() << "Live2D mask buffers:" << maskBuffers;
    CreateRenderer(
        static_cast<Csm::csmUint32>(std::max(width, 1)),
        static_cast<Csm::csmUint32>(std::max(height, 1)),
        maskBuffers);
    // The SDK defaults to a 256px atlas shared by many clipping contexts.
    // This model has 49 contexts, so large masked areas otherwise get only a
    // small fraction of that resolution and show visibly blocky edges.
    GLint maxTextureSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    const int maskSize = std::max(256, std::min(1024, static_cast<int>(maxTextureSize)));
    auto* renderer = GetRenderer<Csm::Rendering::CubismRenderer_OpenGLES2>();
    if (renderer)
    {
        renderer->SetDrawableClippingMaskBufferSize(static_cast<float>(maskSize), static_cast<float>(maskSize));
        renderer->SetOffscreenClippingMaskBufferSize(static_cast<float>(maskSize), static_cast<float>(maskSize));
        qInfo() << "Live2D mask atlas:" << maskSize << "samples requested:" << 4;
    }
    if (!loadTextures())
    {
        return false;
    }

    _updating = false;
    _initialized = true;
    return true;
}

bool PetCubismModel::loadTextures()
{
    auto* renderer = GetRenderer<Csm::Rendering::CubismRenderer_OpenGLES2>();
    if (!renderer)
    {
        return false;
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (Csm::csmInt32 index = 0; index < modelSetting_->GetTextureCount(); ++index)
    {
        const QString relativePath = QString::fromUtf8(modelSetting_->GetTextureFileName(index));
        if (relativePath.isEmpty())
        {
            continue;
        }

        QImage image(QDir(assetDirectory_).filePath(relativePath));
        if (image.isNull())
        {
            qWarning().noquote() << "Live2D texture could not be read:" << relativePath;
            return false;
        }
        image = image.convertToFormat(QImage::Format_RGBA8888);

        GLuint texture = 0;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA,
            image.width(),
            image.height(),
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            image.constBits());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        textureIds_.push_back(texture);
        renderer->BindTexture(index, texture);
    }
    renderer->IsPremultipliedAlpha(false);
    return !textureIds_.empty();
}

void PetCubismModel::update(const float deltaSeconds)
{
    if (!_model || !modelSetting_)
    {
        return;
    }

    const float frameDelta = std::clamp(deltaSeconds, 0.0F, MaximumFrameDelta);

    _model->LoadParameters();
    updateActivityMotion(frameDelta);
    _model->SaveParameters();
    expressions_.update(*_model, frameDelta);
    updateIdleAnimation(frameDelta);
    if (speaking_ && !faceActive_)
    {
        speakingTime_ += frameDelta;
        const float syllable = 0.5F + 0.5F * std::sin(speakingTime_ * 16.0F);
        const float variation = 0.65F + 0.35F * std::sin(speakingTime_ * 3.1F);
        _model->SetParameterValue(Csm::CubismFramework::GetIdManager()->GetId("ParamMouthOpenY"), syllable * variation * 0.8F);
    }
    if (faceActive_)
    {
        faceBody_.update(*_model, faceValues_, frameDelta);
        auto* ids = Csm::CubismFramework::GetIdManager();
        const auto apply = [this, ids](const char* source, const char* target, float min, float max) {
            const auto v = faceValues_.value(QLatin1String(source));
            if (v.isDouble()) _model->SetParameterValue(ids->GetId(target), std::clamp(static_cast<float>(v.toDouble()), min, max));
        };
        apply("FaceAngleX", "AngleX", -30, 30);
        apply("FaceAngleY", "AngleY", -30, 30);
        apply("FaceAngleZ", "AngleZ", -30, 30);
        // The model's VTube Studio settings map input 0..0.8 to 0..1.5.
        const auto applyEye = [this, ids](const char* source, const char* target) {
            const auto v = faceValues_.value(QLatin1String(source));
            if (v.isDouble()) _model->SetParameterValue(ids->GetId(target), mapFaceEyeOpen(static_cast<float>(v.toDouble())));
        };
        applyEye("EyeOpenLeft", "ParamEyeLOpen");
        applyEye("EyeOpenRight", "ParamEyeROpen");
        apply("MouthOpen", "ParamMouthOpenY", 0, 1);
        apply("MouthSmile", "ParamMouthForm", -1, 1);
        apply("EyeLeftX", "ParamEyeBallX", -1, 1);
        apply("EyeLeftY", "ParamEyeBallY", -1, 1);
    }
    _updateScheduler.OnLateUpdate(_model, frameDelta);
    _model->Update();
}

void PetCubismModel::setFaceTracking(const QJsonObject& values, bool active)
{
    if (!active) faceBody_.reset();
    faceValues_ = values;
    faceActive_ = active;
}

void PetCubismModel::setSpeaking(bool speaking)
{
    speaking_ = speaking;
    if (!speaking) speakingTime_ = 0.0F;
}

void PetCubismModel::setActivity(const QString& activity)
{
    desiredPose_ = motionBindings_.contains(activity) ? activity : QStringLiteral("idle");
    expressions_.setActivity(activity);
}

void PetCubismModel::reloadExpressions()
{
    expressions_.load(assetDirectory_, modelName_);
}

void PetCubismModel::previewExpressions(const QJsonArray& selected, bool enabled)
{
    expressions_.setPreview(selected, enabled);
}

void PetCubismModel::updateActivityMotion(const float deltaSeconds)
{
    if (!_motionManager->IsFinished())
    {
        _motionManager->UpdateMotion(_model, deltaSeconds);
        if (!_motionManager->IsFinished()) return;
        currentPose_ = transitionTarget_;
        transitionTarget_.clear();
    }
    if (currentPose_ == desiredPose_) return;

    const bool returning = currentPose_ != QStringLiteral("idle");
    const QString motionPose = returning ? currentPose_ : desiredPose_;
    const QString nextPose = returning ? QStringLiteral("idle") : desiredPose_;
    const auto binding = motionBindings_.value(motionPose).toObject();
    const QString filename = binding.value(returning ? QStringLiteral("leave") : QStringLiteral("enter")).toString();
    const QByteArray bytes = readAsset(filename);
    if (bytes.isEmpty())
    {
        qWarning() << "Missing activity motion for" << motionPose;
        currentPose_ = nextPose;
        return;
    }
    auto* motion = LoadMotion(reinterpret_cast<const Csm::csmByte*>(bytes.constData()),
        static_cast<Csm::csmSizeInt>(bytes.size()), nullptr);
    if (!motion)
    {
        currentPose_ = nextPose;
        return;
    }
    motion->SetLoop(false);
    motion->SetFadeInTime(0.0F);
    motion->SetFadeOutTime(0.0F);
    transitionTarget_ = nextPose;
    _motionManager->StartMotionPriority(motion, true, 1);
}

void PetCubismModel::updateIdleAnimation(const float deltaSeconds)
{
    idleAnimationTime_ += deltaSeconds;

    applyIdleMovement(*_model, idleAnimationTime_);

    float eyeOpen = 1.0F;
    if (idleAnimationTime_ >= nextBlinkTime_)
    {
        const float elapsed = idleAnimationTime_ - nextBlinkTime_;
        if (elapsed < BlinkClosingSeconds)
        {
            eyeOpen = 1.0F - elapsed / BlinkClosingSeconds;
        }
        else if (elapsed < BlinkClosingSeconds + BlinkClosedSeconds)
        {
            eyeOpen = 0.0F;
        }
        else if (elapsed < BlinkClosingSeconds + BlinkClosedSeconds + BlinkOpeningSeconds)
        {
            eyeOpen = (elapsed - BlinkClosingSeconds - BlinkClosedSeconds)
                / BlinkOpeningSeconds;
        }
        else
        {
            const float variation = 0.5F + 0.5F * std::sin(idleAnimationTime_ * 1.731F);
            nextBlinkTime_ = idleAnimationTime_ + 3.0F + 2.0F * variation;
            eyeOpen = 1.0F;
        }
    }
    eyeOpen = std::clamp(eyeOpen, 0.0F, 1.0F);
    _model->SetParameterValue(leftEyeOpenParameterId_, eyeOpen);
    _model->SetParameterValue(rightEyeOpenParameterId_, eyeOpen);
}

void PetCubismModel::draw(const int width, const int height)
{
    if (!_model || width <= 0 || height <= 0)
    {
        return;
    }

    Csm::CubismMatrix44 projection;
    projection.LoadIdentity();
    if (_model->GetCanvasWidth() > 1.0F && width < height)
    {
        _modelMatrix->SetWidth(2.0F);
        projection.Scale(1.0F, static_cast<float>(width) / static_cast<float>(height));
    }
    else
    {
        projection.Scale(static_cast<float>(height) / static_cast<float>(width), 1.0F);
    }

    projection.MultiplyByMatrix(_modelMatrix);
    auto* renderer = GetRenderer<Csm::Rendering::CubismRenderer_OpenGLES2>();
    renderer->SetMvpMatrix(&projection);
    renderer->DrawModel();
}

void PetCubismModel::resize(const int width, const int height)
{
    if (_model && width > 0 && height > 0)
    {
        SetRenderTargetSize(
            static_cast<Csm::csmUint32>(width),
            static_cast<Csm::csmUint32>(height));
    }
}

void PetCubismModel::setPointer(const float x, const float y)
{
    SetDragging(
        std::clamp(x, -1.0F, 1.0F),
        std::clamp(y, -1.0F, 1.0F));
}

void PetCubismModel::releaseOwnedResources()
{
    DeleteRenderer();
    if (!textureIds_.empty())
    {
        glDeleteTextures(
            static_cast<GLsizei>(textureIds_.size()),
            reinterpret_cast<const GLuint*>(textureIds_.data()));
        textureIds_.clear();
    }

    delete modelSetting_;
    modelSetting_ = nullptr;
}
