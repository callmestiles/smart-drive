
/*
#include <Arduino.h>

//  CDnC byte-level half-duplex — single slave test 
//
//   18-clock cycle:
//     cycle  1     : PORTE=IN,  read start bit  (slave drives 1)
//     cycles 2-9   : PORTE=OUT, send byte MSB first
//     cycles 10-17 : PORTE=IN,  receive byte MSB first
//     cycle  18    : PORTE=IN,  read end bit    (slave drives 1)


#define MAX_BITS 8*67
#define NUM_SLAVES 16
#define BYTE_PAUSE_US 2

uint16_t txBuf[MAX_BITS] = {};
uint16_t txLen = 0;
uint8_t clkPin = PA8;

void cdnc_gpio_tx_mode() {
    __HAL_RCC_GPIOE_CLK_ENABLE();
    GPIOE->MODER    = 0x55555555;   // all 16 pins → output
    GPIOE->OSPEEDR  = 0xAAAAAAAA;   // high speed
    GPIOE->ODR      = 0x0000;       // idle low
}

void cdnc_clock_pulse() {
    digitalWrite(clkPin, HIGH);
    delayMicroseconds(30);
    digitalWrite(clkPin, LOW);
    delayMicroseconds(30);
}

//     Write one bit into the bit-plane buffer for one slave 
//     bitPos : which clock-cycle slot (0 = first to be sent)
//     slaveId: which bit within the uint16_t (0–15)
//     value  : 0 or 1
void cdnc_buf_write_bit(int bitPos, uint8_t slaveId, uint8_t value) {
    txBuf[bitPos] &= ~(1 << slaveId);          // clear the bit
    txBuf[bitPos] |= ((value & 1) << slaveId); // set it
}

//     Append one byte for one slave into the buffer 
//     Returns the number of slots consumed (always 8)
//     wrPos is the caller's write-head, advanced by 8 on return
int cdnc_buf_append_byte(uint8_t data, uint8_t slaveId, int wrPos) {
    for (int i = 7; i >= 0; i--) {      // MSB first: start from bit 7
        uint8_t bit = (data >> i) & 1;
        cdnc_buf_write_bit(wrPos + (7 - i), slaveId, bit);
    }
    return wrPos + 8;
}

//     Build a complete single-slave frame in the buffer 
//     [startBit][byte0][byte1]...[byteN][endBit]
//     Returns total number of clock-cycle slots written
int cdnc_build_frame(uint8_t *data, uint8_t len, uint8_t slaveId) {
    int pos = 0;

    // start bit
    cdnc_buf_write_bit(pos, slaveId, 1);
    pos += 1;

    for (int b = 0; b < len; b++) {
        pos = cdnc_buf_append_byte(data[b], slaveId, pos);
        // inter-byte pause is handled in cdnc_transmit(), not a buffer slot
    }

    // end bit
    cdnc_buf_write_bit(pos, slaveId, 1);
    pos += 1;

    return pos; // total clock cycles needed
}

//     Transmit the buffer 
//     totalBits : value returned by cdnc_build_frame()
//     numBytes  : number of bytes in the frame (to know where pauses go)
void cdnc_transmit(int totalBits, uint8_t numBytes) {
    int pos = 0;

    // send start bit (1 clock cycle)
    GPIOE->ODR = txBuf[pos++];
    cdnc_clock_pulse();

    // send each byte (8 clock cycles) with a pause after all but the last
    for (int b = 0; b < numBytes; b++) {
        for (int i = 0; i < 8; i++) {
            GPIOE->ODR = txBuf[pos++];
            cdnc_clock_pulse();
        }
        if (b < numBytes - 1) {
            // inter-byte pause: clock stops, hold last data state
            delayMicroseconds(BYTE_PAUSE_US);
        }
    }

    // send end bit (1 clock cycle)
    GPIOE->ODR = txBuf[pos++];
    cdnc_clock_pulse();
}


void printByte(uint8_t b, bool ln = true) {
  for(int i=0; i<8; i++)
    Serial.print((b & 1<<i) != 0);

  if(ln) Serial.println();            
}

void setup() {
  Serial.begin(115200); 
  while(!Serial) delay(10);

  Serial.println("CDnC step 1 — TX single slave");

  pinMode(clkPin, OUTPUT);
  cdnc_gpio_tx_mode();;


 // build a 2-byte frame for slave 0: [42, 145]
    uint8_t frame[] = { 42, 145 };
    memset(txBuf, 0, sizeof(txBuf));

    int totalBits = cdnc_build_frame(frame, 2, 0);
    Serial.print("Total clock cycles: ");
    Serial.println(totalBits); // expect 1 + 8 + 8 + 1 = 18

    delay(2000);
    cdnc_transmit(totalBits, 2);
    Serial.println("Frame sent.");

    /*
    // build a 2-byte frame for slave 0: [42, 145]
    uint8_t frame[] = { 42, 145 };
    memset(txBuf, 0, sizeof(txBuf));

   // Build frame for Slave 0 (PE0)
    uint8_t frame0[] = { 42, 145 };
    cdnc_build_frame(frame0, 2, 0);

    // Build frame for Slave 1 (PE1)
    uint8_t frame1[] = { 85, 170 };
    int totalBits = cdnc_build_frame(frame1, 2, 1); // Both are 2 bytes, so totalBits is the same

    delay(2000);
    
    // Transmit to ALL configured slaves simultaneously
    cdnc_transmit(totalBits, 2);
    Serial.println("Multi-slave frame sent.");
    
    for(int i=0; i<18; i++){
      printByte(txBuf[i]);
     if( (i == 0) | (i == 8) | (i == 16))
      Serial.println();
  }
    
}

void loop() {

}

*/

