// CDnC_Slave_ATmega328P.ino
// Arduino Uno (ATmega328P) CDnC slave test
// Verifies master's open-drain clock + 3.3V data lines work with 5V ATmega

// ============================================================================
//  CDnC Physical Layer (ATmega328P direct port access)
// ============================================================================
#include <SmartDrive.h>

// Pin definitions
#define DATA_DDR    DDRD
#define DATA_PORT   PORTD
#define DATA_PIN    PIND
#define DATA_BIT    2          // PD2 (Arduino pin 4)

#define CLK_DDR     DDRD
#define CLK_PIN     PIND
#define CLK_BIT     3          // PD3 (Arduino pin 5)

// // Data line control macros
// #define DATA_OUTPUT_MODE()  do { DATA_DDR |= (1 << DATA_BIT); } while(0)
// #define DATA_INPUT_MODE()   do { DATA_DDR &= ~(1 << DATA_BIT); } while(0)
// #define DATA_WRITE_HIGH()   do { DATA_PORT |= (1 << DATA_BIT); } while(0)
// #define DATA_WRITE_LOW()    do { DATA_PORT &= ~(1 << DATA_BIT); } while(0)
// #define DATA_READ()         ((DATA_PIN >> DATA_BIT) & 1)

// ============================================================================
//  CDnC Physical Layer (ATmega328P TRUE OPEN-DRAIN)
// ============================================================================
// In Open-Drain:
// To send LOW:  Set pin as Output (DDR=1). PORT defaults to 0, pulling to GND.
// To send HIGH: Set pin as Input (DDR=0). The external 4.7k pull-up brings it to 5V.

#define DATA_OUTPUT_MODE()  do { DATA_PORT &= ~(1 << DATA_BIT); } while(0) // Ensure PORT is 0
#define DATA_WRITE_LOW()    do { DATA_DDR |= (1 << DATA_BIT); } while(0)   // Drive to GND
#define DATA_WRITE_HIGH()   do { DATA_DDR &= ~(1 << DATA_BIT); } while(0)  // Float to 5V (Pull-up)
#define DATA_INPUT_MODE()   do { DATA_DDR &= ~(1 << DATA_BIT); DATA_PORT &= ~(1 << DATA_BIT); } while(0)
#define DATA_READ()         ((DATA_PIN >> DATA_BIT) & 1)

// Clock reading
#define CLK_READ()          ((CLK_PIN >> CLK_BIT) & 1)

// ============================================================================
//  CDnC Protocol Constants
// ============================================================================
#define DEBOUNCE_US                 350
#define IDLE_THRESHOLD_US           1500
#define MASTER_RESTART_THRESHOLD_US 100000

// ============================================================================
//  CDnC State Machine Variables
// ============================================================================
volatile uint8_t  bitCount             = 0;
volatile uint8_t  rxByte               = 0;       // Byte received from master
volatile uint8_t  txByte               = 0;       // Byte to send to master
volatile uint8_t  txBitsPlaced         = 0;
volatile bool     exchangeDone         = false;
volatile uint32_t lastClockMicros      = 0;
volatile uint8_t  startupFrame         = 0;       // 0=silent, 1=first HIGH, 2=normal
volatile uint32_t lastFrameCompleteMicros = 0;
volatile uint32_t clockEdgeCount = 0;


// ============================================================================
//  OPX TX Queue (responses back to master)
// ============================================================================
#define TX_QUEUE_SIZE  64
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

static void loadNextTxByte() {
    uint8_t b = 0x00;
    txQueuePop(&b);
    txByte = b;
}

// ============================================================================
//  OPX Frame Parser Constants
// ============================================================================
#define NOP_BYTE                0x00
#define SEQ_NUM_FIRE_AND_FORGET 0xFF
#define MAX_PAYLOAD_SIZE        64
#define MAX_FRAME_SIZE          70

// static bool isValidHeader(uint8_t byte) {
//     // Header format: 0b01TTTTTT where T = frame type
//     return (byte & 0xC0) == 0x40;
// }

// static bool isValidHeader(uint8_t byte) {
//     return (byte & 0x1F) == 0x02;  // STX_MASK=0x1F, STX_PATTERN=0x02
// }

// static bool isValidFrameType(uint8_t byte) {
//     return true;  // All frame types valid for test
// }

enum class ParseState : uint8_t {
    WAIT_HEADER,
    WAIT_LENGTH,
    READING_PAYLOAD,
    READING_CRC,
};

