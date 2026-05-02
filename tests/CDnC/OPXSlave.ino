// slave_firmware.ino
// STM32F103 — CDnC slave with OPX frame parser and command dispatch
// Components are not connected; all command execution is Serial.print stubs.

#include <SmartDrive.h>


// ─── CDnC physical layer (unchanged from your working .ino) ───────────────────

#define DATA_PIN_BIT    1   // PA1
#define CLK_PIN_BIT     0   // PA0
#define CRL_PA1_MASK    (0xF << 4)
#define CRL_PA1_INPUT   (0x4 << 4)
#define CRL_PA1_OUTPUT  (0x3 << 4)

#define DATA_OUT_HIGH() do { GPIOA->BSRR = (1 << DATA_PIN_BIT); GPIOA->CRL = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_OUTPUT; } while (0)
#define DATA_OUT_LOW()  do { GPIOA->BSRR = (1 << (DATA_PIN_BIT + 16)); GPIOA->CRL = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_OUTPUT; } while (0)
#define DATA_IN_HIZ()   do { GPIOA->CRL  = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_INPUT; } while (0)

#define DATA_READ()    ((GPIOA->IDR >> DATA_PIN_BIT) & 1)
#define DATA_WRITE(v)  do { if (v) DATA_OUT_HIGH(); else DATA_OUT_LOW(); } while (0)

#define DEBOUNCE_US                 350
#define IDLE_THRESHOLD_US           1500
#define MASTER_RESTART_THRESHOLD_US 100000

volatile uint8_t  bitCount             = 0;
volatile uint8_t  rxByte               = 0;
volatile uint8_t  txByte               = 0;
volatile uint8_t  txBitsPlaced         = 0;
volatile bool     exchangeDone         = false;
volatile uint32_t lastClockMicros      = 0;
volatile uint8_t  startupFrame         = 0;
volatile uint32_t lastFrameCompleteMicros = 0;

// ─── Deferred logger ──────────────────────────────────────────────────────────
// Never call Serial.print() directly from dispatchFrame() or parseByte().
// All output is buffered here and flushed in loop() between exchanges.

#define LOG_QUEUE_SIZE  8
#define LOG_MSG_LEN     80

static char     logQueue[LOG_QUEUE_SIZE][LOG_MSG_LEN];
static uint8_t  logWrite = 0;
static uint8_t  logRead  = 0;

static void logMsg(const char* msg) {
    uint8_t next = (logWrite + 1) % LOG_QUEUE_SIZE;
    if (next == logRead) return;  // full — drop oldest would be riskier, just discard
    strncpy(logQueue[logWrite], msg, LOG_MSG_LEN - 1);
    logQueue[logWrite][LOG_MSG_LEN - 1] = '\0';
    logWrite = next;
}

// Call this in loop() after the exchange block — never inside it
static void flushLog() {
    if (logRead == logWrite) return;
    Serial.print(logQueue[logRead]);
    logRead = (logRead + 1) % LOG_QUEUE_SIZE;
    // One message per loop() tick — keeps Serial from blocking >1ms at a time
}

// Helper to build a log line into a temporary buffer then enqueue it
// Usage: logFmt("[EXEC] BEEP duration=%u", duration)
#include <stdio.h>
static void logFmt(const char* fmt, ...) {
    char tmp[LOG_MSG_LEN];
    va_list args;
    va_start(args, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, args);
    va_end(args);
    logMsg(tmp);
}

void onClockEdge() {
    uint32_t now = micros();

    if (bitCount >= 18) return;

    if (now - lastClockMicros < DEBOUNCE_US) return;

    if (bitCount > 0 && (now - lastClockMicros) > IDLE_THRESHOLD_US) {
        bitCount     = 0;
        rxByte       = 0;
        txBitsPlaced = 0;
    }

    lastClockMicros = now;
    bitCount++;

    if (bitCount == 1) {
        DATA_IN_HIZ();
        return;
    }

    if (bitCount <= 9) {
        rxByte <<= 1;
        rxByte |= DATA_READ();
        if (bitCount == 9) {
            DATA_WRITE((txByte >> 7) & 1);
            txBitsPlaced = 1;
        }
        return;
    }

    if (bitCount <= 17) {
        if (txBitsPlaced < 8) {
            uint8_t bitIdx = 7 - txBitsPlaced;
            DATA_WRITE((txByte >> bitIdx) & 1);
            txBitsPlaced++;
        } else {
            if (startupFrame == 0) DATA_OUT_LOW();
            else                   DATA_OUT_HIGH();
        }
        return;
    }

    if (bitCount == 18) {
        exchangeDone = true;
    }
}

