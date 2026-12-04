#include "grokwatch/settings_scene.hpp"
#include <algorithm>

namespace grokwatch {
namespace {
constexpr int center = 233;
constexpr std::uint32_t white = 0xffffff;
constexpr std::uint32_t gray = 0xa0a0a0;
constexpr std::uint32_t band = 0x1e3a5f;
constexpr std::uint32_t track = 0x303030;
constexpr std::array<std::string_view, 5> menuLabels{"Volume", "Brightness", "Wi-Fi", "Version", "Back"};
using Kind = SettingsActionKind;
using Face = FontFace;

class Layout {
public:
    explicit Layout(SettingsScene& scene) : scene_(scene) { scene_.count = 0; }

    void label(std::string_view text, int x, int y, Face face = Face::Small,
               std::uint32_t color = white, bool alignLeft = false) {
        const auto width = textWidth(text, face);
        auto& item = add(SettingsShape::Text,
                         {alignLeft ? x : x - width / 2, y - lineHeight(face) / 2,
                          width, lineHeight(face)}, color);
        item.font = face;
        const auto size = std::min(text.size(), item.text.size() - 1);
        std::copy_n(text.begin(), size, item.text.begin());
        item.text[size] = '\0';
    }

    void rect(int x, int y, int w, int h, int radius, std::uint32_t color,
              SettingsAction action = {}) {
        auto& item = add(SettingsShape::RoundRect, {x - w / 2, y - h / 2, w, h}, color);
        item.radius = radius;
        item.action = action;
    }

    void button(std::string_view text, int x, int y, int width, int height, Kind kind) {
        rect(x, y, width, height, height / 2, band, {kind});
        label(text, x, y, Face::Bold);
    }

    void circle(int x, int y, int radius, std::uint32_t color, Kind kind = Kind::None) {
        add(SettingsShape::Circle, {x - radius, y - radius, 2 * radius, 2 * radius}, color).action = {kind};
    }

