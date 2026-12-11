#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include "MP3PlayerState.h"
#include "oled.h"
#include "nfc.h"
#include "pins.h"
#include "buttons.h"
#include "screens.h"
#include "sd_card.h"
#include "playlist.h"

//UI
const uint32_t SCREEN_TIMEOUT_MS = 30000;

//global state
MP3State mp3State; 
QueueHandle_t audioCmdQueue = nullptr;

//NVM
static Preferences prefs;
static int bootPlaylistIdx = 0;
const uint32_t NVM_SAVE_FREQ = 1000;


//if settings changed, save them
static void saveSettings() {
    if (prefs.getInt("vol", -1) != mp3State.volume)          prefs.putInt("vol", mp3State.volume);
    if (prefs.getBool("shuf", false) != mp3State.shuffle)    prefs.putBool("shuf", mp3State.shuffle);
    if (prefs.getString("pl", "") != mp3State.currentPlaylist) prefs.putString("pl", mp3State.currentPlaylist);
    if (prefs.getString("song", "") != mp3State.currentSong) prefs.putString("song", mp3State.currentSong);
}

//Core 0: OLED, Buttons, NFC, NVM
void uiTask(void* pvParameters) {
    //defaults
    ButtonEvent btn = NO_INPT;
    bool screenOn = true;
    uint32_t lastEventTime = millis();
    uint32_t displaySongSec = 0;

    //loop
    while (true) {
        //check buttons
        if (recieveBtnInpt(btn, pdMS_TO_TICKS(15))) {
            lastEventTime = millis();
            if (!screenOn) {
                //wake screen, no logic action
                setOLEDPower(true);
                screenOn = true;
                mp3State.dirty = true;
            } else {
                menuLogic(btn);
            }
        }

        //save to NVM once a second
        static uint32_t lastSaveMs = 0;
        if (millis() - lastSaveMs > NVM_SAVE_FREQ) {
            lastSaveMs = millis();
            saveSettings();
        }

        //update screen if 1 sec elapsed on the song
        //updates here because playlist.cpp (Core1) shouldnt be triggering redraws
        uint32_t currSongSec = elapsedSec;  //elapsed sec from playlist.h
        if(currSongSec != displaySongSec) {
            displaySongSec = currSongSec; 
            if (screenOn && mp3State.currScreen == HOME_SCREEN) {
                 mp3State.dirty = true;
            }
        }

        //screen off after timeout
        if (screenOn && (millis() - lastEventTime > SCREEN_TIMEOUT_MS)) {
            setOLEDPower(false);
            screenOn = false;
        }

        //update screen to scrool if name is long
        static uint32_t lastScrollMs = 0;
        if (screenOn && titleScrolling && mp3State.currScreen == HOME_SCREEN &&
            millis() - lastScrollMs > 80) {
            lastScrollMs = millis();
            mp3State.dirty = true;
        }

        if (screenOn) drawScreen();
        pollNFC();
    }
}

// Core 1: Audio Decoding & Command Queue
void musicTask(void* pvParameters) {
    AudioCmd cmd; //declaired in playlists.h

    //loop
    while (true) {

        /*
        -&cmd: Memory addr of the local AudioCmd variable, FreeRTOS copies it from the
        queue into cmd and removes it from the queue.
        -0: do not stall or wait for another command, just return immidiantly
        -pdTRUE = command is successfully pulled from queue (pdFALSE when empty)
        */
        //while there are audio commands to execute
        while (xQueueReceive(audioCmdQueue, &cmd, 0) == pdTRUE) {
            switch (cmd.type) {
                case TOGGLE_PLAY_PAUSE:
                    playPause();
                    break;
                case NEXT:        
                    next(); 
                    break; 
                case PREV:        
                    prev(); 
                    break; 
                case SELECT_PLAYLIST:
                    //checks requeseted playlist index since this pulls from sdcard.cpp
                    if (cmd.value >= 0 && cmd.value < (int)allPlaylists.size()) {
                        callPlaylist(allPlaylists[cmd.value].songIds);
                    }
                    break;
                case SELECT_SONG:  
                    callSong(cmd.value); 
                    break;
                case SET_VOLUME:        
                    setVolume((uint8_t)cmd.value); 
                    break;
                case TOGGLE_SHUFFLE:    
                    setShuffle(cmd.value != 0); 
                    break;
                default: break;
            }
        }
        updateAudioLoop();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("start");

    //I2C
    Wire.begin(SDA_PIN, SCL_PIN);

    //OLED
    initOLED();
    Serial.println("OLED init");
    showMessage("Loading...");

    //SPI and microSD
    pinMode(CS_SD_PIN, OUTPUT);
    digitalWrite(CS_SD_PIN, HIGH);
    //SPI bus  
    SPI.begin(CLK_SD_PIN, DO_SD_PIN, DI_SD_PIN, CS_SD_PIN);
    Serial.println("SPI begin");
    //error if SD not in
    while (!SD.begin(CS_SD_PIN, SPI, 4000000)) {
        Serial.println("SD mount failed");
        showMessage("No SD card", "Insert card...");
        delay(1000);
    }
    Serial.println("SD init");

    //once SD is in, continue
    showMessage("Loading...", "Reading songs");

    //pull from NVM to start playing song
    scanSDCard(); //populates allSongs, allPlaylists, etc with file paths
    prefs.begin("mp3", false); //creates mp3 space in flash to save to
    //constrain check from Claude
    mp3State.volume  = constrain(prefs.getInt("vol", 7), 0, 21); //reads vol (defulats to 7 on 1st boot)
    mp3State.shuffle = prefs.getBool("shuf", false);
    String savedPlaylist = prefs.getString("pl", "ALL SONGS");

    //searches for savedPlaylist
    for (int i = 0; i < (int)allPlaylists.size(); i++) {
        if (allPlaylists[i].name.equalsIgnoreCase(savedPlaylist)) {
            bootPlaylistIdx = i;
            break;
        }
    }
    
    //set up UI from NVM
    mp3State.currPlaylistIdx = bootPlaylistIdx;
    mp3State.viewingPlaylistIdx = bootPlaylistIdx;
    //copies playlists's String name into mp3State.currentPlaylist
    snprintf(mp3State.currentPlaylist, sizeof(mp3State.currentPlaylist), "%s",
            allPlaylists[bootPlaylistIdx].name.c_str());

    //find saved song
    String savedSong = prefs.getString("song", "");
    int startId = -1;
    for (int id : allPlaylists[0].songIds) {
        char title[64];
        getSongTitle(id, title, sizeof(title));
        if (savedSong == title) {
            startId = id;
            break;
        }
    }

    //NFC reader
    initNFC();
    Serial.println("NFC init");

    //dac
    initDAC();
    setVolume(mp3State.volume);
    setShuffle(mp3State.shuffle);
    callPlaylist(allPlaylists[bootPlaylistIdx].songIds);
    if (startId >= 0) {
        callSong(startId);
    }
    Serial.println("DAC init");

    initButtons();
    Serial.println("Buttons init");

    //queues and tasks
    audioCmdQueue = xQueueCreate(10, sizeof(AudioCmd));
    xTaskCreatePinnedToCore(uiTask, "UITask", 8192, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(musicTask, "MusicTask", 8192, NULL, 2, NULL, 1);
}

void loop() {
}


