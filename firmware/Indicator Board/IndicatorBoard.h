#ifndef INDICATOR_BOARD_H
#define INDICATOR_BOARD_H

#include <Arduino.h>
#include <U8g2lib.h>
#include <Encoder.h>
#include <FastLED.h>

// Define a structure for 565 color to make it readable
typedef uint16_t Color565;

class IndicatorBoard
{
private:
    //  Hardware Pointers
    U8G2 *_u8g2;
    Encoder *_encoder;
    CRGB *_leds;

    // Configuration
    int _numLeds;
    int _buzzerPin;
    int _tempPin;

    // Internal Helpers
    CRGB _unpack565(Color565 color);

public:
    // Constructor: Takes pointers to hardware objects
    IndicatorBoard(U8G2 *u8g2, Encoder *encoder, CRGB *ledArray, int numLeds, int buzzerPin, int tempPin);

    void begin();

    // OLED Functions
    void setFont(const uint8_t *font); // U8g2 uses specific font pointers
    void setCursor(int x, int y);
    void printStr(int x, int y, const char *text);
    void drawFrame(int x, int y, int w, int h);
    void drawBar(int x, int y, int w, int h, int percent);

    // LED Functions (FastLED)
    void setFCLEDBlock(Color565 color);
    void setFCLED(int index, Color565 color);

    // System Functions
    float getTemp(bool fahrenheit = false);
    void beep(int durationMs);
    void reset(uint8_t mode); // 0: OLED, 1: LEDs, 2: Both
};

#endif