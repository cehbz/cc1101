#ifdef RX_TEST_ENABLED
#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>

constexpr uint8_t kCc1101CsPin{7};
constexpr uint8_t kCc1101SckPin{4};
constexpr uint8_t kCc1101MosiPin{6};
constexpr uint8_t kCc1101MisoPin{5};
constexpr uint8_t kCc1101Gdo0Pin{3};

constexpr float kFrequencyMhz{433.92};

RCSwitch rcSwitch;

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("CC1101 RF Receiver");
    
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setMHZ(kFrequencyMhz);
    ELECHOUSE_cc1101.SetRx();
    
    rcSwitch.enableReceive(kCc1101Gdo0Pin);
    
    Serial.printf("Listening on %.2f MHz\n", kFrequencyMhz);
    Serial.println("Press remote button now...");
}

void loop() {
    if (rcSwitch.available()) {
        Serial.println("\n--- Signal Received ---");
        Serial.printf("Code: %lu\n", rcSwitch.getReceivedValue());
        Serial.printf("Bit length: %d\n", rcSwitch.getReceivedBitlength());
        Serial.printf("Protocol: %d\n", rcSwitch.getReceivedProtocol());
        Serial.printf("Pulse length: %d us\n", rcSwitch.getReceivedDelay());
        
        rcSwitch.resetAvailable();
    }
}
#endif  // RX_TEST_ENABLED