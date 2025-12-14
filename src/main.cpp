#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>
#include <SPI.h>

namespace {

constexpr uint8_t kCsnPin{7};
constexpr uint8_t kSckPin{4};
constexpr uint8_t kMosiPin{6};
constexpr uint8_t kMisoPin{5};
constexpr uint8_t kGdo0Pin{3};
constexpr uint8_t kGdo2Pin{2};  // wired but unused

constexpr uint32_t kSerialBaud{115200};
constexpr uint32_t kSerialWaitMs{4000};
constexpr uint32_t kPostBootPauseMs{500};
constexpr uint32_t kSerialPollDelayMs{10};
constexpr uint32_t kWarnIntervalMs{1000};
constexpr float kRfFrequencyMHz{433.92F};

class RadioReceiver {
public:
    void begin() {
        waitForSerial();
        Serial.println("\n--- Booting receiver ---");

        initSpi();
        cc1101_ok_ = probeCc1101Version();
        if (!cc1101_ok_) {
            Serial.println("CC1101 not detected; halting radio init.");
    Serial.flush();
            return;
        }

        cc1101_ok_ = initCc1101();
        if (cc1101_ok_) {
            initRcSwitch();
            Serial.println("Setup complete; listening on 433.92 MHz...");
        } else {
            Serial.println("CC1101 init failed; radio disabled.");
        }
        Serial.flush();
    }

    void poll() {
        if (!cc1101_ok_) {
            const auto now = millis();
            if (now - last_warn_ms_ >= kWarnIntervalMs) {
                last_warn_ms_ = now;
                Serial.println("CC1101 not detected; still waiting for hardware...");
    Serial.flush();
            }
            return;
        }

        if (!switch_.available()) {
            return;
        }

        const auto value = switch_.getReceivedValue();
        const auto bits = switch_.getReceivedBitlength();
        const auto proto = switch_.getReceivedProtocol();

        Serial.print("Received: ");
        Serial.print(value);
        Serial.print(" / ");
        Serial.print(bits);
        Serial.print("bit / Protocol: ");
        Serial.println(proto);

        switch_.resetAvailable();
    }

private:
    static void waitForSerial() {
        Serial.begin(kSerialBaud);
        const auto start = millis();
        while (!Serial && (millis() - start) < kSerialWaitMs) {
            delay(kSerialPollDelayMs);
        }
        delay(kPostBootPauseMs);
        Serial.printf("Serial ready: %s (waited %lu ms)\n",
                      Serial ? "yes" : "no",
                      static_cast<unsigned long>(millis() - start));
    }

    static void initSpi()  {
        Serial.println("Initializing SPI...");
        pinMode(kCsnPin, OUTPUT);
        digitalWrite(kCsnPin, HIGH);
        SPI.begin(kSckPin, kMisoPin, kMosiPin, kCsnPin);
        Serial.println("SPI initialized");
    }

    static bool probeCc1101Version() {
        constexpr uint8_t kVersionReg = 0x31;
        const uint8_t addr = kVersionReg | 0x80;  // single read

        SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
        digitalWrite(kCsnPin, LOW);
        SPI.transfer(addr);
        const uint8_t version = SPI.transfer(0x00);
        digitalWrite(kCsnPin, HIGH);
        SPI.endTransaction();

        Serial.printf("CC1101 VERSION read: 0x%02X\n", version);
        const bool ok = version != 0x00 && version != 0xFF;
        return ok;
    }

    static bool initCc1101()  {
        Serial.println("Initializing CC1101...");
#ifdef ELECHOUSE_CC1101_SETSPIPIN
        ELECHOUSE_cc1101.setSpiPin(kSckPin, kMisoPin, kMosiPin, kCsnPin);
        Serial.println("setSpiPin called");
#endif
        Serial.println("Calling CC1101 Init()...");
        ELECHOUSE_cc1101.Init();
        Serial.println("CC1101 Init() complete");

        Serial.println("Setting frequency...");
        ELECHOUSE_cc1101.setMHZ(kRfFrequencyMHz);
        Serial.println("Frequency set");

        Serial.println("Setting Rx mode...");
        ELECHOUSE_cc1101.SetRx();
        Serial.println("Rx mode set");

        return true;
    }

    void initRcSwitch() {
        Serial.println("Enabling RCSwitch receive...");
        switch_.enableReceive(kGdo0Pin);
        Serial.println("RCSwitch enabled");
    }

    bool cc1101_ok_{false};
    uint32_t last_warn_ms_{0};
    RCSwitch switch_;
};

RadioReceiver receiver{};

}  // namespace

void setup() {
    receiver.begin();
}

void loop() {
    receiver.poll();
}