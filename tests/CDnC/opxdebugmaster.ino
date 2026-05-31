#define CDNC_MASTER
#include <Opx.h>

OpxDevice device;

void onCommand(const Command& cmd, const uint8_t& seqNum,
               uint8_t srcTransportID, void*) {
    Serial.print("[MASTER] Command from slave ");
    Serial.print(srcTransportID);
    Serial.print(" type=0x");
    Serial.println(cmd.commandType, HEX);
}

void onResponse(const CommandResponse& r, uint8_t srcTransportID, void*) {
    Serial.print("[MASTER] Response from slave ");
    Serial.print(srcTransportID);
    Serial.print(" cmd=0x");
    Serial.print(r.commandType, HEX);
    Serial.print(" status=");
    Serial.println((uint8_t)r.status);
}


IndicatorBoardController* indicatorBoard = nullptr;

void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);
    Serial.println("=== CDnC Master ===");

    device.onCdncSlaveConnected([](uint8_t slaveIndex, void*) {
        Serial.print("[MASTER] Slave "); Serial.print(slaveIndex); Serial.println(" connected");
    }, nullptr);

    device.onCdncSlaveDisconnected([](uint8_t slaveIndex, void*) {
        Serial.print("[MASTER] Slave "); Serial.print(slaveIndex); Serial.println(" disconnected");
    }, nullptr);

    device.onResponse([](const CommandResponse& r, uint8_t src, void*) {
        Serial.print("[MASTER] Response from slave "); Serial.print(src);
        Serial.print(" cmd=0x"); Serial.print(r.commandType, HEX);
        Serial.print(" status="); Serial.println((uint8_t)r.status);
    }, nullptr);

    device.beginCDnC();
    indicatorBoard = new IndicatorBoardController(*device.comms());
}

void loop() {
    device.exchangeCDnC();
    device.update();

    static uint32_t lastSend = 0;
    if (device.cdncSlaveAlive(0) && millis() - lastSend >= 1000) {
        lastSend = millis();
        indicatorBoard->turnonBuiltinLed(0);
        // Serial.println("[MASTER] Sent turnonBuiltinLed to slave 0");
    }
}

// void setup() {
//     Serial.begin(115200);
//     while (!Serial) delay(10);
//     Serial.println("=== CDnC Master ===");

//     device.onCdncSlaveConnected([](uint8_t slaveIndex, void*) {
//         Serial.print("[MASTER] Slave ");
//         Serial.print(slaveIndex);
//         Serial.println(" connected");
//     }, nullptr);

//     device.onCdncSlaveDisconnected([](uint8_t slaveIndex, void*) {
//         Serial.print("[MASTER] Slave ");
//         Serial.print(slaveIndex);
//         Serial.println(" disconnected");
//     }, nullptr);

//     device.onCommand(onCommand, nullptr);
//     device.onResponse(onResponse, nullptr);

//     device.beginCDnC();
// }

// void loop() {
//     uint16_t valid = device.exchangeCDnC();
//     device.update();

//     static uint32_t lastSend = 0;
//     if (device.cdncSlaveAlive(0) && millis() - lastSend >= 1000) {
//         lastSend = millis();
//         Command cmd;
//         cmd.commandType =ProtocolConstants::HEARTBEAT_COMMAND;
//         device.sendCommand(cmd, 0);
//         Serial.println("[MASTER] Sent command to slave 0");
//     }
// }

// // In master loop(), replace everything with:
// void loop() {
//     // Force send 0xAA (10101010) to slave 0 every exchange
//     cdnc_send_byte(0, 0xAA);
//     cdnc_exchange();
//     delayMicroseconds(CDNC_GAP_US);
// }