static ParseState parseState          = ParseState::WAIT_HEADER;
static uint8_t    frameBuf[MAX_FRAME_SIZE];
static uint8_t    expectedPayloadLen  = 0;
static uint8_t    framePos            = 0;
static bool       frameReady          = false;

static bool parseByte(uint8_t byte) {
    switch (parseState) {

    case ParseState::WAIT_HEADER:
        if (byte == NOP_BYTE) return false;
        if (!ProtocolConstants::isValidHeader(byte) || !ProtocolConstants::isValidFrameType(byte)) {
            Serial.print("[PARSER] bad header 0x"); Serial.println(byte, HEX);
            return false;
        }
        frameBuf[0] = byte;
        framePos    = 1;
        parseState  = ParseState::WAIT_LENGTH;
        return false;

    case ParseState::WAIT_LENGTH:
        expectedPayloadLen = byte;
        frameBuf[framePos++] = byte;
        if (expectedPayloadLen > MAX_PAYLOAD_SIZE) {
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

// ============================================================================
//  Command Dispatch Constants
// ============================================================================
#define CMD_DISCOVERY           0x01
#define CMD_SEND_ID             0x02
#define CMD_BEEP                0x10
#define CMD_LED_SET_BLOCK       0x20
#define CMD_TURNON_BUILTIN_LED  0x30
#define CMD_TURNOFF_BUILTIN_LED 0x31

// Response status as uint8_t (not enum)
#define RESPONSE_STATUS_OK                  0x00
#define RESPONSE_STATUS_UNKNOWN_COMMAND_TYPE 0x04

// ============================================================================
//  Response Builder (fixed)
// ============================================================================
static void sendSimpleResponse(uint8_t seqNum, uint16_t commandType, uint8_t status) {
    // Build minimal OPX response frame
    // Format: [header] [length] [seqNum] [status] [crc_lo] [crc_hi]
    // For test, we send a simple 5-byte response that master can ignore
    
    uint8_t frame[6];
    frame[0] = 0x40;           // Response frame header
    frame[1] = 0x02;           // Length = 2 bytes of payload (seqNum + status)
    frame[2] = seqNum;         // Sequence number
    frame[3] = status;         // Status code
    frame[4] = 0x00;           // CRC low (simplified)
    frame[5] = 0x00;           // CRC high (simplified)
    
    for (uint8_t i = 0; i < 6; i++) {
        txQueuePush(frame[i]);
    }
    
    Serial.print("[RESP] sent response: seq=");
    Serial.print(seqNum);
    Serial.print(" status=0x");
    Serial.println(status, HEX);
}

// ============================================================================
//  Command Dispatcher (fixed)
// ============================================================================
static void dispatchFrame() {
    if (framePos < 2) return;
    
    uint8_t header = frameBuf[0];
    uint8_t length = frameBuf[1];
    
    // Extract command type from header (lower 6 bits)
    uint8_t commandType = header & 0x3F;
    
    // Extract sequence number (assumes it's first byte of payload)
    uint8_t seqNum = SEQ_NUM_FIRE_AND_FORGET;
    if (length >= 1 && framePos >= 3) {
        seqNum = frameBuf[2];
    }
    
    Serial.print("[CMD] type=0x"); Serial.print(commandType, HEX);
    Serial.print(" seq="); Serial.println(seqNum);
    
    switch (commandType) {
        
    case CMD_DISCOVERY:
        Serial.println("[EXEC] DISCOVERY received — sending SEND_ID");
        if (seqNum != SEQ_NUM_FIRE_AND_FORGET) {
            sendSimpleResponse(seqNum, CMD_SEND_ID, RESPONSE_STATUS_OK);
        }
        break;
        
    case CMD_BEEP:
        if (length >= 3 && framePos >= 5) {
            uint16_t duration = (frameBuf[3] << 8) | frameBuf[4];
            Serial.print("[EXEC] BEEP duration="); Serial.println(duration);
        } else {
            Serial.println("[EXEC] BEEP (no duration param)");
        }
        break;
        
    case CMD_LED_SET_BLOCK:
        if (length >= 2 && framePos >= 4) {
            uint16_t color = (frameBuf[3] << 8) | frameBuf[4];
            Serial.print("[EXEC] LED_SET_BLOCK color=0x"); Serial.println(color, HEX);
        } else {
            Serial.println("[EXEC] LED_SET_BLOCK (no color param)");
        }
        break;
        
    case CMD_TURNON_BUILTIN_LED:
        Serial.println("[EXEC] TURNON_BUILTIN_LED");
        pinMode(LED_BUILTIN, OUTPUT);
        digitalWrite(LED_BUILTIN, HIGH);
        break;
        
    case CMD_TURNOFF_BUILTIN_LED:
        Serial.println("[EXEC] TURNOFF_BUILTIN_LED");
        digitalWrite(LED_BUILTIN, LOW);
        break;
        
    default:
        Serial.print("[EXEC] unknown command 0x"); Serial.println(commandType, HEX);
        if (seqNum != SEQ_NUM_FIRE_AND_FORGET) {
            sendSimpleResponse(seqNum, commandType, RESPONSE_STATUS_UNKNOWN_COMMAND_TYPE);
        }
        break;
    }
}

// // ============================================================================
// //  CDnC Clock Edge ISR
// // ============================================================================
void onClockEdge() {
    uint32_t now = micros();
    
    if (bitCount >= 18) return;
    
    // Debounce
    if (now - lastClockMicros < DEBOUNCE_US) return;
    
    // Idle detection - too long between clocks resets the frame
    if (bitCount > 0 && (now - lastClockMicros) > IDLE_THRESHOLD_US) {
        bitCount     = 0;
        rxByte       = 0;
        txBitsPlaced = 0;
    }
    
    lastClockMicros = now;
    bitCount++;
    
    // Cycle 1: Start bit (slave drives HIGH before first clock)
    if (bitCount == 1) {
        DATA_INPUT_MODE();    // Read start bit (should be HIGH)
        return;
    }
    
    // Cycles 2–9: Reading TX byte from master (8 bits)
    if (bitCount <= 9) {
        rxByte <<= 1;
        rxByte |= DATA_READ();
        
        // After reading the 8th bit (cycle 9), prepare to transmit
        if (bitCount == 9) {
            DATA_OUTPUT_MODE();
            DATA_WRITE_HIGH();   // Start driving HIGH initially
            txBitsPlaced = 0;
        }
        return;
    }
    
    // Cycles 10–17: Transmitting RX byte back to master
    if (bitCount <= 17) {
        if (txBitsPlaced < 8) {
            uint8_t bitIdx = 7 - txBitsPlaced;
            if ((txByte >> bitIdx) & 1) {
                DATA_WRITE_HIGH();
            } else {
                DATA_WRITE_LOW();
            }
            txBitsPlaced++;
        } else {
            // After 8 bits, drive end bit (HIGH if startupFrame >= 2)
            if (startupFrame == 0) DATA_WRITE_LOW();
            else                   DATA_WRITE_HIGH();
        }
        return;
    }
    
    // Cycle 18: End bit — transaction complete
    if (bitCount == 18) {
        exchangeDone = true;
    }
}

// // ============================================================================
// //  CDnC Clock Edge ISR (Corrected for FALLING edge timing)
// // ============================================================================
// void onClockEdge() {
//     clockEdgeCount++;
//     uint32_t now = micros();
    
//     if (bitCount >= 18) return;
    
//     // Debounce
//     if (now - lastClockMicros < DEBOUNCE_US) return;
    
//     // Idle detection - too long between clocks resets the frame
//     if (bitCount > 0 && (now - lastClockMicros) > IDLE_THRESHOLD_US) {
//         bitCount     = 0;
//         rxByte       = 0;
//         txBitsPlaced = 0;
//     }
    
//     lastClockMicros = now;
//     bitCount++;
    
//     // Cycle 1: Master just finished reading the Start bit.
//     // Slave must release the line to read the Master's incoming data.
//     if (bitCount == 1) {
//         DATA_INPUT_MODE();
//         return;
//     }
    
//     // Cycles 2–9: Reading TX byte from master (8 bits)
//     if (bitCount <= 9) {
//         rxByte <<= 1;
//         rxByte |= DATA_READ();
        
//         // HANDOVER (Cycle 9): Master just finished sending its last bit and is now Hi-Z.
//         // We must take control of the bus AND output our FIRST bit (MSB) immediately 
//         // so it is ready before the Master reads on the rising edge of Cycle 10.
//         if (bitCount == 9) {
//             DATA_OUTPUT_MODE();
//             if ((txByte >> 7) & 1) {
//                 DATA_WRITE_HIGH();
//             } else {
//                 DATA_WRITE_LOW();
//             }
//             txBitsPlaced = 1; // Mark that 1 bit has already been placed
//         }
//         return;
//     }
    
//     // Cycles 10–17: Transmitting remaining RX byte back to master + End Bit
//     if (bitCount <= 17) {
//         if (txBitsPlaced < 8) {
//             uint8_t bitIdx = 7 - txBitsPlaced;
//             if ((txByte >> bitIdx) & 1) {
//                 DATA_WRITE_HIGH();
//             } else {
//                 DATA_WRITE_LOW();
//             }
//             txBitsPlaced++;
//         } else {
//             // Cycle 17: We have sent all 8 bits.
//             // Drive the End Bit so it's ready for the Master to read on Cycle 18.
//             if (startupFrame == 0) DATA_WRITE_LOW();
//             else                   DATA_WRITE_HIGH();
//         }
//         return;
//     }
    
//     // Cycle 18: Master just finished reading the End bit — transaction complete.
//     if (bitCount == 18) {
//         exchangeDone = true;
//         // Note: The main loop() will handle setting the line HIGH/LOW for the 
//         // next frame's Start Bit during the 5ms gap.
//     }
// }

// ============================================================================
//  Setup
// ============================================================================
void setup() {
    Serial.begin(115200);
    delay(1000);  // Give Serial time to initialize
    Serial.println("\n=== ATmega328P CDnC Slave ===");
    Serial.println("Testing master open-drain clock + 3.3V data");
    
    // Configure pins
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, LOW);
    
    // Data pin: start as input (Hi-Z)
    DATA_INPUT_MODE();
    
    // Clock pin: input with interrupt on RISING edge
    pinMode(CLK_BIT, INPUT);
    attachInterrupt(digitalPinToInterrupt(CLK_BIT), onClockEdge, RISING);
    
    // Initial state: drive data LOW (silent start)
    startupFrame = 0;
    DATA_OUTPUT_MODE();
    DATA_WRITE_LOW();
    
    resetParser();
    
    Serial.println("[READY] Waiting for CDnC frames...");
    Serial.println("[INFO] Expecting DISCOVERY → BEEP → LED_SET_BLOCK");
}

// ============================================================================
//  Main Loop
// ============================================================================
void loop() {

    // static uint32_t lastPrint = 0;
    // if (millis() - lastPrint >= 1000) {
    //     Serial.print("Clock edges/sec: "); Serial.println(clockEdgeCount);
    //     clockEdgeCount = 0;
    //     lastPrint = millis();
    // }


    // Check for exchange completion or idle timeout
    uint8_t  bc;
    uint32_t lcm;
    
    noInterrupts();
    bc = bitCount;
    lcm = lastClockMicros;
    interrupts();
    
    bool idle = (bc > 0) && ((micros() - lcm) > IDLE_THRESHOLD_US);
    
    if (exchangeDone || idle) {
        noInterrupts();
        bool    snap_done = exchangeDone;
        uint8_t snap_rx   = rxByte;
        
        if (snap_done && startupFrame < 2) startupFrame++;
        
        bitCount     = 0;
        rxByte       = 0;
        txBitsPlaced = 0;
        exchangeDone = false;
        
        // Set data line for next frame's start bit
        if (startupFrame == 0) {
            DATA_WRITE_LOW();    // First frame: silent start
        } else {
            DATA_WRITE_HIGH();   // Subsequent frames: start bit HIGH
        }
        
        interrupts();
        
        if (snap_done) {
            lastFrameCompleteMicros = micros();
            
            // Feed received byte into OPX parser
            if (parseByte(snap_rx) && frameReady) {
                dispatchFrame();
                resetParser();
            }
            
            // Load next response byte for the next exchange
            loadNextTxByte();
        }
        
        if (idle && !snap_done) {
            Serial.println("[SLAVE] idle timeout — resetting frame");
        }
    }
    
    // Master restart detection
    if (lastFrameCompleteMicros > 0) {
        if ((micros() - lastFrameCompleteMicros) > MASTER_RESTART_THRESHOLD_US) {
            noInterrupts();
            bitCount     = 0;
            rxByte       = 0;
            txBitsPlaced = 0;
            exchangeDone = false;
            startupFrame = 0;
            DATA_OUTPUT_MODE();
            DATA_WRITE_LOW();
            interrupts();
            lastFrameCompleteMicros = 0;
            resetParser();
            Serial.println("[SLAVE] master restart detected — resetting");
        }
    }
    
    // Heartbeat status every 5 seconds
    static uint32_t lastReport = 0;
    if (millis() - lastReport >= 5000) {
        lastReport = millis();
        Serial.print("[HB] startupFrame="); Serial.print(startupFrame);
        Serial.print(" txQueue="); Serial.println((uint16_t)(txQueueWrite - txQueueRead));
    }
}