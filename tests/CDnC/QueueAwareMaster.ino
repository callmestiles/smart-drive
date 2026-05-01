
#include <Arduino.h>

//  CDnC byte-level half-duplex — multi slave test, Queue Aware
//
//   18-clock cycle:
//     cycle  1     : PORTE=IN,  read start bit  (slave drives 1)
//     cycles 2-9   : PORTE=OUT, send byte MSB first
//     cycles 10-17 : PORTE=IN,  receive byte MSB first
//     cycle  18    : PORTE=IN,  read end bit    (slave drives 1)

#define BUF_SIZE   128                  // power of 2, holds 16 bytes per slave
#define BUF_MASK   (BUF_SIZE - 1)
#define CLK_HALF_US   200
#define GAP_US       5000
#define NUM_SLAVES    16

static volatile uint16_t txBuf[BUF_SIZE];
static volatile uint32_t readPtr = 0;
static volatile uint32_t writePtr[NUM_SLAVES] = {0};



uint8_t clkPin = PA8;

void cdnc_init(void) {
    // Clock line setup
    pinMode(clkPin, OUTPUT);
    digitalWrite(clkPin, LOW);

    // Enable PORTE clock
    __HAL_RCC_GPIOE_CLK_ENABLE();

    // Zero out buffer and pointers
    for (int i = 0; i < BUF_SIZE; i++) txBuf[i] = 0;
    readPtr = 0;
    for (int s = 0; s < NUM_SLAVES; s++) writePtr[s] = 0;

    // Hold clock idle for 100ms — master-restart wake.
    // Slaves detecting >100ms gap will discard partial commands.
    delay(100);
}

// Returns true if byte was enqueued, false if slave's queue is full.
bool cdnc_send_byte(uint8_t slave, uint8_t b) {
    if (slave >= NUM_SLAVES) return false;

    uint32_t w = writePtr[slave];
    uint32_t r = readPtr;

    // Free space ahead of this slave's write pointer
    if ((w - r) + 8 > BUF_SIZE) {
        return false;   // queue would overflow
    }

    uint16_t set_mask   = (uint16_t)1 << slave;
    uint16_t clear_mask = ~set_mask;

    // Write 8 bits, MSB first, into slots w..w+7
    for (int bit = 7; bit >= 0; bit--) {
        uint32_t idx = (w + (7 - bit)) & BUF_MASK;
        if ((b >> bit) & 1) txBuf[idx] |= set_mask;
        else                txBuf[idx] &= clear_mask;
    }

    writePtr[slave] = w + 8;
    return true;
}

// For any slave whose write pointer hasn't gotten ahead of read,
// insert 8 zero-bits worth of pad and bump write pointer forward.
static void cdnc_post_exchange_pad(void) {
    uint32_t r = readPtr;
    for (uint8_t s = 0; s < NUM_SLAVES; s++) {
        if (writePtr[s] <= r) {
            uint16_t clear_mask = ~((uint16_t)1 << s);
            uint32_t w = writePtr[s];
            for (int i = 0; i < 8; i++) {
                txBuf[(w + i) & BUF_MASK] &= clear_mask;
            }
            writePtr[s] = w + 8;
        }
    }
}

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
uint16_t cdnc_exchange(uint8_t *rx_bytes) {
    uint16_t start_bits, end_bits;
    uint16_t rx_planes[8];

    // ─── Cycle 1: read start bit ─────────────
    cdnc_gpio_rx_mode();
    delayMicroseconds(50);
    start_bits = GPIOE->IDR & 0xFFFF;
    cdnc_clock_pulse();

    // ─── Cycles 2-9: TX byte from queue ──────
    cdnc_gpio_tx_mode();
    GPIOE->PUPDR = 0;

    for (int i = 0; i < 8; i++) {
        // Read next plane from buffer
        uint16_t plane = txBuf[(readPtr + i) & BUF_MASK];
        GPIOE->ODR = plane;
        delayMicroseconds(20);

        if (i == 7) {
            // Asymmetric pulse on cycle 9 to fix bit-0 read & avoid contention
            digitalWrite(clkPin, HIGH);
            delayMicroseconds(30);
            cdnc_gpio_rx_mode();
            digitalWrite(clkPin, LOW);
            delayMicroseconds(370);
        } else {
            cdnc_clock_pulse();
        }
    }

    // Advance read pointer past the 8 slots we just transmitted
    readPtr += 8;

    // ─── Cycles 10-17: RX byte from each slave ────────────
    for (int i = 0; i < 8; i++) {
        delayMicroseconds(20);
        rx_planes[i] = GPIOE->IDR & 0xFFFF;
        cdnc_clock_pulse();
    }

    // ─── Cycle 18: read end bit ────────────────
    delayMicroseconds(20);
    end_bits = GPIOE->IDR & 0xFFFF;
    cdnc_clock_pulse();

    // ─── De-interleave RX ─────────────────────
    for (int s = 0; s < NUM_SLAVES; s++) {
        uint8_t byte = 0;
        for (int bit = 0; bit < 8; bit++) {
            byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
        }
        rx_bytes[s] = byte;
    }

    // ─── Maintain queue invariant: pad any underflowed slaves ───
    cdnc_post_exchange_pad();

    return start_bits & end_bits;
}


void setup() {
    Serial.begin(115200);
    while (!Serial) delay(10);

    cdnc_init();
    // Prime each slave's queue with one byte of lead so the first real
    // exchange has data ready, not pad.
    cdnc_send_byte(0, 0xA5);
    cdnc_send_byte(1, 0xA5);

    Serial.println("CDnC queue-based transport — 2 slave test");
    delay(2000);   // give slaves time to boot
}

// void loop() {
//     static uint32_t counter = 0;
//     uint8_t rx[NUM_SLAVES] = {0};

//     // Every loop iteration, queue one byte for each test slave.
//     // If queue is full, send_byte returns false — for now we just ignore that.
//     // cdnc_send_byte(0, counter & 0xFF);
//     // cdnc_send_byte(1, counter & 0xFF);
//     cdnc_send_byte(0, 0xA5);
//   cdnc_send_byte(1, 0xA5);

//     uint16_t valid = cdnc_exchange(rx);

//     if (counter % 100 == 0) {
//         Serial.print("ex#"); Serial.print(counter);
//         Serial.print(" valid=0x"); Serial.print(valid, HEX);
//         Serial.print(" rx0=");     Serial.print(rx[0]);
//         Serial.print(" rx1=");     Serial.print(rx[1]);
//         Serial.println();
//     }

//     counter++;
//     delayMicroseconds(GAP_US);
// }

//Padding stress test
void loop() {
    static uint32_t counter = 0;
    uint8_t rx[NUM_SLAVES] = {0};

    // Slave 0: enqueue every 3rd iteration → expect ~33% real, ~67% pad
    // Slave 1: enqueue every 5th iteration → expect ~20% real, ~80% pad
    if (counter % 3 == 0) cdnc_send_byte(0, 0xA5);
    if (counter % 5 == 0) cdnc_send_byte(1, 0xA5);

    uint16_t valid = cdnc_exchange(rx);

    if (counter % 100 == 0) {
        Serial.print("ex#"); Serial.print(counter);
        Serial.print(" valid=0x"); Serial.print(valid, HEX);
        Serial.print(" rx0=");     Serial.print(rx[0]);
        Serial.print(" rx1=");     Serial.print(rx[1]);
        Serial.println();
    }

    counter++;
    delayMicroseconds(GAP_US);
}