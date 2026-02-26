#ifndef INDICATOR_BOARD_H
#define INDICATOR_BOARD_H

#include <Arduino.h>
#include <U8g2lib.h>
#include <Encoder.h>
#include <FastLED.h>
#include <SmartDrive.h>

// Define a structure for 565 color to make it readable
typedef uint16_t Color565;

class IndicatorBoard
{
private:
    U8G2 *_u8g2;
    Encoder *_encoder;
    CRGB *_leds;

    uint8_t _numLeds;
    uint8_t _buzzerPin;
    uint8_t _tempPin;

    uint32_t _buzzerEndTime;
    bool _isBuzzing;

    CRGB _unpack565(Color565 color);

    BinaryEncoder encoder;
    uint8_t txBuffer[ProtocolConstants::MAX_FRAME_SIZE];

public:
    // Constructor: Takes pointers to hardware objects
    IndicatorBoard(U8G2 *u8g2, Encoder *encoder, CRGB *ledArray, uint8_t numLeds, uint8_t buzzerPin, uint8_t tempPin);

    void begin();
    void update(); // Call this in the main loop to handle updates (e.g., buzzer timing)
    void handleSerial();
    void executeCommand(const Command &cmd);
    void sendResponse(uint16_t commandType, bool success, const char *message = "");
    void sendAck(uint16_t commandType);
    void sendNack(uint16_t commandType, const char *reason);

    // OLED Functions
    void setFont(const uint8_t *font); // U8g2 uses specific font pointers
    void setCursor(uint16_t x, uint16_t y);
    void printStr(uint16_t x, uint16_t y, const char *text);
    void drawFrame(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
    void drawBar(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t percent);
    void clearDisplay();
    void setBrightness(uint8_t brightness);
    void refresh(); // Send buffer to display

    // LED Functions (FastLED)
    void setFCLEDBlock(Color565 color);
    void setFCLED(uint16_t index, Color565 color);

    // System Functions
    float getTemp(bool fahrenheit = false);
    void beep(uint32_t durationMs);
    void reset(uint8_t mode); // 0: OLED, 1: LEDs, 2: Both
};

#endif