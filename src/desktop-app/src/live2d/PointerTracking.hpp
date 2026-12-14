#pragma once

#include <CubismDefaultParameterId.hpp>
#include <Effect/CubismLook.hpp>
#include <Id/CubismIdManager.hpp>

// DeepSeek's physics maps AngleX/Y/Z and PositionX to the rendered head and body.
inline void configurePointerTracking(Csm::CubismLook& look)
{
    auto* ids = Csm::CubismFramework::GetIdManager();
    Csm::csmVector<Csm::CubismLook::LookParameterData> parameters;
    parameters.PushBack({ids->GetId("AngleX"), 20.0F});
    parameters.PushBack({ids->GetId("AngleY"), 0.0F, 18.0F});
    parameters.PushBack({ids->GetId("AngleZ"), 0.0F, 0.0F, -6.0F});
    parameters.PushBack({ids->GetId("PositionX"), 4.0F});
    parameters.PushBack({ids->GetId(Csm::DefaultParameterId::ParamEyeBallX), 0.8F});
    parameters.PushBack({ids->GetId(Csm::DefaultParameterId::ParamEyeBallY), 0.0F, 0.8F});
    look.SetParameters(parameters);
}
