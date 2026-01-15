#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <SPI.h>

#include "codes.h"

// --- Hardware Pin Definitions (ESP32-C3 Super Mini) ---
constexpr int kPinSck = 4;
constexpr int kPinMiso = 5;
constexpr int kPinMosi = 6;
constexpr int kPinCsn = 7;
constexpr int kPinGdo0 = 3;

// --- RF Configuration ---
// Reset to standard center frequency. Auto-Cal will handle the lock.
constexpr float kRfFrequency = 433.92;
constexpr float kRfObservedFrequency = 433.958;

// CC1101 Registers
constexpr uint8_t kRegIocfg0 = 0x02;
constexpr uint8_t kRegPktCtrl0 = 0x08;
constexpr uint8_t kRegMcsm0 = 0x18;       // Auto-Cal enabled
constexpr uint8_t kRegFrend0 = 0x22;      // Front End TX Configuration
constexpr uint8_t kRegPaTable = 0x3E;     // Power Amplifier Table
constexpr uint8_t kValSerialAsync = 0x0D; 
constexpr uint8_t kValPktAsync = 0x32;    
constexpr uint8_t kValAutoCal = 0x18;     
constexpr uint8_t kFREND0_INDEX_0_1 = 0x11; // This tells the chip: "Use Index 0 for Logic 0, Index 1 for Logic 1"

// --- Protocol Timings (Microseconds) ---
constexpr unsigned int kPulseShort = 250; 
constexpr unsigned int kGapLong    = 750;  
constexpr unsigned int kPulseLong  = 750;  
constexpr unsigned int kGapShort   = 250;   

constexpr unsigned int kPacketGap = 8000-kGapLong+50;
constexpr unsigned int kTxGuardTime = 1000;

// Replay settings
constexpr int kSequenceRepeats = 16; 
constexpr int kBitLength = 33;

// --- Signal Polarity ---
constexpr int kCarrierOn = HIGH;
constexpr int kCarrierOff = LOW;

// --- Power Amplifier Table ---
// We bypass setPA() to set specific OOK power levels.
// Index 0 (Logic 0): 0x00 -> OFF (-infinity dBm)
// Index 1 (Logic 1): 0x12 -> ~-20 dBm (Very Low)
// -30  dBm 0x12 (11.9mA)
// -20  dBm 0x0E
// -15  dBm 0x1D
// -10  dBm 0x34
//   0  dBm 0x60 (15.9mA)
//   5  dBm 0x84
//   7  dBm 0xC8
//   7.8dBm 0xC6 (default)
//  10  dBm 0xC0 (29.1 mA)
constexpr uint8_t paTableMinus30dbm = 0x12; // 11.9mA
constexpr uint8_t paTableMinus20dbm = 0x0E;
constexpr uint8_t paTableMinus15dbm = 0x1D;
constexpr uint8_t paTableMinus10dbm = 0x34;
constexpr uint8_t paTable0dbm = 0x60; // 15.9mA
constexpr uint8_t paTable5dbm = 0x84;
constexpr uint8_t paTableLibraryDefault = 0xC6;
constexpr uint8_t paTable7dbm = 0xC8;
constexpr uint8_t paTableDefault = 0x37; // RSSI = keyfob
constexpr uint8_t paTable10dbm = 0xC0; // 29.1 mA

uint8_t paTable0 = 0x00;
uint8_t paTable1 = paTableDefault;
constexpr uint8_t kPATableSize = 2;
std::array<uint8_t, kPATableSize> paTable = {paTable0, paTable1};

// utility constants
constexpr uint8_t kLoopDelayMs = 100;
constexpr uint8_t kSerialBaudRate = 115200;
constexpr uint8_t kSerialInitDelayMs = 2000;
constexpr uint8_t kSerialWaitDelayMs = 10;
constexpr uint8_t kBitsPerUint32 = 32;
constexpr uint8_t kBigPAIncrement = 0x10;

class GateSynthesizer {
 public:
  static void Begin() {
    // 1. Initialize Library
    ELECHOUSE_cc1101.setSpiPin(kPinSck, kPinMiso, kPinMosi, kPinCsn);
    ELECHOUSE_cc1101.setGDO0(kPinGdo0);
    
    if (ELECHOUSE_cc1101.getCC1101()) {
        Serial.println("Connection OK");
    } else {
        Serial.println("Connection Error - Check Wiring");
        while(true) { delay(kLoopDelayMs); }
    }

    ELECHOUSE_cc1101.Init();
    
    // 2. Configure RF Settings
    ELECHOUSE_cc1101.setMHZ(kRfFrequency-(kRfObservedFrequency-kRfFrequency));
    ELECHOUSE_cc1101.setModulation(2); // ASK/OOK
    
    // 3. MANUAL POWER CONFIGURATION (Fix for High Power)
    ELECHOUSE_cc1101.SpiWriteBurstReg(kRegPaTable, paTable.data(), kPATableSize);

    ELECHOUSE_cc1101.SpiWriteReg(kRegFrend0, kFREND0_INDEX_0_1);
    
    // 4. Force Async Configuration
    ELECHOUSE_cc1101.SpiWriteReg(kRegPktCtrl0, kValPktAsync);
    ELECHOUSE_cc1101.SpiWriteReg(kRegIocfg0, kValSerialAsync);
    
    // 5. Enable Auto-Calibration
    ELECHOUSE_cc1101.SpiWriteReg(kRegMcsm0, kValAutoCal);
    
    // 6. Override Pin Mode to OUTPUT
    pinMode(kPinGdo0, OUTPUT);
    digitalWrite(kPinGdo0, kCarrierOff);
    
    Serial.println("System Ready: -20dBm Power, Auto-Cal, 433.92MHz");
  }

