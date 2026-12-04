#include "gw_test.hpp"
#include "grokwatch/settings_keys.hpp"
#include "grokwatch/settings_scene.hpp"
#include "grokwatch/settings_store.hpp"
#include "grokwatch/nvs_precheck.hpp"
#include "grokwatch/font_metrics.hpp"
#include "../settings_snapshot_cases.hpp"

using namespace grokwatch;

namespace {
struct Keys {
    SettingsKeys keys;
    SettingsMenu menu;
    VolumeControl volume;
    int brightness = 4;
    State state = State::Idle;

    void sample(Millis time, bool a, bool b) {
        keys.sample(time, a, b, state, menu, volume, brightness);
    }
    void stable(Millis time, bool a, bool b) {
        sample(time - 20, a, b);
        sample(time - 10, a, b);
        sample(time, a, b);
    }
};

SettingsAction hit(const SettingsMenu& menu, Point point, const NetworkRows& rows = {}) {
    SettingsScene scene;
    makeSettingsScene(scene, {menu, rows});
    return scene.hit(point);
}

void tap(SettingsMenu& menu, Point point, const NetworkRows& rows = {}) {
    menu.gesture({Gesture::Tap, point}, hit(menu, point, rows), 0);
}

NetworkRows examples() {
    return savedNetworkRows({"ExampleNet", "ExampleGuest", "ExampleCafeWithAVeryLongNameHere"},
                            {{"ExampleNet", -65}, {"ExampleCafeWithAVeryLongNameHere", -55}}, 1);
}

bool inside(int x, int y) {
    return (x - 233) * (x - 233) + (y - 233) * (y - 233) <= 225 * 225;
}
}

TEST(settings_chord_opens_and_closes) {
    Keys f;
    f.sample(0, false, false);
    f.stable(30, true, true);
    f.sample(1029, true, true);
    CHECK(!f.menu.open());
    f.sample(1030, true, true);
    CHECK(f.menu.open());
    f.stable(1060, false, false);
    f.stable(1090, true, true);
    f.sample(2090, true, true);
    CHECK(!f.menu.open());
    f.stable(2120, true, false);
    f.sample(2700, true, false);
    CHECK_EQ(f.volume.level(), 26);
    f.stable(2730, false, false);
    f.stable(2760, false, true);
    CHECK_EQ(f.volume.level(), 25);
}

TEST(settings_chord_undoes_first_volume_step) {
    for (const auto delay : {300, 301}) {
        for (const bool hold : {false, true}) {
            Keys f;
            f.sample(0, false, false);
            f.stable(30, true, false);
            CHECK_EQ(f.volume.level(), 27);
            f.stable(30 + delay, true, true);
            if (hold) f.sample(1030 + delay, true, true);
            else f.stable(130 + delay, false, false);
            CHECK_EQ(f.menu.open(), hold);
            CHECK_EQ(f.volume.level(), hold && delay == 300 ? 26 : 27);
        }
    }
}

TEST(settings_open_only_outside_conversation) {
    for (auto state : {State::Idle, State::Disconnected, State::Error, State::Listening,
                       State::Thinking, State::Speaking}) {
        Keys f;
        f.state = state;
        f.sample(0, false, false);
        f.stable(30, true, true);
        f.sample(1030, true, true);
        CHECK_EQ(f.menu.open(), state == State::Idle || state == State::Disconnected ||
                               state == State::Error);
    }
}

TEST(settings_auto_close) {
    SettingsMenu menu;
    menu.show(0);
    menu.activity(100);
    menu.tick(30099);
    CHECK(menu.open());
    menu.tick(30100);
    CHECK(!menu.open());
    menu.show(0);
    menu.switchStarted(1);
    menu.tick(50000);
    CHECK_EQ(menu.page(), SettingsPage::Connecting);
    menu.switchFinished(false, 50000);
    menu.tick(54999);
    CHECK_EQ(menu.page(), SettingsPage::Failed);
    menu.tick(55000);
    CHECK_EQ(menu.page(), SettingsPage::Wifi);
    menu.tick(84999);
    CHECK(menu.open());
    menu.tick(85000);
    CHECK(!menu.open());
}

