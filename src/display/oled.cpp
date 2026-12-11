//Controls firmware for OLED display

#include <Arduino.h>
#include <U8g2lib.h>
#include "pins.h"
#include "oled.h"

//my oled is listed as ch1116, but it's acutally using ssd1306, figured this out using gemini AI
//library source is in oled.h
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

void initOLED() {
    oled.setBusClock(100000); //default is 400000
    oled.begin();
    Serial.println("CH1116 OLED initialized.");
}

void testDisplay() {
    oled.clearBuffer();
    oled.setFont(u8g2_font_ncenB08_tr);
    oled.drawFrame(0, 0, 128, 64);    
    oled.drawStr(14, 28, "ESP32-S3 MP3");
    oled.drawStr(14, 46, "CH1116 OLED OK!");
    oled.sendBuffer();
    Serial.println("OLED draw command sent.");
}

void setOLEDPower(bool on) {
    oled.setPowerSave(on ? 0 : 1);
}

//layout taken almost directly from Claude
void showMessage(const char* line1, const char* line2) {
    oled.clearBuffer();
    oled.setFont(u8g2_font_6x10_tr);

    //centered x = (screen width - text width) / 2
    int x1 = (128 - oled.getStrWidth(line1)) / 2;
    oled.drawStr(x1, line2[0] ? 28 : 36, line1);   // one line sits lower, two lines split

    if (line2[0]) {
        int x2 = (128 - oled.getStrWidth(line2)) / 2;
        oled.drawStr(x2, 44, line2);
    }
    oled.sendBuffer();
}