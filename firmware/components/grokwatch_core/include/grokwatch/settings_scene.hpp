#pragma once
#include "grokwatch/font_metrics.hpp"
#include "grokwatch/settings_menu.hpp"
#include "grokwatch/settings_store.hpp"
#include "grokwatch/wifi_switch.hpp"

namespace grokwatch {
struct SettingsRect {
    int x = 0, y = 0, w = 0, h = 0;
};

enum class SettingsShape { Text, RoundRect, Circle, Arc };
struct SettingsItem {
    SettingsShape shape = SettingsShape::RoundRect;
    SettingsRect bounds;
    std::uint32_t color = 0;
    SettingsAction action;
    // Radius for rounded rectangles, inner radius for arcs.
    int radius = 0;
    int startAngle = 0, sweepAngle = 0;
    FontFace font = FontFace::Small;
    std::array<char, 36> text{};

    SettingsRect touchBounds() const;
};

struct SettingsScene {
    std::array<SettingsItem, 48> items;
    unsigned count = 0;
    SettingsAction hit(Point point) const;
};

struct SettingsView {
    const SettingsMenu& menu;
    const NetworkRows& networks;
    int volume = defaultVolumeLevel;
    int brightness = defaultBrightnessLevel;
    bool saving = false;
    bool gatewayOnline = false;
    bool scanPending = false;
    unsigned attempt = 1;
    Millis remaining = 30000;
    Millis now = 0;
    std::string_view version = "1.3.0";
};

void makeSettingsScene(SettingsScene& scene, const SettingsView& view);
}
