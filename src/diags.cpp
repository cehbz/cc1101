#ifdef DIAGS_ENABLED
#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>
#include <SPI.h>
#include <vector>
#include <cstdint>
#include <algorithm>

constexpr uint8_t kFs1000aTxPin{0};
constexpr uint8_t kFs1000aRxPin{1};

constexpr uint8_t kCc1101Gdo2Pin{2};
constexpr uint8_t kCc1101Gdo0Pin{3};
constexpr uint8_t kCc1101SckPin{4};
constexpr uint8_t kCc1101MisoPin{5};
constexpr uint8_t kCc1101MosiPin{6};
constexpr uint8_t kCc1101CsPin{7};

constexpr uint32_t kTestCode{12345678};
constexpr uint8_t kTestBits{32};
constexpr uint8_t kTestProtocol{1};
constexpr uint16_t kTestPulse{350};

constexpr uint32_t kGateOpenCode{1138407552};
constexpr uint32_t kGateCloseCode{1138398336};
constexpr uint16_t kGatePulse{260};

RCSwitch rcTx;
RCSwitch rcRx;

void printMenu() {
    Serial.println("\n=== CC1101/FS1000A Test Menu ===");
    Serial.println("1 - FS1000A TX -> FS1000A RX (self-test)");
    Serial.println("2 - FS1000A TX -> CC1101 RX @ 433.92 MHz");
    Serial.println("3 - FS1000A TX -> CC1101 RX @ 433.00 MHz");
    Serial.println("4 - CC1101 TX state test @ 433.92 MHz (CCMode 1)");
    Serial.println("5 - CC1101 TX state test @ 433.00 MHz (CCMode 1)");
    Serial.println("6 - CC1101 TX -> FS1000A RX @ 433.92 MHz");
    Serial.println("7 - CC1101 TX -> FS1000A RX @ 433.00 MHz");
    Serial.println("8 - Dump CC1101 key registers");
    Serial.println("9 - CC1101 continuous carrier (CW) test");
    Serial.println("0 - CC1101 minimal TX test (manual register setup)");
    Serial.println("a - Test TX with GDO0 held HIGH");
    Serial.println("b - Test debug (manual STX strobe)");
    Serial.println("m - Test MARCSTATE read");
    Serial.println("f - Listen for keyfob on CC1101");
    Serial.println("o - Send gate OPEN code via CC1101");
    Serial.println("c - Send gate CLOSE code via CC1101");
    Serial.println("O - Test raw OPEN code");
    Serial.println("C - Test raw CLOSE code");
    Serial.println("Enter choice: ");
}

const char* marcstateName(uint8_t state) {
    const std::array<const char*, 23> states = {
        "SLEEP", "IDLE", "XOFF", "VCOON_MC", "REGON_MC", "MANCAL",
        "VCOON", "REGON", "STARTCAL", "BWBOOST", "FS_LOCK", "IFADCON",
        "ENDCAL", "RX", "RX_END", "RX_RST", "TXRX_SWITCH", "RXFIFO_OVERFLOW",
        "FSTXON", "TX", "TX_END", "RXTX_SWITCH", "TXFIFO_UNDERFLOW"
    };
    if (state < 23) {
         return states[state];
    }
    return "UNKNOWN";
}

uint8_t readMarcstate() {
    std::array<uint8_t, 0x01> regs;
    ELECHOUSE_cc1101.SpiReadBurstReg(0x35, regs.data(), 0x01);
    return regs[0] & 0x1F;
}

