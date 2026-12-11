//all GPIO assignments
#pragma once

/*
From Gemini:
Stay away from reserved internal memory & USB pins:
-GPIOs 26–37: Taken internally by the N16R8's 16MB Flash 
 and 8MB Octal PSRAM. Never wire anything to these.
-GPIOs 19 & 20: Used by the native USB D- and D+ lines for 
 Serial monitor / flashing.

Avoid "Strapping Pins" for outputs or pulled-down signals:
-GPIOs 0, 3, 45, and 46 are read at the exact millisecond the 
chip boots to decide boot mode and flash voltage. Leave these 
open (or only use GPIO 0 if you want a built-in "Boot" button input).
*/

//I2C for LCD and NCF reader
#define SDA_PIN  7      //blue wire
#define SCL_PIN  15     //orange wire

//DAC
#define WSEL_DAC_PIN 4    //select data input from left or right channel    white wire
#define DIN_DAC_PIN  5    //data input (left and right data)                brown wire
#define BCLK_DAC_PIN 6    //clock (when amp should read data pin)           purple wire

//Buttons
#define UP_INPT_PIN     18  //green wire
#define DOWN_INPT_PIN   17  //brown wire
#define LEFT_INPT_PIN   16  //orange wire
#define RIGHT_INPT_PIN  8   //yellow wire
#define BACK_INPT_PIN   3   //also triggers menu    white wire
#define ENTR_INPT_PIN   9   //also pauses song      black wire

//SD reader
#define CS_SD_PIN   47 //blue wire
#define DI_SD_PIN   21 //MOSI   green wire
#define DO_SD_PIN   2  //MISO   purple wire
#define CLK_SD_PIN  1  //black wire

//wired pins but did not used them in code
//PowerBoost 1000C
#define BAT_ADC_PIN   11  // ADC2_CH0 - safe while Wi-Fi is disabled
#define USB_SENSE_PIN 12  // Digital input from 10k/10k USB divider




