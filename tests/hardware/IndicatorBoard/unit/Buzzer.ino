// UNIT TEST FOR BUZZER
#include <Arduino.h>

// Pin Definition
const int BUZZER_PIN = 5;

void setup()
{
    pinMode(BUZZER_PIN, OUTPUT);
    Serial.begin(9600);
    Serial.println("Buzzer Unit Test Starting...");
}

void loop()
{
    //  TEST 1: Active Buzzer Logic 
    // If your buzzer is active, this will beep for 1 second
    Serial.println("Buzzer ON");
    digitalWrite(BUZZER_PIN, HIGH);
    delay(1000);

    Serial.println("Buzzer OFF");
    digitalWrite(BUZZER_PIN, LOW);
    delay(1000);

    //  TEST 2: Passive Buzzer Logic 
    // If Test 1 just produced a 'click', use this instead:
    /*
    Serial.println("Playing 1kHz tone");
    tone(BUZZER_PIN, 1000); // Send 1KHz signal
    delay(1000);
    noTone(BUZZER_PIN);     // Stop signal
    delay(1000);
    */
}