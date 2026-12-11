#pragma once
#include <Arduino.h>

enum ScreenState {
    HOME_SCREEN,
    MENU_SCREEN,
    PLAYLISTS_SCREEN,
    SONGLIST_SCREEN
};

//main shared state for the project
struct MP3State {
    ScreenState currScreen = HOME_SCREEN;
    int menuIdx = 0;
    bool dirty = true;
    bool isPlaying = false;
    bool shuffle = false;
    int volume = 7;

    int viewingPlaylistIdx = 0;
    int currPlaylistIdx = 0;

    char currentSong[64] = "No Track";
    char currentPlaylist[32] = "ALL SONGS";
};

extern MP3State mp3State;