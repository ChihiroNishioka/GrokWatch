#include "grokwatch/settings_menu.hpp"
#include <algorithm>
#include <array>

namespace grokwatch {
void SettingsMenu::show(Millis now) {
    page_ = SettingsPage::Menu;
    selection_ = 0;
    wifiSelection_ = 0;
    activity(now);
}

void SettingsMenu::tick(Millis now) {
    if (!open() || page_ == SettingsPage::Connecting) return;
    if (page_ == SettingsPage::Connected || page_ == SettingsPage::Failed) {
        if (now < resultUntil_) return;
        page_ = SettingsPage::Wifi;
        activity(resultUntil_);
    }
    if (now - lastActivity_ >= 30000) close();
}

void SettingsMenu::move(int direction, Millis now, int networks) {
    if (!open()) return;
    activity(now);
    if (page_ == SettingsPage::Menu) selection_ = std::clamp(selection_ + direction, 0, 4);
    if (page_ == SettingsPage::Wifi && networks > 0)
        wifiSelection_ = std::clamp(wifiSelection_ + direction, 0, networks - 1);
}

SettingsAction SettingsMenu::gesture(const GestureEvent& event, SettingsAction action, Millis now) {
    if (!open() || event.kind == Gesture::None) return {};
    activity(now);
    if (event.kind != Gesture::Tap || !event.point) return {};
    switch (action.kind) {
        case SettingsActionKind::Select:
            selection_ = static_cast<int>(action.value);
            break;
        case SettingsActionKind::Open: {
            constexpr std::array pages{SettingsPage::Volume, SettingsPage::Brightness, SettingsPage::Wifi,
                                       SettingsPage::Version, SettingsPage::Closed};
            page_ = pages[selection_];
            break;
        }
        case SettingsActionKind::Network:
            target_ = action.value;
            page_ = SettingsPage::Confirm;
            break;
        case SettingsActionKind::Back:
            page_ = page_ == SettingsPage::Connected || page_ == SettingsPage::Failed
                        ? SettingsPage::Wifi : SettingsPage::Menu;
            break;
        case SettingsActionKind::Cancel:
            page_ = SettingsPage::Wifi;
            break;
        case SettingsActionKind::Connect:
        case SettingsActionKind::Increase:
        case SettingsActionKind::Decrease:
            return action;
        case SettingsActionKind::None:
            break;
    }
    return {};
}

void SettingsMenu::switchStarted(Millis now) {
    if (!open()) return;
    page_ = SettingsPage::Connecting;
    activity(now);
}

void SettingsMenu::switchFinished(bool success, Millis now) {
    if (page_ != SettingsPage::Connecting) return;
    page_ = success ? SettingsPage::Connected : SettingsPage::Failed;
    resultUntil_ = now + 5000;
}
}
