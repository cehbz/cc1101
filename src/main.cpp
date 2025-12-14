#include <Arduino.h>
#include <SPI.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>

// CC1101 433MHz Transceiver
// Receive and transmit capability

constexpr uint8_t kLedPin{8};
constexpr uint8_t kCsnPin{7};
constexpr uint8_t kSckPin{4};
constexpr uint8_t kMosiPin{6};
constexpr uint8_t kMisoPin{5};
constexpr uint8_t kGdo0Pin{3};

constexpr uint32_t kSerialBaud{115200};
constexpr uint32_t kHeartbeatIntervalMs{1000};
constexpr uint32_t kSerialInitIntervalMs{2000};
constexpr float kRfFrequencyMHz{433.92F};
constexpr uint32_t kPulseLength{350};

// Captured gate codes
constexpr uint32_t kGateButtonOpen{1138407552};
constexpr uint32_t kGateButtonClose{1138398336};
constexpr uint8_t kGateBitLength{32};
constexpr uint8_t kGateProtocol{1};

RCSwitch mySwitch;

void setup() {
    pinMode(kLedPin, OUTPUT);
    digitalWrite(kLedPin, LOW);  // LED on during init

    Serial.begin(kSerialBaud);
    delay(kSerialInitIntervalMs);

    Serial.println();
    Serial.println("=== CC1101 Transceiver ===");
    Serial.flush();

    // Initialize SPI
    pinMode(kCsnPin, OUTPUT);
    digitalWrite(kCsnPin, HIGH);
    SPI.begin(kSckPin, kMisoPin, kMosiPin, kCsnPin);

    // Initialize CC1101
    ELECHOUSE_cc1101.setSpiPin(kSckPin, kMisoPin, kMosiPin, kCsnPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setMHZ(kRfFrequencyMHz);

    // Configure RCSwitch for both RX and TX
    mySwitch.enableReceive(kGdo0Pin);
    mySwitch.enableTransmit(kGdo0Pin);
    mySwitch.setProtocol(kGateProtocol);
    mySwitch.setPulseLength(kPulseLength);  // Default for protocol 1

    // Start in RX mode
    ELECHOUSE_cc1101.SetRx();

    Serial.println("Ready. Listening on 433.92 MHz...");
    Serial.printf("Gate codes stored: Button1=%lu, Button2=%lu\n",
                  static_cast<unsigned long>(kGateButtonOpen),
                  static_cast<unsigned long>(kGateButtonClose));
    Serial.flush();

    digitalWrite(kLedPin, HIGH);  // LED off after init
}

void loop() {
    static uint32_t last_heartbeat = 0;
    const auto now = millis();

    // LED heartbeat (no serial output)
    if (now - last_heartbeat >= kHeartbeatIntervalMs) {
        last_heartbeat = now;
        digitalWrite(kLedPin, digitalRead(kLedPin) == LOW ? HIGH : LOW);
    }

    // Log received codes
    if (mySwitch.available()) {
        Serial.printf("Received: %lu / %dbit / Protocol: %d\n",
                      mySwitch.getReceivedValue(),
                      mySwitch.getReceivedBitlength(),
                      mySwitch.getReceivedProtocol());
        Serial.flush();
        mySwitch.resetAvailable();
    }
}
