#ifndef INDICATOR_BOARD_H
#define INDICATOR_BOARD_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <RTClib.h> // Assuming Adafruit RTClib for simplicity

// Define a structure for 565 color to make it readable
typedef uint16_t Color565;

class IndicatorBoard
{
private:
    // -- Hardware Pointers --
    Adafruit_SSD1306 *_display;
    Adafruit_NeoPixel *_leds;
    RTC_DS3231 *_rtc; // Or whatever RTC you use

    // -- Pin Definitions --
    int _buzzerPin;
    int _tempSensorPin;

    // -- State Variables --
    Color565 _fgColor; // For OLED
    Color565 _bgColor; // For OLED

    // -- Internal Helper: Convert 565 (Protocol) to 888 (Hardware) --
    // Returns a 32-bit color explicitly for NeoPixels
    uint32_t _565to888(Color565 color)
    {
        // Extract 5 bits of Red, shift to top 5 bits of byte
        uint8_t r = (color >> 11) << 3;
        // Extract 6 bits of Green, shift to top 6 bits of byte
        uint8_t g = ((color >> 5) & 0x3F) << 2;
        // Extract 5 bits of Blue, shift to top 5 bits of byte
        uint8_t b = (color & 0x1F) << 3;

        // Note: The shifting <<3 and <<2 is a fast way to map 0-31 to 0-255 roughly.
        // For higher precision, we map: (val * 255) / 31

        return _leds->Color(r, g, b);
    }

public:
    // Constructor: Takes pointers to hardware objects
    IndicatorBoard(Adafruit_SSD1306 *display, Adafruit_NeoPixel *leds, RTC_DS3231 *rtc, int buzzerPin, int tempSensorPin)
        : _display(display), _leds(leds), _rtc(rtc), _buzzerPin(buzzerPin), _tempSensorPin(tempSensorPin) {}

    void begin()
    {
        pinMode(_buzzerPin, OUTPUT);
        // Display and LED begin() are usually called in main setup,
        // but can be put here if passed by reference logic allows.
        _fgColor = 0xFFFF; // Default White
        _bgColor = 0x0000; // Default Black
    }

    // OLED FUNCTIONS
    void setBGColour(Color565 color)
    {
        _bgColor = color;
        // Logic to fill screen with bg color if supported
    }

    void setFGColour(Color565 color)
    {
        _fgColor = color;
        _display->setTextColor((color > 0) ? SSD1306_WHITE : SSD1306_BLACK);
    }

    // Helper to set both at once (packet optimization)
    void setColour(Color565 fg, Color565 bg)
    {
        setFGColour(fg);
        setBGColour(bg);
    }

    void setFont(int fontIndex)
    {
        // You can map an integer index to specific GFX fonts included in your project
        // if(fontIndex == 0) _display->setFont(NULL); // Default
        // if(fontIndex == 1) _display->setFont(&FreeMono9pt7b);
    }

    void setCursor(int x, int y)
    {
        _display->setCursor(x, y);
    }

    // Handles text and basic UTF-8 "emojis" if mapped manually
    void print(String text)
    {
        // If middleware sends specific bytes for emojis (e.g. 0x01 for a smiley),
        // scan the string here and draw bitmaps instead of text for those bytes.
        _display->print(text);
        _display->display();
    }

    void drawFrame(int x, int y, int w, int h)
    {
        _display->drawRect(x, y, w, h, SSD1306_WHITE);
        _display->display();
    }

    // Fill the frame (Progess Bar logic)
    void drawBar(int x, int y, int w, int h, int percent)
    {
        int fillWidth = (w * percent) / 100;
        _display->drawRect(x, y, w, h, SSD1306_WHITE);         // Frame
        _display->fillRect(x, y, fillWidth, h, SSD1306_WHITE); // Fill
        _display->display();
    }

    void drawBitmap(int x, int y, int w, int h, const uint8_t *bitmap)
    {
        _display->drawBitmap(x, y, bitmap, w, h, SSD1306_WHITE);
        _display->display();
    }

    // LED FUNCTIONS (WS2812B)

    // Set all LEDs to one 565 color
    void setFCLEDBlock(Color565 color)
    {
        uint32_t rgb888 = _565to888(color);
        for (int i = 0; i < _leds->numPixels(); i++)
        {
            _leds->setPixelColor(i, rgb888);
        }
        _leds->show();
    }

    // Set specific LED
    void setFCLED(int index, Color565 color)
    {
        if (index < _leds->numPixels())
        {
            _leds->setPixelColor(index, _565to888(color));
            _leds->show();
        }
    }

    // SENSOR & SYSTEM FUNCTIONS

    // Unit: 0 = Celsius, 1 = Fahrenheit
    float getTemp(uint8_t unit)
    {
        // Oversampling logic we discussed previously
        long sum = 0;
        for (int i = 0; i < 10; i++)
            sum += analogRead(_tempSensorPin);
        float voltage = (sum / 10.0) * (5.0 / 1023.0); // Adjust 5.0 to 3.3 if STM32!

        float tempC = (voltage - 0.5) * 100.0; // TMP36 formula

        if (unit == 1)
            return (tempC * 9.0 / 5.0) + 32.0;
        return tempC;
    }

    // Returns a Unix timestamp or a formatted string depending on need
    String getTime()
    {
        DateTime now = _rtc->now();
        return String(now.hour()) + ":" + String(now.minute());
    }

    void beep(int durationMs)
    {
        digitalWrite(_buzzerPin, HIGH);
        delay(durationMs); // Blocking delay might be bad for comms!
                           // Better to use millis() timer in loop if possible.
        digitalWrite(_buzzerPin, LOW);
    }

    // Reset components
    void reset(uint8_t componentFlag)
    {
        // 0x01 = Reset OLED
        // 0x02 = Reset LEDs
        // 0xFF = Reset Board (Software Reboot)

        if (componentFlag & 0x01)
        {
            _display->clearDisplay();
            _display->display();
        }
        if (componentFlag & 0x02)
        {
            _leds->clear();
            _leds->show();
        }
        if (componentFlag == 0xFF)
        {
            // NVIC_SystemReset(); // For STM32
            // ESP.restart();      // For ESP32
        }
    }
};

#endif