// ─── OPX TX queue ─────────────────────────────────────────────────────────────
// Slave needs to send multi-byte OPX frames back to master one byte per
// exchange. A small ring buffer holds the serialized response bytes and
// feeds txByte before each exchange.

#define TX_QUEUE_SIZE  128
#define TX_QUEUE_MASK  (TX_QUEUE_SIZE - 1)

static uint8_t  txQueue[TX_QUEUE_SIZE];
static uint16_t txQueueWrite = 0;
static uint16_t txQueueRead  = 0;

static bool txQueuePush(uint8_t b) {
    if ((uint16_t)(txQueueWrite - txQueueRead) >= TX_QUEUE_SIZE) return false;
    txQueue[txQueueWrite & TX_QUEUE_MASK] = b;
    txQueueWrite++;
    return true;
}

static bool txQueuePop(uint8_t* out) {
    if (txQueueRead == txQueueWrite) return false;
    *out = txQueue[txQueueRead & TX_QUEUE_MASK];
    txQueueRead++;
    return true;
}

// Load next byte from TX queue into txByte before each exchange.
// If queue is empty, txByte stays 0x00 (NOP pad).
static void loadNextTxByte() {
    uint8_t b = 0x00;
    txQueuePop(&b);
    txByte = b;
}

// ─── OPX frame parser ─────────────────────────────────────────────────────────
// Identical state machine to CDnCTransport::parseByte() on the master.
// Fed one byte at a time from rxByte after each completed exchange.

enum class ParseState : uint8_t {
    WAIT_HEADER,
    WAIT_LENGTH,
    READING_PAYLOAD,
    READING_CRC,
};

static ParseState parseState          = ParseState::WAIT_HEADER;
static uint8_t    frameBuf[ProtocolConstants::MAX_FRAME_SIZE];
static uint8_t    expectedPayloadLen  = 0;
static uint8_t    framePos            = 0;
static bool       frameReady          = false;

static bool parseByte(uint8_t byte) {
    switch (parseState) {

    case ParseState::WAIT_HEADER:
        if (byte == ProtocolConstants::NOP_BYTE)          return false;
        if (!ProtocolConstants::isValidHeader(byte) ||
            !ProtocolConstants::isValidFrameType(byte)) {
            Serial.print("[PARSER] bad header 0x"); Serial.println(byte, HEX);
            return false;
        }
        frameBuf[0] = byte;
        framePos    = 1;
        parseState  = ParseState::WAIT_LENGTH;
        return false;

    case ParseState::WAIT_LENGTH:
        expectedPayloadLen  = byte;
        frameBuf[framePos++] = byte;
        if (expectedPayloadLen > ProtocolConstants::MAX_PAYLOAD_SIZE) {
            Serial.println("[PARSER] length too large, resyncing");
            parseState = ParseState::WAIT_HEADER;
            framePos   = 0;
            return false;
        }
        parseState = (expectedPayloadLen == 0)
            ? ParseState::READING_CRC
            : ParseState::READING_PAYLOAD;
        return false;

    case ParseState::READING_PAYLOAD:
        frameBuf[framePos++] = byte;
        if (framePos == (uint8_t)(2 + expectedPayloadLen)) {
            parseState = ParseState::READING_CRC;
        }
        return false;

    case ParseState::READING_CRC:
        frameBuf[framePos++] = byte;
        frameReady = true;
        return true;
    }
    return false;
}

static void resetParser() {
    parseState         = ParseState::WAIT_HEADER;
    framePos           = 0;
    expectedPayloadLen = 0;
    frameReady         = false;
}

// ─── OPX response builder ─────────────────────────────────────────────────────
// Serialises a CommandResponse frame and pushes it into txQueue byte by byte.

static BinaryEncoder encoder;

