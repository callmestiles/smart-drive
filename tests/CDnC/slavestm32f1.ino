// #include <Arduino.h>

// // Use volatile for variables shared with ISRs
// volatile uint32_t data     = 0;
// volatile uint8_t  bitCount = 0;
// volatile bool     done     = false;

// // Define pins for STM32
// const int clockPin = PA0; 
// const int dataPin  = PA1;

// // The Interrupt Service Routine (ISR)
// // Note: In STM32, ISRs should be kept as fast as possible
// void  handleInterrupt() {
//     if (done) return; // Wait for loop to clear the previous frame

//     data <<= 1;
//     if (digitalRead(dataPin)) {
//         data |= 1;
//     }
//     bitCount++;

//     if (bitCount == 18) {
//         done = true;
//     }
// }

// void printFrame(uint32_t b) {
//     for (int i = 17; i >= 0; i--) {
//         Serial.print((b >> i) & 1);
//         if (i == 17 || i == 9 || i == 1) Serial.print(" ");
//     }
//     Serial.println();
// }

// void setup() {
//     Serial.begin(115200);
    
//     pinMode(clockPin, INPUT);
//     pinMode(dataPin, INPUT);

//     // STM32 allows interrupts on ALMOST any pin
//     // Use digitalPinToInterrupt to get the correct EXTI line
//     attachInterrupt(digitalPinToInterrupt(clockPin), handleInterrupt, RISING);
// }

// void loop() {
//     if (done) {
//         printFrame(data);
        
//         // Reset state
//         noInterrupts(); // Critical Section: prevent bitCount changing during reset
//         data = 0;
//         bitCount = 0;
//         done = false;
//         interrupts();
//     }
// }

#include <Arduino.h>

// ─── CDnC byte-level half-duplex slave — STM32F103 ───────────────────────────
//
//   PA0 = clock input (interrupt-driven)
//   PA1 = data bidirectional

// ─── Direct register macros ──────────────────────────────────────────────────
//   PA1 in CRL occupies bits 4-7
//
//   To configure PA1 as input floating (mode=00, cnf=01):
//     CRL bits 4-7 = 0100 = 0x4
//   To configure PA1 as output push-pull 50MHz (mode=11, cnf=00):
//     CRL bits 4-7 = 0011 = 0x3

#define DATA_PIN_BIT      1   // PA1
#define CLK_PIN_BIT       0   // PA0

#define CRL_PA1_MASK      (0xF << 4)
#define CRL_PA1_INPUT     (0x4 << 4)   // input floating
#define CRL_PA1_OUTPUT    (0x3 << 4)   // output push-pull 50MHz

#define DATA_OUT_HIGH() do {                           \
    GPIOA->BSRR = (1 << DATA_PIN_BIT);                 \
    GPIOA->CRL  = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_OUTPUT; \
} while (0)

#define DATA_OUT_LOW() do {                            \
    GPIOA->BSRR = (1 << (DATA_PIN_BIT + 16));          \
    GPIOA->CRL  = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_OUTPUT; \
} while (0)

#define DATA_IN_HIZ() do {                             \
    GPIOA->CRL  = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_INPUT;  \
} while (0)

#define DATA_READ()    ((GPIOA->IDR >> DATA_PIN_BIT) & 1)
#define DATA_WRITE(v)  do { if (v) DATA_OUT_HIGH(); else DATA_OUT_LOW(); } while (0)

#define IDLE_THRESHOLD_US  600

// ─── Exchange state ──────────────────────────────────────────────────────────
volatile uint8_t  bitCount        = 0;
volatile uint8_t  rxByte          = 0;
volatile uint8_t  txByte          = 170;
volatile uint8_t  txBitsPlaced    = 0;
volatile bool     exchangeDone    = false;
volatile uint32_t lastClockMicros = 0;

// ─── Trace buffer ────────────────────────────────────────────────────────────
volatile uint8_t  trace_bitCount[20];
volatile uint8_t  trace_dataRead[20];
volatile uint8_t  trace_idx = 0;

// ─── Print-once latch ────────────────────────────────────────────────────────
//     Once we print an exchange, we don't print again until a clean new
//     exchange begins (bitCount goes from 0 → 1 again).
volatile bool     alreadyPrinted = false;

