//playlist logic and DAC firmware
#include <Arduino.h>
#include <vector>
#include <cstdlib>
#include "MP3PlayerState.h"
#include "pins.h"
#include "playlist.h"
#include <SD.h>
#include <Audio.h>
#include "sd_card.h"
#include "screens.h"

//libraries and sytax 
//https://cdn-learn.adafruit.com/downloads/pdf/adafruit-micro-sd-breakout-board-card-tutorial.pdf
//https://github.com/schreibfaul1/ESP32-audioI2S
//https://registry.platformio.org/libraries/esphome/ESP32-audioI2S
//https://docs.espressif.com/projects/arduino-esp32/en/latest/api/sd.html

std::vector<int> playlist; //initializes a C++ ArrayList (has .size, .clear, .push_back, and more)
int currSongIdx;
int nextSongIdx; 
int overrideSongId = -1;

int prevSongs[20];
int prevSongsIdx; 
int prevSongLen;

static bool doShuffle;

volatile uint32_t elapsedSec = 0;
volatile uint32_t totalSec = 0;

//holds MP3 decoder state, I2S DMA buffer, and vol
static Audio audio;

//talk with other core
void sendAudioCmd(AudioCmdType type, int value) {
    if (audioCmdQueue != nullptr) {
        AudioCmd cmd = {};   
        cmd.type = type;
        cmd.value = value;
        xQueueSend(audioCmdQueue, &cmd, 0);
    }
}

/////////////////DAC funcitons/////////////////
void initDAC() {
    audio.setPinout(BCLK_DAC_PIN, WSEL_DAC_PIN, DIN_DAC_PIN);
    audio.setVolume(7); //0-21
}

void playSong() {
    int songId = -1;

    //if user selected a specific song, play that
    if (overrideSongId >= 0) {
        songId = overrideSongId;
    } else {
        if (currSongIdx < 0 || currSongIdx >= (uint16_t)playlist.size()) {
            return;
        }
        songId = playlist[currSongIdx];
    }

    if (songId < 0 || songId >= (uint16_t)allSongs.size()) return;
    
    const char* path = allSongs[songId].c_str(); //turn path into str

    //Safety check from Gemini
    // quiries FAT32 filesystem on SD if file exists, returns bool
    if (SD.exists(path)) { 
        //Takes SD filesystem object and string (const char*) path starting with "/"
        audio.connecttoFS(SD, path);
        getSongTitle(songId, mp3State.currentSong, sizeof(mp3State.currentSong));
        mp3State.isPlaying = true;
        mp3State.dirty = true;
    } else {
        Serial.printf("Song not found: %s\n", path);
    }
}

void updateAudioLoop() {
    //reads a small block of compressed MP3, decodes them into PCM
    //audio frames, and pushes them to I2S DMA buffer
    audio.loop();

    static uint32_t lastSampleMs = 0;
    if (millis() - lastSampleMs >= 500) {
        lastSampleMs = millis();
        elapsedSec = audio.getAudioCurrentTime();
        totalSec = audio.getAudioFileDuration();
    }
}

void playPause() {
    //toggles bool in Audio
    if (playlist.empty() && overrideSongId < 0) return;
    audio.pauseResume();
    mp3State.isPlaying = audio.isRunning();
    mp3State.dirty = true;
}

void setVolume(uint8_t volume) {
    if (volume > 21) volume = 21; //no 0 check bc it's unsigned number
    audio.setVolume(volume);
}

//////////////////logic funtions////////////////
int setNextSong() {
    if (playlist.empty()) { 
        nextSongIdx = -1; 
        return -1; 
    }

    if (doShuffle) {
        nextSongIdx = rand() % playlist.size();
    } else {
        nextSongIdx = (currSongIdx + 1) % playlist.size();
    }
    return nextSongIdx;
}

void setShuffle(bool shuffleState) {
    doShuffle = shuffleState;
    setNextSong();
}

//set up new playlist if selected
void callPlaylist(const std::vector<int>& newPlaylist) { //& passes a ref, cost makes sures it's read only
    overrideSongId = -1;
    playlist = newPlaylist;
    currSongIdx = (playlist.empty()) ? -1 : 0; 
    prevSongsIdx = 0; 
    prevSongLen = 0;
    setNextSong();
    playSong();
    
}

//safety for taking out the SD card
void clear() {
    playlist.clear();
    currSongIdx = -1;
    prevSongsIdx = 0;
    prevSongLen = 0;
    setNextSong();
}

//set up new song if selected
int callSong(int songId) {
    if (songId < 0 || songId >= (int)allSongs.size()) return -1;
    overrideSongId = songId;
    playSong();
    return songId;
}

int next() {
    if (playlist.empty()) { 
        return -1; 
    }

    //if a one-off song was playing, resume the active playlist at nextSongIdx
    if (overrideSongId >= 0) {
        overrideSongId = -1;
        currSongIdx = nextSongIdx;
        setNextSong();
        playSong();
        return playlist[currSongIdx];
    }

    prevSongsIdx = (prevSongsIdx + 1) % 20; 
    prevSongs[prevSongsIdx] = currSongIdx;
    if (prevSongLen < 20) prevSongLen++;
    
    currSongIdx = nextSongIdx;
    setNextSong();
    
    playSong();
    return(playlist[currSongIdx]); 
}

int prev() {
    //restart one-off song or go to what was current song
    if (overrideSongId >= 0) {
        if (elapsedSec <= 3) {
            overrideSongId = -1;
            if (playlist.empty() || currSongIdx < 0) {
                return -1;
            }
            playSong();
            return playlist[currSongIdx];
        }
        playSong();
        return overrideSongId;
    }

    if (playlist.empty() || currSongIdx < 0) return -1;

    if (elapsedSec > 3 || prevSongLen == 0) {
        playSong();                       // restart current song
        return playlist[currSongIdx];
    }

    nextSongIdx = currSongIdx;

    currSongIdx = prevSongs[prevSongsIdx];
    prevSongsIdx = (prevSongsIdx - 1 + 20) % 20; //idea from Gemini to backwards wrap and avoid neg numbers
    prevSongLen--;
    playSong();

    return(playlist[currSongIdx]); //same here
}

/////////////////auto next///////////////////
//From Gemini
/*
void audio_eof_mp3(const char *info): Inside ESP32-audioI2S, 
this function prototype is marked with __attribute__((weak)). 
In C/C++, a weak symbol means "if the user defines a function 
with this exact name and parameter list anywhere in their project, 
call theirs; otherwise, do nothing." When audio.loop() hits the 
end-of-file (eof) of an MP3, it automatically invokes your function 
and passes the filename in info.
https://gcc.gnu.org/onlinedocs/gcc/Common-Function-Attributes.html
*/
// Weak callback triggered automatically by ESP32-audioI2S when a track finishes
void audio_eof_mp3(const char *info) {
    Serial.printf("Track ended: %s\n", info);
    next();
}




