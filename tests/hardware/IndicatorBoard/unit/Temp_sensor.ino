
// UNIT TEST FOR TEMP SENSOR
#include <Arduino.h>

const int TEMP_PIN = A1;

void setup()
{
    Serial.begin(9600);
    Serial.println("Temperature Sensor Unit Test Starting...");
}

void loop()
{
    int samples = 10;
    float rawSum = 0;

    // Take 10 readings quickly
    for (int i = 0; i < samples; i++)
    {
        rawSum += analogRead(TEMP_PIN);
        delay(10);
    }

    // Calculate Average
    float averageRaw = rawSum / samples;

    // Convert to Voltage (using 5.0V as reference)
    float voltage = averageRaw * (5.0 / 1023.0);

    // LM35 Formula: 10mV per degree
    float tempC = voltage * 100.0;

    Serial.print("Avg Raw: ");
    Serial.print(averageRaw);
    Serial.print(" | Temp: ");
    Serial.print(tempC);
    Serial.println("°C");

    delay(1000);
}