/*

#include <Arduino.h>

//  CDnC byte-level half-duplex — single slave test 
//
//   18-clock cycle:
//     cycle  1     : PORTE=IN,  read start bit  (slave drives 1)
//     cycles 2-9   : PORTE=OUT, send byte MSB first
//     cycles 10-17 : PORTE=IN,  receive byte MSB first
//     cycle  18    : PORTE=IN,  read end bit    (slave drives 1)


#define CLK_HALF_US   200
#define GAP_US       1000
#define NUM_SLAVES    16

uint8_t clkPin = PA8;

void cdnc_gpio_tx_mode() {
    GPIOE->MODER    = 0x55555555;   // all 16 pins → output
    GPIOE->OSPEEDR  = 0xAAAAAAAA;   // high speed
}

void cdnc_gpio_rx_mode() {
    GPIOE->MODER   = 0x00000000;   // all 16 → input
    GPIOE->PUPDR   = 0xAAAAAAAA;   // pull-down on all 16
                                   // (so silent slaves read as 0, not floating)
}

void cdnc_clock_pulse() {
    digitalWrite(clkPin, HIGH);
    delayMicroseconds(CLK_HALF_US);
    digitalWrite(clkPin, LOW);
    delayMicroseconds(CLK_HALF_US);
}

void printBin8(uint8_t v) {
    for (int i = 7; i >= 0; i--) Serial.print((v >> i) & 1);
}

void printBin16(uint16_t v) {
    for (int i = 15; i >= 0; i--) {
        Serial.print((v >> i) & 1);
        if (i == 8) Serial.print(' ');
    }
}


//   One byte exchange with all 16 slaves in parallel 
//   tx_bytes[i] : byte to send to slave i
//   rx_bytes[i] : byte received from slave i (filled on return)
//   returns     : bitmask of valid exchanges (start AND end bits both 1)
uint16_t cdnc_exchange(uint8_t *tx_bytes, uint8_t *rx_bytes) {
    uint16_t trace_idr[19];   // 18 cycles + initial idle read
    uint16_t trace_odr[19];
    char     trace_phase[19];
    
    uint16_t start_bits, end_bits;
    uint16_t rx_planes[8];

    // master starts in RX mode (idle); slave is driving start bit HIGH
    cdnc_gpio_rx_mode();
    delayMicroseconds(50);   // let slave's pre-armed start bit settle on the line

    //  Cycle 1: read start bit, then clock 
    start_bits     = GPIOE->IDR & 0xFFFF;     // read BEFORE clock
    trace_idr[0]   = start_bits;
    trace_odr[0]   = 0;
    trace_phase[0] = 'S';
    cdnc_clock_pulse();   // edge → slave goes Hi-Z

    //  Cycles 2-9: TX byte MSB first 
    cdnc_gpio_tx_mode();
    GPIOE->PUPDR = 0x00000000;
    for (int bit = 7; bit >= 0; bit--) {
        uint16_t plane = 0;
        for (int s = 0; s < NUM_SLAVES; s++) {
            plane |= ((uint16_t)((tx_bytes[s] >> bit) & 1)) << s;
        }
        GPIOE->ODR = plane;
        delayMicroseconds(20);   // setup time before clock
        trace_idr[8 - bit + 1]   = 0;
        trace_odr[8 - bit + 1]   = plane;
        trace_phase[8 - bit + 1] = 'T';
        cdnc_clock_pulse();      // slave reads on rising edge
    }

    //  Switch to RX BEFORE slave starts driving ──
    // Slave's ISR sees bitCount==9 on cycle 9's edge and immediately
    // starts driving. We must switch direction quickly.
    cdnc_gpio_rx_mode();

    //  Cycles 10-17: RX byte MSB first ─
    for (int i = 0; i < 8; i++) {
        delayMicroseconds(20);   // let slave settle the bit
        rx_planes[i]          = GPIOE->IDR & 0xFFFF;
        trace_idr[9 + i + 1]   = rx_planes[i];
        trace_odr[9 + i + 1]   = 0;
        trace_phase[9 + i + 1] = 'R';
        cdnc_clock_pulse();      // slave updates to next bit on rising edge
    }

    //  Cycle 18: read end bit 
    delayMicroseconds(20);
    end_bits          = GPIOE->IDR & 0xFFFF;
    trace_idr[17 + 1]   = end_bits;
    trace_odr[17 + 1]   = 0;
    trace_phase[17 + 1] = 'E';
    cdnc_clock_pulse();   // final edge → slave marks done

    //  De-interleave RX 
    for (int s = 0; s < NUM_SLAVES; s++) {
        uint8_t byte = 0;
        for (int bit = 0; bit < 8; bit++) {
            byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
        }
        rx_bytes[s] = byte;
    }

    //  Now safe to print ──
    for (int i = 1; i <= 18; i++) {
        Serial.print("  cycle "); Serial.print(i);
        Serial.print(" ["); Serial.print(trace_phase[i]); Serial.print("]");
        Serial.print(" ODR=");    printBin16(trace_odr[i]);
        Serial.print(" IDR=");    printBin16(trace_idr[i]);
        Serial.println();
    }
    Serial.print("  start_bits="); printBin16(start_bits); Serial.println();
    Serial.print("  end_bits  ="); printBin16(end_bits);   Serial.println();

    return start_bits & end_bits;
}

void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);

    // FIRST: stabilize clock line so slaves don't see noise edges
    pinMode(clkPin, OUTPUT);
    digitalWrite(clkPin, LOW);
    delay(100);

    Serial.println("CDnC byte-level half-duplex — 2 slave test");

    __HAL_RCC_GPIOE_CLK_ENABLE();
    delay(2000);   // give slaves time to boot

    uint8_t tx[NUM_SLAVES] = {0};
    uint8_t rx[NUM_SLAVES] = {0};

    // What master sends to each slave
    tx[0] = 42;     // 0b00101010 → slave 0
    tx[1] = 85;     // 0b01010101 → slave 1

    Serial.print("TX to slave 0: "); Serial.print(tx[0]);
    Serial.print(" ("); printBin8(tx[0]); Serial.println(")");

    Serial.print("TX to slave 1: "); Serial.print(tx[1]);
    Serial.print(" ("); printBin8(tx[1]); Serial.println(")");
    Serial.println();

    uint16_t valid = cdnc_exchange(tx, rx);

    Serial.println();
    Serial.print("RX from slave 0: "); Serial.print(rx[0]);
    Serial.print(" ("); printBin8(rx[0]); Serial.println(")");
    Serial.print("(slave 0 was programmed to send 145 = 10010001)");
    Serial.println();

    Serial.print("RX from slave 1: "); Serial.print(rx[1]);
    Serial.print(" ("); printBin8(rx[1]); Serial.println(")");
    Serial.print("(slave 1 was programmed to send 170 = 10101010)");
    Serial.println();

    Serial.print("valid mask: 0x"); Serial.println(valid, HEX);
    Serial.println("(expect 0x0003 — both slaves valid)");
}

void loop() {GAP_US;}
*/


