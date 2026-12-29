#pragma once
#include "vertical.h"
namespace CameraHorizontal {
inline constexpr std::size_t kRightX=0, kRightZ=8;
inline int FromSlider(float value) noexcept { return CameraVertical::FromSlider(value); }
// Use camera-relative +X projected into the world horizontal plane.
// Normalizing makes the requested lateral distance independent of roll.
inline bool Delta(float x,float z,int tenths,float& dx,float& dz) noexcept {
    if (!tenths || tenths<CameraVertical::kMin || tenths>CameraVertical::kMax ||
        !std::isfinite(x) || !std::isfinite(z)) return false;
    const float length2=x*x+z*z;
    if (!std::isfinite(length2) || length2<0.0001f || length2>1.01f) return false;
    const float scale=static_cast<float>(tenths)*CameraVertical::kStep/std::sqrt(length2);
    dx=x*scale; dz=z*scale;
    return std::isfinite(dx) && std::isfinite(dz);
}
}
