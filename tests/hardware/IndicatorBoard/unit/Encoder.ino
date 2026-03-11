// UNIT TEST FOR ENCODER
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Encoder.h>

// Rotary encoder pins
#define ENCODER_CLK 0
#define ENCODER_DT 2
#define ENCODER_SW 1

// Initialize rotary encoder
Encoder myEnc(ENCODER_CLK, ENCODER_DT);

void setup()
{
    // Initialize serial communication
    Serial.begin(9600);

    // Configure rotary encoder button pin
    pinMode(ENCODER_SW, INPUT_PULLUP);
}

void loop()
{
    // Read rotary encoder position
    static long oldPosition = -999;
    long newPosition = myEnc.read() / 4; // Adjust for encoder resolution
    if (newPosition != oldPosition)
    {
        oldPosition = newPosition;
        display.clearDisplay();
        display.setCursor(0, 0);
        display.print(F("Position: "));
        display.println(newPosition);
        display.display();
    }

    // Check if the button is pressed
    if (digitalRead(ENCODER_SW) == LOW)
    {
        display.setCursor(0, 20);
        display.println(F("Button Pressed!"));
        display.display();
        delay(200); // Debounce delay
    }
}