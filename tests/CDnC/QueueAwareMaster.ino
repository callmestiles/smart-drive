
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
#define RX_BUF_SIZE   32                  // bytes of receive history per slave
#define RX_BUF_MASK   (RX_BUF_SIZE - 1)
#define DETECT_WINDOW       8        // recent frames tracked per slave
#define DETECT_THRESHOLD    6        // need ≥6 of 8 valid to be considered alive


typedef enum {
    CDNC_SLAVE_OFFLINE = 0,
    CDNC_SLAVE_ONLINE  = 1,
    CDNC_SLAVE_WAKING  = 2,
} cdnc_slave_state_t;

static bool saw_silent[NUM_SLAVES] = {false};
static uint16_t valid_history[NUM_SLAVES] = {0};   // rolling bitfield, 1 bit per recent frame
static cdnc_slave_state_t slave_state[NUM_SLAVES];
static uint8_t  rxBuf[NUM_SLAVES][RX_BUF_SIZE];
static uint32_t rxWritePtr[NUM_SLAVES] = {0};
static uint32_t rxReadPtr[NUM_SLAVES]  = {0};

static volatile uint16_t txBuf[BUF_SIZE];
static volatile uint32_t readPtr = 0;
static volatile uint32_t writePtr[NUM_SLAVES] = {0};
static volatile uint32_t cnt_rx_drops[NUM_SLAVES] = {0};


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

    for (int s = 0; s < NUM_SLAVES; s++) {
      rxWritePtr[s] = 0;
      rxReadPtr[s]  = 0;
      // rxBuf doesn't need clearing — read pointer guards garbage
    }

    for (uint8_t s = 0; s < NUM_SLAVES; s++) {
      valid_history[s] = 0;
      slave_state[s]   = CDNC_SLAVE_OFFLINE;
    }
    for (uint8_t s = 0; s < NUM_SLAVES; s++) {
      valid_history[s] = 0;
      slave_state[s]   = CDNC_SLAVE_OFFLINE;
      saw_silent[s]    = false;
  }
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

static void cdnc_rx_enqueue(uint8_t slave, uint8_t b) {
    uint32_t w = rxWritePtr[slave];
    uint32_t r = rxReadPtr[slave];

    // If full, drop oldest by advancing read pointer.
    // (Alternative policy: drop newest by returning early. Decide later.)
    if ((w - r) >= RX_BUF_SIZE) {
        cnt_rx_drops[slave]++;
        rxReadPtr[slave] = w - RX_BUF_SIZE + 1;
    }

    rxBuf[slave][w & RX_BUF_MASK] = b;
    rxWritePtr[slave] = w + 1;
}

bool cdnc_recv_byte(uint8_t slave, uint8_t *out) {
    if (slave >= NUM_SLAVES) return false;
    uint32_t r = rxReadPtr[slave];
    uint32_t w = rxWritePtr[slave];
    if (r == w) return false;   // queue empty
    *out = rxBuf[slave][r & RX_BUF_MASK];
    rxReadPtr[slave] = r + 1;
    return true;
}

