// Cross-Verification: CC1101 <-> FS1000A RF modules
// Tests both TX and RX paths to verify hardware functionality

#include <Arduino.h>
#include <SPI.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>   
#include <RCSwitch.h>
#include <array>

// ============================================================================
// Pin Assignments (ESP32-C3 Super Mini)
// ============================================================================

// LED
constexpr uint8_t kLedPin{8};

// FS1000A pins
constexpr uint8_t kFs1000aTxPin{0};  // FS1000A TX DATA pin
constexpr uint8_t kFs1000aRxPin{1};  // FS1000A RX DATA pin

// CC1101 SPI pins (ESP32-C3 default SPI)
constexpr uint8_t kCc1101CsPin{7};    // CS/SS
constexpr uint8_t kCc1101SckPin{4};   // SCK
constexpr uint8_t kCc1101MosiPin{6};  // MOSI
constexpr uint8_t kCc1101MisoPin{5};  // MISO
constexpr uint8_t kCc1101Gdo0Pin{3};  // GDO0 (RX interrupt)
// constexpr uint8_t kCc1101Gdo2Pin{3};  // GDO2 (TX status, optional)

// ============================================================================
// Configuration
// ============================================================================

constexpr uint32_t kSerialBaud{115200};
constexpr uint32_t kHeartbeatIntervalMs{10000};

// RF configuration
constexpr float kRfFrequencyMhz{433.92F};  // Common 433 MHz ISM band

// Gate codes (captured from original remote)
constexpr uint32_t kGateOpen{1138407552};
constexpr uint32_t kGateClose{1138398336};
constexpr uint8_t kCodeBitLength{32};

// Test code (simple pattern for verification)
constexpr uint32_t kTestCode{0xABCD1234};

// RCSwitch protocol settings
constexpr uint8_t kRcProtocol{1};
constexpr uint16_t kRcPulseLength{350};
constexpr uint8_t kRcRepeatCount{5};

// Test timing and sampling constants
constexpr int kSampleCount100{100};
constexpr int kSampleCount50{50};
constexpr int kSampleDelayUs100{100};
constexpr int kDelayMs50{50};
constexpr int kDelayMs100{100};
constexpr int kDelayMs300{300};
constexpr int kDelayMs500{500};
constexpr int kDelayMs2000{2000};
constexpr int kTestTimeoutMs500{500};
constexpr int kPassiveListenMs10000{10000};
constexpr int kLoopDelayMs5{5};
constexpr int kLoopDelayMs10{10};
constexpr int kRssiChangeThreshold{10};
constexpr int kRfDetectionThreshold{20};
constexpr int kRfHighThreshold{100};
constexpr int kRssiBaselineOffset{30};
constexpr int kBlinkRepeatCount{10};
constexpr int kTestAttempts{3};
constexpr int kMinPassThreshold{2};
constexpr uint8_t kCc1101VersionReg{0x31};
constexpr uint8_t kInvalidRegValue{0xFF};

// ============================================================================
// Global Objects
// ============================================================================

RCSwitch fs1000aTx;  // FS1000A transmitter
RCSwitch cc1101Rx;   // CC1101 receiver (using RCSwitch for decoding)

// ============================================================================
// Helper Functions
// ============================================================================

void blinkLed(uint8_t count, uint16_t delayMs = kDelayMs100) {
    for (uint8_t i = 0; i < count; i++) {
        digitalWrite(kLedPin, LOW);  // LED on
        delay(delayMs);
        digitalWrite(kLedPin, HIGH);  // LED off
        delay(delayMs);
    }
}

// Sample a pin multiple times and return the count of HIGH readings
int samplePin(uint8_t pin, int samples, int delayUs) {
    int highCount = 0;
    for (int i = 0; i < samples; i++) {
        if (digitalRead(pin) == HIGH) {
            highCount++;
        }
        delayMicroseconds(delayUs);
    }
    return highCount;
}

// ============================================================================
// Test 1: CC1101 TX -> FS1000A RX
// ============================================================================

