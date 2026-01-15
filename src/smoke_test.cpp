#ifdef SMOKE_TEST_ENABLED
#include <Arduino.h>
#include "esp_system.h"

constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t SERIAL_WAIT_MS = 4000;
constexpr uint32_t POST_BOOT_PAUSE_MS = 500;

static const char* resetReasonToStr(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON: return "power on";
        case ESP_RST_EXT: return "external reset";
        case ESP_RST_SW: return "software reset";
        case ESP_RST_PANIC: return "panic";
        case ESP_RST_INT_WDT: return "interrupt watchdog";
        case ESP_RST_TASK_WDT: return "task watchdog";
        case ESP_RST_WDT: return "other watchdog";
        case ESP_RST_DEEPSLEEP: return "deepsleep";
        case ESP_RST_BROWNOUT: return "brownout";
        case ESP_RST_SDIO: return "sdio";
        default: return "unknown";
    }
}

void setup() {
    Serial.begin(SERIAL_BAUD);

    const uint32_t start_time = millis();
    while (!Serial && (millis() - start_time) < SERIAL_WAIT_MS) {
        delay(10);
    }

    delay(POST_BOOT_PAUSE_MS);  // give USB CDC a moment to settle

    Serial.println();
    Serial.println("=== ESP32-C3 Serial Smoke Test ===");
    Serial.printf("Baud: %u\n", SERIAL_BAUD);
    Serial.printf("Serial ready: %s (waited %lu ms)\n", Serial ? "yes" : "no", static_cast<unsigned long>(millis() - start_time));
    Serial.printf("Reset reason: %s\n", resetReasonToStr(esp_reset_reason()));
    Serial.printf("Free heap: %lu bytes\n", static_cast<unsigned long>(ESP.getFreeHeap()));
    Serial.println("If you see this, USB CDC is alive.");
    Serial.println("-----------------------------------");
    Serial.flush();
}

void loop() {
    static uint32_t counter = 0;
    Serial.printf("Heartbeat %lu ms | count=%lu | heap=%lu\n",
                  millis(),
                  static_cast<unsigned long>(counter),
                  static_cast<unsigned long>(ESP.getFreeHeap()));
    Serial.flush();
    ++counter;
    delay(1000);
}
#endif  // SMOKE_TEST_ENABLED
