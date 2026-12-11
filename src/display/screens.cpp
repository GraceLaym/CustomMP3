//logic for drawing current screen, includes the main state machine for the mp3 player
#include <Arduino.h>
#include <stdio.h>
#include "MP3PlayerState.h"
#include "oled.h"
#include "screens.h"
#include "sd_card.h"
#include "playlist.h"

/*
Code reference:
https://github.com/olikraus/u8g2/wiki/u8g2reference
https://github.com/olikraus/u8g2/wiki/setup_tutorial
https://github.com/olikraus/u8g2/wiki/fntlistall
*/

extern MP3State mp3State;
//get screen from oled.cpp
extern U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled;

//UI consts
const int maxRows = 4; 
const int rowHeight = 12;  
const int startY = 14; 
const int totHeight = maxRows * rowHeight;

//scrolling var
bool titleScrolling = false;



//had help from Gemini AI to get font, size, and spacing correct for all drawing commands
//shared base for all Screens
static void drawTopBar(const char* title) {
    char volBuf[12];
    snprintf(volBuf, sizeof(volBuf), "Vol:%d", mp3State.volume);
    oled.setFont(u8g2_font_6x10_tr);
    int volX = 126 - oled.getStrWidth(volBuf);
    oled.drawStr(volX, 10, volBuf);

    //trims title so long playlist names don't collide with volume (~36px wide)
    char safeTitle[16];
    snprintf(safeTitle, sizeof(safeTitle), "%.14s", title ? title : "");

    oled.drawStr(2, 10, safeTitle);
    oled.drawHLine(0, 12, 128);
}

//help from Claude for spacing and scroll bar logic
//shared base for Playlists Screen and Songs Screen
static void drawList(const char* title, const std::vector<String>& items) {
    drawTopBar(title);

    int itemCount = (int)items.size();

    if (itemCount <= 0) return; //just show the top bar if empty playlist

    int selIdx = constrain(mp3State.menuIdx, 0, itemCount - 1); 
    int scrollOffset = 0; //item in top row of the screen
    if (selIdx >= maxRows) {
        //bottom row idx = scrollOffset + (maxRows - 1), so selIdx - that is the offset
        scrollOffset = selIdx - maxRows + 1; 
    }

    //e.g. if there are less than 4 (scrollOffset should = 0, but is there for safety)
    int visibleRows = min(itemCount - scrollOffset, maxRows);

    bool showScrollBar = (itemCount > maxRows); 
    int rowWidth = showScrollBar ? 124 : 128;

    oled.setFont(u8g2_font_6x10_tr);

    //print the rows
    for(int i = 0; i < visibleRows; i++) {
        int itemIdx = scrollOffset + i;
        int yTop = startY + (i * rowHeight);

        //highlight the selected index
        if (itemIdx == selIdx) {
            oled.setDrawColor(1);
            oled.drawBox(0, yTop, rowWidth, rowHeight);
            oled.setDrawColor(0);
            //down shift of 9 centers the 7 pixel test in the 12 pixel box
            //.c_str() returns a const char* pointer to the internal character array stored inside 
            //that String object without copying any memory (.drawStr needs pointer, not a String)
            oled.drawStr(4, yTop + 9, items[itemIdx].c_str()); 
            oled.setDrawColor(1);   
        } else {
            oled.drawStr(4, yTop + 9, items[itemIdx].c_str());
        }
        
        if (showScrollBar) {
            int thumbHight = max(6, (totHeight * maxRows) / itemCount);
            int maxScroll = itemCount - maxRows;
            int thumbY = startY + ((totHeight - thumbHight) * scrollOffset) / maxScroll;
            oled.drawBox(126, thumbY, 2, thumbHight);
        }
    }
}

//help from Claude for spacing and timing logic
static void scrollTitle(const char* text, int x, int baselineY) {
    const int areaWidth = 128 - x;
    const int speed = 25;              //pixels per second
    const uint32_t pause = 1500;       //hold still at the start and at the end

    static char lastText[64] = "";
    static uint32_t startTime = 0;

    //checks if new song name
    if (strcmp(lastText, text) != 0) {
        //copy new title to lastText
        snprintf(lastText, sizeof(lastText), "%s", text);
        startTime = millis(); //restart time so scroll starts at start of title
    }

    //if short name, dont scroll, just draw
    int textWidth = oled.getStrWidth(text);
    if (textWidth <= areaWidth) {
        titleScrolling = false;
        oled.drawStr(x, baselineY, text);
        return;
    }

    titleScrolling = true;
    int maxOffset = textWidth - areaWidth; //how far to scroll
    uint32_t scrollTime = maxOffset * 1000UL / speed; //time to scroll (pixels to ms)
    uint32_t cycle = pause + scrollTime + pause; //start pause + slide + end pause
    uint32_t currScrollTime = (millis() - startTime) % cycle;

    int offset = 0;
    if (currScrollTime > pause) {
        offset = (currScrollTime - pause) * speed / 1000;
        if (offset > maxOffset) offset = maxOffset; //sit at end during end pause
    }

    //keeps it off the play icon
    oled.setClipWindow(x, 0, 127, 63);          
    oled.drawStr(x - offset, baselineY, text);
    oled.setMaxClipWindow();
}

