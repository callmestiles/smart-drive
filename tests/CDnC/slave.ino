#include <Arduino.h>


volatile uint32_t data     = 0;
volatile uint8_t  bitCount = 0;
volatile bool     done     = false;

void interrupt() {
    if (bitCount >= 18) return;   // stop after one full frame

    data <<= 1;
    data |= digitalRead(4);
    bitCount++;

    if (bitCount == 18) done = true;
}

void printFrame(uint32_t b, bool ln = true) {
    // print bit17 down to bit0 (MSB first = order of arrival)
    for (int i = 17; i >= 0; i--) {
        Serial.print((b >> i) & 1);
        
        // Fix: Use logical OR '||' instead of bitwise OR '|' for conditionals
        if (i == 17 || i == 9 || i == 1)   
            Serial.print(" ");
    }
    if (ln) Serial.println();
}

void setup() {
    Serial.begin(115200);
    attachInterrupt(1, interrupt, RISING);
    pinMode(3, INPUT);
    pinMode(4, INPUT);
}

void loop() {
    // Now you can safely uncomment this!
    if (done) {
        printFrame(data);
        
        // Reset so it can catch the next frame if you send one
        done = false;
        bitCount = 0;
        data = 0;
    }
}
