#include "app.hpp"
#include "settings_store.hpp"
#include "esp_log.h"
#include "esp_random.h"
#include <type_traits>

using namespace gwapp;

extern "C" void app_main() {
    static_assert(std::is_trivially_copyable_v<Captured>);

    esp_log_level_set("*", ESP_LOG_NONE);
    esp_log_level_set("grokwatch", ESP_LOG_INFO);
    if (!initBoard()) {
        ESP_LOGE("grokwatch", "board_init_failed");
        return;
    }

    static App app(esp_random(), nowMs());
    const auto stored = loadSettings();
    app.volume.setLevel(stored.values.volume);
    app.brightness = stored.values.brightness;
    app.wifiSlot = stored.values.wifi;
    app.settingsSaving = stored.saving;
    ESP_LOGI("grokwatch", "diag stack free main=%u",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));

    app.mutex = xSemaphoreCreateMutex();
    app.gestures = xQueueCreate(16, sizeof(grokwatch::GestureEvent));
    app.captured = xQueueCreate(12, sizeof(Captured));
    if (!app.mutex || !app.gestures || !app.captured) {
        ESP_LOGE("grokwatch", "allocation_failed");
        return;
    }

    if (xTaskCreate(buttonTask, "buttons", 4096, &app, 5, &app.buttonTaskHandle) != pdPASS ||
        xTaskCreate(renderTask, "render", 8192, &app, 4, &app.renderTaskHandle) != pdPASS ||
        xTaskCreate(touchTask, "touch", 4096, &app, 5, &app.touchTaskHandle) != pdPASS ||
        xTaskCreate(audioTask, "audio", 6144, &app, 6, &app.audioTaskHandle) != pdPASS ||
        xTaskCreate(netTask, "net", 12288, &app, 5, &app.netTaskHandle) != pdPASS) {
        ESP_LOGE("grokwatch", "task_start_failed");
    }
}
