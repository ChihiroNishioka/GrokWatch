#include "grokwatch/settings_store.hpp"

namespace grokwatch {
std::uint32_t packSettings(SettingsValues values) {
    return 1u | (static_cast<std::uint32_t>(values.volume) << 8) |
           (static_cast<std::uint32_t>(values.brightness) << 16) | (values.wifi << 24);
}

SettingsValues unpackSettings(std::uint32_t word) {
    SettingsValues values;
    if ((word & 255) != 1) return values;
    const auto volume = static_cast<int>((word >> 8) & 255);
    const auto brightness = static_cast<int>((word >> 16) & 255);
    const auto slot = word >> 24;
    if (volume <= volumeSteps) values.volume = volume;
    if (brightness == clampBrightness(brightness)) values.brightness = brightness;
    if (slot >= 1 && slot <= 3) values.wifi = slot;
    return values;
}

void SaveScheduler::observe(std::uint32_t value, Millis now) {
    if (current_ == value) return;
    current_ = value;
    changedAt_ = now;
}

bool SaveScheduler::due(Millis now, bool enabled, bool busy) const {
    return enabled && !busy && !atLimit() && current_ != saved_ && now - changedAt_ >= 5000 &&
           (writes_ == 0 || now - savedAt_ >= 60000);
}

void SaveScheduler::saved(Millis now) {
    saved_ = current_;
    savedAt_ = now;
    ++writes_;
}
}