void testCc1101TxToFs1000aRx() {
    Serial.println("\n=== Test 1: CC1101 TX -> FS1000A RX ===");
    Serial.println("Testing CC1101 transmitter and FS1000A receiver...");
    Serial.println("Using CC1101 GDO0 with RCSwitch protocol for encoded data...\n");
    
    // Set up FS1000A receiver
    RCSwitch fs1000aRx;
    fs1000aRx.enableReceive(digitalPinToInterrupt(kFs1000aRxPin));
    
    // Configure RCSwitch transmitter on CC1101's GDO0 pin
    RCSwitch cc1101Tx;
    cc1101Tx.enableTransmit(kCc1101Gdo0Pin);
    cc1101Tx.setProtocol(kRcProtocol);
    cc1101Tx.setPulseLength(kRcPulseLength);
    cc1101Tx.setRepeatTransmit(kRcRepeatCount);
    
    // Put CC1101 in TX mode (keeps it ready to transmit)
    ELECHOUSE_cc1101.SetTx();
    delay(kDelayMs100);  // Let it stabilize
    
    // Test data transmission
    const uint32_t testCode = 0xCC1101A5;
    int passCount = 0;
    const int numAttempts = kTestAttempts;
    
    for (int attempt = 0; attempt < numAttempts; attempt++) {
        // Clear any pending data
        while (fs1000aRx.available()) {
            fs1000aRx.resetAvailable();
        }
        
        Serial.printf("Attempt %d: Sending 0x%08lX via CC1101 GDO0...", 
                     attempt + 1, static_cast<unsigned long>(testCode));
        
        // Transmit via CC1101's GDO0 pin
        digitalWrite(kLedPin, LOW);  // LED on during TX
        cc1101Tx.send(testCode, kCodeBitLength);
        digitalWrite(kLedPin, HIGH);  // LED off
        
        // Wait for reception
        uint32_t startTime = millis();
        bool received = false;
        
        while (millis() - startTime < kTestTimeoutMs500) {
            if (fs1000aRx.available()) {
                uint32_t value = fs1000aRx.getReceivedValue();
                if (value == testCode) {
                    Serial.println(" ✓ PASS");
                    passCount++;
                    received = true;
                    break;
                }
                if (value != 0) {
                    Serial.printf(" ✗ Got 0x%08lX\n", static_cast<unsigned long>(value));
                    received = true;
                    break;
                }
                fs1000aRx.resetAvailable();
            }
            delay(kLoopDelayMs5);
        }
        
        if (!received) {
            Serial.println(" ✗ No data");
        }
        
        delay(kDelayMs100);  // Inter-attempt delay
    }
    
    // Return CC1101 to idle
    ELECHOUSE_cc1101.setSidle();
    fs1000aRx.disableReceive();
    
    // Results
    Serial.println();
    Serial.printf("Results: %d/%d attempts successful\n", passCount, numAttempts);
    if (passCount >= kMinPassThreshold) {
        Serial.println("✓ PASS: CC1101 TX -> FS1000A RX working!");
    } else if (passCount == 1) {
        Serial.println("⚠ PARTIAL: Unreliable transmission");
    } else {
        Serial.println("✗ FAIL: CC1101 TX -> FS1000A RX not working");
        Serial.println("  Check: CC1101 antenna, FS1000A RX wiring, frequency match");
    }
    Serial.println("=====================================\n");
}

// ============================================================================
// Test 2: FS1000A TX -> CC1101 RX
// ============================================================================

