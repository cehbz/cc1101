#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>
#include <SPI.h>

RCSwitch mySwitch = RCSwitch();

// CC1101 SPI Pin Definitions
#define CC1101_CSN  7  // Chip Select (CSN) - GPIO7
#define CC1101_SCK  4  // Serial Clock (SCK) - GPIO4
#define CC1101_MOSI 6  // Master Out Slave In (MOSI) - GPIO6
#define CC1101_MISO 5  // Master In Slave Out (MISO) - GPIO5
#define CC1101_GDO0 3  // General Purpose Digital Output 0 - GPIO3 (for RCSwitch)
#define CC1101_GDO2 2  // General Purpose Digital Output 2 - GPIO2 (wired but not used)

// Constants
#define SERIAL_BAUD 115200
#define RF_FREQUENCY_MHZ 433.92

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(1000);  // Give serial time to initialize
    
    Serial.println("Starting setup...");
    
    // Initialize SPI with custom pins for ESP32-C3
    Serial.println("Initializing SPI...");
    SPI.begin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CSN);
    Serial.println("SPI initialized");
    
    // Initialize CC1101 - library should use the SPI instance configured above
    Serial.println("Initializing CC1101...");
    #ifdef ELECHOUSE_CC1101_SETSPIPIN
        ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CSN);
        Serial.println("setSpiPin called");
    #endif
    
    Serial.println("Calling CC1101 Init()...");
    ELECHOUSE_cc1101.Init();
    Serial.println("CC1101 Init() complete");
    
    Serial.println("Setting frequency...");
    ELECHOUSE_cc1101.setMHZ(RF_FREQUENCY_MHZ);
    Serial.println("Frequency set");
    
    Serial.println("Setting Rx mode...");
    ELECHOUSE_cc1101.SetRx();
    Serial.println("Rx mode set");
    
    Serial.println("Enabling RCSwitch receive...");
    mySwitch.enableReceive(CC1101_GDO0);
    Serial.println("RCSwitch enabled");
    
    Serial.println("Listening on 433.92 MHz...");
    Serial.println("Setup complete!");
}

void loop() {
    if (mySwitch.available()) {
        Serial.print("Received: ");
        Serial.print(mySwitch.getReceivedValue());
        Serial.print(" / ");
        Serial.print(mySwitch.getReceivedBitlength());
        Serial.print("bit / Protocol: ");
        Serial.println(mySwitch.getReceivedProtocol());
        
        mySwitch.resetAvailable();
    }
}