void dumpRegisters() {
    Serial.println("\n--- CC1101 Registers ---");
    
    // Read config registers (0x00-0x2E) in one burst
    std::array<uint8_t, 0x2F> regs;
    ELECHOUSE_cc1101.SpiReadBurstReg(0x00, regs.data(), 0x2F);
    
    // Read PATABLE
    std::array<uint8_t, 8> patable;
    ELECHOUSE_cc1101.SpiReadBurstReg(0x3E, patable.data(), 8);    
    // 0x00 - IOCFG2
    Serial.printf("0x00 IOCFG2:    0x%02X  GDO2_INV=%d GDO2_CFG=%d\n", 
        regs[0x00], (regs[0x00] >> 6) & 0x01, regs[0x00] & 0x3F);
    
    // 0x01 - IOCFG1
    Serial.printf("0x01 IOCFG1:    0x%02X  GDO1_DS=%d GDO1_INV=%d GDO1_CFG=%d\n",
        regs[0x01], (regs[0x01] >> 7) & 0x01, (regs[0x01] >> 6) & 0x01, regs[0x01] & 0x3F);
    
    // 0x02 - IOCFG0
    Serial.printf("0x02 IOCFG0:    0x%02X  TEMP_SENSOR_EN=%d GDO0_INV=%d GDO0_CFG=%d\n",
        regs[0x02], (regs[0x02] >> 7) & 0x01, (regs[0x02] >> 6) & 0x01, regs[0x02] & 0x3F);
    
    // 0x03 - FIFOTHR
    Serial.printf("0x03 FIFOTHR:   0x%02X  ADC_RETENTION=%d CLOSE_IN_RX=%d FIFO_THR=%d\n",
        regs[0x03], (regs[0x03] >> 6) & 0x01, (regs[0x03] >> 4) & 0x03, regs[0x03] & 0x0F);
    
    // 0x04-0x05 - SYNC1, SYNC0
    Serial.printf("0x04 SYNC1:     0x%02X\n", regs[0x04]);
    Serial.printf("0x05 SYNC0:     0x%02X  SYNC=0x%04X\n", regs[0x05], (regs[0x04] << 8) | regs[0x05]);
    
    // 0x06 - PKTLEN
    Serial.printf("0x06 PKTLEN:    0x%02X  (%d bytes)\n", regs[0x06], regs[0x06]);
    
    // 0x07 - PKTCTRL1
    Serial.printf("0x07 PKTCTRL1:  0x%02X  PQT=%d CRC_AUTOFLUSH=%d APPEND_STATUS=%d ADR_CHK=%d\n",
        regs[0x07], (regs[0x07] >> 5) & 0x07, (regs[0x07] >> 3) & 0x01, 
        (regs[0x07] >> 2) & 0x01, regs[0x07] & 0x03);
    
    // 0x08 - PKTCTRL0
    const char* pktFormats[] = {"Normal", "Sync serial", "Random TX", "Async serial"};
    const char* lengthCfgs[] = {"Fixed", "Variable", "Infinite", "Reserved"};
    Serial.printf("0x08 PKTCTRL0:  0x%02X  WHITE_DATA=%d PKT_FORMAT=%d(%s) CRC_EN=%d LENGTH_CONFIG=%d(%s)\n",
        regs[0x08], (regs[0x08] >> 6) & 0x01, (regs[0x08] >> 4) & 0x03, 
        pktFormats[(regs[0x08] >> 4) & 0x03], (regs[0x08] >> 2) & 0x01,
        regs[0x08] & 0x03, lengthCfgs[regs[0x08] & 0x03]);
    
    // 0x09 - ADDR
    Serial.printf("0x09 ADDR:      0x%02X\n", regs[0x09]);
    
    // 0x0A - CHANNR
    Serial.printf("0x0A CHANNR:    0x%02X\n", regs[0x0A]);
    
    // 0x0B - FSCTRL1
    Serial.printf("0x0B FSCTRL1:   0x%02X  FREQ_IF=%d\n", regs[0x0B], regs[0x0B] & 0x1F);
    
    // 0x0C - FSCTRL0
    Serial.printf("0x0C FSCTRL0:   0x%02X  FREQOFF=%d\n", regs[0x0C], (int8_t)regs[0x0C]);
    
    // 0x0D-0x0F - FREQ2, FREQ1, FREQ0
    uint32_t freq = ((uint32_t)regs[0x0D] << 16) | ((uint32_t)regs[0x0E] << 8) | regs[0x0F];
    float mhz = freq * 26.0 / 65536.0;
    Serial.printf("0x0D FREQ2:     0x%02X\n", regs[0x0D]);
    Serial.printf("0x0E FREQ1:     0x%02X\n", regs[0x0E]);
    Serial.printf("0x0F FREQ0:     0x%02X  FREQ=0x%06X (%.4f MHz)\n", regs[0x0F], freq, mhz);
    
    // 0x10 - MDMCFG4
    uint8_t rxBwE = (regs[0x10] >> 6) & 0x03;
    uint8_t rxBwM = (regs[0x10] >> 4) & 0x03;
    float rxBw = 26000000.0 / (8.0 * (4 + rxBwM) * (1 << rxBwE));
    Serial.printf("0x10 MDMCFG4:   0x%02X  CHANBW_E=%d CHANBW_M=%d (%.1f kHz) DRATE_E=%d\n",
        regs[0x10], rxBwE, rxBwM, rxBw / 1000.0, regs[0x10] & 0x0F);
    
    // 0x11 - MDMCFG3
    Serial.printf("0x11 MDMCFG3:   0x%02X  DRATE_M=%d\n", regs[0x11], regs[0x11]);
    
    // 0x12 - MDMCFG2
    const char* modNames[] = {"2-FSK", "GFSK", "?", "ASK/OOK", "4-FSK", "?", "?", "MSK"};
    const char* syncModes[] = {"No preamble/sync", "15/16 sync", "16/16 sync", "30/32 sync",
                               "No preamble/sync CS", "15/16+CS", "16/16+CS", "30/32+CS"};
    Serial.printf("0x12 MDMCFG2:   0x%02X  DEM_DCFILT_OFF=%d MOD_FORMAT=%d(%s) MANCHESTER_EN=%d SYNC_MODE=%d(%s)\n",
        regs[0x12], (regs[0x12] >> 7) & 0x01, (regs[0x12] >> 4) & 0x07, 
        modNames[(regs[0x12] >> 4) & 0x07], (regs[0x12] >> 3) & 0x01,
        regs[0x12] & 0x07, syncModes[regs[0x12] & 0x07]);
    
    // 0x13 - MDMCFG1
    const char* numPreamble[] = {"2", "3", "4", "6", "8", "12", "16", "24"};
    Serial.printf("0x13 MDMCFG1:   0x%02X  FEC_EN=%d NUM_PREAMBLE=%d(%s) CHANSPC_E=%d\n",
        regs[0x13], (regs[0x13] >> 7) & 0x01, (regs[0x13] >> 4) & 0x07,
        numPreamble[(regs[0x13] >> 4) & 0x07], regs[0x13] & 0x03);
    
    // 0x14 - MDMCFG0
    Serial.printf("0x14 MDMCFG0:   0x%02X  CHANSPC_M=%d\n", regs[0x14], regs[0x14]);
    
    // 0x15 - DEVIATN
    uint8_t devE = (regs[0x15] >> 4) & 0x07;
    uint8_t devM = regs[0x15] & 0x07;
    float deviation = (26000000.0 / (1 << 17)) * (8 + devM) * (1 << devE);
    Serial.printf("0x15 DEVIATN:   0x%02X  DEVIATION_E=%d DEVIATION_M=%d (%.1f kHz)\n",
        regs[0x15], devE, devM, deviation / 1000.0);
    
    // 0x16 - MCSM2
    Serial.printf("0x16 MCSM2:     0x%02X  RX_TIME_RSSI=%d RX_TIME_QUAL=%d RX_TIME=%d\n",
        regs[0x16], (regs[0x16] >> 4) & 0x01, (regs[0x16] >> 3) & 0x01, regs[0x16] & 0x07);
    
    // 0x17 - MCSM1
    const char* ccaModes[] = {"Always", "RSSI below", "Unless receiving", "RSSI below unless receiving"};
    const char* rxoffModes[] = {"IDLE", "FSTXON", "TX", "Stay in RX"};
    const char* txoffModes[] = {"IDLE", "FSTXON", "Stay in TX", "RX"};
    Serial.printf("0x17 MCSM1:     0x%02X  CCA_MODE=%d(%s) RXOFF_MODE=%d(%s) TXOFF_MODE=%d(%s)\n",
        regs[0x17], (regs[0x17] >> 4) & 0x03, ccaModes[(regs[0x17] >> 4) & 0x03],
        (regs[0x17] >> 2) & 0x03, rxoffModes[(regs[0x17] >> 2) & 0x03],
        regs[0x17] & 0x03, txoffModes[regs[0x17] & 0x03]);
    
    // 0x18 - MCSM0
    const char* fsAutocal[] = {"Never", "From IDLE", "To IDLE", "Every 4th to IDLE"};
    const char* poTimeout[] = {"1", "16", "64", "256"};
    Serial.printf("0x18 MCSM0:     0x%02X  FS_AUTOCAL=%d(%s) PO_TIMEOUT=%d(%sx) PIN_CTRL_EN=%d XOSC_FORCE_ON=%d\n",
        regs[0x18], (regs[0x18] >> 4) & 0x03, fsAutocal[(regs[0x18] >> 4) & 0x03],
        (regs[0x18] >> 2) & 0x03, poTimeout[(regs[0x18] >> 2) & 0x03],
        (regs[0x18] >> 1) & 0x01, regs[0x18] & 0x01);
    
    // 0x19 - FOCCFG
    Serial.printf("0x19 FOCCFG:    0x%02X  FOC_BS_CS_GATE=%d FOC_PRE_K=%d FOC_POST_K=%d FOC_LIMIT=%d\n",
        regs[0x19], (regs[0x19] >> 5) & 0x01, (regs[0x19] >> 3) & 0x03,
        (regs[0x19] >> 2) & 0x01, regs[0x19] & 0x03);
    
    // 0x1A - BSCFG
    Serial.printf("0x1A BSCFG:     0x%02X  BS_PRE_KI=%d BS_PRE_KP=%d BS_POST_KI=%d BS_POST_KP=%d BS_LIMIT=%d\n",
        regs[0x1A], (regs[0x1A] >> 6) & 0x03, (regs[0x1A] >> 4) & 0x03,
        (regs[0x1A] >> 3) & 0x01, (regs[0x1A] >> 2) & 0x01, regs[0x1A] & 0x03);
    
    // 0x1B - AGCCTRL2
    const char* maxDvgaGain[] = {"All", "Highest disabled", "2 highest disabled", "3 highest disabled"};
    const char* maxLnaGain[] = {"Max", "-2.6dB", "-6.1dB", "-7.4dB", "-9.2dB", "-11.5dB", "-14.6dB", "-17.1dB"};
    Serial.printf("0x1B AGCCTRL2:  0x%02X  MAX_DVGA_GAIN=%d MAX_LNA_GAIN=%d MAGN_TARGET=%d\n",
        regs[0x1B], (regs[0x1B] >> 6) & 0x03, (regs[0x1B] >> 3) & 0x07, regs[0x1B] & 0x07);
    
    // 0x1C - AGCCTRL1
    Serial.printf("0x1C AGCCTRL1:  0x%02X  AGC_LNA_PRIORITY=%d CS_REL_THR=%d CS_ABS_THR=%d\n",
        regs[0x1C], (regs[0x1C] >> 6) & 0x01, (regs[0x1C] >> 4) & 0x03, regs[0x1C] & 0x0F);
    
    // 0x1D - AGCCTRL0
    const char* hyst[] = {"No", "Low", "Medium", "Large"};
    const char* waitTime[] = {"8", "16", "24", "32"};
    const char* agcFreeze[] = {"Normal", "On sync", "Manual analog", "Manual both"};
    const char* filterLen[] = {"8", "16", "32", "64"};
    Serial.printf("0x1D AGCCTRL0:  0x%02X  HYST_LEVEL=%d WAIT_TIME=%d AGC_FREEZE=%d FILTER_LENGTH=%d\n",
        regs[0x1D], (regs[0x1D] >> 6) & 0x03, (regs[0x1D] >> 4) & 0x03,
        (regs[0x1D] >> 2) & 0x03, regs[0x1D] & 0x03);
    
    // 0x1E - WOREVT1
    Serial.printf("0x1E WOREVT1:   0x%02X\n", regs[0x1E]);
    
    // 0x1F - WOREVT0
    Serial.printf("0x1F WOREVT0:   0x%02X  EVENT0=0x%04X\n", regs[0x1F], (regs[0x1E] << 8) | regs[0x1F]);
    
    // 0x20 - WORCTRL
    Serial.printf("0x20 WORCTRL:   0x%02X  RC_PD=%d EVENT1=%d RC_CAL=%d WOR_RES=%d\n",
        regs[0x20], (regs[0x20] >> 7) & 0x01, (regs[0x20] >> 4) & 0x07,
        (regs[0x20] >> 3) & 0x01, regs[0x20] & 0x03);
    
    // 0x21 - FREND1
    Serial.printf("0x21 FREND1:    0x%02X  LNA_CURRENT=%d LNA2MIX_CURRENT=%d LODIV_BUF_CURRENT_RX=%d MIX_CURRENT=%d\n",
        regs[0x21], (regs[0x21] >> 6) & 0x03, (regs[0x21] >> 4) & 0x03,
        (regs[0x21] >> 2) & 0x03, regs[0x21] & 0x03);
    
    // 0x22 - FREND0
    Serial.printf("0x22 FREND0:    0x%02X  LODIV_BUF_CURRENT_TX=%d PA_POWER=%d\n",
        regs[0x22], (regs[0x22] >> 4) & 0x03, regs[0x22] & 0x07);
    
    // 0x23-0x26 - FSCAL3-0
    Serial.printf("0x23 FSCAL3:    0x%02X\n", regs[0x23]);
    Serial.printf("0x24 FSCAL2:    0x%02X\n", regs[0x24]);
    Serial.printf("0x25 FSCAL1:    0x%02X\n", regs[0x25]);
    Serial.printf("0x26 FSCAL0:    0x%02X\n", regs[0x26]);
    
    // 0x27-0x28 - RCCTRL1-0
    Serial.printf("0x27 RCCTRL1:   0x%02X\n", regs[0x27]);
    Serial.printf("0x28 RCCTRL0:   0x%02X\n", regs[0x28]);
    
    // 0x29-0x2E - Test registers
    Serial.printf("0x29 FSTEST:    0x%02X\n", regs[0x29]);
    Serial.printf("0x2A PTEST:     0x%02X\n", regs[0x2A]);
    Serial.printf("0x2B AGCTEST:   0x%02X\n", regs[0x2B]);
    Serial.printf("0x2C TEST2:     0x%02X\n", regs[0x2C]);
    Serial.printf("0x2D TEST1:     0x%02X\n", regs[0x2D]);
    Serial.printf("0x2E TEST0:     0x%02X\n", regs[0x2E]);
    
    // Read status registers individually
    auto readStatus = [](uint8_t addr) -> uint8_t {
        return ELECHOUSE_cc1101.SpiReadReg(addr | 0x40);
    };

    Serial.printf("\n--- Status Registers ---\n");
    Serial.printf("0x30 PARTNUM:   0x%02X\n", readStatus(0x30));
    Serial.printf("0x31 VERSION:   0x%02X\n", readStatus(0x31));
    Serial.printf("0x32 FREQEST:   0x%02X  (%d)\n", readStatus(0x32), (int8_t)readStatus(0x32));
    uint8_t lqi = readStatus(0x33);
    Serial.printf("0x33 LQI:       0x%02X  CRC_OK=%d LQI=%d\n", lqi, (lqi >> 7) & 0x01, lqi & 0x7F);
    Serial.printf("0x34 RSSI:      0x%02X  (%d dBm approx)\n", readStatus(0x34), (int8_t)readStatus(0x34) / 2 - 74);
    Serial.printf("0x35 MARCSTATE: 0x%02X  (%s)\n", readStatus(0x35) & 0x1F, marcstateName(readStatus(0x35) & 0x1F));
    Serial.printf("0x36 WORTIME1:  0x%02X\n", readStatus(0x36));
    Serial.printf("0x37 WORTIME0:  0x%02X\n", readStatus(0x37));
    uint8_t pktstatus = readStatus(0x38);
    Serial.printf("0x38 PKTSTATUS: 0x%02X  CRC_OK=%d CS=%d PQT_REACHED=%d CCA=%d SFD=%d GDO2=%d GDO0=%d\n",
        pktstatus, (pktstatus >> 7) & 0x01, (pktstatus >> 6) & 0x01,
        (pktstatus >> 5) & 0x01, (pktstatus >> 4) & 0x01,
        (pktstatus >> 3) & 0x01, (pktstatus >> 2) & 0x01, pktstatus & 0x01);
    Serial.printf("0x39 VCO_VC_DAC: 0x%02X\n", readStatus(0x39));
    uint8_t txbytes = readStatus(0x3A);
    Serial.printf("0x3A TXBYTES:   0x%02X  UNDERFLOW=%d NUM=%d\n", txbytes, (txbytes >> 7) & 0x01, txbytes & 0x7F);
    uint8_t rxbytes = readStatus(0x3B);
    Serial.printf("0x3B RXBYTES:   0x%02X  OVERFLOW=%d NUM=%d\n", rxbytes, (rxbytes >> 7) & 0x01, rxbytes & 0x7F);
    Serial.printf("0x3C RCCTRL1_STATUS: 0x%02X\n", readStatus(0x3C));
    Serial.printf("0x3D RCCTRL0_STATUS: 0x%02X\n", readStatus(0x3D));
    
    // PATABLE
    Serial.printf("\n--- PA Table ---\n");
    Serial.printf("0x3E PATABLE:   %02X %02X %02X %02X %02X %02X %02X %02X\n",
        patable[0], patable[1], patable[2], patable[3],
        patable[4], patable[5], patable[6], patable[7]);
    Serial.printf("     (OOK uses [0]=off, [%d]=on based on PA_POWER)\n", regs[0x22] & 0x07);
}

