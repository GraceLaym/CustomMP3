# Game Boy-Inspired NFC MP3 Player (ESP32-S3)

## Overview:
This project is a Game Boy-inspired mp3 player with the ability to read NFC tags to trigger premade playlists. Its parts consist of:
- ESP32-S3 N16R8: Microcontroller, runs all logic, holds NVS for flash, 
- Adafruit PCM510x I2S DAC: Audio Output, decodes digital PCM audio to analog output. Comes with a headphone jack
- Adafruit PowerBoost 1000C: ESP32 power source (interfaces with battery)
- Rechargeable 3.3V LiPo Battery: Power supply for the Power Boost 1000C
- Adafruit MicroSD card breakout board+: Interfaces with microSD card so ESP32-S3 can read and output the mp3 files
- 16GB MicroSD Card: Stores all music in MP3 files 
- PN532 NFC Reader: Reads NFC tags periodically and sends signal to esp32 if tag is read
- NTAG213 NFC tags: Tags to trigger different playlists
- 1.54 Inch OLED I2C IIC Display Module 12864 128x64 Pixel SSD1309 Driver I2C Serial Interface Display Board Module: Screen to display current song, menu, and other graphical information
- buttons: inputs to control device
- switch: connect and disconnect the battery 
- perf board: holds and connects components
- wired headphones/earbuds: used to listen to music from DAC (no speaker implemented in device)

This was built with PlatformIO in VS Code using Arduino framework. The layout for the SD Card is FAT32, each folder in the root is a playlist and holds .mp3 files.

## Libraries
### 3rd Party Libraries (all were used unmodified): 
- U8g2: Controls OLED display over I2C
    - https://github.com/olikraus/u8g2 
- Adafruit PN532: Communicates with PN532 NFC scanner over I2C 
    - https://github.com/adafruit/Adafruit-PN532 
- ESP32-audioI2S: Decodes .mp3 files from the microSD and sends digital information over I2S to an external DAC
    - https://github.com/schreibfaul1/ESP32-audioI2S 

### Built-In ESP32 Arduino / FreeRTOS Libraries:
- Arduino: Core ESP32-S3 Arduino framework functions
- Wire: I2C Driver for OLED and NFC reader
- SPI: SPI driver for communication with microSD card reader
- SD.h: Navigates and scans files
- FS.h: Reads FAT32 microSD card files 
- Preferences.h: Accesses and saves to Non-volatile flash storage 
- FreeRTOS: allows for task scheduling across cores and thread safety 

## Challenges:
- Trying to fit all parts of the device into a box where all needed ports are facing outward, the buttons and screen are accessible, and is visually appealing. 
- Wiring all the devices together. I made many mistakes while soldering and had to redo connections. I also had to swap to thicker wires for many of my devices later into the project
- The DAC was making a clicking sound when playing so I had to give it its own source of power and ground pin to prevent interference from other devices. I also wrapped its logic wires with the ground wire as additional protection
- Debugging why the NFC reader was not consistently reading tags. It was because clock speed did not allow for its full UID packet to be sent to the ESP. 
- Understanding and using the new libraries took some time to learn, though AI was a great help in that.
- Interfacing with the SD card for the first time took some time to debug and I am still not totally sure what I was doing wrong the first time. 


## Goals Unable to Achieve (& why):
- Wanted to add battery percent but did not add the right wire when soldering. By the time I realized this, I had already enclosed the device and did not have the time to go back and fix it.
- Wanted to 3d print a case to put the device into, but ran out of time to do so. This also ended up making my device bigger and less stable than I would have liked

## Related Projects:
As stated above, this is based off an mp3 player and functions as one. The main difference is the theming to visually look like a Game Boy and its ability to read NFC tags to trigger specific playlists. It also lacks many of a classic mp3 player's abilities such as connecting to the internet and a speaker since this is a much simpler version. 

## Future Additions: 
- Replace the screen with a larger one to more visually resemble a Game Boy
- Rewire the devices to make it more space efficient and connections stronger
- 3D print a case to customize it more and hopefully decrease the size
- add a speaker
- add a visual to show battery life left
- add setting to turn automatic looping of a playlist on or off
- add a simple AI that can read the songs on the device and create a playlist according to a prompt from the user

## Circuit Diagram:
![Circuit Diagram](images/circuitDiagram.png)

- The OLED and and NFC Reader share the same I2C bus
- PowerBoost steps the 3.7 V LiPo up to 5 V for the ESP32

## Images:
![Lower Level Basic Layout](images/lowerLayout.png)
![Upper Level Basic Layout](images/upperLayout.png)
![Basic Wired Prototype](images/fullWiring.png)
![Basic Prototype](images/basicPrototype.png)
![Top View](images/topView.png)
![Side View](images/sideView.png)
![Overall View](images/completedProject.png)
![Device On](images/deviceOn.png)


## AI use policy:
I used Gemini Hydrogen for the majority of the project, and some Claude near the end. I used them to:
- research parts that worked together well for my project
- find libraries to use parts effectively
- generate code to individually test if each part is working
- review architecture (specifically FreeRTOS task queueing)
- ask which parts should not be placed next to each other physically
- general debugging (understanding error messages, finding logic bugs, code reviews, reasons DAC may be making a clicking noise)
- more detail in code comments