#include <Arduino.h>

//  CDnC byte-level half-duplex — multi slave test, continuous loop
//
//   18-clock cycle:
//     cycle  1     : PORTE=IN,  read start bit  (slave drives 1)
//     cycles 2-9   : PORTE=OUT, send byte MSB first
//     cycles 10-17 : PORTE=IN,  receive byte MSB first
//     cycle  18    : PORTE=IN,  read end bit    (slave drives 1)


#define CLK_HALF_US   200
#define GAP_US       5000
#define NUM_SLAVES    16

uint8_t clkPin = PA8;

void cdnc_gpio_tx_mode() {
    GPIOE->MODER    = 0x55555555;   // all 16 pins → output
    GPIOE->OSPEEDR  = 0xAAAAAAAA;   // high speed
}

void cdnc_gpio_rx_mode() {
    GPIOE->MODER   = 0x00000000;   // all 16 → input
    GPIOE->PUPDR   = 0xAAAAAAAA;   // pull-down on all 16
                                   // (so silent slaves read as 0, not floating)
}

void cdnc_clock_pulse() {
    digitalWrite(clkPin, HIGH);
    delayMicroseconds(CLK_HALF_US);
    digitalWrite(clkPin, LOW);
    delayMicroseconds(CLK_HALF_US);
}


