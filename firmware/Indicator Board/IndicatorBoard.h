//
// IndicatorBoard.h
// Slave-side driver for the SmartDrive indicator board.
//
// Owns all hardware peripherals (OLED, LEDs, buzzer, temp sensor)
// and the full CDnC comms stack internally. The .ino only needs:
//
//   indicatorBoard.begin();
//   // in loop():
//   indicatorBoard.update();
//
// The transport changed from UART → CDnC but the public API is identical.
//

#ifndef INDICATOR_BOARD_H
#define INDICATOR_BOARD_H

#include <Arduino.h>
#include <U8g2lib.h>
#include <FastLED.h>
#include <SmartDrive.h>

#define SLAVE_ID 0
#define PROTOCOL_REVISION 1
#define SLAVE_CAPABILITIES 0x0000 // expand as features are added

typedef uint16_t Color565;

class IndicatorBoard
{
public:
    // Construction
    // Pass in the hardware objects that live in the .ino (OLED, LED array).
    // CDnC pins are passed here too so the transport is fully self-contained.
    IndicatorBoard(
        U8G2 *u8g2,
        CRGB *ledArray,
        uint8_t numLeds,
        uint8_t dataPin,
        uint8_t clkPin,
        uint8_t buzzerPin,
        uint8_t tempPin

    );

    //  Lifecycle
    void begin();  // init hardware, register callback, show splash screen
    void update(); // call every loop() — handles buzzer timeout + CDnC listen

    //  Direct hardware API (callable locally on the Uno if ever needed) ─
    void setFCLEDBlock(Color565 color);
    void setFCLED(uint16_t index, Color565 color);
    void setBrightness(uint8_t brightness);
    void clearDisplay();
    float readTemp(bool fahrenheit = false);

private:
    //  Hardware peripherals
    U8G2 *_u8g2;
    CRGB *_leds;
    uint8_t _numLeds;
    uint8_t _buzzerPin;
    uint8_t _tempPin;
    uint8_t _clkPin;

    //  Non-blocking buzzer state
    uint32_t _buzzerEndTime = 0;
    bool _isBuzzing = false;

    //  SmartDrive comms stack (no heap — direct members)
    BinaryEncoder _encoder;
    ArduinoParallelCDnCTransport _transport;
    CommunicationManager _comms;

    //  Internal helpers
    static CRGB _unpack565(Color565 color);
    bool _ledsDirty = false;
    void _handleCommand(const Command &cmd, const uint8_t seqNum);
    void _sendAck(uint16_t originalCmd, const uint8_t seqNum);
    void _sendNack(uint16_t originalCmd, const uint8_t seqNum, const char *reason = "Error");

    // Static trampoline — CommunicationManager callback must be a free function
    // or static method. Recovers the IndicatorBoard instance via context pointer.
    static void _commandRouter(const Command &cmd, const uint8_t &seqNum, void *context);
};

#endif // INDICATOR_BOARD_H
