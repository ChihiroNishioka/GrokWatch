import asyncio
import re
import secrets
from urllib.error import HTTPError

from aiohttp import web
import pytest

from support import serve


REQUIRED_STRINGS = (
    "GROKWATCH_WIFI2_SSID", "GROKWATCH_WIFI2_PASSWORD",
    "GROKWATCH_WIFI3_SSID", "GROKWATCH_WIFI3_PASSWORD",
    "GROKWATCH_WIFI_SSID", "GROKWATCH_WIFI_PASSWORD", "GROKWATCH_GATEWAY_HOST", "GROKWATCH_DEVICE_TOKEN",
)


@pytest.fixture
def firmware_sources(repo_root):
    firmware = repo_root / "firmware"
    sources = [p for base in ("main", "components") for p in (firmware / base).rglob("*")
               if p.suffix in {".c", ".h", ".cpp", ".hpp"}]
    assert sources
    return {path: path.read_text() for path in sources}


def test_no_secret_defaults(repo_root):
    firmware = repo_root / "firmware"
    kconfig = (firmware / "main/Kconfig.projbuild").read_text()
    sdkconfig = (firmware / "sdkconfig.defaults").read_text()
    for key in REQUIRED_STRINGS:
        block = re.search(rf"^config {key}\s*\n((?:[ \t]+[^\n]*\n)*)", kconfig, re.MULTILINE)
        assert block, key
        assert re.findall(r"^\s*default (.+)$", block[1], re.MULTILINE) == ['""'], key
        assert all(value == '""' for value in re.findall(rf"^CONFIG_{key}=(.*)$", sdkconfig, re.MULTILINE)), key


def test_wifi_gateway_flags_are_boolean_and_opt_in_for_extra_slots(repo_root):
    firmware = repo_root / "firmware"
    kconfig = (firmware / "main/Kconfig.projbuild").read_text()
    sdkconfig = (firmware / "sdkconfig.defaults").read_text()
    config_store = (firmware / "main/config_store.cpp").read_text()
    for slot, suffix in enumerate(("", "2", "3")):
        key = f"GROKWATCH_WIFI{suffix}_GATEWAY"
        default = "y" if slot == 0 else "n"
        block = re.search(rf"^config {key}\s*\n((?:[ \t]+[^\n]*\n)*)", kconfig, re.MULTILINE)
        assert block, key
        assert re.search(r'^\s*bool "[^"]+"$', block[1], re.MULTILINE), key
        assert re.findall(r"^\s*default (.+)$", block[1], re.MULTILINE) == [default], key
        assert all(value == default for value in re.findall(rf"^CONFIG_{key}=(.*)$", sdkconfig, re.MULTILINE)), key
        guard, value = ("ifndef", "false") if default == "y" else ("ifdef", "true")
        assert f"#{guard} CONFIG_{key}\n    config.wifiGateways[{slot}] = {value};\n#endif" in config_store, key


def test_nvs_calls_are_allowlisted(firmware_sources):
    allowed = {"nvs_flash_init_partition", "nvs_open", "nvs_get_u32",
               "nvs_set_u32", "nvs_commit", "nvs_close"}
    seen = set()
    for path, source in firmware_sources.items():
        calls = set(re.findall(r"\b(nvs_\w+)\s*\(", source))
        reads = set(re.findall(r"\b(esp_partition_(?:read|find_first))\s*\(", source))
        if path.as_posix().endswith("/firmware/main/settings_store.cpp"):
            assert calls == allowed
            assert reads == {"esp_partition_read", "esp_partition_find_first"}
            assert set(re.findall(r'\bnvs_open\(("[^"]+")', source)) == {'"grokwatch"'}
            assert len(re.findall(r'\bnvs_open\("grokwatch",', source)) == 2
        else:
            assert not calls and not reads, path
        seen.update(calls)
    assert seen == allowed


def test_no_flash_mutation_calls(firmware_sources):
    prohibited = re.compile(
        r"\b(?:\w*flash_\w*erase\w*|"
        r"(?:esp_partition|spi_flash|esp_flash)_(?:erase|write)\w*)\s*\("
    )
    for path, source in firmware_sources.items():
        assert not prohibited.search(source), path


def test_no_secret_logging(firmware_sources):
    for path, source in firmware_sources.items():
        for call in re.findall(r"\bESP_LOG[A-Z_]+\s*\((.*?);", source, re.DOTALL):
            assert not re.search(r"\b\w*(?:password|token|ssid)\w*\b", call, re.IGNORECASE), path


def test_no_address_logging(firmware_sources):
    prohibited = re.compile(
        r"\b(?:config|config_|IP2STR|IPSTR|ip_info|esp_ip4addr_ntoa|MACSTR|bssid|ssid|"
        r"password|token|host|port|target_bytes)\b|\.(?:host|port)\b",
        re.IGNORECASE,
    )
    for path, source in firmware_sources.items():
        for call in re.findall(r"\bESP_LOG[A-Z_]+\s*\((.*?);", source, re.DOTALL):
            assert not prohibited.search(call), path


def test_log_formats_allowlisted(repo_root):
    net = (repo_root / "firmware/main/net_task.cpp").read_text()
    buttons = (repo_root / "firmware/main/button_task.cpp").read_text()
    main = (repo_root / "firmware/main/app_main.cpp").read_text()
    store = (repo_root / "firmware/main/settings_store.cpp").read_text()
    formats = set(re.findall(r'ESP_LOG[A-Z_]+\([^\n]*?"((?:diag|volume|settings|wifi switch)[^"\n]*)"', net + buttons + main + store))
    assert formats == {
        "diag wifi: associated",
        "diag wifi: disconnected reason=%d",
        "diag wifi: got ip",
        "diag scan: failed",
        "diag scan: non-ascii ap ch=%u",
        "diag scan: target found ch=%u auth=%d rssi=%d",
        "diag scan: aps=%u non_ascii=%d target_found=%d",
        "diag ws: connecting",
        "diag ws: connected",
        "diag ws: error",
        "diag ws: disconnected",
        "diag stack free net=%u audio=%u render=%u buttons=%u touch=%u",
        "volume value=%u",
        "diag stack free main=%u",
        "settings store=%s",
        "settings save limit reached",
        "wifi switch: start slot=%u",
        "wifi switch: ok slot=%u",
        "wifi switch: reverted slot=%u",
    }


async def test_documented_reply_sender_rejects_redirect(repo_root):
    namespace = {}
    document = (repo_root / "docs/BRIDGE_WEBHOOK.md").read_text()
    script = document.split("```python\n", 1)[1].split("```", 1)[0]
    exec(script, namespace)
    arrivals = []

    async def target(request):
        arrivals.append(request.method)
        return web.Response()

    async def redirect(request):
        raise web.HTTPFound("/target")

    app = web.Application()
    app.router.add_post("/v1/reply", redirect)
    app.router.add_route("*", "/target", target)
    async with serve(app) as base:
        with pytest.raises(HTTPError) as error:
            await asyncio.to_thread(namespace["send_reply"], base, "fixture", secrets.token_urlsafe(32), "返事")
        assert error.value.code == 302
    assert not arrivals
