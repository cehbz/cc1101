#ifdef REPLAY_ENABLED
#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>
#include <vector>
#include <optional>
#include <string>
#include <SPI.h>

// --- Pin Definitions ---
constexpr int PIN_GDO0 = 3;
constexpr int PIN_SCK = 4;
constexpr int PIN_MISO = 5;
constexpr int PIN_MOSI = 6;
constexpr int PIN_CSN = 7;

constexpr uint8_t kInterTransmissionDelay = 10;
constexpr uint8_t kTransmissionCount = 5;
constexpr size_t kNoiseFilterMinTimings = 20;
constexpr unsigned long kSerialBaudRate = 115200;
constexpr unsigned long kSerialInitDelayMs = 3000;
constexpr unsigned long kSerialWaitDelayMs = 10;

// --- RF Configuration ---
constexpr float RF_FREQUENCY = 433.92;

// --- Data Structure ---
struct RawCode {
    std::vector<unsigned int> timings;

    // Helper to check if valid
    [[nodiscard]] bool isValid() const { return !timings.empty(); }
};

class GateRemote {
    private:
        RCSwitch mySwitch;
        RawCode openCode;   // No longer wrapped in std::optional
        RawCode closeCode;  // Just a plain struct (vector defaults to empty)
        bool isScanning = false;

    // Helper to replay raw timings
    void replayRaw(const std::vector<unsigned int>& timings) {
        if (timings.empty()) { 
            return;
        }

        // Disable interrupts/radio RX to prevent interference
        mySwitch.disableReceive();
        ELECHOUSE_cc1101.SetTx();
        
        // Ensure the transmission pin is output
        pinMode(PIN_GDO0, OUTPUT);
        digitalWrite(PIN_GDO0, LOW);

        // Raw Replay Loop (Bit-Banging)
        // Repeat transmission 5 times to ensure reception
        for (int rpt = 0; rpt < kTransmissionCount; rpt++) {
            // Usually, the raw array starts with the first "Low" or "High" depending on implementation.
            // RCSwitch raw data is strictly durations.
            // We alternate logical states.
            
            for (size_t i = 0; i < timings.size(); i++) {
                // For most 433MHz signals, simple High/Low toggling works.
                // RCSwitch raw data typically captures [Sync-Low, High, Low, High, Low...]
                // The logical state to write depends on where the capture started.
                // A common pattern is that even indices are Low, odd are High, or vice versa.
                // We toggle state on every timing duration.
                
                // Assuming starting state. The first timing is usually the gap *before* the signal 
                // or the first pulse. We toggle.
                
                int pinState = (i % 2 == 0) ? HIGH : LOW; 
                digitalWrite(PIN_GDO0, pinState);
                delayMicroseconds(timings[i]);
            }
            // Ensure pin is low after transmission
            digitalWrite(PIN_GDO0, LOW);
            // Inter-transmission gap
            delay(kInterTransmissionDelay); 
        }

        // Restore RX mode
        pinMode(PIN_GDO0, INPUT);
        ELECHOUSE_cc1101.SetRx();
        mySwitch.enableReceive(digitalPinToInterrupt(PIN_GDO0));
    }

public:
    GateRemote() = default;

    void begin() {
        Serial.println("GateRemote::begin()");
#ifdef notdef
        // SPI Initialization
        // Manual SPI setup
        // TODO: should not need to do this?
        pinMode(PIN_CSN, OUTPUT);
        digitalWrite(PIN_CSN, HIGH);
        // TODO: do not need to pass in explicit values if ESP32C3 is set properly
        SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CSN);
        
        if (ELECHOUSE_cc1101.getCC1101()) {
            Serial.println("CC1101 Connection OK");
        } else {
            Serial.println("CC1101 Connection Error");
            ELECHOUSE_cc1101.setSpiPin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CSN);
        }

        ELECHOUSE_cc1101.Init();
        ELECHOUSE_cc1101.setMHZ(RF_FREQUENCY);
        ELECHOUSE_cc1101.SetRx();
        
        mySwitch.enableReceive(digitalPinToInterrupt(PIN_GDO0));
        Serial.println("System Ready.");