static void sendResponse(uint8_t seqNum, uint16_t commandType,
                         ProtocolConstants::ResponseStatus status)
{
    CommandResponse resp;
    resp.seqNum      = seqNum;
    resp.commandType = commandType;
    resp.status      = status;

    SerializedData frame = encoder.serializeResponse(resp);
    if (frame.size == 0) {
        Serial.println("[RESP] serialization failed");
        return;
    }
    for (size_t i = 0; i < frame.size; i++) {
        if (!txQueuePush(frame.data[i])) {
            Serial.println("[RESP] TX queue overflow");
            break;
        }
    }
}

// ─── Command dispatch ─────────────────────────────────────────────────────────
// Decodes a complete OPX frame and stubs out execution with Serial prints.
// Sends a response for any command whose seqNum != SEQ_NUM_FIRE_AND_FORGET.

// ─── Command dispatch ─────────────────────────────────────────────────────────

static void dispatchFrame() {
    RawData raw { frameBuf, framePos };

    uint8_t payloadOut[ProtocolConstants::MAX_PAYLOAD_SIZE];
    uint8_t payloadSize = 0;
    uint8_t seqNum      = 0;

    if (!encoder.extractCommandPayload(raw, payloadOut, payloadSize, seqNum)) {
        logMsg("[DISPATCH] CRC fail or bad frame, discarding\n");
        return;
    }

    Command cmd;
    if (!CommandPacker::unpack(payloadOut, payloadSize, cmd)) {
        logMsg("[DISPATCH] unpack failed\n");
        if (seqNum != ProtocolConstants::SEQ_NUM_FIRE_AND_FORGET) {
            sendResponse(seqNum, cmd.commandType,
                         ProtocolConstants::ResponseStatus::UNKNOWN_COMMAND_TYPE);
        }
        return;
    }

    logFmt("[CMD] type=0x%X seq=%u\n", cmd.commandType, seqNum);

    ProtocolConstants::ResponseStatus status = ProtocolConstants::ResponseStatus::OK;

    switch (cmd.commandType) {

    case IndicatorBoardCommandType::DISCOVERY:
        logMsg("[EXEC] DISCOVERY received — sending SEND_ID\n");
        sendResponse(seqNum, IndicatorBoardCommandType::SEND_ID,
                     ProtocolConstants::ResponseStatus::OK);
        break;

    case IndicatorBoardCommandType::BEEP:
        logFmt("[EXEC] BEEP duration=%u\n", (uint16_t)cmd.params[0]);
        break;

    case IndicatorBoardCommandType::LED_SET_BLOCK:
        logFmt("[EXEC] LED_SET_BLOCK color=0x%04X\n", (uint16_t)cmd.params[0]);
        break;

    case IndicatorBoardCommandType::LED_SET_SINGLE:
        logFmt("[EXEC] LED_SET_SINGLE index=%u color=0x%04X\n",
               (uint16_t)cmd.params[0], (uint16_t)cmd.params[1]);
        break;

    case IndicatorBoardCommandType::OLED_CLEAR:
        logMsg("[EXEC] OLED_CLEAR\n");
        break;

    case IndicatorBoardCommandType::OLED_REFRESH:
        logMsg("[EXEC] OLED_REFRESH\n");
        break;

    case IndicatorBoardCommandType::OLED_PRINT_STR:
        logFmt("[EXEC] OLED_PRINT_STR x=%u y=%u text=%s\n",
               (uint16_t)cmd.params[0],
               (uint16_t)cmd.params[1],
               (const char*)cmd.params[2]);
        break;

    case IndicatorBoardCommandType::OLED_DRAW_FRAME:
        logFmt("[EXEC] OLED_DRAW_FRAME x=%u y=%u w=%u\n",
               (uint16_t)cmd.params[0],
               (uint16_t)cmd.params[1],
               (uint16_t)cmd.params[2]);
        break;

    case IndicatorBoardCommandType::OLED_DRAW_BAR:
        logFmt("[EXEC] OLED_DRAW_BAR x=%u y=%u percent=%u\n",
               (uint16_t)cmd.params[0],
               (uint16_t)cmd.params[1],
               (uint8_t)cmd.params[2]);
        break;

    case IndicatorBoardCommandType::OLED_SET_BRIGHTNESS:
        logFmt("[EXEC] OLED_SET_BRIGHTNESS brightness=%u\n", (uint8_t)cmd.params[0]);
        break;

    case IndicatorBoardCommandType::OLED_SET_FONT:
        logFmt("[EXEC] OLED_SET_FONT font_id=%u\n", (uint8_t)cmd.params[0]);
        break;

    case IndicatorBoardCommandType::OLED_SET_CURSOR:
        logFmt("[EXEC] OLED_SET_CURSOR x=%u y=%u\n",
               (uint16_t)cmd.params[0],
               (uint16_t)cmd.params[1]);
        break;

    case IndicatorBoardCommandType::RESET:
        logFmt("[EXEC] RESET mode=%u\n", (uint8_t)cmd.params[0]);
        break;

    case IndicatorBoardCommandType::TURNON_BUILTIN_LED:
        logMsg("[EXEC] TURNON_BUILTIN_LED\n");
        digitalWrite(PC13, LOW);
        break;

    case IndicatorBoardCommandType::TURNOFF_BUILTIN_LED:
        logMsg("[EXEC] TURNOFF_BUILTIN_LED\n");
        digitalWrite(PC13, HIGH);
        break;

    default:
        logFmt("[EXEC] unknown command 0x%X\n", cmd.commandType);
        status = ProtocolConstants::ResponseStatus::UNKNOWN_COMMAND_TYPE;
        break;
    }

    if (seqNum != ProtocolConstants::SEQ_NUM_FIRE_AND_FORGET) {
        sendResponse(seqNum, cmd.commandType, status);
    }
}

