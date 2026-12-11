#pragma once
#include <Arduino.h>
#include <vector>

//sent to Audio Task (Core 1)
enum AudioCmdType {
    TOGGLE_PLAY_PAUSE,
    NEXT,
    PREV,
    SELECT_PLAYLIST,
    SELECT_SONG,
    SET_VOLUME,
    TOGGLE_SHUFFLE
};

struct AudioCmd {
    AudioCmdType type;
    int value; //different purpose for differnt commands
    //playlist index, song index, volume (0-21), shuffle (0/1)
};

extern QueueHandle_t audioCmdQueue;

extern std::vector<int> playlist; //initializes ArrayList (has .size, .clear, .push_back, etc.)
extern int currSongIdx;
extern int nextSongIdx; 

extern int prevSongs[20];
extern int prevSongsIdx; 
extern int prevSongLen;

extern volatile uint32_t elapsedSec;
extern volatile uint32_t totalSec;

void sendAudioCmd(AudioCmdType type, int value = -1);

//DAC functions
void initDAC();
void playSong();
void updateAudioLoop();
void playPause();
void setVolume(uint8_t volume);

//Logic functions
void setShuffle(bool shuffleState);
int setNextSong();
void callPlaylist(const std::vector<int>& newPlaylistId);
int callSong(int newSongId);
int next();
int prev();
void clear();