//used Gemini to get spacing correct
void drawHomeScreen() {
    drawTopBar(mp3State.currentPlaylist);

    //play/pause icon
    if (!mp3State.isPlaying) {
        oled.drawTriangle(4, 28, 4, 42, 15, 35);
    } else {
        oled.drawBox(4, 28, 4, 14);
        oled.drawBox(11, 28, 4, 14);
    }

    //song title
    oled.setFont(u8g2_font_7x13B_tr);
    scrollTitle(mp3State.currentSong, 21, 40);


    //helped by Claude for logic and syntax

    //elapsed / total time
    //from playlist.cpp
    uint32_t currSongTime = elapsedSec;
    uint32_t totSongTime  = totalSec;

    unsigned int currMins = currSongTime / 60;
    unsigned int currSecs = currSongTime % 60;
    
    //format to M:SS (add leading 0 if seconds < 10)
    char timeBuf[24];
    //check if song length is known
    if (totSongTime > 0) {
        unsigned int totMins = totSongTime / 60;
        unsigned int totSecs = totSongTime % 60;
        //builds formatted string and stores it in char array timeBuf
        //char array, size of array, string
        snprintf(timeBuf, sizeof(timeBuf), "%u:%02u / %u:%02u", currMins, currSecs, totMins, totSecs);
    } else {
        snprintf(timeBuf, sizeof(timeBuf), "%u:%02u", currMins, currSecs);
    }
    oled.setFont(u8g2_font_6x10_tr);
    oled.drawStr(2, 54, timeBuf);

    //progress bar at bottom
    oled.drawFrame(2, 57, 124, 6);
    if (totSongTime > 0) {
        int w = (int)min((uint32_t)122, (currSongTime * 122) / totSongTime);
        if (w > 0) oled.drawBox(3, 58, w, 4);
    }

}

static void drawMenuScreen() {
    std::vector<String> menuItems = {
        "Current Playlist",                                  //0
        "All Playlists",                                     //1
        mp3State.shuffle ? "Shuffle: ON" : "Shuffle: OFF"    //2
    };
    drawList("MENU", menuItems);
}

static void drawPlaylistsScreen() {
    if (allPlaylists.empty()) {
        drawTopBar("PLAYLISTS");
        return;
    }

    std::vector<String> playlistNames;
    //create list of names and send it
    for (int i = 0; i < (int)allPlaylists.size(); i++) {
        playlistNames.push_back(allPlaylists[i].name);
    }

    drawList("PLAYLISTS", playlistNames);
}

static void drawSonglistScreen() {
    if (allPlaylists.empty() || mp3State.viewingPlaylistIdx < 0 || (mp3State.viewingPlaylistIdx >= static_cast<int>(allPlaylists.size()))) {
        drawTopBar("SONGS");
        return;
    }

    std::vector<String> songNames;
    songNames.push_back("PLAY PLAYLIST");

    //got row buffer idea from Gemini AI, only the fisrt 32 chars since oled deosnt diplay much anyway
    char rowBuffer[32];

    for (int id : allPlaylists[mp3State.viewingPlaylistIdx].songIds) {
        getSongTitle(id, rowBuffer, sizeof(rowBuffer));
        songNames.push_back(rowBuffer);
    }
    drawList("SONGS", songNames);
}

void drawScreen() {
    if (!mp3State.dirty) return; 
    mp3State.dirty = false;

    /* 
    According to Google Gemini "Because your constructor ends in _F_, U8g2 keeps a 
    Full 128×64 pixel copy (1,024 bytes) inside your ESP32-S3's RAM instead of 
    sending every single pixel over I2C one by one as you draw..." 
    essentially, use .clear buffer to wipe 1024 byte copy, write to the screen, then
    send it all with .sendBuffer
    */

    oled.clearBuffer();
    oled.setDrawColor(1); 

    switch (mp3State.currScreen) {
        case HOME_SCREEN:
            drawHomeScreen();
            break;
        
        case MENU_SCREEN:
            drawMenuScreen();
            break;

        case PLAYLISTS_SCREEN:
            drawPlaylistsScreen();
            break;

        case SONGLIST_SCREEN:
            drawSonglistScreen();
            break;
    }

    oled.sendBuffer();

}


