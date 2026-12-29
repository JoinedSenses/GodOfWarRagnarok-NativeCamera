#pragma once
#include <algorithm>
#include <cstddef>
#include <cmath>

// Store half-units as integers: 0 = native camera, 1..16 = 0.5..8.0.
// This avoids float rounding in the INI and in the atomic setting.
namespace CameraDistance {
inline constexpr int kMin = 0, kMax = 16;
inline constexpr float kStep = 0.5f;
inline constexpr std::size_t kOrbitDistanceOffset = 0x18;
inline bool FromSlider(float value, int& units) noexcept {
    if (!std::isfinite(value)) return false;
    units = static_cast<int>(std::lround(std::clamp(value / kStep,
        static_cast<float>(kMin), static_cast<float>(kMax))));
    return true;
}
inline float ToSlider(int units) noexcept { return units * kStep; }

// A requested absolute orbit radius, not an additive or multiplying
// adjustment. Skip invalid, degenerate or unsupported native distances.
inline float Requested(float nativeDistance, int units) noexcept {
    if (units <= kMin || units > kMax || !std::isfinite(nativeDistance) ||
        nativeDistance < 0.1f || nativeDistance > 1000.0f) return nativeDistance;
    return ToSlider(units);
}
} // namespace CameraDistance
