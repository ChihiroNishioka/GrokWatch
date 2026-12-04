#pragma once
#include "grokwatch/brightness.hpp"
#include "grokwatch/volume.hpp"

namespace grokwatch {
struct SettingsValues {
    int volume = defaultVolumeLevel;
    int brightness = defaultBrightnessLevel;
    unsigned wifi = 1;
};

std::uint32_t packSettings(SettingsValues values);
SettingsValues unpackSettings(std::uint32_t word);

class SaveScheduler {
public:
    explicit SaveScheduler(std::uint32_t initial) : current_(initial), saved_(initial) {}
    void observe(std::uint32_t value, Millis now);
    bool due(Millis now, bool enabled, bool busy) const;
    void saved(Millis now);
    bool atLimit() const { return writes_ == 100; }

private:
    std::uint32_t current_;
    std::uint32_t saved_;
    Millis changedAt_ = 0;
    Millis savedAt_ = 0;
    unsigned writes_ = 0;
};
}