void pollMarcstate(int count, int delayMs) {
    for (int i = 0; i < count; i++) {
        uint8_t marcstate = readMarcstate();
        Serial.printf("  [%d] MARCSTATE: 0x%02X (%s)\n", i, marcstate, marcstateName(marcstate));
        if (marcstate == 0x13) {
            Serial.println("  SUCCESS: Reached TX state!");
            return;
        }
        delay(delayMs);
    }
    Serial.println("  FAIL: Never reached TX state");
}

void cc1101RxMode(float mhz) {
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setMHZ(mhz);
    ELECHOUSE_cc1101.setRxBW(812.50);
    ELECHOUSE_cc1101.SetRx();
    rcRx.enableReceive(kCc1101Gdo0Pin);
}

void fs1000aRxMode() {
    rcRx.enableReceive(kFs1000aRxPin);
}

void fs1000aTxMode() {
    rcTx.enableTransmit(kFs1000aTxPin);
    rcTx.setProtocol(kTestProtocol);
    rcTx.setPulseLength(kTestPulse);
}

void sendTestCode(RCSwitch& tx) {
    Serial.printf("Sending code %lu...\n", kTestCode);
    tx.send(kTestCode, kTestBits);
    Serial.println("Sent.");
}

bool waitForCode(unsigned long timeoutMs) {
    unsigned long start = millis();
    while (millis() - start < timeoutMs) {
        if (rcRx.available()) {
            Serial.printf("RECEIVED: code=%lu bits=%d proto=%d pulse=%d\n",
                rcRx.getReceivedValue(),
                rcRx.getReceivedBitlength(),
                rcRx.getReceivedProtocol(),
                rcRx.getReceivedDelay());
            rcRx.resetAvailable();
            return true;
        }
    }
    Serial.println("TIMEOUT - no signal received");
    return false;
}

