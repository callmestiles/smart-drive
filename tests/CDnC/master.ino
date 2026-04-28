#include <Arduino.h>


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
    for(int i=0; i<18; i++){
      printByte(txBuf[i]);
     if( (i == 0) | (i == 8) | (i == 16))
      Serial.println();
  }
    
}

void loop() {

}