void printBin8(uint8_t v) {
    for (int i = 7; i >= 0; i--) Serial.print((v >> i) & 1);
}

void printBin16(uint16_t v) {
    for (int i = 15; i >= 0; i--) {
        Serial.print((v >> i) & 1);
        if (i == 8) Serial.print(' ');
    }
}


//   One byte exchange with all 16 slaves in parallel 
//   tx_bytes[i] : byte to send to slave i
//   rx_bytes[i] : byte received from slave i (filled on return)
//   returns     : bitmask of valid exchanges (start AND end bits both 1)
uint16_t cdnc_exchange(uint8_t *tx_bytes, uint8_t *rx_bytes) {
    uint16_t trace_idr[19];   // 18 cycles + initial idle read
    uint16_t trace_odr[19];
    char     trace_phase[19];
    
    uint16_t start_bits, end_bits;
    uint16_t rx_planes[8];

    // master starts in RX mode (idle); slave is driving start bit HIGH
    cdnc_gpio_rx_mode();
    delayMicroseconds(50);   // let slave's pre-armed start bit settle on the line

    //  Cycle 1: read start bit, then clock 
    start_bits     = GPIOE->IDR & 0xFFFF;     // read BEFORE clock
    trace_idr[0]   = start_bits;
    trace_odr[0]   = 0;
    trace_phase[0] = 'S';
    cdnc_clock_pulse();   // edge → slave goes Hi-Z

    //  Cycles 2-9: TX byte MSB first 
    cdnc_gpio_tx_mode();
    GPIOE->PUPDR = 0x00000000;
    for (int bit = 7; bit >= 0; bit--) {
        uint16_t plane = 0;
        for (int s = 0; s < NUM_SLAVES; s++) {
            plane |= ((uint16_t)((tx_bytes[s] >> bit) & 1)) << s;
        }
        GPIOE->ODR = plane;
        delayMicroseconds(20);   // setup time before clock
        trace_idr[8 - bit + 1]   = 0;
        trace_odr[8 - bit + 1]   = plane;
        trace_phase[8 - bit + 1] = 'T';
        cdnc_clock_pulse();      // slave reads on rising edge
    }

    //  Switch to RX BEFORE slave starts driving ──
    // Slave's ISR sees bitCount==9 on cycle 9's edge and immediately
    // starts driving. We must switch direction quickly.
    cdnc_gpio_rx_mode();

    //  Cycles 10-17: RX byte MSB first ─
    for (int i = 0; i < 8; i++) {
        delayMicroseconds(20);   // let slave settle the bit
        rx_planes[i]          = GPIOE->IDR & 0xFFFF;
        trace_idr[9 + i + 1]   = rx_planes[i];
        trace_odr[9 + i + 1]   = 0;
        trace_phase[9 + i + 1] = 'R';
        cdnc_clock_pulse();      // slave updates to next bit on rising edge
    }

    //  Cycle 18: read end bit 
    delayMicroseconds(20);
    end_bits          = GPIOE->IDR & 0xFFFF;
    trace_idr[17 + 1]   = end_bits;
    trace_odr[17 + 1]   = 0;
    trace_phase[17 + 1] = 'E';
    cdnc_clock_pulse();   // final edge → slave marks done

    //  De-interleave RX 
    for (int s = 0; s < NUM_SLAVES; s++) {
        uint8_t byte = 0;
        for (int bit = 0; bit < 8; bit++) {
            byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
        }
        rx_bytes[s] = byte;
    }

    //  Now safe to print ──
    for (int i = 1; i <= 18; i++) {
        Serial.print("  cycle "); Serial.print(i);
        Serial.print(" ["); Serial.print(trace_phase[i]); Serial.print("]");
        Serial.print(" ODR=");    printBin16(trace_odr[i]);
        Serial.print(" IDR=");    printBin16(trace_idr[i]);
        Serial.println();
    }
    Serial.print("  start_bits="); printBin16(start_bits); Serial.println();
    Serial.print("  end_bits  ="); printBin16(end_bits);   Serial.println();

    return start_bits & end_bits;
}

// uint16_t cdnc_exchange_silent(uint8_t *tx_bytes, uint8_t *rx_bytes) {
//     uint16_t start_bits, end_bits;
//     uint16_t rx_planes[8];

//     cdnc_gpio_rx_mode();
//     delayMicroseconds(50);

//     start_bits = GPIOE->IDR & 0xFFFF;
//     cdnc_clock_pulse();