void test1_fs1000a_self() {
    Serial.println("\n--- Test 1: FS1000A self-test ---");
    fs1000aTxMode();
    fs1000aRxMode();
    delay(100);
    sendTestCode(rcTx);
    waitForCode(2000);
}

void test2_fs1000a_to_cc1101_43392() {
    Serial.println("\n--- Test 2: FS1000A TX -> CC1101 RX @ 433.92 MHz ---");
    fs1000aTxMode();
    cc1101RxMode(433.92);
    delay(100);
    sendTestCode(rcTx);
    waitForCode(2000);
}

void test3_fs1000a_to_cc1101_43300() {
    Serial.println("\n--- Test 3: FS1000A TX -> CC1101 RX @ 433.00 MHz ---");
    fs1000aTxMode();
    cc1101RxMode(433.00);
    delay(100);
    sendTestCode(rcTx);
    waitForCode(2000);
}

void test4_cc1101_tx_43392() {
    Serial.println("\n--- Test 4: CC1101 TX state test @ 433.92 MHz ---");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);
    
    Serial.println("Before SetTx:");
    dumpRegisters();
    
    Serial.println("\nCalling SetTx and polling MARCSTATE:");
    ELECHOUSE_cc1101.SetTx();
    pollMarcstate(10, 10);
    
    ELECHOUSE_cc1101.setSidle();
}

