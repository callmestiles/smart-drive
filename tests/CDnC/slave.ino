#include <Arduino.h>


uint8_t data = 0;

void interrupt() {
  data <<= 1;
  data |= digitalRead(4);
}

void printByte(uint8_t b, bool ln = true) {
  for(int i=0; i<8; i++)
    Serial.print((b & 1<<i) != 0);

  if(ln) Serial.println();
}


void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  attachInterrupt(1, &interrupt, RISING);
  pinMode(3, INPUT);
  pinMode(4, INPUT);
}

void loop() {
  printByte(data);
  // put your main code here, to run repeatedly:

}
