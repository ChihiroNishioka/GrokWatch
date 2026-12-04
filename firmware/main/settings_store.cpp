#include "settings_store.hpp"
#include "grokwatch/nvs_precheck.hpp"
#include "esp_log.h"
#include "sdkconfig.h"

#ifdef CONFIG_GROKWATCH_SETTINGS_SAVE
#include "esp_flash_encrypt.h"
#include "esp_partition.h"
#include "nvs.h"
#include "nvs_flash.h"
#endif

namespace gwapp {
namespace {
void reportStore(const char* status) {
    ESP_LOGI("grokwatch", "settings store=%s", status);
}

LoadedSettings unavailable(const char* reason) {
    reportStore(reason);
    return {};
}
}

LoadedSettings loadSettings() {
#ifdef CONFIG_GROKWATCH_SETTINGS_SAVE
    using namespace grokwatch;
    const auto* partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
    if (!partition) return unavailable("no_partition");
    if (partition->encrypted || esp_flash_encryption_enabled() ||
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS_KEYS, nullptr))
        return unavailable("encrypted");
    NvsPrecheck precheck(partition->size);
    if (!precheck.valid()) return unavailable("precheck");
    static std::array<std::uint8_t, nvsChunkSize> bytes{};
    for (std::size_t offset = 0; offset < partition->size; offset += bytes.size()) {
        if (esp_partition_read(partition, offset, bytes.data(), bytes.size()) != ESP_OK ||
            !precheck.chunk(bytes.data(), bytes.size())) return unavailable("precheck");
    }
    if (!precheck.ready()) return unavailable("precheck");
    if (nvs_flash_init_partition("nvs") != ESP_OK) return unavailable("init_failed");

    nvs_handle_t handle;
    const auto opened = nvs_open("grokwatch", NVS_READONLY, &handle);
    if (opened != ESP_OK && opened != ESP_ERR_NVS_NOT_FOUND) return unavailable("open_failed");
    std::uint32_t word = 0;
    if (opened == ESP_OK) {
        const auto read = nvs_get_u32(handle, "settings", &word);
        nvs_close(handle);
        if (read != ESP_OK && read != ESP_ERR_NVS_NOT_FOUND && read != ESP_ERR_NVS_TYPE_MISMATCH)
            return unavailable("open_failed");
        if (read != ESP_OK) word = 0;
    }
    reportStore("ready");
    return {unpackSettings(word), true};
#else
    return unavailable("disabled");
#endif
}

bool writeSettings(std::uint32_t word) {
#ifdef CONFIG_GROKWATCH_SETTINGS_SAVE
    nvs_handle_t handle;
    if (nvs_open("grokwatch", NVS_READWRITE, &handle) != ESP_OK) {
        reportStore("open_failed");
        return false;
    }
    const bool ok = nvs_set_u32(handle, "settings", word) == ESP_OK && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    if (!ok) reportStore("write_failed");
    return ok;
#else
    static_cast<void>(word);
    return false;
#endif
}
}