void test5_cc1101_tx_43300() {
    Serial.println("\n--- Test 5: CC1101 TX state test @ 433.00 MHz ---");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.00);
    ELECHOUSE_cc1101.setPA(12);
    
    Serial.println("Before SetTx:");
    dumpRegisters();
    
    Serial.println("\nCalling SetTx and polling MARCSTATE:");
    ELECHOUSE_cc1101.SetTx();
    pollMarcstate(10, 10);
    
    ELECHOUSE_cc1101.setSidle();
}

void test6_cc1101_to_fs1000a_43392() {
    Serial.println("\n--- Test 6: CC1101 TX -> FS1000A RX @ 433.92 MHz ---");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);
    
    fs1000aRxMode();
    
    rcTx.enableTransmit(kCc1101Gdo0Pin);
    rcTx.setProtocol(kTestProtocol);
    rcTx.setPulseLength(kTestPulse);
    
    ELECHOUSE_cc1101.SetTx();
    delay(10);
    
    uint8_t marcstate = readMarcstate();
    Serial.printf("MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    uint8_t frend0 = ELECHOUSE_cc1101.SpiReadReg(0x22);
    uint8_t patable = ELECHOUSE_cc1101.SpiReadReg(0x3E | 0x40);
    Serial.printf("FREND0: 0x%02X  PATABLE[0]: 0x%02X\n", frend0, patable);
   
    sendTestCode(rcTx);
    ELECHOUSE_cc1101.setSidle();
    waitForCode(2000);
}

void test7_cc1101_to_fs1000a_43300() {
    Serial.println("\n--- Test 7: CC1101 TX -> FS1000A RX @ 433.00 MHz ---");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.00);
    ELECHOUSE_cc1101.setPA(12);
    
    fs1000aRxMode();
    
    rcTx.enableTransmit(kCc1101Gdo0Pin);
    rcTx.setProtocol(kTestProtocol);
    rcTx.setPulseLength(kTestPulse);
    
    ELECHOUSE_cc1101.SetTx();
    delay(10);
    
    uint8_t marcstate = readMarcstate();
    Serial.printf("MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    uint8_t frend0 = ELECHOUSE_cc1101.SpiReadReg(0x22);
    uint8_t patable = ELECHOUSE_cc1101.SpiReadReg(0x3E | 0x40);
    Serial.printf("FREND0: 0x%02X  PATABLE[0]: 0x%02X\n", frend0, patable);
   
    sendTestCode(rcTx);
    ELECHOUSE_cc1101.setSidle();
    waitForCode(2000);
}

// Test 9: Continuous carrier wave - simplest possible TX
void test9_continuous_carrier() {
    Serial.println("\n--- Test 9: CC1101 Continuous Carrier (CW) Test ---");
    Serial.println("This bypasses all modulation - just turns on the RF carrier.");
    
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);
    
    // Set to 2-FSK with zero deviation = continuous carrier
    ELECHOUSE_cc1101.setModulation(0);  // 2-FSK
    ELECHOUSE_cc1101.setDeviation(0);   // Zero deviation = CW
    
    Serial.println("Config set. Attempting TX...");
    
    // Strobe TX directly
    ELECHOUSE_cc1101.SpiStrobe(0x35);  // STX
    
    Serial.println("Polling MARCSTATE:");
    pollMarcstate(20, 50);
    
    Serial.println("\nRegisters in TX attempt:");
    dumpRegisters();
    
    Serial.println("\nCarrier should be on for 3 seconds (if TX works)...");
    delay(3000);
    
    ELECHOUSE_cc1101.setSidle();
    Serial.println("Carrier off.");
}