void testFs1000aTxToCc1101Rx() {
    Serial.println("\n=== Test 2: FS1000A TX -> CC1101 RX ===");
    Serial.println("Testing FS1000A transmitter and CC1101 receiver...");
    Serial.println("Using CC1101 GDO0 with RCSwitch protocol for encoded data...\n");
    
    // Put CC1101 in RX mode
    ELECHOUSE_cc1101.SetRx();
    delay(kDelayMs100);  // Let it stabilize
    
    // Set up receiver on CC1101's GDO0 pin
    RCSwitch cc1101Rx;
    cc1101Rx.enableReceive(digitalPinToInterrupt(kCc1101Gdo0Pin));
    
    // Test data transmission
    const uint32_t testCode = 0xF5A00078;
    int passCount = 0;
    const int numAttempts = kTestAttempts;
    
    for (int attempt = 0; attempt < numAttempts; attempt++) {
        // Clear any pending data
        while (cc1101Rx.available()) {
            cc1101Rx.resetAvailable();
        }
        
        Serial.printf("Attempt %d: Sending 0x%08lX via FS1000A...", 
                     attempt + 1, static_cast<unsigned long>(testCode));
        
        // Transmit via FS1000A
        digitalWrite(kLedPin, LOW);  // LED on during TX
        fs1000aTx.send(testCode, kCodeBitLength);
    digitalWrite(kLedPin, HIGH);  // LED off
    
        // Wait for reception on CC1101
        uint32_t startTime = millis();
        bool received = false;
        
        while (millis() - startTime < kTestTimeoutMs500) {
            if (cc1101Rx.available()) {
                uint32_t value = cc1101Rx.getReceivedValue();
                if (value == testCode) {
                    Serial.println(" ✓ PASS");
                    passCount++;
                    received = true;
                    break;
                }
                if (value != 0) {
                    Serial.printf(" ✗ Got 0x%08lX\n", static_cast<unsigned long>(value));
                    received = true;
                    break;
                }
                cc1101Rx.resetAvailable();
            }
            delay(kLoopDelayMs5);
        }
        
        if (!received) {
            Serial.println(" ✗ No data");
        }
        
        delay(kDelayMs100);  // Inter-attempt delay
    }
    
    // Return CC1101 to idle
    cc1101Rx.disableReceive();
    ELECHOUSE_cc1101.setSidle();
    
    // Results
    Serial.println();
    Serial.printf("Results: %d/%d attempts successful\n", passCount, numAttempts);
    if (passCount >= kMinPassThreshold) {
        Serial.println("✓ PASS: FS1000A TX -> CC1101 RX working!");
    } else if (passCount == 1) {
        Serial.println("⚠ PARTIAL: Unreliable transmission");
    } else {
        Serial.println("✗ FAIL: FS1000A TX -> CC1101 RX not working");
        Serial.println("  Check: FS1000A TX wiring/antenna, CC1101 antenna, frequency match");
    }
    Serial.println("=====================================\n");
}

// ============================================================================
// Test 3: FS1000A TX -> FS1000A RX (Loopback)
// ============================================================================

void testFs1000aLoopback() {
    Serial.println("\n=== Test 3: FS1000A TX -> FS1000A RX ===");
    Serial.println("Testing FS1000A transmitter and receiver (separate modules)...");
    Serial.println("Transmitting and verifying random 32-bit encoded data...\n");
    
    // Set up receiver
    RCSwitch fs1000aRx;
    fs1000aRx.enableReceive(digitalPinToInterrupt(kFs1000aRxPin));
    
    // Test patterns: mix of random and known patterns
    const std::array<uint32_t, 8> testPatterns = {{
        0xAAAAAAAA,  // Alternating bits
        0x55555555,  // Inverse alternating
        0x12345678,  // Sequential
        0xDEADBEEF,  // Classic test pattern
        0x00FF00FF,  // Byte pattern
        static_cast<uint32_t>(random(0x10000000, 0x7FFFFFFF)),  // Random 1
        static_cast<uint32_t>(random(0x10000000, 0x7FFFFFFF)),  // Random 2
        static_cast<uint32_t>(random(0x10000000, 0x7FFFFFFF))   // Random 3
    }};
    
    const size_t numTests = testPatterns.size();
    int passCount = 0;
    int failCount = 0;
    
    for (size_t i = 0; i < numTests; i++) {
        uint32_t testCode = testPatterns[i];
        
        Serial.printf("Test %d: Sending 0x%08lX... ", 
                     static_cast<int>(i + 1),
                     static_cast<unsigned long>(testCode));
        
        // Clear any pending data
        while (fs1000aRx.available()) {
            fs1000aRx.resetAvailable();
        }
        
        // Transmit
        digitalWrite(kLedPin, LOW);  // LED on during TX
        fs1000aTx.send(testCode, kCodeBitLength);
        digitalWrite(kLedPin, HIGH);  // LED off
        
        // Wait for reception (with timeout)
        uint32_t startTime = millis();
        bool received = false;
        uint32_t receivedValue = 0;
        
        while (millis() - startTime < kTestTimeoutMs500) {
            if (fs1000aRx.available()) {
                receivedValue = fs1000aRx.getReceivedValue();
                if (receivedValue != 0) {
                    received = true;
                    break;
                }
                fs1000aRx.resetAvailable();
            }
            delay(kLoopDelayMs5);
        }
        
        // Verify
        if (received && receivedValue == testCode) {
            Serial.printf("✓ PASS (0x%08lX)\n", static_cast<unsigned long>(receivedValue));
            passCount++;
        } else if (received) {
            Serial.printf("✗ FAIL - Got 0x%08lX (expected 0x%08lX)\n", 
                         static_cast<unsigned long>(receivedValue),
                         static_cast<unsigned long>(testCode));
            failCount++;
        } else {
            Serial.println("✗ FAIL - No data received");
            failCount++;
        }
        
        delay(kDelayMs100);  // Inter-test delay
    }
    
    fs1000aRx.disableReceive();
    
    // Summary
    Serial.println();
    Serial.printf("Results: %d/%d tests passed (%.1f%%)\n", 
                 passCount, static_cast<int>(numTests),
                 (100.0 * passCount) / numTests);
    
    if (passCount == static_cast<int>(numTests)) {
        Serial.println("✓✓✓ EXCELLENT: FS1000A data integrity verified!");
    } else if (passCount >= static_cast<int>(numTests) * 3 / 4) {
        Serial.println("⚠ PARTIAL: Some data errors detected");
        Serial.println("  Check: Antenna positioning, interference, signal strength");
    } else {
        Serial.println("✗✗✗ POOR: Significant data errors");
        Serial.println("  Check: Module wiring, power stability, antenna coupling");
    }
    Serial.println("=====================================\n");
}

