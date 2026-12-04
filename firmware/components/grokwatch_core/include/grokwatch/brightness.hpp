#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace grokwatch {
inline constexpr std::array<std::uint8_t, 8> brightnessLevels{32, 64, 96, 127, 160, 192, 224, 255};
inline constexpr int defaultBrightnessLevel = 4;

constexpr int clampBrightness(int level) {
    return std::clamp(level, 1, static_cast<int>(brightnessLevels.size()));
}

constexpr std::uint8_t brightnessValue(int level) {
    return brightnessLevels[clampBrightness(level) - 1];
}
}