// Test 0: Manual minimal TX setup
void test0_minimal_tx() {
    Serial.println("\n--- Test 0: Minimal Manual TX Setup ---");
    Serial.println("Setting up CC1101 with minimal register writes...");
    
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    
    // Reset
    ELECHOUSE_cc1101.SpiStrobe(0x30);  // SRES
    delay(100);
    
    // Wait for idle
    uint8_t marcstate = readMarcstate();
    Serial.printf("After reset, MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    
    // Minimal config for 433.92 MHz OOK TX
    // These are the absolute minimum registers needed
    
    // Frequency (433.92 MHz with 26 MHz crystal)
    // FREQ = 433.92 * 2^16 / 26 = 1093805 = 0x10B07D
    ELECHOUSE_cc1101.SpiWriteReg(0x0D, 0x10);  // FREQ2
    ELECHOUSE_cc1101.SpiWriteReg(0x0E, 0xB0);  // FREQ1  
    ELECHOUSE_cc1101.SpiWriteReg(0x0F, 0x7D);  // FREQ0
    
    // Modulation: ASK/OOK
    ELECHOUSE_cc1101.SpiWriteReg(0x12, 0x30);  // MDMCFG2: ASK/OOK, no sync
    
    // Packet format: async serial (for rc-switch compatibility)
    ELECHOUSE_cc1101.SpiWriteReg(0x08, 0x30);  // PKTCTRL0: async serial mode
    
    // PA table for OOK (on/off)
    uint8_t paTable[] = {0x00, 0xC0};  // Off, max power
    ELECHOUSE_cc1101.SpiWriteBurstReg(0x3E, paTable, 2);
    
    // FREND0: use PA table index 1 for TX
    ELECHOUSE_cc1101.SpiWriteReg(0x22, 0x11);
    
    Serial.println("\nRegisters after manual config:");
    dumpRegisters();
    
    // Calibrate
    ELECHOUSE_cc1101.SpiStrobe(0x33);  // SCAL
    delay(100);
    
    marcstate = readMarcstate();
    Serial.printf("After calibration, MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    
    // Try TX
    Serial.println("\nAttempting TX strobe:");
    ELECHOUSE_cc1101.SpiStrobe(0x35);  // STX
    pollMarcstate(20, 50);
    
    Serial.println("\nFinal register state:");
    dumpRegisters();
    
    ELECHOUSE_cc1101.setSidle();
}

void testF_keyfob() {
    Serial.println("\n--- Listening for keyfob on CC1101 @ 433.92 MHz ---");
    Serial.println("Press keyfob button (press any key to stop)...");
    cc1101RxMode(433.92);
    
    while (!Serial.available()) {
        if (rcRx.available()) {
            int8_t freqest = (int8_t)ELECHOUSE_cc1101.SpiReadReg(0x32 | 0x40);
            float offsetHz = freqest * 26000000.0 / 16384.0;
            float actualFreq = 433.92 + (offsetHz / 1000000.0);
            
            Serial.printf("KEYFOB: code=%lu bits=%d proto=%d pulse=%d\n",
                rcRx.getReceivedValue(),
                rcRx.getReceivedBitlength(),
                rcRx.getReceivedProtocol(),
                rcRx.getReceivedDelay());
            Serial.printf("        FREQEST=%d offset=%.0fHz actual=%.4fMHz\n",
                freqest, offsetHz, actualFreq);
            
            rcRx.resetAvailable();
        }
    }
    while (Serial.available()) Serial.read();
}

void testG_gate_open() {
    Serial.println("\n--- Sending Gate OPEN Code ---");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);
    ELECHOUSE_cc1101.SpiWriteReg(0x08, 0x30);  // PKTCTRL0: async serial mode
    ELECHOUSE_cc1101.SpiWriteReg(0x02, 0x2F);  // IOCFG0: High-Z (tri-state)

    rcTx.enableTransmit(kCc1101Gdo0Pin);
    rcTx.setProtocol(1);
    rcTx.setPulseLength(kGatePulse);
    
    ELECHOUSE_cc1101.SetTx();
    delay(10);
    
    uint8_t marcstate = readMarcstate();
    Serial.printf("MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    uint8_t frend0 = ELECHOUSE_cc1101.SpiReadReg(0x22);
    uint8_t patable = ELECHOUSE_cc1101.SpiReadReg(0x3E | 0x40);
    Serial.printf("FREND0: 0x%02X  PATABLE[0]: 0x%02X\n", frend0, patable);

    Serial.printf("Sending OPEN code %lu...\n", kGateOpenCode);
    rcTx.send(kGateOpenCode, 32);
    
    ELECHOUSE_cc1101.setSidle();
    Serial.println("Sent.");
}

void testH_gate_close() {
    Serial.println("\n--- Sending Gate CLOSE Code ---");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);
    ELECHOUSE_cc1101.SpiWriteReg(0x08, 0x30);  // PKTCTRL0: async serial mode
    ELECHOUSE_cc1101.SpiWriteReg(0x02, 0x2F);  // IOCFG0: High-Z (tri-state)

    rcTx.enableTransmit(kCc1101Gdo0Pin);
    rcTx.setProtocol(1);
    rcTx.setPulseLength(kGatePulse);
    
    ELECHOUSE_cc1101.SetTx();
    delay(10);
    
    uint8_t marcstate = readMarcstate();
    Serial.printf("MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    uint8_t frend0 = ELECHOUSE_cc1101.SpiReadReg(0x22);
    uint8_t patable = ELECHOUSE_cc1101.SpiReadReg(0x3E | 0x40);
    Serial.printf("FREND0: 0x%02X  PATABLE[0]: 0x%02X\n", frend0, patable);
    
    Serial.printf("Sending CLOSE code %lu...\n", kGateCloseCode);
    rcTx.send(kGateCloseCode, 32);
    
    ELECHOUSE_cc1101.setSidle();
    Serial.println("Sent.");
}

void test_tx_with_gdo0_high() {
    Serial.println("\n--- Test: TX with GDO0 held HIGH ---");
    
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);
    
    // Force GDO0 high as output
    pinMode(kCc1101Gdo0Pin, OUTPUT);
    digitalWrite(kCc1101Gdo0Pin, HIGH);
    
    Serial.println("GDO0 set HIGH");
    dumpRegisters();
    
    ELECHOUSE_cc1101.SetTx();
    delay(100);  // Longer delay
    
    Serial.println("After SetTx with 100ms delay:");
    pollMarcstate(10, 100);
    
    digitalWrite(kCc1101Gdo0Pin, LOW);
    pinMode(kCc1101Gdo0Pin, INPUT);
    ELECHOUSE_cc1101.setSidle();
}

void test4_debug() {
    Serial.println("\n--- Test 4 Debug: Manual STX strobe ---");
    
    Serial.println("Setting up CC1101...");
    Serial.println("setSpiPin...");
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    Serial.println("Init...");
    ELECHOUSE_cc1101.Init();
    Serial.println("setMHZ...");
    ELECHOUSE_cc1101.setMHZ(433.92);
    Serial.println("setPA...");
    ELECHOUSE_cc1101.setPA(12);
    
    // Don't use async serial mode - use normal FIFO mode
    ELECHOUSE_cc1101.SpiWriteReg(0x08, 0x00);  // PKTCTRL0: normal mode, fixed length
    ELECHOUSE_cc1101.SpiWriteReg(0x06, 0x01);  // PKTLEN: 1 byte
    
    // Write a dummy byte to TX FIFO
    ELECHOUSE_cc1101.SpiWriteReg(0x3F, 0xAA);  // TX FIFO
    
    Serial.println("Before STX:");
    dumpRegisters();
    
    // First go to IDLE
    ELECHOUSE_cc1101.SpiStrobe(0x36);  // SIDLE
    delay(10);
    Serial.printf("After SIDLE: MARCSTATE = 0x%02X\n", readMarcstate());
    
    // Then calibrate
    ELECHOUSE_cc1101.SpiStrobe(0x33);  // SCAL
    delay(100);
    Serial.printf("After SCAL: MARCSTATE = 0x%02X\n", readMarcstate());
    
    // Now TX
    Serial.println("Sending STX strobe (0x35)...");
    ELECHOUSE_cc1101.SpiStrobe(0x35);  // STX
    
    pollMarcstate(20, 50);
    
    ELECHOUSE_cc1101.setSidle();
}

void testMarcstateRead() {
    Serial.println("\n--- MARCSTATE Read Test ---");
    
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    
    // Method 1: Library function
    uint8_t m1 = ELECHOUSE_cc1101.SpiReadReg(0x35); // should read STX
    
    // Method 2: Explicit burst read (status register)
    uint8_t m2 = ELECHOUSE_cc1101.SpiReadReg(0x35 | 0xC0); // should read MARCSTATE
    
    // Method 2: Library burst read (status register)
    std::array<uint8_t, 0x01> regs;
    ELECHOUSE_cc1101.SpiReadBurstReg(0x35, regs.data(), 0x01); // should read MARCSTATE
    uint8_t m3 = regs[0];

    // Method 4: Manual SPI
    digitalWrite(kCc1101CsPin, LOW);
    delayMicroseconds(5);
    uint8_t m4 = SPI.transfer(0x35 | 0xC0);  // Read burst
    uint8_t m5 = SPI.transfer(0x00);
    digitalWrite(kCc1101CsPin, HIGH);
    
    Serial.printf("Method 1 (library read reg):              0x%02X (state: %d)\n", m1, m1 & 0x1F);
    Serial.printf("Method 2 (library read reg | burst mask): 0x%02X (state: %d)\n", m2, m2 & 0x1F);
    Serial.printf("Method 3 (library burst read):            0x%02X (state: %d)\n", m3, m3 & 0x1F);
    Serial.printf("Method 4 (manual SPI | burst mask):       0x%02X (state: %d)\n", m4, m4 & 0x1F);
    Serial.printf("Method 5 (manual SPI | burst mask):       0x%02X (state: %d)\n", m5, m5 & 0x1F);
    
    Serial.println("\nExpected after Init(): IDLE (1)");
}

bool testSpi() {
    Serial.println("Testing SPI connection...");
    
    // Manual SPI setup
    pinMode(kCc1101CsPin, OUTPUT);
    digitalWrite(kCc1101CsPin, HIGH);
    
    SPI.begin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, -1);
    SPI.beginTransaction(SPISettings(100000, MSBFIRST, SPI_MODE0));
    
    // Try to read VERSION register (0x31 | 0xC0 for status read)
    digitalWrite(kCc1101CsPin, LOW);
    delayMicroseconds(5);
    SPI.transfer(0x31 | 0xC0);
    uint8_t version = SPI.transfer(0x00);
    digitalWrite(kCc1101CsPin, HIGH);
    
    Serial.printf("CC1101 VERSION: 0x%02X (expect 0x14)\n", version);
    
    SPI.endTransaction();
    
    if (version == 0x14) {
        Serial.println("SPI OK");
        return true;
    }
    if (version == 0x00 || version == 0xFF) {
        Serial.println("SPI FAIL - no response (check wiring)");
        return false;
    }

    Serial.printf("SPI FAIL - unexpected version (got 0x%02X)\n", version);
    return false;
   
}

