// UNIT TEST FOR OLED DISPLAY
#include <Arduino.h>

#include <Wire.h>
#include <U8g2lib.h>

// SH1106 128x64 I2C
// U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0);
U8G2_SSD1306_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, -1);

void setup()
{
    u8g2.begin();
}

void loop()
{
    u8g2.firstPage();
    do
    {
        // intentionally empty
    } while (u8g2.nextPage());

    u8g2.setFont(u8g2_font_ncenB14_tr);
    //   u8g2.drawStr(10, 30, "HELLO");
    u8g2.firstPage();
    do
    {
        u8g2.drawStr(10, 30, "HELLO");
    } while (u8g2.nextPage());
    //   u8g2.sendBuffer();
    delay(1000);

    u8g2.firstPage();
    do
    {
        u8g2.clearBuffer();
        u8g2.sendBuffer();
    } while (u8g2.nextPage());
}