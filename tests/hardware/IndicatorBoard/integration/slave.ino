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
//   GND         ↔  GND
//

#include <Arduino.h>
#include <U8g2lib.h>
#include <FastLED.h>
#include "IndicatorBoard.h"

#define SLAVE_ID            0
#define PROTOCOL_REVISION   1
#define SLAVE_CAPABILITIES  0x0000   // expand as features are added


//  Pin definitions
#define PIN_DATA 4
#define PIN_CLK 3
#define PIN_BUZZ 5
#define PIN_LED 6
#define PIN_TEMP A1
#define NUM_LEDS 9

//  Hardware objects (owned by .ino, passed into IndicatorBoard)
// U8G2_SSD1306_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, /* reset= */ -1);
U8G2_SSD1306_128X64_NONAME_1_SW_I2C u8g2(U8G2_R0, /*SCL*/ 9, /*SDA*/ 8, U8X8_PIN_NONE); // temporary software sda and scl
// A4 and A5 are dead

CRGB leds[NUM_LEDS];

//  IndicatorBoard — all comms and hardware logic lives inside
IndicatorBoard indicatorBoard(
    &u8g2,
    leds, NUM_LEDS,
    PIN_DATA, PIN_CLK,
    PIN_BUZZ,
    PIN_TEMP);

void setup()
{
    pinMode(5, OUTPUT);
    digitalWrite(5, HIGH);
    delay(500);
    digitalWrite(5, LOW);

    pinMode(8, INPUT_PULLUP); // SDA
    pinMode(9, INPUT_PULLUP); // SCL

    Serial.begin(115200);

    delay(1000);
    Serial.println("Booting...");

    //  FastLED must be registered before begin() calls FastLED.show()
    FastLED.addLeds<WS2812, PIN_LED, GRB>(leds, NUM_LEDS);
    // Serial.println("FastLED ready");
    FastLED.setBrightness(50);

    indicatorBoard.begin();
    Serial.println("Board initialized");

    // digitalWrite(5, HIGH);
    // delay(500);
    // digitalWrite(5, LOW);
}

void loop()
{
    indicatorBoard.update();
}