TEST(settings_menu_navigation) {
    SettingsMenu menu;
    menu.show(0);
    menu.move(-1, 0);
    CHECK_EQ(menu.selection(), 0);
    tap(menu, {233, 233});
    CHECK_EQ(menu.page(), SettingsPage::Volume);
    CHECK_EQ(hit(menu, {343, 330}).kind, SettingsActionKind::Increase);
    tap(menu, {233, 405});
    tap(menu, {233, 303});
    CHECK_EQ(menu.selection(), 1);
    tap(menu, {233, 233});
    CHECK_EQ(menu.page(), SettingsPage::Brightness);
    tap(menu, {233, 405});
    menu.move(1, 0);
    tap(menu, {233, 233});
    CHECK_EQ(menu.page(), SettingsPage::Wifi);
    const auto rows = examples();
    tap(menu, {230, 163}, rows);
    CHECK_EQ(menu.page(), SettingsPage::Wifi);
    tap(menu, {230, 233}, rows);
    CHECK_EQ(menu.page(), SettingsPage::Confirm);
    CHECK_EQ(menu.target(), 2);
    tap(menu, {316, 310}, rows);
    CHECK_EQ(menu.page(), SettingsPage::Wifi);
    tap(menu, {233, 420}, rows);
    menu.move(1, 0);
    tap(menu, {233, 233});
    CHECK_EQ(menu.page(), SettingsPage::Version);
    tap(menu, {233, 400});
    menu.move(1, 0);
    menu.move(1, 0);
    CHECK_EQ(menu.selection(), 4);
    tap(menu, {233, 233});
    CHECK(!menu.open());
}

TEST(settings_ignores_long_press_and_drag) {
    SettingsMenu menu;
    menu.show(0);
    for (auto kind : {Gesture::LongPress, Gesture::DragStart, Gesture::DragMove, Gesture::DragEnd}) {
        menu.gesture({kind, Point{233, 233}}, hit(menu, {233, 233}), 1);
        CHECK_EQ(menu.page(), SettingsPage::Menu);
    }
}

TEST(wake_not_allowed_while_settings_open) {
    CHECK(wakeAllowed(true, true, State::Idle, false));
    CHECK(!wakeAllowed(true, true, State::Idle, true));
    CHECK(!wakeAllowed(true, true, State::Speaking, false));
    CHECK(!wakeAllowed(false, true, State::Idle, false));
    CHECK(!wakeAllowed(true, false, State::Idle, false));
}

TEST(brightness_steps) {
    const std::array<int, 8> values{32, 64, 96, 127, 160, 192, 224, 255};
    for (int i = 1; i <= 8; ++i) CHECK_EQ(brightnessValue(i), values[i - 1]);
    CHECK_EQ(brightnessValue(defaultBrightnessLevel), 127);
    CHECK_EQ(brightnessValue(0), 32);
    CHECK_EQ(brightnessValue(9), 255);
}

TEST(settings_pack_roundtrip_and_validation) {
    CHECK_EQ(packSettings({51, 8, 3}), 0x03083301u);
    const auto values = unpackSettings(0x03083301u);
    CHECK_EQ(values.volume, 51);
    CHECK_EQ(values.brightness, 8);
    CHECK_EQ(values.wifi, 3u);
    CHECK_EQ(packSettings(unpackSettings(0x03083302u)), 0x01041a01u);
    CHECK_EQ(packSettings(unpackSettings(0x03083401u)), 0x03081a01u);
    CHECK_EQ(packSettings(unpackSettings(0x03003301u)), 0x03043301u);
    CHECK_EQ(packSettings(unpackSettings(0x04083301u)), 0x01083301u);
}

TEST(save_scheduler_quiet_period_and_same_value) {
    SaveScheduler scheduler(1);
    CHECK(!scheduler.due(5000, true, false));
    scheduler.observe(2, 6000);
    CHECK(!scheduler.due(10999, true, false));
    CHECK(scheduler.due(11000, true, false));
    scheduler.saved(11000);
    CHECK(!scheduler.due(80000, true, false));
    scheduler.observe(3, 80001);
    scheduler.observe(2, 82000);
    CHECK(!scheduler.due(100000, true, false));
}

TEST(save_scheduler_interval_busy_and_cap) {
    SaveScheduler scheduler(0);
    Millis time = 5000;
    for (unsigned i = 1; i <= 100; ++i, time += 60000) {
        scheduler.observe(i, time - 5000);
        CHECK(!scheduler.due(time - 1, true, false));
        CHECK(!scheduler.due(time, false, false));
        CHECK(!scheduler.due(time, true, true));
        CHECK(scheduler.due(time, true, false));
        scheduler.saved(time);
    }
    scheduler.observe(101, time - 5000);
    CHECK(!scheduler.due(time, true, false));
}

