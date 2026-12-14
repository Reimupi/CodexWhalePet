#pragma once

#include <CubismFramework.hpp>
#include <Id/CubismIdManager.hpp>
#include <Model/CubismModel.hpp>
#include <QJsonObject>
#include <algorithm>
#include <cmath>

// The model's original VTube Studio setup maps face rotation to PositionX/Y/Z,
// which its physics rig uses to drive the body and secondary motion.
class FaceBodyTracking final
{
public:
    void reset() { for (float& value : angles_) value = 0.0F; }

    void update(Csm::CubismModel& model, const QJsonObject& values, float seconds)
    {
        static constexpr const char* inputs[] = {"FaceAngleX", "FaceAngleY", "FaceAngleZ"};
        static constexpr const char* outputs[] = {"PositionX", "PositionY", "PositionZ"};
        const float blend = 1.0F - std::exp(-std::clamp(seconds, 0.0F, 0.1F) / 0.28F);
        auto* ids = Csm::CubismFramework::GetIdManager();
        for (int i = 0; i < 3; ++i)
        {
            const auto value = values.value(QLatin1String(inputs[i]));
            if (!value.isDouble()) continue;
            const float target = std::clamp(static_cast<float>(value.toDouble()), -30.0F, 30.0F);
            angles_[i] += (target - angles_[i]) * blend;
            model.SetParameterValue(ids->GetId(outputs[i]), angles_[i]);
        }
    }
private:
    float angles_[3] = {};
};
