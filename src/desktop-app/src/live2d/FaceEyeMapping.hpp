#pragma once
#include <algorithm>

// Derived from the model's original VTube Studio parameter settings.
inline float mapFaceEyeOpen(float value)
{
    return std::clamp(value * (1.5F / 0.8F), 0.0F, 1.5F);
}
