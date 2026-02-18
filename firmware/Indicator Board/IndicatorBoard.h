#ifndef INDICATOR_BOARD_H
#define INDICATOR_BOARD_H

#include <stdint.h>

class IndicatorBoard
{
public:
    // We define a custom type for the 16-bit color
    typedef uint16_t Color565;

    IndicatorBoard();
    void begin(); // Initialization for OLED, LEDs, and Buzzer

    // --- OLED Functions ---
    void setBGColour(Color565 color);
    void setFGColour(Color565 color);
    void setFont(uint8_t fontIndex);
    void setCursor(int16_t x, int16_t y);
    void print(const char *text); // Handles UTF8 and splitting
    void drawBitmap(const uint8_t *bitmap, uint8_t w, uint8_t h);

    // Shapes / Progress Bars
    void drawFrame(int16_t x, int16_t y, int16_t w, int16_t h);
    void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1);

    // --- LED Functions (WS2812B) ---
    void setAllLEDs(Color565 color); // Your setFCLEDBlock
    void setSingleLED(uint8_t index, Color565 color);

    // --- Buzzer ---
    void beep(uint16_t frequency, uint16_t duration_ms);

    // --- System Control ---
    enum ResetType
    {
        RESET_LEDS,
        RESET_OLED,
        RESET_BOARD
    };
    void reset(ResetType type);

private:
    // Helper function to convert 24-bit (from middleware) to 16-bit (for hardware)
    Color565 convertTo565(uint8_t r, uint8_t g, uint8_t b);
};

#endif