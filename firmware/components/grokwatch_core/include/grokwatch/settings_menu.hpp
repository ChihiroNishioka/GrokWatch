#pragma once
#include "grokwatch/avatar_state.hpp"
#include "grokwatch/gesture.hpp"

namespace grokwatch {
enum class SettingsPage { Closed, Menu, Volume, Brightness, Wifi, Confirm, Connecting, Connected, Failed, Version };
enum class SettingsActionKind { None, Select, Open, Increase, Decrease, Network, Back, Connect, Cancel };
struct SettingsAction {
    SettingsActionKind kind = SettingsActionKind::None;
    unsigned value = 0;
};

constexpr bool settingsMayOpen(State state) {
    return state == State::Idle || state == State::Disconnected || state == State::Error;
}

constexpr bool wakeAllowed(bool linkReady, bool wakeEnabled, State state, bool settingsOpen) {
    return linkReady && wakeEnabled && state == State::Idle && !settingsOpen;
}

class SettingsMenu {
public:
    SettingsPage page() const { return page_; }
    bool open() const { return page_ != SettingsPage::Closed; }
    int selection() const { return selection_; }
    int wifiSelection() const { return wifiSelection_; }
    unsigned target() const { return target_; }

    void show(Millis now);
    void close() { page_ = SettingsPage::Closed; }
    void activity(Millis now) { lastActivity_ = now; }
    void tick(Millis now);
    void move(int direction, Millis now, int networks = 0);
    SettingsAction gesture(const GestureEvent& event, SettingsAction action, Millis now);
    void switchStarted(Millis now);
    void switchFinished(bool success, Millis now);

private:
    SettingsPage page_ = SettingsPage::Closed;
    int selection_ = 0;
    int wifiSelection_ = 0;
    unsigned target_ = 0;
    Millis lastActivity_ = 0;
    Millis resultUntil_ = 0;
};
}
