// #define CDNC_SLAVE
// #include <Opx.h>

// OpxDevice device;

// #define DATA_PIN 4
// #define CLK_PIN  3

// void onCommand(const Command& cmd, const uint8_t& seqNum,
//                uint8_t srcTransportID, void*) {
//     Serial.print("[SLAVE] cmd=0x");
//     Serial.println(cmd.commandType, HEX);

//     device.sendResponse(seqNum, cmd.commandType,
//                         ProtocolConstants::ResponseStatus::OK);
// }

// void setup() {
//     Serial.begin(115200);
//     delay(1000);
    
//     // Verify CRC matches master
//     uint8_t testFrame[] = {0x02, 0x00, 0x00, 0xFC};
//     RawData rd{testFrame, 4};
//     uint8_t crc = CRC8::compute(rd);
//     Serial.print("CRC of frame bytes=0x");
//     Serial.println(crc, HEX);
//     // Should print 0xD6 if matching master
    
//     device.onCommand(onCommand, nullptr);
//     device.beginCDnC(DATA_PIN, CLK_PIN);
// }

// void loop() {
//     device.update();

//     static uint32_t last = 0;
// if (millis() - last >= 2000) {
//     last = millis();
//     Serial.print("[SLAVE] total=");
//     Serial.print(CDnCSlaveTransport::instance()->totalExchanges());
//     Serial.print(" nonZero=");
//     Serial.print(CDnCSlaveTransport::instance()->nonZeroCount());
//     Serial.print(" last=0x");
//     Serial.print(CDnCSlaveTransport::instance()->lastNonZero(), HEX);
//     Serial.print(" badHdr=0x");
//     Serial.println(CDnCSlaveTransport::instance()->lastBadHeader(), HEX);
// }
// }


#define CDNC_SLAVE
#include <Opx.h>

OpxDevice device;

#define DATA_PIN 4
#define CLK_PIN  3

void onCommand(const Command& cmd, const uint8_t& seqNum,
               uint8_t srcTransportID, void*) {
    Serial.print("[SLAVE] cmd=0x"); Serial.println(cmd.commandType, HEX);

    if (cmd.commandType == IndicatorBoardCommandType::TURNON_BUILTIN_LED) {
        Serial.println("[SLAVE] turning on LED");
        digitalWrite(5, HIGH);
    }

    bool sent = device.sendResponse(seqNum, cmd.commandType,
                        ProtocolConstants::ResponseStatus::OK);
    Serial.print("[SLAVE] sendResponse="); Serial.println(sent);

    // In slave onCommand or anywhere in loop:
    // Command notification;
    // notification.commandType = IndicatorBoardCommandType::SEND_ID;
    // notification.params[0] = 42;
    // device.sendCommand(notification);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("=== CDnC Slave ===");
    pinMode(5, OUTPUT);
    digitalWrite(5, LOW);

    device.onCommand(onCommand, nullptr);
    device.beginCDnC(DATA_PIN, CLK_PIN);
}

void loop() {
    device.update();
}