//state machine
void menuLogic(ButtonEvent btn) {
    if (btn == NO_INPT) {
        return;
    }

    static bool prevStateMenu = false; //bool to know if SONG_SCREEN was called by menu or playlist
    
    switch (mp3State.currScreen) {
        case HOME_SCREEN: 
            switch (btn) {
                case UP_INPT:
                    mp3State.volume = min(mp3State.volume + 1, 21);
                    sendAudioCmd(SET_VOLUME, mp3State.volume);
                    break;

                case DOWN_INPT:
                    mp3State.volume = max(mp3State.volume - 1, 0);
                    sendAudioCmd(SET_VOLUME, mp3State.volume);
                    break;

                case LEFT_INPT:
                    sendAudioCmd(PREV);
                    break;

                case RIGHT_INPT:
                    sendAudioCmd(NEXT);
                    break;

                case ENTER_INPT:
                    sendAudioCmd(TOGGLE_PLAY_PAUSE);
                    break;

                case BACK_INPT:
                    mp3State.currScreen = MENU_SCREEN;
                    mp3State.menuIdx = 0;
                    break;

                default:
                    break;
                }
            break;
            
        case MENU_SCREEN:
            switch (btn) {
                case UP_INPT:
                    mp3State.menuIdx = max(0, mp3State.menuIdx - 1);
                    break;

                case DOWN_INPT:
                    mp3State.menuIdx = min(2, mp3State.menuIdx + 1); 
                    break;

                case ENTER_INPT:
                    if (mp3State.menuIdx == 0) { //current playlist songs
                        mp3State.viewingPlaylistIdx = mp3State.currPlaylistIdx;
                        prevStateMenu = true; 
                        mp3State.currScreen = SONGLIST_SCREEN;
                        mp3State.menuIdx = 0;
                    } else if (mp3State.menuIdx == 1) {
                        mp3State.currScreen = PLAYLISTS_SCREEN;
                        mp3State.menuIdx = 0;
                    } else if (mp3State.menuIdx == 2) {
                        mp3State.shuffle = (mp3State.shuffle) ? false : true; 
                        sendAudioCmd(TOGGLE_SHUFFLE, mp3State.shuffle ? 1 : 0);
                    }
                    break;
                    

                case BACK_INPT:
                    mp3State.currScreen = HOME_SCREEN;
                    mp3State.menuIdx = 0;
                    break;

                default:
                    break;
            }
            break;

        case PLAYLISTS_SCREEN:
            switch (btn) {
                case UP_INPT:
                    mp3State.menuIdx = max(0, mp3State.menuIdx - 1);
                    break;

                case DOWN_INPT:
                    mp3State.menuIdx = min((int)allPlaylists.size() - 1, mp3State.menuIdx + 1);
                    break;

                case ENTER_INPT:
                    if (allPlaylists.empty()) break;
                    mp3State.viewingPlaylistIdx = mp3State.menuIdx;
                    prevStateMenu = false;
                    mp3State.currScreen = SONGLIST_SCREEN;
                    mp3State.menuIdx = 0;
                    break;

                case BACK_INPT:
                    mp3State.viewingPlaylistIdx = mp3State.menuIdx;
                    mp3State.currScreen = MENU_SCREEN;
                    mp3State.menuIdx = 0;
                    break;

                default:
                    break;
                }
            break;

        case SONGLIST_SCREEN:
            //if the playlist is empty/out of bounds, dont do anything with the button press
            if (allPlaylists.empty() || mp3State.viewingPlaylistIdx < 0 || mp3State.viewingPlaylistIdx >= (int)allPlaylists.size()) {
                if (btn == BACK_INPT) {
                    mp3State.currScreen = (prevStateMenu) ? MENU_SCREEN : PLAYLISTS_SCREEN;
                    mp3State.menuIdx = 0;
                }
                break;
            }

            switch (btn) {
                case UP_INPT:
                    mp3State.menuIdx = max(0, mp3State.menuIdx - 1);
                    break;

                case DOWN_INPT: {
                    int songCount = (int)allPlaylists[mp3State.viewingPlaylistIdx].songIds.size();
                    mp3State.menuIdx = min(songCount, mp3State.menuIdx + 1);
                    break;
                }

                case ENTER_INPT: {
                    //first entry on every playlist screen is always a row that says
                    //PLAY PLAYLIST and hitting it starts playing that playlist
                    if (mp3State.menuIdx == 0) {
                        mp3State.currPlaylistIdx = mp3State.viewingPlaylistIdx;
                        strncpy(mp3State.currentPlaylist, allPlaylists[mp3State.currPlaylistIdx].name.c_str(), sizeof(mp3State.currentPlaylist) - 1);
                        mp3State.currentPlaylist[sizeof(mp3State.currentPlaylist) - 1] = '\0';    
                        
                        sendAudioCmd(SELECT_PLAYLIST, mp3State.currPlaylistIdx);//start playlist
                        mp3State.isPlaying = true;
                        mp3State.currScreen = HOME_SCREEN;
                        mp3State.menuIdx = 0;

                    } else {
                        int songId = allPlaylists[mp3State.viewingPlaylistIdx].songIds[mp3State.menuIdx - 1];
                        getSongTitle(songId, mp3State.currentSong, sizeof(mp3State.currentSong));
                        //start this specific song (don't swap to that playlist though)
                        sendAudioCmd(SELECT_SONG, songId);
                        mp3State.isPlaying = true;
                        mp3State.currScreen = HOME_SCREEN;
                        mp3State.menuIdx = 0;
                    }
                    break;
                }

                case BACK_INPT:
                    mp3State.currScreen = (prevStateMenu) ? MENU_SCREEN : PLAYLISTS_SCREEN;
                    mp3State.menuIdx = 0;
                    break;

                default:
                    break;
                }
            break;

        default:
            break;
    }
    mp3State.dirty = 1;
}




