#ifdef CC1101RXTX_ENABLED
#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>

constexpr uint8_t kCc1101CsPin{7};
constexpr uint8_t kCc1101SckPin{4};
constexpr uint8_t kCc1101MosiPin{6};
constexpr uint8_t kCc1101MisoPin{5};
constexpr uint8_t kCc1101Gdo0Pin{3};

constexpr float kFrequencyMhz{433.92};

constexpr uint32_t kCodeOpen{1138407552};
constexpr uint32_t kCodeClose{1138398336};
constexpr uint8_t kBitLength{32};
constexpr uint8_t kProtocol{1};
constexpr uint16_t kPulseLength{260};

RCSwitch rcSwitch;

void setup() {
    Serial.begin(115200);
    delay(2000);
    Serial.println("CC1101 TX Test");
    
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.setGDO0(kCc1101Gdo0Pin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(0);         // Asynchronous serial mode - GDO0 is TX data input
    ELECHOUSE_cc1101.setModulation(2);     // ASK/OOK
    ELECHOUSE_cc1101.setMHZ(kFrequencyMhz);
    ELECHOUSE_cc1101.setPA(12);
    
    rcSwitch.enableTransmit(kCc1101Gdo0Pin);
    rcSwitch.setProtocol(kProtocol);
    rcSwitch.setPulseLength(kPulseLength);
    
    Serial.println("Commands: 'o' = open, 'c' = close");
}

void loop() {
    if (Serial.available()) {
        char cmd = Serial.read();
        if (cmd == 'o') {
            Serial.println("Sending OPEN...");
            ELECHOUSE_cc1101.SetTx();
            rcSwitch.send(kCodeOpen, kBitLength);
            ELECHOUSE_cc1101.setSidle();
            Serial.println("Sent");
        } else if (cmd == 'c') {
            Serial.println("Sending CLOSE...");
            ELECHOUSE_cc1101.SetTx();
            rcSwitch.send(kCodeClose, kBitLength);
            ELECHOUSE_cc1101.setSidle();
            Serial.println("Sent");
        }
    }
}
#endif  // CC1101RXTX_ENABLED