//nfc reader polling and tag matching logic
#include <Arduino.h>
#include <Adafruit_PN532.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include "MP3PlayerState.h"
#include "oled.h"
#include "nfc.h"
#include "pins.h"
#include "screens.h"
#include "sd_card.h"
#include "playlist.h"

//3rd party library used to interface with NFC reader
//source: https://github.com/adafruit/Adafruit-PN532


extern MP3State mp3State;

//keep pointer null until Wire.begin() runs inside initNFC()
static Adafruit_PN532* nfc = nullptr;

//uid formatting from Gemini
struct NfcTagMap {
    const char* uid;          //uppercase and colon-separated hex ("04:A2:3B:91")
    const char* playlistName; //must match folder name on SD card exactly
};

//all tags
static const NfcTagMap tagTable[] = {
    { "04:E3:15:3D:C8:2A:81", "Super Mario Land" },
    { "04:97:BF:38:C9:2A:81", "GAAC" },
    { "04:4A:46:0E:CC:2A:81", "My Music"},
    { "04:B8:AD:3E:C8:2A:81", "Pokemon R&B"}
};

static const int tagTableSize = sizeof(tagTable) / sizeof(tagTable[0]);

static String lastUid = "";
static unsigned long lastScanMs = 0;

void initNFC() {
    //-1 = no IRQ or RESET pin connected, &Wire = addr of shared I2C 
    nfc = new Adafruit_PN532(-1, -1, &Wire);
    nfc->begin();

    //check if reader is connected and responding
    uint32_t versiondata = nfc->getFirmwareVersion();
    if (!versiondata) {
        Serial.println("ERROR: PN532 not found!");
        delete nfc;
        nfc = nullptr;
        return;
    }

    //from Gemini
    Serial.printf("Found chip PN5%02X, Firmware %d.%d\n",
                  (versiondata >> 24) & 0xFF,
                  (versiondata >> 16) & 0xFF,
                  (versiondata >> 8) & 0xFF);

    nfc->SAMConfig();
    Serial.println("NFC ready—waiting for tag...");
}

void pollNFC() {
    if (!nfc) return;

    static unsigned long lastPollTime = 0;
    unsigned long currPollTime = millis();
    if (currPollTime - lastPollTime < 200) {
        return;
    }
    lastPollTime = currPollTime;

    uint8_t uid[7] = {0};
    uint8_t uidLength = 0;

    //returns true if tag detected
    //radio protocol, uid, memory addr of uidlen, timeout 
    //increased to 50ms timout so 7-byte UID tags enough time to finish sending
    if (!nfc->readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 50)) {
        return;
    }

    // Format UID as "XX:XX:XX:XX" (from Gemini)
    char uidStr[24] = {0};
    size_t offset = 0;
    for (uint8_t i = 0; i < uidLength && offset < sizeof(uidStr) - 3; i++) {
        offset += snprintf(uidStr + offset, sizeof(uidStr) - offset,
                           (i == 0) ? "%02X" : ":%02X", uid[i]);
    }

    unsigned long now = millis();
    //ignore repeated reads of same tag within 1500ms 
    if (lastUid == uidStr && (now - lastScanMs) < 1500) {
        return;
    }
    lastUid = uidStr;
    lastScanMs = now;

    Serial.printf("Scanned Tag UID: %s\n", uidStr);

    //search for tag
    for (int i = 0; i < tagTableSize; i++) {
        if (strcmp(uidStr, tagTable[i].uid) == 0) {
            //search for playlist
            for (int j = 0; j < (int)allPlaylists.size(); j++) {
                if (allPlaylists[j].name.equalsIgnoreCase(tagTable[i].playlistName)) {
                    mp3State.currPlaylistIdx = j;
                    //copies String into char array currentPlaylist in mp3State
                    snprintf(mp3State.currentPlaylist, sizeof(mp3State.currentPlaylist), "%s",
                             allPlaylists[j].name.c_str());

                    //call this playlist and start playing 1st song
                    sendAudioCmd(SELECT_PLAYLIST, j);
                    mp3State.isPlaying = true;
                    mp3State.currScreen = HOME_SCREEN;
                    mp3State.menuIdx = 0;
                    mp3State.dirty = true;
                    Serial.printf("Loaded playlist: %s\n", allPlaylists[j].name.c_str());
                    return;
                }
            }
            Serial.printf("Tag matched '%s', but folder was not found on SD!\n", tagTable[i].playlistName);
            return;
        }
    }
    Serial.println("Unmapped tag—add this UID to tagTable[] in nfc.cpp");
}

