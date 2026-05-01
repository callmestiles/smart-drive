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


/*
#include <Arduino.h>

//  CDnC byte-level half-duplex slave — STM32F103 
//
//   PA0 = clock input (interrupt-driven)
//   PA1 = data bidirectional

//  Direct register macros 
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

//  Exchange state ──
volatile uint8_t  bitCount        = 0;
volatile uint8_t  rxByte          = 0;
volatile uint8_t  txByte          = 170;
volatile uint8_t  txBitsPlaced    = 0;
volatile bool     exchangeDone    = false;
volatile uint32_t lastClockMicros = 0;

//  Trace buffer ─
volatile uint8_t  trace_bitCount[20];
volatile uint8_t  trace_dataRead[20];
volatile uint8_t  trace_idx = 0;

//  Print-once latch 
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
    */


    #include <Arduino.h>

#define DATA_PIN_BIT      1   // PA1
#define CLK_PIN_BIT       0   // PA0
#define CRL_PA1_MASK      (0xF << 4)
#define CRL_PA1_INPUT     (0x4 << 4)
#define CRL_PA1_OUTPUT    (0x3 << 4)

#define DATA_OUT_HIGH() do { GPIOA->BSRR = (1 << DATA_PIN_BIT); GPIOA->CRL = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_OUTPUT; } while (0)
#define DATA_OUT_LOW()  do { GPIOA->BSRR = (1 << (DATA_PIN_BIT + 16)); GPIOA->CRL = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_OUTPUT; } while (0)
#define DATA_IN_HIZ()   do { GPIOA->CRL  = (GPIOA->CRL & ~CRL_PA1_MASK) | CRL_PA1_INPUT;  } while (0)

#define DATA_READ()    ((GPIOA->IDR >> DATA_PIN_BIT) & 1)
#define DATA_WRITE(v)  do { if (v) DATA_OUT_HIGH(); else DATA_OUT_LOW(); } while (0)

// Real clock period is 400µs. Anything closer than 350µs is noise.
#define DEBOUNCE_US         350
#define IDLE_THRESHOLD_US   1500
#define MASTER_RESTART_THRESHOLD_US   100000   // 100ms in microseconds

volatile uint8_t  bitCount        = 0;
volatile uint8_t  rxByte          = 0;
volatile uint8_t  txByte          = 50;
volatile uint8_t  txBitsPlaced    = 0;
volatile bool     exchangeDone    = false;
volatile uint32_t lastClockMicros = 0;
volatile uint8_t startupFrame = 0;   // 0 = first frame, 1 = second frame, 2+ = normal
volatile uint32_t lastFrameCompleteMicros = 0;

//  Diagnostic counters (ISR-side) 
volatile uint32_t cnt_isr_total      = 0;   // every ISR entry
volatile uint32_t cnt_debounce_drop  = 0;   // dropped by DEBOUNCE_US filter
volatile uint32_t cnt_phantom_edge   = 0;   // ISR fires while bitCount >= 18
volatile uint32_t cnt_gap_reset      = 0;   // gap-detect mid-frame resets
volatile uint32_t cnt_success        = 0;   // exchanges completed cleanly
volatile uint32_t cnt_idle_abort     = 0;   // loop() reset due to idle, not done
volatile uint32_t cnt_abort_at_bc[19] = {0};// index = bitCount when aborted, 0..18
volatile uint8_t  cnt_success_at_bc;        // sanity: should always be 18
volatile uint8_t  trace_final_bc[32]  = {0};
volatile uint8_t  trace_idx           = 0;
volatile uint32_t cnt_reached_bc[19] = {0};
volatile uint32_t cnt_rx_pad = 0;     // received 0x00 (likely a pad)
volatile uint32_t cnt_rx_other = 0;   // received something else (bug indicator)
volatile uint32_t cnt_master_restart = 0;