namespace {
// ESP-IDF v5.5.4 nvs_partition_gen.py generate, format V2, 0x3000 bytes.
constexpr std::array<std::uint8_t, 32> idfHeader{
    0xfe,0xff,0xff,0xff, 0,0,0,0, 0xfe,0xff,0xff,0xff, 0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0xff,0xff,0xff,0xff, 0x84,0x2d,0xba,0xb9
};
using Page = std::array<std::uint8_t, 4096>;
Page page() {
    Page bytes;
    bytes.fill(0xff);
    return bytes;
}
bool precheck(std::initializer_list<Page> pages, unsigned extraBytes = 0) {
    NvsPrecheck scan(pages.size() * 4096 + extraBytes);
    for (const auto& bytes : pages) {
        for (unsigned offset = 0; offset < bytes.size(); offset += 512)
            if (!scan.chunk(bytes.data() + offset, 512)) return false;
    }
    return scan.ready();
}
}

TEST(nvs_header_crc_matches_idf) {
    CHECK_EQ(nvsHeaderCrc(idfHeader.data()), 0xb9ba2d84u);
}

TEST(nvs_precheck_accepts_valid_pages) {
    auto active = page();
    std::copy(idfHeader.begin(), idfHeader.end(), active.begin());
    auto full = active;
    full[0] = 0xfc;
    CHECK(precheck({page(), page(), page()}));
    CHECK(precheck({active, page(), full, page()}));
}

TEST(nvs_precheck_requires_plaintext_item_headers) {
    // IDF 5.5.4 V2 string item for sample="fixture", followed by its raw payload.
    constexpr std::array<std::uint8_t, 32> item{
        0x01,0x21,0x02,0xff, 0xbf,0xe4,0x66,0x37, 0x73,0x61,0x6d,0x70, 0x6c,0x65,0x00,0x00,
        0,0,0,0, 0,0,0,0, 0x08,0x00,0xff,0xff, 0x24,0xe5,0x68,0x0f
    };
    constexpr char payload[] = "fixture";
    for (auto state : {0xfe, 0xfc}) {
        for (unsigned entry : {13, 14}) {
            auto used = page();
            std::copy(idfHeader.begin(), idfHeader.end(), used.begin());
            used[0] = state;
            const unsigned offset = 64 + entry * 32;
            for (auto i : {entry, entry + 1})
                used[32 + i / 4] &= ~(1u << (2 * (i % 4)));
            std::copy(item.begin(), item.end(), used.begin() + offset);
            std::copy(std::begin(payload), std::end(payload), used.begin() + offset + item.size());
            CHECK(precheck({used, page(), page()}));
            used[offset + 8] ^= 0x80;
            CHECK(!precheck({used, page(), page()}));
        }
    }
}

TEST(nvs_precheck_rejects_unsafe_pages) {
    auto invalid = page();
    invalid.back() = 0;
    CHECK(!precheck({invalid, page(), page()}));
    CHECK(!precheck({page(), page()}));
    CHECK(!precheck({page(), page(), page()}, 1));
    std::copy(idfHeader.begin(), idfHeader.end(), invalid.begin());
    CHECK(!precheck({invalid, invalid, page()}));
    ++invalid[4];
    CHECK(!precheck({invalid, page(), page()}));
    std::copy(idfHeader.begin(), idfHeader.end(), invalid.begin());
    for (auto state : {0xf8, 0xf0, 0xe0, 0x00}) {
        invalid[0] = state;
        CHECK(!precheck({invalid, page(), page()}));
    }
    invalid[0] = 0xfe;
    for (auto version : {0xfd, 0xff}) {
        invalid[8] = version;
        const auto crc = nvsHeaderCrc(invalid.data());
        for (unsigned i = 0; i < 4; ++i) invalid[28 + i] = crc >> (8 * i);
        CHECK(!precheck({invalid, page(), page()}));
    }
}

TEST(wifi_switch_succeeds_on_new_ip) {
    WifiSwitch wifi(1);
    CHECK_EQ(wifi.start(2, 100, 4), WifiAction::Start);
    CHECK_EQ(wifi.current(), 1u);
    CHECK_EQ(wifi.tick(101, 5), WifiAction::Connected);
    CHECK_EQ(wifi.current(), 2u);
    CHECK(!wifi.busy());
}

