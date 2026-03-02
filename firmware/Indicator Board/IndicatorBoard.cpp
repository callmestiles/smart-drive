#include "IndicatorBoard.h"
#include <smartdrive/transport/ArduinoSerialTransport.h>
#include <smartdrive/core/CommunicationManager.h>
#include <smartdrive/types/ProtocolTypes.h>
#include <smartdrive/core/ValueSource.h>

// Font mapping
static const uint8_t *fontMap[] = {
    u8g2_font_ncenB08_tr, // 0: small
    u8g2_font_ncenB10_tr, // 1: medium
    // u8g2_font_ncenB12_tr,  // 2: large
    // u8g2_font_ncenB14_tr,  // 3: x-large
    // u8g2_font_profont15_tf // 4: mono
};

IndicatorBoard::IndicatorBoard(
    U8G2 *u8g2,
    Encoder *encoder,
    CRGB *ledArray,
    uint8_t numLeds,
    uint8_t buzzerPin,
    uint8_t tempPin)
    : _u8g2(u8g2), _encoder(encoder), _leds(ledArray), _numLeds(numLeds), _buzzerPin(buzzerPin), _tempPin(tempPin), _buzzerEndTime(0), _isBuzzing(false), _binaryEncoder(), _transport(Serial, 115200), _commManager(_binaryEncoder, _transport)
{
}

void IndicatorBoard::begin()
{
    // Initialize hardware
    if (_u8g2)
    {
        _u8g2->begin();
        _u8g2->setFont(u8g2_font_ncenB08_tr);

        _u8g2->firstPage();
        do
        {
            _u8g2->drawStr(10, 30, "HELLO");
        } while (_u8g2->nextPage());

        delay(1000);
    }

    pinMode(_buzzerPin, OUTPUT);
    digitalWrite(_buzzerPin, LOW);

    // Create objects dynamically
    _binaryEncoder = new BinaryEncoder();
    _transport = new ArduinoSerialTransport(Serial, 115200);
    _transport->begin();
    _commManager = new CommunicationManager(_binaryEncoder, _transport);
    _commManager->onCommandReceived(_onCommandReceived, this);
}

void IndicatorBoard::update()
{
    if (Serial.available() > 0)
    {
        digitalWrite(BUILTIN_LED, LOW);
        delay(50);
        digitalWrite(BUILTIN_LED, HIGH);
    }

    if (_isBuzzing && millis() >= _buzzerEndTime)
    {
        digitalWrite(_buzzerPin, LOW);
        _isBuzzing = false;
    }

    // Process incoming commands
    _commManager->listen();
}

// ============= PRIVATE METHODS =============

// Private Helper: The 5-6-5 Unpacker
CRGB IndicatorBoard::_unpack565(Color565 color)
{
    // uint8_t r = (color >> 11) << 3;
    // uint8_t g = ((color >> 5) & 0x3F) << 2;
    // uint8_t b = (color & 0x1F) << 3;
    // return CRGB(r, g, b);

    // 5-5-6 Mapping
    uint8_t r = (color >> 11) << 3;         // 5 bits
    uint8_t g = ((color >> 6) & 0x1F) << 3; // 5 bits
    uint8_t b = (color & 0x3F) << 2;        // 6 bits (More resolution for blue)
    return CRGB(r, g, b);
}

// // LED color conversion
// CRGB IndicatorBoard::_unpack565(Color565 color)
// {
//     uint8_t r = (color >> 11) & 0x1F;
//     uint8_t g = (color >> 5) & 0x3F;
//     uint8_t b = color & 0x1F;

//     r = (r * 255) / 31;
//     g = (g * 255) / 63;
//     b = (b * 255) / 31;

//     return CRGB(r, g, b);
// }

void IndicatorBoard::_onCommandReceived(const Command &cmd, void *context)
{
    if (context)
    {
        static_cast<IndicatorBoard *>(context)->_handleCommand(cmd);
    }
}

// ============= PUBLIC CORE FUNCTIONS =============
void IndicatorBoard::setBrightness(uint8_t brightness)
{
    FastLED.setBrightness(brightness);
    FastLED.show();
}

void IndicatorBoard::refresh()
{
    _u8g2->firstPage();
    do
    {
        // redraw whatever state your UI holds
    } while (_u8g2->nextPage());
}

void IndicatorBoard::setFCLEDBlock(Color565 color)
{
    CRGB pixel = _unpack565(color);
    fill_solid(_leds, _numLeds, pixel);
    FastLED.show();
}

void IndicatorBoard::setFCLED(uint16_t index, Color565 color)
{
    if (index < _numLeds)
    {
        _leds[index] = _unpack565(color);
        FastLED.show();
    }
}

float IndicatorBoard::getTemp(bool fahrenheit)
{
    int raw = 0;
    for (int i = 0; i < 10; i++)
        raw += analogRead(_tempPin);
    float voltage = (raw / 10.0) * (5.0 / 1023.0);
    float c = voltage * 100.0; // Adjust for LM35 or TMP36 (-0.5 offset)
    return fahrenheit ? (c * 1.8 + 32) : c;
}

void IndicatorBoard::beep(uint32_t durationMs)
{
    digitalWrite(_buzzerPin, HIGH);
    _buzzerEndTime = millis() + durationMs;
    _isBuzzing = true;
}

