import re
import subprocess
import sys


def test_settings_routes_gestures_away_from_avatar(repo_root):
    net = (repo_root / "firmware/main/net_task.cpp").read_text()
    assert re.search(r"if \(routeSettingsGesture\(event, at, wifiStarted\)\) continue;", net)
    assert net.index("routeSettingsGesture(event, at, wifiStarted)") < net.index("avatar_.touch(event, at)")
    assert "wakeAllowed(" in net


def test_brightness_is_applied_by_render_only(repo_root):
    paths = (repo_root / "firmware/main").glob("*")
    callers = {p.name for p in paths if p.suffix in (".cpp", ".hpp") and "setBrightness(" in p.read_text()}
    assert callers == {"render_task.cpp"}


def test_settings_store_order_and_guards(repo_root):
    main = repo_root / "firmware/main"
    store = (main / "settings_store.cpp").read_text()
    app = (main / "app_main.cpp").read_text()
    assert store.index("precheck.ready()") < store.index('nvs_flash_init_partition("nvs")')
    assert app.index("initBoard()") < app.index("loadSettings(") < app.index("xTaskCreate(")
    assert "M5GFX still contains NVS calls" in (main.parent / "CMakeLists.txt").read_text()
    assert re.search(r"internal_imu\s*=\s*false", (main / "board.cpp").read_text())
    assert '#error "GrokWatch requires Wi-Fi and PHY NVS storage to be disabled"' in (
        main / "net_task.cpp"
    ).read_text()


def test_settings_store_rejects_encryption_before_nvs_access(repo_root):
    store = (repo_root / "firmware/main/settings_store.cpp").read_text()
    before_read = store.split("LoadedSettings loadSettings()", 1)[1].split("esp_partition_read(", 1)[0]
    assert re.search(
        r"if \(partition->encrypted \|\| esp_flash_encryption_enabled\(\) \|\|\s*"
        r"esp_partition_find_first\(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS_KEYS, nullptr\)\)"
        r'\s*return unavailable\("encrypted"\);',
        before_read,
    )
    assert store.index("esp_partition_read(") < store.index('nvs_flash_init_partition("nvs")')


def test_websocket_start_requires_gateway_enabled_wifi(repo_root):
    net = (repo_root / "firmware/main/net_task.cpp").read_text()
    assert re.search(
        r"linkAction\(link_\.wifi\(hasIp && stationConfigured_ && config_\.wifiHasGateway\(wifi_\.current\(\)\),"
        r" now\), now\);",
        net,
    )
    assert re.findall(r"link_\.wifi\((.*?), now\)", net) == [
        "false", "hasIp && stationConfigured_ && config_.wifiHasGateway(wifi_.current())",
    ]
    assert net.count("link_.tick(") == net.count(
        "LinkAction::Connect && (!gatewayWifiAssociated() || !socket_.open(config_))"
    ) == 1
    assert net.count("esp_websocket_client_start(") == net.count("socket_.open(") == 1
    assert "esp_wifi_sta_get_ap_info(&ap) != ESP_OK" in net
    assert "std::string_view(ssid, strnlen(ssid, sizeof(ap.ssid))) == config_.wifiName(slot)" in net
    switch = net.split("if (target != 0) {", 1)[1].split("return true;", 1)[0]
    assert switch.index("link_.wifi(false, at)") < switch.index("reconnectWifi(target, true)")


def test_release_version_script_passes_at_1_3_0(repo_root):
    result = subprocess.run([sys.executable, "scripts/release_version.py"], cwd=repo_root,
                            capture_output=True, text=True, check=True)
    assert result.stdout.strip() == "1.3.0"
