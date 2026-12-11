#pragma once
#include <Arduino.h>
#include <vector>

struct Playlist {
    String name;
    std::vector<int> songIds;
};

extern std::vector<String> allSongs;
extern std::vector<Playlist> allPlaylists;

void scanSDCard();

void getSongTitle(int songId, char* outBuf, size_t bufSize);