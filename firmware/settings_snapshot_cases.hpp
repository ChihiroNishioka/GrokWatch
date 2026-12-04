#pragma once
#include "grokwatch/settings_scene.hpp"

namespace grokwatch {
inline constexpr std::array settingsSnapshotNames{
    "01-menu-volume", "02-menu-brightness", "03-menu-wifi", "04-menu-version", "05-menu-back",
    "06-volume", "07-brightness", "08-wifi", "09-confirm", "10-connecting", "11-connected",
    "12-failed", "13-version-saving-on", "14-version-saving-off",
};
inline constexpr auto settingsSnapshotCount = settingsSnapshotNames.size();

inline void makeSettingsSnapshot(unsigned index, SettingsScene& scene) {
    SettingsMenu menu;
    menu.show(0);
    const unsigned selection = index < 5 ? index : index < 8 ? index - 5 : index < 12 ? 2 : 3;
    for (unsigned i = 0; i < selection; ++i) menu.move(1, 0);
    const GestureEvent tap{Gesture::Tap, Point{233, 233}};
    if (index >= 5) menu.gesture(tap, {SettingsActionKind::Open}, 0);
    if (index >= 8 && index <= 11) {
        menu.gesture(tap, {SettingsActionKind::Network, 2}, 0);
        if (index >= 9) menu.switchStarted(0);
        if (index >= 10) menu.switchFinished(index == 10, 0);
    }
    const auto rows = savedNetworkRows({"ExampleNet", "ExampleGuest", "ExampleCafeWithAVeryLongNameHere"},
                                      {{"ExampleNet", -55}, {"ExampleCafeWithAVeryLongNameHere", -65}},
                                      index == 10 ? 2 : 1);
    SettingsView view{menu, rows};
    view.saving = index != 13;
    view.gatewayOnline = true;
    view.remaining = 24000;
    view.now = 420;
    makeSettingsScene(scene, view);
}
}
