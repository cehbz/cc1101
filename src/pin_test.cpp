#ifdef PIN_TEST_ENABLED
#include <Arduino.h>
#include <array>

// Pin definitions
constexpr uint8_t kFs1000aTxPin{0};
constexpr uint8_t kFs1000aRxPin{1};
constexpr uint8_t kCc1101CsPin{7};
constexpr uint8_t kCc1101SckPin{4};
constexpr uint8_t kCc1101MosiPin{6};
constexpr uint8_t kCc1101MisoPin{5};
constexpr uint8_t kCc1101Gdo0Pin{3};

// Test parameters
constexpr uint32_t kSerialBaudRate{115200};
constexpr uint32_t kSerialInitDelayMs{10};
constexpr uint32_t kPulseWidthMs{100};
constexpr uint32_t kPulsesPerPin{5};
constexpr uint32_t kInterSequenceDelayMs{5000};

struct PinInfo {
    uint8_t num;
    const char* name;
};

constexpr std::array<PinInfo, 7> kPins{{
    {kFs1000aTxPin, "FS1000A_TX (GPIO0)"},
    {kFs1000aRxPin, "FS1000A_RX (GPIO1)"},
    {kCc1101Gdo0Pin, "CC1101_GDO0 (GPIO3)"},
    {kCc1101SckPin, "CC1101_SCK (GPIO4)"},
    {kCc1101MisoPin, "CC1101_MISO (GPIO5)"},
    {kCc1101MosiPin, "CC1101_MOSI (GPIO6)"},
    {kCc1101CsPin, "CC1101_CS (GPIO7)"},
}};

void setup() {
    Serial.begin(kSerialBaudRate);
    while (!Serial) { delay(kSerialInitDelayMs); }
    
    Serial.println("\n\nGPIO Pin Test");
    Serial.println("=============\n");
    
    for (const auto& pin : kPins) {
        pinMode(pin.num, OUTPUT);
        digitalWrite(pin.num, LOW);
    }
}

void pulsePin(uint8_t pin, const char* name) {
    Serial.printf("Testing: %s\n", name);
    
    for (uint32_t i = 0; i < kPulsesPerPin; ++i) {
        digitalWrite(pin, HIGH);
        delay(kPulseWidthMs);
        digitalWrite(pin, LOW);
        delay(kPulseWidthMs);
    }
    
    Serial.println("  Done\n");
}

void loop() {
    Serial.println("--- Starting pin test sequence ---\n");
    
    for (const auto& pin : kPins) {
        pulsePin(pin.num, pin.name);
    }
    
    Serial.println("--- Sequence complete ---\n");
    delay(kInterSequenceDelayMs);
}
#endif  // PIN_TEST_ENABLED