// ============================================================================
// Test 4: Passive Receive Monitor (for external remotes/transmitters)
// ============================================================================

void testPassiveReceive() {
    Serial.println("\n=== Test 4: Passive Receive Monitor ===");
    Serial.println("Listening for ANY RF signals for 10 seconds...");
    Serial.println("Press your remote/keyfob or trigger another transmitter now!\n");
    
    // Set up receiver
    RCSwitch fs1000aRx;
    fs1000aRx.enableReceive(digitalPinToInterrupt(kFs1000aRxPin));
    
    uint32_t startTime = millis();
    int signalCount = 0;
    
    while (millis() - startTime < kPassiveListenMs10000) {
        if (fs1000aRx.available()) {
            uint32_t value = fs1000aRx.getReceivedValue();
            unsigned int bitLength = fs1000aRx.getReceivedBitlength();
            unsigned int protocol = fs1000aRx.getReceivedProtocol();
            unsigned int delay_us = fs1000aRx.getReceivedDelay();
            
            if (value != 0) {
                signalCount++;
                Serial.printf("Signal #%d:\n", signalCount);
                Serial.printf("  Code:      0x%08lX (%lu decimal)\n", 
                             static_cast<unsigned long>(value),
                             static_cast<unsigned long>(value));
                Serial.printf("  Bits:      %u\n", bitLength);
                Serial.printf("  Protocol:  %u\n", protocol);
                Serial.printf("  Delay:     %u us\n", delay_us);
                Serial.println();
            }
            
            fs1000aRx.resetAvailable();
        }
        delay(kLoopDelayMs10);
    }
    
    fs1000aRx.disableReceive();
    
    Serial.println("Listening complete.");
    if (signalCount > 0) {
        Serial.printf("✓ Detected %d signal(s)\n", signalCount);
    } else {
        Serial.println("✗ No signals detected");
        Serial.println("  Check: FS1000A RX power, antenna, transmitter in range");
    }
    Serial.println("=====================================\n");
}

// ============================================================================
// Main Menu
// ============================================================================

void printHelp() {
    Serial.println("\n=== Cross-Verification Test Menu ===");
    Serial.println("  1 - Test CC1101 TX -> FS1000A RX");
    Serial.println("  2 - Test FS1000A TX -> CC1101 RX");
    Serial.println("  3 - Test FS1000A TX -> FS1000A RX (data integrity)");
    Serial.println("  4 - Passive receive monitor (listen for signals)");
    Serial.println("  a - Run all tests");
    Serial.println("  s - Show status");
    Serial.println("  h - Show this help");
    Serial.println("=====================================\n");
}

void showStatus() {
    Serial.println("\n=== System Status ===");
    Serial.printf("CC1101 frequency: %.2f MHz\n", kRfFrequencyMhz);
    Serial.printf("FS1000A TX pin:   GPIO%d\n", kFs1000aTxPin);
    Serial.printf("FS1000A RX pin:   GPIO%d\n", kFs1000aRxPin);
    Serial.printf("CC1101 CS pin:    GPIO%d\n", kCc1101CsPin);
    Serial.printf("CC1101 GDO0 pin:  GPIO%d\n", kCc1101Gdo0Pin);
    Serial.printf("Free heap:        %lu bytes\n", static_cast<unsigned long>(ESP.getFreeHeap()));
    
    // Test CC1101 communication
    Serial.print("CC1101 version:   ");
    byte version = ELECHOUSE_cc1101.SpiReadStatus(kCc1101VersionReg);  // VERSION register
    if (version != 0 && version != kInvalidRegValue) {
        Serial.printf("0x%02X (OK)\n", version);
    } else {
        Serial.printf("0x%02X (communication issue!)\n", version);
    }
    Serial.println("====================\n");
}