  static void TransmitSequence(uint32_t payload_a, uint32_t payload_b) {
    Serial.println("Transmitting Toggle Sequence...");
    
    // 1. Enter TX Mode (Triggers Auto-Cal)
    ELECHOUSE_cc1101.SetTx();
    
    pinMode(kPinGdo0, OUTPUT); 
    digitalWrite(kPinGdo0, kCarrierOff);

    // 2. Guard Delay (Wait for Cal + Ramp-up)
    delayMicroseconds(kTxGuardTime);

    // 3. Sequence Loop
    for (int i = 0; i < kSequenceRepeats; ++i) {
      uint32_t current_payload = (i % 2 == 0) ? payload_a : payload_b;
      
      TransmitPacket(current_payload);
      
      if (i < kSequenceRepeats - 1) {
        delayMicroseconds(kPacketGap);
      }
    }

    // 4. Return to RX/Idle
    digitalWrite(kPinGdo0, kCarrierOff);
    ELECHOUSE_cc1101.SetRx(); 
    Serial.println("Sequence Done.");
  }

 private:
  static void TransmitPacket(uint32_t payload) {
    // MSB First
    for (int i = kBitsPerUint32 - 1; i >= 0; --i) {
      bool bit = ((payload >> i) & 1) != 0;
      SendBit(bit);
    }
    // Stop Bit
    SendBit(true);
    
  }
  static void SendBit(bool is_one) {
    if (is_one) {
      // Logic 1: Short Pulse / Long Gap
      digitalWrite(kPinGdo0, kCarrierOn);
      delayMicroseconds(kPulseShort);
      digitalWrite(kPinGdo0, kCarrierOff);
      delayMicroseconds(kGapLong);
    } else {
      // Logic 0: Long Pulse / Short Gap
      digitalWrite(kPinGdo0, kCarrierOn);
      delayMicroseconds(kPulseLong);
      digitalWrite(kPinGdo0, kCarrierOff);
      delayMicroseconds(kGapShort);
    }
  }
};

GateSynthesizer g_synthesizer;

void setup() {
  Serial.begin(kSerialBaudRate);
  // Wait up to kSerialInitDelayMs for Serial to be ready, checking every 10ms
  {
    unsigned long start = millis();
    while (!Serial && (millis() - start < kSerialInitDelayMs)) {
      delay(kSerialWaitDelayMs);
    }
  }
  GateSynthesizer::Begin();
}

void loop() {
  if (Serial.available() != 0) {
    char chr = Serial.read();
    while(Serial.available() != 0) { Serial.read(); } 

    switch(chr) {
      case 'o':
      case 'O':
        GateSynthesizer::TransmitSequence(kCodeOpen0, kCodeOpen1);
        break;
      case 'c':
      case 'C':
        GateSynthesizer::TransmitSequence(kCodeClose0, kCodeClose1);
        break;
      case '=':
        if (paTable1 < UINT8_MAX) { paTable1++; }
        Serial.printf("PA1: 0x%02X\n", paTable1);
        ELECHOUSE_cc1101.SpiWriteBurstReg(kRegPaTable, paTable.data(), kPATableSize);
        break;
      case '-':
        if (paTable1 > 0x00) { paTable1--; }
        Serial.printf("PA1: 0x%02X\n", paTable1);
        ELECHOUSE_cc1101.SpiWriteBurstReg(kRegPaTable, paTable.data(), kPATableSize);
        break;
      case '+':
        if (paTable1 < UINT8_MAX-kBigPAIncrement+1) { paTable1 += kBigPAIncrement; }
        else { paTable1 = UINT8_MAX; }
        Serial.printf("PA1: 0x%02X\n", paTable1);
        ELECHOUSE_cc1101.SpiWriteBurstReg(kRegPaTable, paTable.data(), kPATableSize);
        break;
      case '_':
        if (paTable1 > kBigPAIncrement) { paTable1 -= kBigPAIncrement; }
        else { paTable1 = 0x00; }
        Serial.printf("PA1: 0x%02X\n", paTable1);
        ELECHOUSE_cc1101.SpiWriteBurstReg(kRegPaTable, paTable.data(), kPATableSize);
        break;
      default:
        break;
    }
  }
  delay(kLoopDelayMs);
}