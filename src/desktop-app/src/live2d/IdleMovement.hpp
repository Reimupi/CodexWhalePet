#pragma once

#include <CubismDefaultParameterId.hpp>
#include <CubismFramework.hpp>
#include <Id/CubismIdManager.hpp>
#include <Model/CubismModel.hpp>

#include <cmath>

// Apply before the look and physics updaters, so secondary motion follows it.
inline void applyIdleMovement(Csm::CubismModel& model, const float seconds)
{
    constexpr float pi = 3.14159265358979323846F;
    auto* ids = Csm::CubismFramework::GetIdManager();
    const float breath = 0.5F + 0.5F * std::sin(2.0F * pi * seconds / 2.7F);
    const float sway = std::sin(2.0F * pi * seconds / 8.0F);
    const float tilt = std::sin(2.0F * pi * seconds / 8.0F + 0.45F);
    model.SetParameterValue(ids->GetId(Csm::DefaultParameterId::ParamBreath), breath);
    model.AddParameterValue(ids->GetId("AngleX"), 6.0F * sway);
    model.AddParameterValue(ids->GetId("AngleZ"), 3.5F * tilt);
    model.AddParameterValue(ids->GetId("PositionX"), 2.5F * sway);
}
