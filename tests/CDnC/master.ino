#include <Arduino.h>

uint16_t data[100] = {};

int wrpos[16] = {};

uint8_t port[] = {PE0, PE1, PE2, PE3, PE4, PE5, PE6, PE7, PE8, PE9, PE10, PE11, PE12, PE13, PE14, PE15};
uint8_t clk = PA8;

void writeByte(char d, uint8_t dev) {
  for(int i=0; i<8; i++) {
    uint16_t &dpos = data[(7+wrpos[dev]-i)];
    dpos &= ~(1<<dev);
    dpos |= ((d & (1<<i)) != 0) << dev;
  }
  wrpos[dev] += 8;
}

void sendBit(uint16_t data) {
  GPIOE->ODR = data;

  digitalWrite(clk, 1);
  delay(1);
  digitalWrite(clk, 0);
  delay(1);
}

void sendByte() { 
  for(int i=0; i<8; i++)
    sendBit(data[i]);
}

void printByte(uint8_t b, bool ln = true) {
  for(int i=0; i<8; i++)
    Serial.print((b & 1<<i) != 0);

  if(ln) Serial.println();            
}

void setup() {
  Serial.begin(115200); 
  while(!Serial) delay(10);

  Serial.println("starting");

  pinMode(clk, OUTPUT);

  // 1. Enable the clock for PORTE
  __HAL_RCC_GPIOE_CLK_ENABLE();

  // 2. Set all 16 pins of PORTE to Output
  // Each pin has 2 bits in MODER: 01 is Output mode.
  // 0x55555555 sets all 16 pins (32 bits total) to 01.
  GPIOE->MODER = 0x55555555;
  
  // Optional: Set speed to High (10) or Very High (11) if toggling fast
  GPIOE->OSPEEDR = 0xAAAAAAAA;


  // put your setup code here, to run once:
  writeByte(42, 0);
  writeByte(145, 1);
  for(int i=0; i<8; i++)
    printByte(data[i]);

  delay(2000);
  sendByte();
}

void loop() {
  // put your main code here, to run repeatedly:

}