uint8_t cdnc_rx_available(uint8_t slave) {
    if (slave >= NUM_SLAVES) return 0;
    uint32_t avail = rxWritePtr[slave] - rxReadPtr[slave];
    return (avail > 255) ? 255 : (uint8_t)avail;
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

static uint8_t popcount_window(uint16_t v) {
    uint16_t masked = v & ((1U << DETECT_WINDOW) - 1);
    uint8_t count = 0;
    while (masked) {
        count += masked & 1;
        masked >>= 1;
    }
    return count;
}

static void cdnc_update_detection(uint16_t valid_mask) {
    for (uint8_t s = 0; s < NUM_SLAVES; s++) {
        uint8_t bit = (valid_mask >> s) & 1;
        valid_history[s] = (valid_history[s] << 1) | bit;
        uint8_t recent = popcount_window(valid_history[s]);

        cdnc_slave_state_t prev = slave_state[s];
        cdnc_slave_state_t next = prev;

        // Detect silent-then-present pattern
        if (prev == CDNC_SLAVE_ONLINE && bit == 0) {
            // Online slave just went silent — could be restart's silent frame
            saw_silent[s] = true;
        } else if (saw_silent[s] && bit == 1) {
            // Silent followed by present: this is the restart signature
            next = CDNC_SLAVE_WAKING;
            saw_silent[s] = false;
        } else if (prev == CDNC_SLAVE_WAKING) {
            // // WAKING is transient — go back to ONLINE on next normal frame
            // next = (recent >= DETECT_THRESHOLD) ? CDNC_SLAVE_ONLINE : CDNC_SLAVE_OFFLINE;
            // WAKE is one-frame transient. Slave just announced itself, trust it.
            next = CDNC_SLAVE_ONLINE;
        } else {
            // Normal threshold-based detection
            next = (recent >= DETECT_THRESHOLD) ? CDNC_SLAVE_ONLINE : CDNC_SLAVE_OFFLINE;
            // Clear saw_silent if we drifted to OFFLINE without seeing a present-bit
            if (next == CDNC_SLAVE_OFFLINE) saw_silent[s] = false;
        }

        slave_state[s] = next;
    }
}

cdnc_slave_state_t cdnc_slave_state_get(uint8_t slave) {
    if (slave >= NUM_SLAVES) return CDNC_SLAVE_OFFLINE;
    return slave_state[slave];
}

bool cdnc_slave_alive(uint8_t slave) {
    return cdnc_slave_state_get(slave) == CDNC_SLAVE_ONLINE;
}

uint16_t cdnc_alive_mask(void) {
    uint16_t mask = 0;
    for (uint8_t s = 0; s < NUM_SLAVES; s++) {
        if (slave_state[s] == CDNC_SLAVE_ONLINE) mask |= (1U << s);
    }
    return mask;
}

static const char* state_str(cdnc_slave_state_t s) {
    switch (s) {
        case CDNC_SLAVE_OFFLINE: return "off";
        case CDNC_SLAVE_ONLINE:  return "ON";
        case CDNC_SLAVE_WAKING:  return "WAKE";
        default:                 return "?";
    }
}

//   One byte exchange with all 16 slaves in parallel 
//   tx_bytes[i] : byte to send to slave i
//   rx_bytes[i] : byte received from slave i (filled on return)
//   returns     : bitmask of valid exchanges (start AND end bits both 1)
uint16_t cdnc_exchange(void) {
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


    uint16_t valid = start_bits & end_bits;

    // ─── De-interleave RX ─────────────────────
    // for (int s = 0; s < NUM_SLAVES; s++) {
    //     uint8_t byte = 0;
    //     for (int bit = 0; bit < 8; bit++) {
    //         byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
    //     }
    //     rx_bytes[s] = byte;
    // }
     // De-interleave RX into per-slave queues
    for (int s = 0; s < NUM_SLAVES; s++) {
        uint8_t byte = 0;
        for (int bit = 0; bit < 8; bit++) {
            byte |= ((rx_planes[bit] >> s) & 1) << (7 - bit);
        }
        cdnc_rx_enqueue(s, byte);
    }

    // ─── Maintain queue invariant: pad any underflowed slaves ───
    cdnc_post_exchange_pad();

    cdnc_update_detection(valid);
    return valid;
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


// //Padding stress test
// void loop() {
//     static uint32_t counter = 0;
//     uint8_t rx[NUM_SLAVES] = {0};

//     // Slave 0: enqueue every 3rd iteration → expect ~33% real, ~67% pad
//     // Slave 1: enqueue every 5th iteration → expect ~20% real, ~80% pad
//     if (counter % 3 == 0) cdnc_send_byte(0, 0xA5);
//     if (counter % 5 == 0) cdnc_send_byte(1, 0xA5);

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

// // queue overflow handling
// void loop() {
//     static uint32_t counter = 0;

//     cdnc_send_byte(0, 0xA5);
//     cdnc_send_byte(1, 0xA5);

//     uint16_t valid = cdnc_exchange();

//     uint8_t b0 = 0, b1 = 0;
//     bool got0 = false, got1 = false;

//     // Drain only every 50 frames — far slower than arrival rate.
//     // Pull ONE byte per slave so the queue keeps growing and we can
//     // observe the drop policy.
//     if (counter % 50 == 0) {
//         got0 = cdnc_recv_byte(0, &b0);
//         got1 = cdnc_recv_byte(1, &b1);
//     }

//     if (counter % 100 == 0) {
//         Serial.print("ex#"); Serial.print(counter);
//         Serial.print(" valid=0x"); Serial.print(valid, HEX);
//         Serial.print(" rx0=");     Serial.print(got0 ? b0 : 0);
//         Serial.print(" rx1=");     Serial.print(got1 ? b1 : 0);
//         Serial.print(" drops0=");  Serial.print(cnt_rx_drops[0]);
//         Serial.print(" drops1=");  Serial.print(cnt_rx_drops[1]);
//         Serial.print(" avail0=");  Serial.print(cdnc_rx_available(0));
//         Serial.print(" avail1=");  Serial.print(cdnc_rx_available(1));
//         Serial.println();
//     }

//     counter++;
//     delayMicroseconds(GAP_US);
// }

//Master loop with detection visible
void loop() {
    static uint32_t counter = 0;
    static cdnc_slave_state_t prev_state[NUM_SLAVES] = {CDNC_SLAVE_OFFLINE};

    cdnc_send_byte(0, 0xA5);
    cdnc_send_byte(1, 0xA5);

    uint16_t valid = cdnc_exchange();

    for (uint8_t s = 0; s < NUM_SLAVES; s++) {
    cdnc_slave_state_t cur = cdnc_slave_state_get(s);
    if (cur != prev_state[s]) {
        Serial.print("ex#"); Serial.print(counter);
        Serial.print(" slave "); Serial.print(s);
        Serial.print(" "); Serial.print(state_str(prev_state[s]));
        Serial.print(" -> "); Serial.println(state_str(cur));
        prev_state[s] = cur;
    }
}

    uint8_t b0 = 0, b1 = 0;
    cdnc_recv_byte(0, &b0);
    cdnc_recv_byte(1, &b1);

    if (counter % 100 == 0) {
        Serial.print("ex#"); Serial.print(counter);
        Serial.print(" valid=0x"); Serial.print(valid, HEX);
        Serial.print(" alive=0x"); Serial.print(cdnc_alive_mask(), HEX);
        Serial.print(" s0="); Serial.print(cdnc_slave_alive(0) ? "ON" : "off");
        Serial.print(" s1="); Serial.print(cdnc_slave_alive(1) ? "ON" : "off");
        Serial.println();
    }

    counter++;
    delayMicroseconds(GAP_US);
}