// slave.ino — Arduino Uno CDnC Sister Board
//
// The IndicatorBoard class owns everything:
//   - CDnC transport (bit-bang, half-duplex)
//   - BinaryEncoder + CommunicationManager
//   - OLED, LEDs, buzzer, temp sensor
//
// This file only wires up hardware objects and calls begin()/update().
//
// Wiring:
//   PD4 (Pin 4) ↔ STM32 PB5 (DATA)
//   PD3 (Pin 3) ←  STM32 PB3 (CLK)   ← master always drives CLK
//   PD7 (Pin 7) ←  STM32 PB4 (CS)    ← master asserts to start transaction
//   GND         ↔  GND
//
// TODO: reassign encoder off pin 3 (conflicts with CLK)

#include <Arduino.h>
#include <U8g2lib.h>
#include <FastLED.h>
#include "IndicatorBoard.h"

// Pin definitions
#define PIN_DATA 4
#define PIN_CLK 3
#define PIN_CS 8
#define PIN_BUZZ 5
#define PIN_LED 6
#define PIN_TEMP A1
#define NUM_LEDS 9

//  Hardware objects (owned by .ino, passed into IndicatorBoard)
U8G2_SSD1306_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, /* reset= */ -1);
CRGB leds[NUM_LEDS];

//  IndicatorBoard — all comms and hardware logic lives inside
IndicatorBoard indicatorBoard(
    &u8g2,
    leds, NUM_LEDS,
    PIN_DATA, PIN_CLK, PIN_CS,
    PIN_BUZZ,
    PIN_TEMP);

void setup()
{
    // FastLED must be registered before begin() calls FastLED.show()
    FastLED.addLeds<WS2812, PIN_LED, GRB>(leds, NUM_LEDS);
    FastLED.setBrightness(50);

    indicatorBoard.begin();
    digitalWrite(5, HIGH);
    delay(250);
    digitalWrite(5, LOW);
    // Serial.begin(115200);
    // Serial.println("slave started");
}

void loop()
{
    indicatorBoard.update();
}