namespace GateParams {
    // Adjusted frequency to better match the +9.1kHz peak of the fob
    constexpr float targetFrequency = 433.916;

    // Pulse timings
    constexpr uint16_t shortPulse = 264;  
    constexpr uint16_t longPulse  = 764;  
    constexpr uint16_t shortGap   = 246;  
    constexpr uint16_t longGap    = 736;  
    constexpr uint16_t syncPulse  = 4824; 
    constexpr uint16_t syncGap    = 28400; // The 28.4ms initial quiet period
    constexpr uint16_t frameGap   = 8116;  // The 8.1ms inter-frame gap
}

void sendBufferBits(const std::vector<uint8_t>& buffer, const size_t bitCount) {
    for (size_t i = 0; i < bitCount; ++i) {
        const size_t byteIdx = i / 8;
        const uint8_t bitIdx  = 7 - (i % 8);
        const bool isOne      = ((buffer[byteIdx] >> bitIdx) & 0x01) != 0;

        if (isOne) {
            // Bit 1: SHORT pulse, LONG gap
            digitalWrite(kCc1101Gdo0Pin, HIGH);
            delayMicroseconds(GateParams::shortPulse); 
            digitalWrite(kCc1101Gdo0Pin, LOW);
            delayMicroseconds(GateParams::longGap);    
        } else {
            // Bit 0: LONG pulse, SHORT gap
            digitalWrite(kCc1101Gdo0Pin, HIGH);
            delayMicroseconds(GateParams::longPulse);  
            digitalWrite(kCc1101Gdo0Pin, LOW);
            delayMicroseconds(GateParams::shortGap);   
        }
    }
}