// ─── Setup ────────────────────────────────────────────────────────────────────

void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);
    Serial.println("=== STM32F103 OPX slave ===");

    pinMode(PC13, OUTPUT);
    digitalWrite(PC13, HIGH);   // LED off

    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    GPIOA->CRL = (GPIOA->CRL & ~(0xF << 0)) | (0x4 << 0);   // PA0 input

    DATA_OUT_LOW();   // first start bit will be silent (startupFrame == 0)
    attachInterrupt(digitalPinToInterrupt(PA0), onClockEdge, RISING);

    resetParser();
}

// ─── Loop ─────────────────────────────────────────────────────────────────────

void loop() {
    // ── Exchange completion ────────────────────────────────────────────────────
    noInterrupts();
    uint8_t  _bc  = bitCount;
    uint32_t _lcm = lastClockMicros;
    interrupts();

    bool idle = (_bc > 0) && ((micros() - _lcm) > IDLE_THRESHOLD_US);

    if (exchangeDone || idle) {
        noInterrupts();
        bool    snap_done = exchangeDone;
        uint8_t snap_bc   = bitCount;
        uint8_t snap_rx   = rxByte;

        if (snap_done && startupFrame < 2) startupFrame++;

        bitCount     = 0;
        rxByte       = 0;
        txBitsPlaced = 0;
        exchangeDone = false;

        if      (startupFrame == 0) DATA_OUT_LOW();
        else if (startupFrame == 1) DATA_OUT_HIGH();
        else                        DATA_OUT_HIGH();

        interrupts();

        if (snap_done) {
            lastFrameCompleteMicros = micros();

            // Feed received byte into OPX parser
            if (parseByte(snap_rx) && frameReady) {
                dispatchFrame();
                resetParser();
            }

            // Load next response byte into txByte for the next exchange
            loadNextTxByte();
        }
        // idle aborts are silently ignored — parser holds its state
    }

    // ── Master-gap detection (unchanged from your .ino) ───────────────────────
    if (lastFrameCompleteMicros > 0) {
        if ((micros() - lastFrameCompleteMicros) > MASTER_RESTART_THRESHOLD_US) {
            noInterrupts();
            bitCount      = 0;
            rxByte        = 0;
            txBitsPlaced  = 0;
            exchangeDone  = false;
            startupFrame  = 0;
            DATA_OUT_LOW();
            interrupts();
            lastFrameCompleteMicros = 0;
            resetParser();
            Serial.println("[SLAVE] master restart detected, resetting");
        }
    }

    flushLog();

    // ── Heartbeat ─────────────────────────────────────────────────────────────
     static uint32_t lastReport = 0;
    if (millis() - lastReport >= 5000) {
        lastReport = millis();
        logFmt("[HB] startupFrame=%u txQ=%u\n",
               startupFrame,
               (uint16_t)(txQueueWrite - txQueueRead));
    }
}
