#pragma once
#include <cstdint>

namespace CameraFeatures {
enum class Result { Ready, Unavailable, Failed };
struct Availability {
    bool fov=false, distance=false, vertical=false, horizontal=false;
};
bool PrepareCinematics();
bool AllowOverrides() noexcept;
Result PrepareFov();
Result PrepareOrbit(Availability& available);
inline bool Prepare(Availability& available) {
    available={};
    if (!PrepareCinematics()) return false;
    const auto fov=PrepareFov();
    if (fov==Result::Failed) return false;
    available.fov=fov==Result::Ready;
    const auto orbit=PrepareOrbit(available);
    return orbit!=Result::Failed && (available.fov || available.distance);
}
void SetFov(float value,uint32_t configured);
void SetDistance(float value,uint32_t configured);
void SetVertical(float value,uint32_t configured);
void SetHorizontal(float value,uint32_t configured);
void SetCinematics(float value,uint32_t configured);
}
