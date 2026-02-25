#include "IndicatorBoard.h"

IndicatorBoard::IndicatorBoard(U8G2 *u8g2, Encoder *encoder, CRGB *ledArray, uint8_t numLeds, uint8_t buzzerPin, uint8_t tempPin)
{
    _u8g2 = u8g2;
    _encoder = encoder;
    _leds = ledArray;
    _numLeds = numLeds;
    _buzzerPin = buzzerPin;
    _tempPin = tempPin;
    _isBuzzing = false;
    _buzzerEndTime = 0;
}

void IndicatorBoard::begin()
{
    pinMode(_buzzerPin, OUTPUT);
    digitalWrite(_buzzerPin, LOW);
    // Note: We assume u8g2.begin() and FastLED.addLeds are called in the main .ino
    // to keep the library flexible for different pin setups.
}

void IndicatorBoard::update()
{
    if (_isBuzzing && millis() >= _buzzerEndTime)
    {
        digitalWrite(_buzzerPin, LOW);
        _isBuzzing = false;
    }
}

// MIGHT CHANGE LOGIC LATER
void IndicatorBoard::handleSerial()
{
    static uint8_t rxBuffer[ProtocolConstants::MAX_FRAME_SIZE];
    static uint8_t index = 0;
    static bool waitingForFrame = true;

    while (Serial.available())
    {
        uint8_t byte = Serial.read();

        if (waitingForFrame)
        {
            if (ProtocolConstants::isValidHeader(byte))
            {
                rxBuffer[0] = byte;
                index = 1;
                waitingForFrame = false;
            }
            continue;
        }

        if (index < ProtocolConstants::MAX_FRAME_SIZE)
        {
            rxBuffer[index++] = byte;
        }
        else
        {
            waitingForFrame = true;
            index = 0;
            continue;
        }

        if (index >= 2)
        {
            uint8_t payloadLength = rxBuffer[1];
            uint8_t expectedFrameSize = ProtocolConstants::PROTOCOL_OVERHEAD + payloadLength;

            if (expectedFrameSize > ProtocolConstants::MAX_FRAME_SIZE)
            {
                waitingForFrame = true;
                index = 0;
                continue;
            }

            if (index == expectedFrameSize)
            {
                RawData rawData;
                rawData.data = rxBuffer;
                rawData.size = index;

                Command cmd;
                if (encoder.deserializeCommand(rawData, cmd))
                {
                    executeCommand(cmd);
                }
                else
                {
                    // CRC check failed - send NACK
                    Serial.println("CRC check failed");
                    sendNack(0xFFFF, "CRC error");
                }

                waitingForFrame = true;
                index = 0;
            }
        }
    }
}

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

// OLED Implementation
void IndicatorBoard::setBrightness(uint8_t brightness)
{
    FastLED.setBrightness(brightness);
    FastLED.show();
}

void IndicatorBoard::setFont(const uint8_t *font)
{
    _u8g2->setFont(font);
}

void IndicatorBoard::setCursor(uint16_t x, uint16_t y)
{
    _u8g2->setCursor(x, y);
}

void IndicatorBoard::drawFrame(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    _u8g2->firstPage();
    do
    {
        _u8g2->drawFrame(x, y, w, h);
    } while (_u8g2->nextPage());
}

void IndicatorBoard::printStr(uint16_t x, uint16_t y, const char *text)
{
    _u8g2->firstPage();
    do
    {
        _u8g2->drawUTF8(x, y, text);
    } while (_u8g2->nextPage());
}

void IndicatorBoard::drawBar(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t percent)
{
    int fill = (w * percent) / 100;
    _u8g2->firstPage();
    do
    {
        _u8g2->drawFrame(x, y, w, h);
        _u8g2->drawBox(x, y, fill, h);
    } while (_u8g2->nextPage());
}

void IndicatorBoard::refresh()
{
    _u8g2->sendBuffer();
}

// LED Implementation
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

void IndicatorBoard::clearDisplay()
{
    _u8g2->firstPage();
    do
    {
        _u8g2->clearBuffer();
        _u8g2->sendBuffer();
    } while (_u8g2->nextPage());
}

// System Implementation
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

void IndicatorBoard::reset(uint8_t mode)
{
    if (mode == 0 || mode == 3)
    {
        _u8g2->clearBuffer();
        _u8g2->sendBuffer();
    }
    if (mode == 1 || mode == 3)
    {
        fill_solid(_leds, _numLeds, CRGB::Black);
        FastLED.show();
    }
    if (mode == 2)
    {
// This is a "Soft Reset" for most MCUs
#ifdef ESP32
        ESP.restart();
#else
        // Standard AVR/Arduino reset
        void (*resetFunc)(void) = 0;
        resetFunc();
#endif
    }
}

void IndicatorBoard::executeCommand(const Command &cmd)
{

    Serial.println("=== COMMAND RECEIVED ===");

    Serial.print("Command Type: 0x");
    Serial.println(cmd.commandType, HEX);

    // Print all non-empty parameters
    for (int i = 0; i < 3; i++)
    {
        if (cmd.params[i].getType() != ValueType::EMPTY)
        {
            Serial.print("Param[");
            Serial.print(i);
            Serial.print("]: ");

            switch (cmd.params[i].getType())
            {
            case ValueType::UINT8:
                Serial.print(static_cast<uint8_t>(cmd.params[i]));
                Serial.println(" (UINT8)");
                break;
            case ValueType::INT8:
                Serial.print(static_cast<int8_t>(cmd.params[i]));
                Serial.println(" (INT8)");
                break;
            case ValueType::UINT16:
                Serial.print(static_cast<uint16_t>(cmd.params[i]));
                Serial.println(" (UINT16)");
                break;
            case ValueType::INT16:
                Serial.print(static_cast<int16_t>(cmd.params[i]));
                Serial.println(" (INT16)");
                break;
            case ValueType::UINT32:
                Serial.print(static_cast<uint32_t>(cmd.params[i]));
                Serial.println(" (UINT32)");
                break;
            case ValueType::INT32:
                Serial.print(static_cast<int32_t>(cmd.params[i]));
                Serial.println(" (INT32)");
                break;
            case ValueType::FLOAT:
                Serial.print(static_cast<float>(cmd.params[i]), 4);
                Serial.println(" (FLOAT)");
                break;
            case ValueType::STRING:
                Serial.print("\"");
                Serial.print(static_cast<const char *>(cmd.params[i]));
                Serial.println("\" (STRING)");
                break;
            default:
                Serial.println("Unknown type");
                break;
            }
        }
    }

    Serial.println("========================\n");

    // Optional: blink LED to show command received
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);
    delay(50);
    digitalWrite(LED_BUILTIN, LOW);
}

void IndicatorBoard::sendResponse(uint16_t commandType, bool success, const char *message)
{

    Command response;

    // define response command types
    // 0x8000 + original command type for success ACK
    // 0x8001 + original command type for error NACK
    if (success)
    {
        response.commandType = 0x8000 | commandType; // ACK bit set
    }
    else
    {
        response.commandType = 0x8001 | commandType; // NACK bit set
    }

    // Add response message if provided
    if (message && strlen(message) > 0)
    {
        response.params[0] = message;
    }

    // Serialize and send
    SerializedData data = encoder.serializeCommand(response);
    if (data.size > 0)
    {
        Serial.write(data.data, data.size);
    }
}

void IndicatorBoard::sendAck(uint16_t commandType)
{
    sendResponse(commandType, true, "OK");
}

void IndicatorBoard::sendNack(uint16_t commandType, const char *reason)
{
    sendResponse(commandType, false, reason);
}