//     cdnc_gpio_tx_mode();
//     GPIOE->PUPDR = 0x00000000;
//     for (int bit = 7; bit >= 0; bit--) {
//         uint16_t plane = 0;
//         for (int s = 0; s < NUM_SLAVES; s++) {
//             plane |= ((uint16_t)((tx_bytes[s] >> bit) & 1)) << s;
//         }
//         GPIOE->ODR = plane;
//         delayMicroseconds(20);
//         cdnc_clock_pulse();
//     }

//     cdnc_gpio_rx_mode();
//     for (int i = 0; i < 8; i++) {
//         delayMicroseconds(20);
//         rx_planes[i] = GPIOE->IDR & 0xFFFF;
//         cdnc_clock_pulse();
//     }

//     delayMicroseconds(20);
//     end_bits = GPIOE->IDR & 0xFFFF;
//     cdnc_clock_pulse();

//     for (int s = 0; s < NUM_SLAVES; s++) {
//         uint8_t byte = 0;
//         for (int bit = 0; bit < 8; bit++) {
//             byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
//         }
//         rx_bytes[s] = byte;
//     }

//     return start_bits & end_bits;
// }

uint16_t cdnc_exchange_silent(uint8_t *tx_bytes, uint8_t *rx_bytes) {
    uint16_t start_bits, end_bits;
    uint16_t rx_planes[8];

    // cycle 1: read start bit
    cdnc_gpio_rx_mode();
    delayMicroseconds(50);
    start_bits = GPIOE->IDR & 0xFFFF;
    cdnc_clock_pulse();

    // cycles 2-9: TX
    cdnc_gpio_tx_mode();
    GPIOE->PUPDR = 0;
    for (int bit = 7; bit >= 0; bit--) {
        uint16_t plane = 0;
        for (int s = 0; s < NUM_SLAVES; s++) {
            plane |= ((uint16_t)((tx_bytes[s] >> bit) & 1)) << s;
        }
        GPIOE->ODR = plane;
        delayMicroseconds(20);

        // if (bit == 0) {
        //     cdnc_gpio_rx_mode();
        //     cdnc_clock_pulse();    
        // } else {
        //     cdnc_clock_pulse();              
        // }

        if (bit == 0) {
            // Asymmetric pulse: short HIGH (slave reads bit 0), flip to RX, long LOW
            digitalWrite(clkPin, HIGH);
            delayMicroseconds(30);             // slave reads bit 0 here
            cdnc_gpio_rx_mode();               // master releases line
            digitalWrite(clkPin, LOW);
            delayMicroseconds(370);            // matches normal cycle period
        } else {
            cdnc_clock_pulse();
        }
    }


    // cycles 10-17: RX (master is already INPUT from handover)
    for (int i = 0; i < 8; i++) {
        delayMicroseconds(20);
        rx_planes[i] = GPIOE->IDR & 0xFFFF;
        cdnc_clock_pulse();
    }

    // cycle 18: read end bit
    delayMicroseconds(20);
    end_bits = GPIOE->IDR & 0xFFFF;
    cdnc_clock_pulse();

    // de-interleave
    for (int s = 0; s < NUM_SLAVES; s++) {
        uint8_t byte = 0;
        for (int bit = 0; bit < 8; bit++) {
            byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
        }
        rx_bytes[s] = byte;
    }

    return start_bits & end_bits;
}


void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);

    // FIRST: stabilize clock line so slaves don't see noise edges
    pinMode(clkPin, OUTPUT);
    digitalWrite(clkPin, LOW);
    delay(100);

    Serial.println("CDnC byte-level half-duplex — 2 slave test");

    __HAL_RCC_GPIOE_CLK_ENABLE();
    delay(2000);   // give slaves time to boot

}

// void loop() {GAP_US;}
void loop() {
    static uint32_t counter = 0;

    uint8_t tx[NUM_SLAVES] = {0};
    uint8_t rx[NUM_SLAVES] = {0};

    // Send incrementing counter to slaves 0 and 1
    tx[0] = counter & 0xFF;
    tx[1] = (counter ^ 0xFF) & 0xFF;   // inverse, just to differentiate

    uint16_t valid = cdnc_exchange_silent(tx, rx);

     if (counter % 100 == 0) {
        Serial.print("ex#"); Serial.print(counter);
        Serial.print(" valid=0x"); Serial.print(valid, HEX);
        Serial.print(" rx0="); Serial.print(rx[0]);
        Serial.print(" rx1="); Serial.print(rx[1]);
        Serial.println();
    }

    counter++;
    delayMicroseconds(GAP_US);
}