void txInit() {    // Restore initialization exactly as it was
    ELECHOUSE_cc1101.setSpiPin(kCc1101SckPin, kCc1101MisoPin, kCc1101MosiPin, kCc1101CsPin);
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(1);
    ELECHOUSE_cc1101.setModulation(2);
    ELECHOUSE_cc1101.setMHZ(GateParams::targetFrequency); // 433.89 MHz
    ELECHOUSE_cc1101.setPA(12);
    
    // Explicit register writes from previous working code
    ELECHOUSE_cc1101.SpiWriteReg(0x08, 0x30);  // PKTCTRL0: Async serial mode
    ELECHOUSE_cc1101.SpiWriteReg(0x02, 0x0D);  // IOCFG0: GDO0 = serial TX data

    // 1. DRIVE THE PIN LOW FIRST (Ensures silence when TX starts)
    pinMode(kCc1101Gdo0Pin, OUTPUT);
    digitalWrite(kCc1101Gdo0Pin, LOW); 

    // 2. Clear PA Table and set FREND0 (Ensures 0x00 is actually used for Low)
    std::array<uint8_t, 2> paTable = {0x00, 0xC0}; 
    ELECHOUSE_cc1101.SpiWriteBurstReg(0x3E, paTable.data(), 2);
    ELECHOUSE_cc1101.SpiWriteReg(0x22, 0x11); // FREND0: Use index 0 for '0' and index 1 for '1'

    // 3. Start Transmission
    ELECHOUSE_cc1101.SetTx();
    // delay(10); // REDUCE THIS if possible, or ensure digitalWrite is LOW during it    
    delay(10); // Standard lock delay
    
    // Diagnostic state check
    uint8_t marcstate = readMarcstate();
    Serial.printf("MARCSTATE: 0x%02X (%s)\n", marcstate, marcstateName(marcstate));
    
    if (marcstate != 0x13) {
        Serial.println("Error: Radio not in TX state.");
        return;
    }
}

void sendCode(const std::vector<uint8_t>& payload, const uint32_t bitCount = 132) {
    txInit(); 

    // 1. Send ONE-TIME Sync Sequence
    digitalWrite(kCc1101Gdo0Pin, HIGH);
    delayMicroseconds(GateParams::syncPulse); 
    digitalWrite(kCc1101Gdo0Pin, LOW);
    delayMicroseconds(GateParams::syncGap); // 28.4ms

    // 2. Continuous Repetition
    for (int repeat = 0; repeat < 15; ++repeat) { 
        sendBufferBits(payload, bitCount);
        digitalWrite(kCc1101Gdo0Pin, LOW);
        delayMicroseconds(GateParams::frameGap); // 8.1ms
    }
    ELECHOUSE_cc1101.setSidle();
}

void testRawClose() {
    Serial.println("\n--- Sending 132-bit CLOSE Frame (C++17) ---");

    // bc 25 4b 7f de 12 b5 bf ef 09 52 df f7 84 ad 6f + f
    sendCode( {
        0xBC, 0x25, 0x4B, 0x7F, 0xDE, 0x12, 0xB5, 0xBF, 
        0xEF, 0x09, 0x52, 0xDF, 0xF7, 0x84, 0xAD, 0x6F, 
        0xF0 // Final 4 bits: 1111
    }, 132);

}

void testRawOpen() {
    Serial.println("--- Sending 132-bit OPEN code (Restored Freq & Logic) ---");
    
    // The full 132-bit pattern (BC 25 67 7F DE 12 A3 BF EF 09 59 DF F7 84 A8 EF + F)
    sendCode({
        0xBC, 0x25, 0x67, 0x7F, 0xDE, 0x12, 0xA3, 0xBF, 
        0xEF, 0x09, 0x59, 0xDF, 0xF7, 0x84, 0xA8, 0xEF, 
        0xF0 
    }, 132);
        
    // Optional: Some protocols require the frameGap (8.1ms) between repetitions
    // instead of the syncGap (28.4ms). If 28.4ms fails, try GateParams::frameGap.
}

void setup() {
    Serial.begin(115200);
    delay(2000);
    Serial.println("CC1101/FS1000A Debug Tool v2");
    
    if (!testSpi()) {
        Serial.println("HALTED - fix SPI connection");
        while (1) {
            delay(1000);
        }
    }

    pinMode(kFs1000aTxPin, OUTPUT);
    pinMode(kFs1000aRxPin, INPUT);
    
    printMenu();
}

void loop() {
    if (Serial.available()) {
        char c = Serial.read();
        while (Serial.available()) Serial.read();
        
        switch (c) {
            case '1': test1_fs1000a_self(); break;
            case '2': test2_fs1000a_to_cc1101_43392(); break;
            case '3': test3_fs1000a_to_cc1101_43300(); break;
            case '4': test4_cc1101_tx_43392(); break;
            case '5': test5_cc1101_tx_43300(); break;
            case '6': test6_cc1101_to_fs1000a_43392(); break;
            case '7': test7_cc1101_to_fs1000a_43300(); break;
            case '8': dumpRegisters(); break;
            case '9': test9_continuous_carrier(); break;
            case '0': test0_minimal_tx(); break;
            case 'a': test_tx_with_gdo0_high(); break;
            case 'b': test4_debug(); break;
            case 'm': testMarcstateRead(); break;
            case 'f': testF_keyfob(); break;
            case 'o': testG_gate_open(); break;
            case 'c': testH_gate_close(); break;
            case 'O': testRawOpen(); break;
            case 'C': testRawClose(); break;
            default: break;
        }
        printMenu();
    }
}
#endif  // DIAGS_ENABLED