// ============================================================================
// Setup & Loop
// ============================================================================

void setup() {
    // LED setup
    pinMode(kLedPin, OUTPUT);
    digitalWrite(kLedPin, LOW);  // LED on during init
    
    // Serial
    Serial.begin(kSerialBaud);
    delay(kDelayMs2000);  // Wait for USB CDC
    
    Serial.println("\n=== CC1101 <-> FS1000A Cross-Verification ===");
    Serial.println("Initializing...\n");
    
    // FS1000A pins
    pinMode(kFs1000aTxPin, OUTPUT);
    digitalWrite(kFs1000aTxPin, LOW);
    pinMode(kFs1000aRxPin, INPUT);
    
    // Configure FS1000A transmitter (RCSwitch)
    fs1000aTx.enableTransmit(kFs1000aTxPin);
    fs1000aTx.setProtocol(kRcProtocol);
    fs1000aTx.setPulseLength(kRcPulseLength);
    fs1000aTx.setRepeatTransmit(kRcRepeatCount);
    Serial.println("✓ FS1000A transmitter configured");
    
    // Initialize SPI for CC1101
    SPI.begin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    
    // Initialize CC1101
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.setGDO0(kCc1101Gdo0Pin);
    // Note: GDO2 is optional and not configured via library API
    
    if (ELECHOUSE_cc1101.getCC1101()) {
        Serial.println("✓ CC1101 detected");
        ELECHOUSE_cc1101.Init();
        ELECHOUSE_cc1101.setMHZ(kRfFrequencyMhz);
        ELECHOUSE_cc1101.setSidle();  // Start in idle mode
        Serial.printf("✓ CC1101 initialized at %.2f MHz\n", kRfFrequencyMhz);
    } else {
        Serial.println("✗ ERROR: CC1101 not detected!");
        Serial.println("  Check wiring: CS, SCK, MOSI, MISO, power");
        blinkLed(kBlinkRepeatCount, kDelayMs100);  // Error indication
    }
    
    digitalWrite(kLedPin, HIGH);  // LED off, init complete
    
    printHelp();
    showStatus();
    
    Serial.println("Ready! Use logic analyzer to capture signals.");
    Serial.println("Channels: SPI (CS/SCK/MOSI/MISO), FS1000A TX/RX, +3.3V, GND\n");
}

void loop() {
    static uint32_t lastHeartbeat = 0;
    const uint32_t now = millis();
    
    // Heartbeat
    if (now - lastHeartbeat >= kHeartbeatIntervalMs) {
        lastHeartbeat = now;
        Serial.printf("[%lu] Heartbeat (heap: %lu)\n", 
                     static_cast<unsigned long>(now),
                     static_cast<unsigned long>(ESP.getFreeHeap()));
    }
    
    // Handle serial commands
    if (Serial.available() > 0) {
        char cmd = Serial.read();
        
        // Ignore whitespace
        if (cmd == '\n' || cmd == '\r' || cmd == ' ' || cmd == '\t') {
            return;
        }
        
        switch (cmd) {
            case '1':
                testCc1101TxToFs1000aRx();
                break;
                
            case '2':
                testFs1000aTxToCc1101Rx();
                break;
                
            case '3':
                testFs1000aLoopback();
                break;
                
            case '4':
                testPassiveReceive();
                break;
                
            case 'a':
            case 'A':
                Serial.println("\n=== Running All Tests ===\n");
                testCc1101TxToFs1000aRx();
                delay(kDelayMs500);
                testFs1000aTxToCc1101Rx();
                delay(kDelayMs500);
                testFs1000aLoopback();
                delay(kDelayMs500);
                testPassiveReceive();
                Serial.println("=== All Tests Complete ===\n");
                break;
                
            case 's':
            case 'S':
                showStatus();
                break;
                
            case 'h':
            case 'H':
            case '?':
                printHelp();
                break;
                
            default:
                Serial.printf("Unknown command: '%c'. Press 'h' for help.\n", cmd);
                break;
        }
    }
}