volatile uint32_t cnt_rx_match    = 0;
volatile uint32_t cnt_rx_mismatch = 0;
volatile uint8_t  expectedRx      = 0;   // master sends 0, 1, 2, ... in our test

volatile uint32_t max_intraframe_gap = 0;
volatile uint32_t last_intraframe_gap = 0;
 
void onClockEdge() {
    cnt_isr_total++;
    uint32_t now = micros();

    // Phantom-edge accounting: count BEFORE debounce so we see all noise.
    // Anything firing while bitCount >= 18 is by definition not a frame edge.
    if (bitCount >= 18) {
        cnt_phantom_edge++;
        // Don't update lastClockMicros — we want idle-detect to still fire
        // even if phantom edges keep arriving.
        return;
    }

    // Debounce: real edges are 400µs apart, anything tighter is a glitch.
    if (now - lastClockMicros < DEBOUNCE_US) {
        cnt_debounce_drop++;
        return;
    }

     // Track inter-edge gap WITHIN a frame (bitCount > 0 means we're mid-frame)
    if (bitCount > 0) {
        uint32_t gap = now - lastClockMicros;
        last_intraframe_gap = gap;
        if (gap > max_intraframe_gap) max_intraframe_gap = gap;
    }

    // Mid-frame gap → resync to start of next frame.
    if (bitCount > 0 && (now - lastClockMicros) > IDLE_THRESHOLD_US) {
        cnt_gap_reset++;
        bitCount      = 0;
        rxByte        = 0;
        txBitsPlaced  = 0;
    }

    lastClockMicros = now;
    bitCount++;
    if (bitCount <= 18) cnt_reached_bc[bitCount]++;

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
            if (startupFrame == 0) {
                DATA_OUT_LOW();   // first frame: silent end bit
            } else {
                DATA_OUT_HIGH();  // normal end bit
            }
        }
        return;
    }

    if (bitCount == 18) {
        exchangeDone = true;
    }
}

void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);
    Serial.println("\n=== STM32F103 slave (silent diagnostic build) ===");

    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    GPIOA->CRL = (GPIOA->CRL & ~(0xF << 0)) | (0x4 << 0);

    DATA_OUT_LOW();   // first start bit is silent
    attachInterrupt(digitalPinToInterrupt(PA0), onClockEdge, RISING);
}

