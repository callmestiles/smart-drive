#ifndef INDICATOR_BOARD_H
#define INDICATOR_BOARD_H

#include <Arduino.h>
#include <U8g2lib.h>
#include <Encoder.h>
#include <FastLED.h>

// SmartDrive necessary includes
#include <smartdrive/protocol/BinaryEncoder.h>
#include <smartdrive/constants/ProtocolConstants.h>
#include <smartdrive/generated/CommandTypes.h>


// Forward declarations for types used only in implementation
struct Command;
class ArduinoSerialTransport;
class CommunicationManager;  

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


    // SmartDrive components - use pointers to delay construction
    BinaryEncoder _binaryEncoder;
    ArduinoSerialTransport _transport;
    CommunicationManager _commManager;

    CRGB _unpack565(Color565 color);
    static void _onCommandReceived(const Command& cmd, void* context);
    void _handleCommand(const Command& cmd);    
     void _sendResponse(uint16_t originalCommand, bool success, const char* message = "");

public:
    // Constructor: Takes pointers to hardware objects
    IndicatorBoard(U8G2 *u8g2, Encoder *encoder, CRGB *ledArray, uint8_t numLeds, uint8_t buzzerPin, uint8_t tempPin);

    void begin();
    void update();
    
    //Core Functions
    void setFCLEDBlock(Color565 color);
    void setFCLED(uint16_t index, Color565 color);
    float getTemp(bool fahrenheit = false);
    void beep(uint32_t durationMs);
    void setBrightness(uint8_t brightness);
    void refresh(); // Send buffer to display

    // // (COMMENTED OUT TO SAVE SPACE)
    // // OLED Functions 
    // void setFont(const uint8_t *font); // U8g2 uses specific font pointers
    // void setCursor(uint16_t x, uint16_t y);
    // void printStr(uint16_t x, uint16_t y, const char *text);
    // void drawFrame(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
    // void drawBar(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t percent);
    // void clearDisplay();

    // // System Functions
    // void reset(uint8_t mode); // 0: OLED, 1: LEDs, 2: Both
};

#endif