/**
 * @file main.cpp
 * @brief Application entry point for the custom DualShock 4 USB HID gamepad.
 */

#include "ds4_gamepad.hpp"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "app_main";

/**
 * @brief ESP-IDF entry point initializing the DS4 gamepad and polling loop.
 */
extern "C" void app_main(void)
{
    ds4::Gamepad gamepad;
    ESP_ERROR_CHECK(gamepad.init());
    ESP_LOGI(TAG, "DS4 gamepad ready");

    uint32_t tick = 0;
    while (true) {
        if (gamepad.is_ready()) {
            ds4::State state{};

            // Test pattern: toggle Cross every ~1 s (50 * 20 ms).
            // Replace with GPIO/ADC readings, e.g.:
            //   state.buttons.up = ...;
            //   state.buttons.home = ...;
            //   state.lx = ...; // -128..127 (0 = center)
            //   state.set_l2(raw_l2);
            //   state.set_r2(raw_r2);
            state.buttons.cross = ((tick / 50) % 2 == 0);

            gamepad.send(state);
            tick++;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
