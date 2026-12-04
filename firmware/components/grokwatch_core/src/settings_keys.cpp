#include "grokwatch/settings_keys.hpp"
#include "grokwatch/brightness.hpp"

namespace grokwatch {
void SettingsKeys::sample(Millis now, bool up, bool down, State state, SettingsMenu& menu,
                          VolumeControl& volume, int& brightness, int networks) {
    const auto page = menu.page();
    const auto prior = keys_.pressed();
    if (page != lastPage_ && prior != 0) suppressSingle_ = true;
    lastPage_ = page;
    const bool volumePage = page == SettingsPage::Closed || page == SettingsPage::Volume;
    // VolumeKeys supplies debounce and repeat for all pages. Map brightness endpoints
    // to its endpoints so a held key also stops repeating at the brightness limit.
    int level = defaultVolumeLevel;
    if (volumePage) level = volume.level();
    if (page == SettingsPage::Brightness)
        level = brightness == 1 ? 0 : brightness == 8 ? volumeSteps : brightness;
    const int next = keys_.sample(now, up, down, level);
    const auto pressed = keys_.pressed();
    if (pressed != 0 || prior != 0) {
        if (menu.open()) menu.activity(now);
    }

    if (pressed == 0) {
        chordArmed_ = true;
        chordDone_ = false;
        chordAt_.reset();
    }
    if (pressed == 3) {
        if (!chordArmed_ || chordDone_) return;
        if (!chordAt_) {
            chordAt_ = now;
            if (firstStep_ && now - *firstStep_ > 300) firstStep_.reset();
        }
        if (now - *chordAt_ < 1000) return;
        chordDone_ = true;
        if (menu.open()) {
            menu.close();
        } else if (settingsMayOpen(state)) {
            if (firstStep_) volume.setLevel(beforeStep_);
            menu.show(now);
        }
        return;
    }
    if (chordAt_) {
        chordAt_.reset();
        chordDone_ = pressed != 0;
    }
    if (pressed == 0 || prior == 3) firstStep_.reset();

    if (!suppressSingle_ && next != level) {
        const int direction = next > level ? 1 : -1;
        if (volumePage) {
            if (page == SettingsPage::Closed && prior == 0 && pressed != 0) {
                beforeStep_ = level;
                firstStep_ = now;
            }
            volume.setLevel(next);
        } else if (page == SettingsPage::Brightness) {
            brightness = clampBrightness(brightness + direction);
        } else if (pressed != prior && pressed != 0) {
            menu.move(-direction, now, networks);
        }
    }
    if (pressed == 0) suppressSingle_ = false;
}
}
