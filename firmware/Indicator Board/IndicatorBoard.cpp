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

// THE PARSER: This will handle the 16-byte packets from STM32
// MIGHT CHANGE LOGIC LATER - THIS IS JUST A START
void IndicatorBoard::handleSerial()
{
    if (Serial.available() >= 16)
    {
        uint8_t buffer[16];
        Serial.readBytes(buffer, 16);

        if (buffer[0] == 0xAA)
        { // Header check
            uint8_t cmd = buffer[1];
            Color565 color = (buffer[2] << 8) | buffer[3];

            switch (cmd)
            {
            case 0x01:
                setFCLEDBlock(color);
                break;
            case 0x02:
                beep(buffer[4] * 10);
                break; // Byte 4 as duration
            case 0x03:
                reset(buffer[5]);
                break;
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