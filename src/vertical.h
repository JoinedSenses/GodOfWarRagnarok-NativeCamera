#pragma once
#include <cmath>
#include <algorithm>
#include <cstddef>

namespace CameraVertical {
inline constexpr std::size_t kOrbitYOffset=4;
inline constexpr std::size_t kControllerOrbitOffset=0xbf0;
inline constexpr std::size_t kControllerMatrixOffset=0xec0;
inline constexpr std::size_t kMatrixTranslationYOffset=0x34;
inline constexpr int kMin=-15,kMax=15;
inline constexpr float kStep=0.1f;
inline int FromSlider(float value) noexcept {
    if (!std::isfinite(value)) return 0;
    return static_cast<int>(std::lround(std::clamp(value,-1.5f,1.5f)*10.0f));
}
}