    void arc(int start, int sweep, std::uint32_t color) {
        if (sweep <= 0) return;
        auto& item = add(SettingsShape::Arc, {center - 219, center - 219, 438, 438}, color);
        item.radius = 205;
        item.startAngle = start;
        item.sweepAngle = sweep;
    }

private:
    SettingsItem& add(SettingsShape shape, SettingsRect bounds, std::uint32_t color) {
        auto& item = scene_.items[scene_.count++];
        item = {};
        item.shape = shape;
        item.bounds = bounds;
        item.color = color;
        return item;
    }
    SettingsScene& scene_;
};

std::string nameOf(const SettingsView& view, unsigned slot) {
    for (const auto& row : view.networks)
        if (row.slot == slot) return displaySsid(row.name, Face::Bold);
    return {};
}

unsigned currentSlot(const SettingsView& view) {
    for (const auto& row : view.networks)
        if (row.current) return row.slot;
    return 0;
}

void drawMenu(Layout& draw, int selection) {
    draw.label("Settings", center, 80, Face::Small, gray);
    for (int offset = -1; offset <= 1; ++offset) {
        const auto index = selection + offset;
        if (index < 0 || index >= static_cast<int>(menuLabels.size())) continue;
        const auto y = center + 70 * offset;
        draw.rect(center, y, 300, offset == 0 ? 64 : 42, 32, offset == 0 ? band : 0,
                  {offset == 0 ? Kind::Open : Kind::Select, static_cast<unsigned>(index)});
        draw.label(menuLabels[index], center, y, offset == 0 ? Face::Bold : Face::Body,
                   offset == 0 ? white : gray);
    }
    draw.label("Tap to open", center, 392, Face::Small, gray);
}

void drawLevel(Layout& draw, const SettingsView& view, bool brightness) {
    draw.label(brightness ? "Brightness" : "Volume", center, 90, Face::Small, gray);
    draw.label(std::to_string(brightness ? view.brightness : view.volume), center, center, Face::Large);
    if (brightness) {
        for (int i = 0; i < 8; ++i)
            draw.arc(135 + i * 34, 32, i < view.brightness ? 0xffd54a : track);
    } else {
        draw.arc(135, 270, track);
        draw.arc(135, view.volume * 270 / volumeSteps, 0x22c7ff);
    }
    draw.circle(123, 330, 36, band, Kind::Decrease);
    draw.circle(343, 330, 36, band, Kind::Increase);
    draw.label("-", 123, 330, Face::Bold);
    draw.label("+", 343, 330, Face::Bold);
    draw.button("Back", center, 405, 110, 44, Kind::Back);
}

void drawWifi(Layout& draw, const SettingsView& view) {
    draw.label("Wi-Fi", center, 80, Face::Small, gray);
    for (unsigned i = 0; i < view.networks.size(); ++i) {
        const auto& row = view.networks[i];
        const int y = 163 + static_cast<int>(i) * 70;
        const bool selected = static_cast<int>(i) == view.menu.wifiSelection();
        const auto face = selected ? Face::Bold : Face::Body;
        draw.rect(center, y, 324, 50, 25, selected ? band : 0,
                  {row.current ? Kind::None : Kind::Network, row.slot});
        if (row.current) draw.circle(91, y, 6, white);
        draw.label(displaySsid(row.name, face), 104, y, face, white, true);
        if (view.scanPending || row.bars == 0) {
            draw.label(view.scanPending ? "Scanning..." : "Not seen", 378, y, Face::Small, gray);
        } else {
            for (int bar = 0; bar < 4; ++bar) {
                const int height = 6 + 6 * bar;
                draw.rect(350 + 10 * bar, y + 12 - height / 2, 6, height, 1,
                          bar < row.bars ? white : gray);
            }
        }
    }
    draw.label(view.gatewayOnline ? "Gateway: online" : "Gateway: offline", center, 372, Face::Small, gray);
    draw.button("Back", center, 420, 110, 40, Kind::Back);
}
}

SettingsRect SettingsItem::touchBounds() const {
    return {bounds.x - 8, bounds.y - 8, bounds.w + 16, bounds.h + 16};
}

SettingsAction SettingsScene::hit(Point point) const {
    for (unsigned i = 0; i < count; ++i) {
        const auto& item = items[i];
        if (item.action.kind == Kind::None) continue;
        const auto r = item.touchBounds();
        if (point.x >= r.x && point.x < r.x + r.w && point.y >= r.y && point.y < r.y + r.h)
            return item.action;
    }
    return {};
}

void makeSettingsScene(SettingsScene& scene, const SettingsView& view) {
    Layout draw(scene);
    switch (view.menu.page()) {
        case SettingsPage::Closed: break;
        case SettingsPage::Menu: drawMenu(draw, view.menu.selection()); break;
        case SettingsPage::Volume: drawLevel(draw, view, false); break;
        case SettingsPage::Brightness: drawLevel(draw, view, true); break;
        case SettingsPage::Wifi: drawWifi(draw, view); break;
        case SettingsPage::Confirm:
            draw.label("Switch to", center, 150);
            draw.label(nameOf(view, view.menu.target()), center, 210, Face::Bold);
            draw.button("Connect", 150, 310, 130, 60, Kind::Connect);
            draw.button("Cancel", 316, 310, 130, 60, Kind::Cancel);
            break;
        case SettingsPage::Connecting:
            draw.label("Connecting...", center, 170, Face::Bold);
            draw.label(nameOf(view, view.menu.target()), center, 230, Face::Bold);
            draw.label("Attempt " + std::to_string(view.attempt) + "/2  " +
                           std::to_string((view.remaining + 999) / 1000) + "s", center, 290);
            draw.arc(static_cast<int>((view.now % 1000) * 360 / 1000), 100, 0xb07cff);
            break;
        case SettingsPage::Connected:
            draw.label("Connected", center, 170, Face::Bold, 0x3ddc84);
            draw.label(nameOf(view, currentSlot(view)), center, 235, Face::Bold);
            draw.button("OK", center, 390, 110, 44, Kind::Back);
            break;
        case SettingsPage::Failed:
            draw.label("Couldn't connect", center, 170, Face::Bold, 0xffb000);
            draw.label("Back to", center, 225);
            draw.label(nameOf(view, currentSlot(view)), center, 270, Face::Bold);
            draw.button("OK", center, 390, 110, 44, Kind::Back);
            break;
        case SettingsPage::Version:
            draw.label("GrokWatch", center, 170, Face::Bold);
            draw.label("v" + std::string(view.version.substr(0, 31)), center, 235, Face::Large);
            draw.label(view.saving ? "Saving: on" : "Saving: off", center, 310);
            draw.button("Back", center, 400, 110, 44, Kind::Back);
            break;
    }
}
}