void onClockEdge() {
    if (bitCount >= 18) return;

    lastClockMicros = micros();
    bitCount++;

    if (trace_idx < 20) {
        trace_bitCount[trace_idx] = bitCount;
        trace_dataRead[trace_idx] = DATA_READ();
        trace_idx++;
    }

    // edge 1: switch to Hi-Z input (master read start bit before this edge)
    if (bitCount == 1) {
        DATA_IN_HIZ();
        return;
    }

    // edges 2-9: read master's byte, MSB first
    if (bitCount <= 9) {
        rxByte <<= 1;
        rxByte |= DATA_READ();

        if (bitCount == 9) {
            // flip to OUTPUT, place MSB of txByte for master to read on edge 10
            DATA_WRITE((txByte >> 7) & 1);
            txBitsPlaced = 1;
        }
        return;
    }

    // edges 10-17: place next TX bit
    if (bitCount <= 17) {
        if (txBitsPlaced < 8) {
            uint8_t bitIdx = 7 - txBitsPlaced;
            DATA_WRITE((txByte >> bitIdx) & 1);
            txBitsPlaced++;
        } else {
            DATA_OUT_HIGH();   // end bit
        }
        return;
    }

    if (bitCount == 18) {
        exchangeDone = true;
        return;
    }
}

void printBin8(uint8_t v) {
    for (int i = 7; i >= 0; i--) Serial.print((v >> i) & 1);
}

void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);
    Serial.println();
    Serial.println("=== STM32F103 slave ready ===");
    Serial.print("will send: "); Serial.print(txByte);
    Serial.print(" ("); printBin8(txByte); Serial.println(")");

    // Enable GPIOA clock
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;

    // PA0 → input floating (clock)
    GPIOA->CRL = (GPIOA->CRL & ~(0xF << 0)) | (0x4 << 0);

    // PA1 → output, pre-arm HIGH (start bit)
    DATA_OUT_HIGH();

    attachInterrupt(digitalPinToInterrupt(PA0), onClockEdge, RISING);
}


// void loop() {
//     bool idle = (bitCount > 0) &&
//                 ((micros() - lastClockMicros) > IDLE_THRESHOLD_US);

//     if ((exchangeDone || idle) && !alreadyPrinted) {
//         Serial.println();
//         Serial.print("--- exchange ended at bitCount="); Serial.println(bitCount);
//         Serial.print("rx byte: "); Serial.print(rxByte);
//         Serial.print(" ("); printBin8(rxByte); Serial.println(")");

//         Serial.println("trace (edge → bitCount, dataRead):");
//         for (uint8_t i = 0; i < trace_idx; i++) {
//             Serial.print("  edge "); Serial.print(i + 1);
//             Serial.print(": bitCount="); Serial.print(trace_bitCount[i]);
//             Serial.print(", dataRead=");  Serial.println(trace_dataRead[i]);
//         }
//         Serial.println("=== printed; awaiting next exchange ===");
//         alreadyPrinted = true;
//     }
// }
void loop() {
    if (exchangeDone && !alreadyPrinted) {
        // atomic snapshot
        noInterrupts();
        uint8_t  snap_bitCount = bitCount;
        uint8_t  snap_rxByte   = rxByte;
        uint8_t  snap_idx      = trace_idx;
        uint8_t  snap_bc[20];
        uint8_t  snap_dr[20];
        for (uint8_t i = 0; i < snap_idx; i++) {
            snap_bc[i] = trace_bitCount[i];
            snap_dr[i] = trace_dataRead[i];
        }
        interrupts();

        Serial.println();
        Serial.print("--- exchange complete at bitCount=");
        Serial.println(snap_bitCount);
        Serial.print("rx byte: "); Serial.print(snap_rxByte);
        Serial.print(" ("); printBin8(snap_rxByte); Serial.println(")");

        Serial.println("trace:");
        for (uint8_t i = 0; i < snap_idx; i++) {
            Serial.print("  edge "); Serial.print(i + 1);
            Serial.print(": bc="); Serial.print(snap_bc[i]);
            Serial.print(", read="); Serial.println(snap_dr[i]);
        }
        alreadyPrinted = true;
    }
}