#pragma once
#include "grokwatch/settings_menu.hpp"
#include "grokwatch/volume.hpp"

namespace grokwatch {
class SettingsKeys {
public:
    void sample(Millis now, bool up, bool down, State state, SettingsMenu& menu,
                VolumeControl& volume, int& brightness, int networks = 0);
    bool takeLogRequest() { return keys_.takeLogRequest(); }

private:
    VolumeKeys keys_;
    SettingsPage lastPage_ = SettingsPage::Closed;
    std::optional<Millis> firstStep_;
    std::optional<Millis> chordAt_;
    int beforeStep_ = 0;
    bool chordArmed_ = false;
    bool chordDone_ = false;
    bool suppressSingle_ = false;
};
}
