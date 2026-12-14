#include "live2d/CubismRuntime.hpp"
#include "live2d/IdleMovement.hpp"
#include "live2d/PointerTracking.hpp"
#include "live2d/StateExpressions.hpp"
#include "live2d/FaceBodyTracking.hpp"
#include "live2d/FaceEyeMapping.hpp"
#include <Model/CubismUserModel.hpp>
#include <Model/CubismModel.hpp>
#include <Id/CubismIdManager.hpp>
#include <Motion/CubismMotionManager.hpp>
#include <Physics/CubismPhysics.hpp>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QDebug>
#include <QJsonArray>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <cmath>
#include <vector>

class TestModel : public Csm::CubismUserModel
{
public:
    bool open(const QString& path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return false;
        const auto data = file.readAll();
        LoadModel(reinterpret_cast<const Csm::csmByte*>(data.constData()), data.size());
        if (!_model) return false;
        _model->SaveParameters();
        return true;
    }
    float value(const char* id)
    {
        return _model->GetParameterValue(Csm::CubismFramework::GetIdManager()->GetId(id));
    }
    bool checkIdle(const QString& physicsPath)
    {
        auto* ids = Csm::CubismFramework::GetIdManager();
        const auto breathId = ids->GetId(Csm::DefaultParameterId::ParamBreath);
        if (_model->GetParameterIndex(breathId) >= _model->GetParameterCount()) return false;
        QFile physicsFile(physicsPath);
        if (!physicsFile.open(QIODevice::ReadOnly)) return false;
        const auto physicsBytes = physicsFile.readAll();
        LoadPhysics(reinterpret_cast<const Csm::csmByte*>(physicsBytes.constData()), physicsBytes.size());
        if (!_physics) return false;
        auto vertices = [this]() {
            std::vector<float> result;
            for (int i = 0; i < _model->GetDrawableCount(); ++i)
            {
                const auto* data = _model->GetDrawableVertices(i);
                const int count = 2 * _model->GetDrawableVertexCount(i);
                if (count > 0) result.insert(result.end(), data, data + count);
            }
            return result;
        };
        _model->LoadParameters();
        _model->SetParameterValue(breathId, 0.0F);
        _physics->Stabilization(_model);
        _model->Update();
        const auto before = vertices();
        _model->LoadParameters();
        _model->SetParameterValue(breathId, 1.0F);
        _physics->Stabilization(_model);
        _model->Update();
        const auto after = vertices();
        bool breathMovesGeometry = false;
        for (size_t i = 0; i < before.size(); ++i)
            if (std::abs(before[i] - after[i]) > 0.0001F) { breathMovesGeometry = true; break; }
        _model->LoadParameters();
        applyIdleMovement(*_model, 2.0F);
        _physics->Stabilization(_model);
        const float right = value("ParamAngleX");
        _model->LoadParameters();
        applyIdleMovement(*_model, 6.0F);
        _physics->Stabilization(_model);
        const float left = value("ParamAngleX");
        return breathMovesGeometry && right * left < 0.0F && std::abs(right - left) > 1.0F;
    }
    bool checkPointerTracking()
    {
        if (!_physics) return false;
        auto* look = Csm::CubismLook::Create();
        configurePointerTracking(*look);
        auto sample = [this, look](float direction) {
            _model->LoadParameters();
            look->UpdateParameters(_model, direction, direction);
            _physics->Stabilization(_model);
            return std::vector<float>{value("ParamAngleX"), value("ParamAngleY"),
                value("ParamEyeBallX"), value("ParamEyeBallY")};
        };
        const auto negative = sample(-1.0F);
        const auto positive = sample(1.0F);
        Csm::CubismLook::Delete(look);
        _model->LoadParameters();
        for (size_t i = 0; i < negative.size(); ++i)
        {
            const float minimumChange = i < 2 ? 2.0F : 0.5F;
            if (negative[i] * positive[i] >= 0.0F
                || std::abs(positive[i] - negative[i]) < minimumChange) return false;
        }
        return true;
    }
    bool checkFaceBodyPhysics()
    {
        if (!_physics) return false;
        FaceBodyTracking body;
        auto sample = [this, &body](int direction) {
            QJsonObject input{{"FaceAngleX", 25 * direction}, {"FaceAngleY", 20 * direction}, {"FaceAngleZ", 20 * direction}};
            for (int i = 0; i < 180; ++i)
            {
                _model->LoadParameters();
                body.update(*_model, input, 1.0F / 60.0F);
                _physics->Evaluate(_model, 1.0F / 60.0F);
            }
            return std::vector<float>{value("ParamBodyAngleX"), value("ParamBodyAngleY"), value("ParamBodyAngleZ")};
        };
        const auto negative = sample(-1);
        const auto positive = sample(1);
        _model->LoadParameters();
        for (size_t i = 0; i < negative.size(); ++i)
            if (std::abs(positive[i] - negative[i]) < 0.5F) return false;
        return true;
    }
    bool checkEyeMapping()
    {
        auto* ids = Csm::CubismFramework::GetIdManager();
        for (const char* eye : {"ParamEyeLOpen", "ParamEyeROpen"})
        {
            const auto id = ids->GetId(eye);
            _model->SetParameterValue(id, mapFaceEyeOpen(0.8F));
            if (_model->GetParameterValue(id) < 1.45F) return false;
            _model->SetParameterValue(id, mapFaceEyeOpen(0.0F));
            if (std::abs(_model->GetParameterValue(id)) > 0.01F) return false;
        }
        _model->LoadParameters();
        return true;
    }
    bool checkSpeakingMouth()
    {
        auto* ids = Csm::CubismFramework::GetIdManager();
        const auto id = ids->GetId("ParamMouthOpenY");
        if (_model->GetParameterIndex(id) >= _model->GetParameterCount()) return false;
        auto vertices = [this]() {
            std::vector<float> result;
            for (int i = 0; i < _model->GetDrawableCount(); ++i) {
                const int count = 2 * _model->GetDrawableVertexCount(i);
                const auto* data = _model->GetDrawableVertices(i);
                if (count > 0) result.insert(result.end(), data, data + count);
            }
            return result;
        };
        _model->LoadParameters();
        _model->SetParameterValue(id, 0.0F);
        _model->Update();
        const auto closed = vertices();
        _model->SetParameterValue(id, 0.8F);
        _model->Update();
        const auto open = vertices();
        _model->LoadParameters();
        for (size_t i = 0; i < closed.size(); ++i)
            if (std::abs(closed[i] - open[i]) > 0.0001F) return true;
        return false;
    }
    bool checkExpressions(const QString& directory)
    {
        StateExpressions expressions;
        expressions.load(directory, QStringLiteral("test-model"));
        auto frame = [this, &expressions]() {
            _model->LoadParameters();
            expressions.update(*_model, 0.016F);
        };
        expressions.setActivity(QStringLiteral("thinking"));
        for (int i = 0; i < 35; ++i) frame();
        if (value("key3") < 0.9F || value("key8") < 0.9F || value("key4") > 0.1F) return false;
        expressions.setActivity(QStringLiteral("working"));
        for (int i = 0; i < 60; ++i)
        {
            frame();
            if (value("key3") > 0.01F && value("key4") > 0.01F) return false;
        }
        if (value("key4") < 0.9F || value("key7") < 0.9F
            || value("key3") > 0.1F || value("key8") > 0.1F
            || value("LeanInput") > -1.0F) return false;
        expressions.setActivity(QStringLiteral("idle"));
        for (int i = 0; i < 35; ++i) frame();
        const bool clear = value("key3") < 0.01F && value("key4") < 0.01F
            && value("key7") < 0.01F && value("key8") < 0.01F
            && std::abs(value("LeanInput")) < 0.01F;
        _model->LoadParameters();
        return clear;
    }
    bool checkExpressionReload(const QString& directory)
    {
        QTemporaryDir temporary;
        if (!temporary.isValid()) return false;
        const QByteArray old = qgetenv("WHALEMAID_TEST_STATE_DIRECTORY");
        qputenv("WHALEMAID_TEST_STATE_DIRECTORY", temporary.path().toUtf8());
        const auto restore = qScopeGuard([old] { if (old.isNull()) qunsetenv("WHALEMAID_TEST_STATE_DIRECTORY"); else qputenv("WHALEMAID_TEST_STATE_DIRECTORY", old); });
        const QString model = QStringLiteral("reload-test");
        QString error;
        QJsonObject config{{"thinking", QJsonArray{QStringLiteral("Exp3/脸红.exp3.json")}}};
        if (!ExpressionBindings::save(model, config, &error)) return false;
        StateExpressions expressions;
        expressions.load(directory, model);
        expressions.setActivity(QStringLiteral("thinking"));
        auto advance = [this, &expressions] { for (int i=0; i<60; ++i) { _model->LoadParameters(); expressions.update(*_model, 0.016F); } };
        advance();
        if (value("key7") < 0.9F || value("key3") > 0.1F) return false;
        config.insert("thinking", QJsonArray{QStringLiteral("Exp3/圈圈眼.exp3.json")});
        if (!ExpressionBindings::save(model, config, &error)) return false;
        expressions.load(directory, model);
        advance();
        const bool applied = value("key3") > 0.9F && value("key7") < 0.1F;
        expressions.setPreview(QJsonArray{QStringLiteral("Exp3/脸红.exp3.json")}, true);
        expressions.setActivity(QStringLiteral("working"));
        advance();
        const bool previewApplied = value("key7") > 0.9F && value("key4") < 0.1F;
        expressions.setPreview({}, false);
        advance();
        const bool restoredLatest = value("key7") > 0.9F && value("key4") > 0.9F;
        _model->LoadParameters();
        return applied && previewApplied && restoredLatest;
    }
    bool play(const QString& path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return false;
        const auto data = file.readAll();
        auto* motion = LoadMotion(reinterpret_cast<const Csm::csmByte*>(data.constData()), data.size(), nullptr);
        if (!motion) return false;
        motion->SetLoop(false);
        motion->SetFadeInTime(0);
        motion->SetFadeOutTime(0);
        _motionManager->StartMotionPriority(motion, true, 1);
        for (int frame = 0; frame < 200 && !_motionManager->IsFinished(); ++frame)
        {
            _model->LoadParameters();
            _motionManager->UpdateMotion(_model, 0.016F);
            _model->SaveParameters();
        }
        return _motionManager->IsFinished();
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (argc != 2 || !CubismRuntime::acquire()) return 1;
    int result = 0;
    {
        const QDir assets(QString::fromLocal8Bit(argv[1]));
        TestModel model;
        if (!model.open(assets.filePath(QStringLiteral("大肥鱼.moc3")))) result = 2;
        else
        {
            const float face = model.value("Param56");
            if (!model.checkIdle(assets.filePath(QStringLiteral("大肥鱼.physics3.json")))) result = 7;
            else if (!model.checkPointerTracking()) result = 9;
            else if (!model.checkFaceBodyPhysics()) result = 10;
            else if (!model.checkEyeMapping()) result = 11;
            else if (!model.checkSpeakingMouth()) result = 12;
            else if (!model.checkExpressions(assets.absolutePath())) result = 8;
            else if (!model.checkExpressionReload(assets.absolutePath())) result = 13;
            else if (!model.play(assets.filePath("Animation/thinking-in.motion3.json"))
                || model.value("Movement2") < 0.9F
                || std::abs(model.value("Param56") - face) > 0.001F) result = 3;
            else if (!model.play(assets.filePath("Animation/thinking-out.motion3.json"))
                || model.value("Movement2") > 0.1F) result = 4;
            else if (!model.play(assets.filePath("Animation/working-in.motion3.json"))
                || model.value("Movement3") < 0.9F) result = 5;
            else if (!model.play(assets.filePath("Animation/working-out.motion3.json"))
                || model.value("Movement3") > 0.1F) result = 6;
        }
    }
    CubismRuntime::release();
    qInfo() << "DeepSeek motion integration result:" << result;
    return result;
}
