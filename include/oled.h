#pragma once
#include <U8g2lib.h>

//3rd party library used to control screen
//source: https://github.com/olikraus/u8g2
extern U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2;

void initOLED();
void testDisplay();
void setOLEDPower(bool on);
void showMessage(const char* line1, const char* line2 = "");