void IndicatorBoard::_handleCommand(const Command &cmd)
{
    switch (cmd.commandType)
    {
    case CommandType::OLED_PRINT_STR:
        if (!cmd.params[0].isEmpty() && !cmd.params[1].isEmpty() && !cmd.params[2].isEmpty())
        {
            uint16_t x = static_cast<uint16_t>(cmd.params[0]);
            uint16_t y = static_cast<uint16_t>(cmd.params[1]);
            const char *text = static_cast<const char *>(cmd.params[2]);

            // DIRECT OLED IMPLEMENTATION - no separate function
            _u8g2->firstPage();
            do
            {
                _u8g2->drawUTF8(x, y, text);
            } while (_u8g2->nextPage());

            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::OLED_DRAW_FRAME:
        if (!cmd.params[0].isEmpty() && !cmd.params[1].isEmpty() &&
            !cmd.params[2].isEmpty() && !cmd.params[3].isEmpty())
        {
            uint16_t x = static_cast<uint16_t>(cmd.params[0]);
            uint16_t y = static_cast<uint16_t>(cmd.params[1]);
            uint16_t w = static_cast<uint16_t>(cmd.params[2]);
            uint16_t h = static_cast<uint16_t>(cmd.params[3]);

            // DIRECT OLED IMPLEMENTATION
            _u8g2->firstPage();
            do
            {
                _u8g2->drawFrame(x, y, w, h);
            } while (_u8g2->nextPage());

            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::OLED_DRAW_BAR:
        if (!cmd.params[0].isEmpty() && !cmd.params[1].isEmpty() && !cmd.params[2].isEmpty())
        {
            uint16_t x = static_cast<uint16_t>(cmd.params[0]);
            uint16_t y = static_cast<uint16_t>(cmd.params[1]);
            uint8_t percent = static_cast<uint8_t>(cmd.params[2]);
            int fill = (100 * percent) / 100; // w=100, h=10 fixed

            // DIRECT OLED IMPLEMENTATION
            _u8g2->firstPage();
            do
            {
                _u8g2->drawFrame(x, y, 100, 10);
                _u8g2->drawBox(x, y, fill, 10);
            } while (_u8g2->nextPage());

            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::OLED_CLEAR:
        // DIRECT OLED IMPLEMENTATION
        _u8g2->firstPage();
        do
        {
            // intentionally empty
        } while (_u8g2->nextPage());

        _sendResponse(cmd.commandType, true);
        break;

    case CommandType::OLED_SET_BRIGHTNESS:
        if (!cmd.params[0].isEmpty())
        {
            setBrightness(static_cast<uint8_t>(cmd.params[0]));
            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::LED_SET_BLOCK:
        if (!cmd.params[0].isEmpty())
        {
            setFCLEDBlock(static_cast<uint16_t>(cmd.params[0]));
            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::LED_SET_SINGLE:
        if (!cmd.params[0].isEmpty() && !cmd.params[1].isEmpty())
        {
            uint16_t index = static_cast<uint16_t>(cmd.params[0]);
            if (index < _numLeds)
            {
                setFCLED(index, static_cast<uint16_t>(cmd.params[1]));
                _sendResponse(cmd.commandType, true);
            }
            else
            {
                _sendResponse(cmd.commandType, false, "Invalid LED index");
            }
        }
        break;

    case CommandType::BEEP:
        if (!cmd.params[0].isEmpty())
        {
            beep(static_cast<uint32_t>(cmd.params[0]));
            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::GET_TEMP:
    {
        bool fahrenheit = !cmd.params[0].isEmpty() &&
                          (static_cast<uint8_t>(cmd.params[0]) != 0);
        float temp = getTemp(fahrenheit);

        Command response;
        response.commandType = CommandType::SEND_ACK;
        response.params[0] = cmd.commandType;
        response.params[1] = temp;
        _commManager->dispatch(response);
    }
    break;

    case CommandType::RESET:
        if (!cmd.params[0].isEmpty())
        {
            uint8_t mode = static_cast<uint8_t>(cmd.params[0]);
            if (mode == 0 || mode == 3)
            {
                // Clear display directly
                _u8g2->firstPage();
                do
                {
                    _u8g2->clearBuffer();
                    _u8g2->sendBuffer();
                } while (_u8g2->nextPage());
            }
            if (mode == 1 || mode == 3)
            {
                fill_solid(_leds, _numLeds, CRGB::Black);
                FastLED.show();
            }
            if (mode == 2)
            {
                void (*resetFunc)(void) = 0;
                resetFunc();
            }
            _sendResponse(cmd.commandType, true);
        }
        break;

    case CommandType::OLED_SET_FONT:
        if (!cmd.params[0].isEmpty())
        {
            uint8_t fontId = static_cast<uint8_t>(cmd.params[0]);
            if (fontId < 2 && _u8g2)
            {
                _u8g2->setFont(fontMap[fontId]);
                _sendResponse(cmd.commandType, true);
            }
            else
            {
                _sendResponse(cmd.commandType, false, "Invalid font ID");
            }
        }
        break;

    default:
        _sendResponse(cmd.commandType, false, "Unknown command");
        break;
    }
}

void IndicatorBoard::_sendResponse(uint16_t originalCommand, bool success, const char *message)
{
    Command response;
    response.commandType = success ? CommandType::SEND_ACK : CommandType::SEND_NACK;
    response.params[0] = originalCommand;

    if (message && strlen(message) > 0)
    {
        response.params[1] = message;
    }

    _commManager->dispatch(response);
}