TEST(wifi_switch_retries_then_reverts) {
    WifiSwitch wifi(3);
    CHECK_EQ(wifi.start(2, 100, 4), WifiAction::Start);
    CHECK_EQ(wifi.tick(15099, 4), WifiAction::None);
    CHECK_EQ(wifi.tick(15100, 4), WifiAction::Retry);
    CHECK_EQ(wifi.tick(30099, 4), WifiAction::None);
    CHECK_EQ(wifi.tick(30100, 4), WifiAction::Revert);
    CHECK_EQ(wifi.current(), 3u);
    CHECK(!wifi.busy());
}

TEST(wifi_switch_ignores_stale_ip_and_repeats) {
    WifiSwitch wifi(1);
    CHECK_EQ(wifi.start(1, 0, 5), WifiAction::None);
    CHECK_EQ(wifi.start(4, 0, 5), WifiAction::None);
    CHECK_EQ(wifi.start(3, 0, 5), WifiAction::Start);
    CHECK_EQ(wifi.tick(5, 5), WifiAction::None);
    CHECK_EQ(wifi.start(2, 10, 5), WifiAction::None);
    CHECK_EQ(wifi.tick(50, 6), WifiAction::Connected);
    CHECK_EQ(wifi.current(), 3u);
}

TEST(saved_network_rows) {
    const auto rows = savedNetworkRows({"ExampleNet", "", "ExampleGuest"},
                                       {{"ExampleNet", -75}, {"ExampleNet", -55}}, 1);
    CHECK_EQ(rows.size(), 2u);
    CHECK_EQ(rows[0].slot, 1u);
    CHECK(rows[0].current);
    CHECK_EQ(rows[0].bars, 4);
    CHECK_EQ(rows[1].slot, 3u);
    CHECK_EQ(rows[1].bars, 0);
    CHECK_EQ(signalBars(-56), 3);
    CHECK_EQ(signalBars(-65), 3);
    CHECK_EQ(signalBars(-66), 2);
    CHECK_EQ(signalBars(-75), 2);
    CHECK_EQ(signalBars(-76), 1);
}

TEST(ssid_display_replaces_and_truncates) {
    CHECK_EQ(displaySsid("X\xc3\xa9\xe3\x81\x82\xf0\x9f\x98\x80\t", FontFace::Body), "X????");
    for (const auto font : {FontFace::Body, FontFace::Bold}) {
        const auto label = displaySsid(std::string(32, 'W'), font);
        CHECK_EQ(label.substr(label.size() - 3), "...");
        CHECK(textWidth(label, font) <= 220);
        CHECK(textWidth(label + "W", font) > 220);
    }
}

TEST(settings_scene_fits_round_screen) {
    for (unsigned i = 0; i < settingsSnapshotCount; ++i) {
        SettingsScene scene;
        makeSettingsSnapshot(i, scene);
        CHECK(scene.count > 0 && scene.count <= 48);
        for (unsigned j = 0; j < scene.count; ++j) {
            const auto& item = scene.items[j];
            if (item.shape != SettingsShape::Text && item.action.kind == SettingsActionKind::None) continue;
            const auto& r = item.shape == SettingsShape::Text ? item.bounds : item.touchBounds();
            CHECK(inside(r.x, r.y));
            CHECK(inside(r.x + r.w, r.y));
            CHECK(inside(r.x, r.y + r.h));
            CHECK(inside(r.x + r.w, r.y + r.h));
            if (item.action.kind == SettingsActionKind::None) continue;
            for (unsigned k = 0; k < j; ++k) {
                if (scene.items[k].action.kind == SettingsActionKind::None) continue;
                const auto b = scene.items[k].touchBounds();
                CHECK(r.x + r.w <= b.x || b.x + b.w <= r.x ||
                      r.y + r.h <= b.y || b.y + b.h <= r.y);
            }
        }
    }
}

TEST(settings_scene_hits_match_actions) {
    SettingsMenu menu;
    menu.show(0);
    const auto rows = examples();
    menu.move(1, 0);
    menu.move(1, 0);
    tap(menu, {233, 233}, rows);
    tap(menu, {230, 233}, rows);
    CHECK_EQ(hit(menu, {150, 310}, rows).kind, SettingsActionKind::Connect);
    CHECK_EQ(hit(menu, {316, 310}, rows).kind, SettingsActionKind::Cancel);
    menu.switchStarted(0);
    CHECK_EQ(hit(menu, {150, 310}, rows).kind, SettingsActionKind::None);
    menu.switchFinished(true, 1);
    CHECK_EQ(hit(menu, {233, 390}, rows).kind, SettingsActionKind::Back);
    tap(menu, {233, 390}, rows);
    CHECK_EQ(menu.page(), SettingsPage::Wifi);
}