void loop() {
    // Reset state machine when an exchange completes OR when bus has been
    // idle long enough to mean "frame is over, whatever state we're in".
    noInterrupts();
    uint8_t  _bc  = bitCount;
    uint32_t _lcm = lastClockMicros;
    interrupts();
    uint32_t _now = micros();
    bool idle = (_bc > 0) && ((_now - _lcm) > IDLE_THRESHOLD_US);


    if (exchangeDone || idle) {
      noInterrupts();
      bool snap_done = exchangeDone;
      uint8_t snap_bc = bitCount;
      uint8_t snap_rx = rxByte;
      
      // Increment startupFrame first, so re-arm sees the post-increment value
      if (snap_done && startupFrame < 2) startupFrame++;
      
      bitCount = 0;
      rxByte = 0;
      txBitsPlaced = 0;
      exchangeDone = false;
      
      // Re-arm based on the new startupFrame value
      if (startupFrame == 0) {
          DATA_OUT_LOW();    // about to drive the FIRST start bit (silent)
      } else if (startupFrame == 1) {
          DATA_OUT_HIGH();   // about to drive the SECOND start bit (I am here)
      } else {
          DATA_OUT_HIGH();   // normal operation forever
      }
      
      trace_final_bc[trace_idx & 0x1F] = snap_bc;
      trace_idx++;
      interrupts();

      if (snap_done) {
          cnt_success++;
          lastFrameCompleteMicros = micros();  
          if      (snap_rx == 0xA5) cnt_rx_match++;
          else if (snap_rx == 0x00) cnt_rx_pad++;
          else                      cnt_rx_other++;
      } else {
          cnt_idle_abort++;
          if (snap_bc <= 18) cnt_abort_at_bc[snap_bc]++;
      }
  }

  // Master-gap detection: if we've been idle for >100ms between frames,
  // master probably restarted. Reset our state and re-trigger silent-then-present.
  if (lastFrameCompleteMicros > 0) {
      uint32_t now2 = micros();
      if ((now2 - lastFrameCompleteMicros) > MASTER_RESTART_THRESHOLD_US) {
          noInterrupts();
          bitCount      = 0;
          rxByte        = 0;
          txBitsPlaced  = 0;
          exchangeDone  = false;
          startupFrame  = 0;                   // re-trigger silent-then-present
          DATA_OUT_LOW();                      // first start bit will be silent
          interrupts();
          lastFrameCompleteMicros = 0;         // don't fire again until next real frame
          cnt_master_restart++;                // diagnostic counter
      }
  }

    // Heartbeat: print counters once per second. This is the ONLY Serial
    // output in the hot path, so it cannot saturate the TX buffer.
    static uint32_t lastReport = 0;
    uint32_t now = millis();
    if (now - lastReport >= 1000) {
        lastReport = now;

        noInterrupts();
        uint32_t s_total    = cnt_isr_total;
        uint32_t s_debounce = cnt_debounce_drop;
        uint32_t s_phantom  = cnt_phantom_edge;
        uint32_t s_gap      = cnt_gap_reset;
        uint32_t s_success  = cnt_success;
        uint32_t s_abort    = cnt_idle_abort;
        uint32_t s_match    = cnt_rx_match;     
        uint32_t s_mismatch = cnt_rx_mismatch; 
        uint32_t s_pad      = cnt_rx_pad;       
        uint32_t s_other    = cnt_rx_other; 
        uint32_t s_master_restart = cnt_master_restart; 
        uint32_t s_hist[19];
        for (int i = 0; i < 19; i++) s_hist[i] = cnt_abort_at_bc[i];
        uint8_t idx = trace_idx;
        uint8_t buf[32];
        for (int i = 0; i < 32; i++) buf[i] = trace_final_bc[i];

        uint32_t s_max_gap = max_intraframe_gap;
        max_intraframe_gap = 0;  
        interrupts();

       

        Serial.print("isr=");      Serial.print(s_total);
        Serial.print(" deb=");     Serial.print(s_debounce);
        Serial.print(" phantom="); Serial.print(s_phantom);
        Serial.print(" gap=");     Serial.print(s_gap);
        Serial.print(" ok=");      Serial.print(s_success);
        Serial.print(" abort=");   Serial.println(s_abort);
        Serial.print(" rx_ok=");   Serial.print(s_match);
        Serial.print(" rx_bad=");  Serial.print(s_mismatch);
        Serial.print(" rx_match="); Serial.print(s_match);
        Serial.print(" rx_pad=");   Serial.print(s_pad);
        Serial.print(" rx_other="); Serial.print(s_other);
        Serial.print(" mres="); Serial.print(s_master_restart);

        Serial.print("  abort_at_bc:");
        for (int i = 0; i <= 18; i++) {
            if (s_hist[i] > 0) {
                Serial.print(" "); Serial.print(i);
                Serial.print("="); Serial.print(s_hist[i]);
            }
        }
        //  Serial.print();
        Serial.print("  recent_bc:");
        // print in chronological order
        for (int i = 0; i < 32; i++) {
            Serial.print(" ");
            Serial.print(buf[(idx + i) & 0x1F]);
        }
        Serial.print(" max_gap_us="); Serial.println(s_max_gap);

        Serial.println();

        Serial.print("  reached_bc:");
        for (int i = 1; i <= 18; i++) {
            Serial.print(" "); Serial.print(i);
            Serial.print("=");  Serial.print(cnt_reached_bc[i]);
        }
        Serial.println();

    }