#endif
        ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
        ELECHOUSE_cc1101.Init();
        ELECHOUSE_cc1101.setMHZ(kFrequencyMhz);
        ELECHOUSE_cc1101.SetRx();

        mySwitch.enableReceive(kCc1101Gdo0Pin);
        Serial.println("GateRemote::begin() done.");
    }

    void update() {
        if (isScanning && mySwitch.available()) {
            // Get pointer to internal buffer
            const unsigned int* rawBuffer = mySwitch.getReceivedRawdata();
            
            // Note: RCSwitch returns raw timings. 
            // While getReceivedValue() is limited to 32-bit, getReceivedRawdata is not.
            // However, we rely on the library's internal detection of a "message end" (long gap).
            
            // Create a local RawCode
            RawCode captured;
            // Usually standard size is roughly 2x the bit length + sync
            // We iterate up to RCSWITCH_MAX_CHANGES or until we hit 0/garbage
            // But RCSwitch doesn't give a 'rawLength' variable easily. 
            // We estimate using getReceivedBitlength * 2 for standard protocols,
            // but for unknown long codes, we copy the buffer manually.
            
            // Heuristic: RCSwitch stores the data. We can copy the defined buffer size
            // or iterate until we see a 0 (if the buffer is zero-init).
            // A safer bet with RCSwitch is to iterate 'getReceivedBitlength() * 2'.
            // If the library detected 128 bits, bitlength will be 128.
            unsigned int len = mySwitch.getReceivedBitlength() * 2; 

            // Only capture if length is significant (> 0)
            if (len > 0) {
                captured.timings.assign(rawBuffer, rawBuffer + len);
                
                // Store temporarily
                if (captured.isValid() && captured.timings.size() > kNoiseFilterMinTimings) { // Noise filter
                    Serial.printf("Captured signal. Length: %d timings\n", captured.timings.size());
                    
                    // Simple logic to autosave to 'open' if empty, else overwrite
                    // This is placeholder logic for the scan command.
                    // In a real scan, you might just buffer the last one.
                    openCode = captured; 
                }
            }
            mySwitch.resetAvailable();
        }
    }

    void startScan() {
        isScanning = true;
        Serial.println("Scanning...");
    }

    void stopScan() {
        isScanning = false;
        Serial.println("Stopped.");
    }

    void saveOpen() {
        if (openCode.isValid()) {
            Serial.println("Open code saved.");
        } else {
            Serial.println("No code to save.");
        }
    }
    
    // We reuse openCode slot for the last captured signal in this simplified CLI
    void saveClose() {
        if (openCode.isValid()) {
            closeCode = openCode; 
            Serial.println("Close code saved.");
        }
    }

    void transmitOpen() { 
        if(openCode.isValid()) {
            Serial.println("Replaying OPEN...");
            replayRaw(openCode.timings); 
        } else {
            Serial.println("No Open code defined.");
        }
    }

    void transmitClose() { 
        if(closeCode.isValid()) {
            Serial.println("Replaying CLOSE...");
            replayRaw(closeCode.timings); 
        } else {
            Serial.println("No Close code defined.");
        }
    }
};

void printMenu() {
    Serial.println("Commands: 's' = start scan, 'S' = stop scan, 'o' = save open, 'c' = save close, 'O' = transmit open, 'C' = transmit close");
}

GateRemote gateRemote;

void setup() {
    Serial.begin(kSerialBaudRate);
    unsigned long start = millis();
    while (!Serial && (millis() - start < kSerialInitDelayMs)) {
        delay(kSerialWaitDelayMs);
    }
    Serial.println("System Initializing...");
    gateRemote.begin();
    printMenu();
}

void loop() {
    // gateRemote.update();

    if (Serial.available() != 0) {
        char chr = Serial.read();
        while (Serial.available() != 0)  {
            Serial.read();
        }
        
        switch (chr) {
            case 's': gateRemote.startScan(); break;
            case 'S': gateRemote.stopScan(); break;
            case 'o': gateRemote.saveOpen(); break;
            case 'c': gateRemote.saveClose(); break;
            case 'O': gateRemote.transmitOpen(); break;
            case 'C': gateRemote.transmitClose(); break;
            default: break;
        }
        printMenu();
    }
}
#endif  // REPLAY_ENABLED