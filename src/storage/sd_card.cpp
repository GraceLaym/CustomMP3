//SD card reader firmware and reading logic
#include "sd_card.h"
#include <SD.h>
#include <vector>

//Arduino SD library refrence
//https://github.com/espressif/arduino-esp32/tree/master/libraries/SD

std::vector<String> allSongs; //this is indexed to find the path for any given song
std::vector<Playlist> allPlaylists; //this is indexed to find a specific playlist

 
void scanSDCard() {
    allSongs.clear();
    allPlaylists.clear();

    //remember, ALL SONGS playlist always is idx 0
    Playlist allSongsPlaylist;
    allSongsPlaylist.name = "ALL SONGS";
    allPlaylists.push_back(allSongsPlaylist);
    
    //open SD card
    File root = SD.open("/");
    if (!root || !root.isDirectory()) {
        Serial.println("Failed to open root directory");
        return;
    }

    //scan through folder and get all subfolders (playlists)
    File folder = root.openNextFile(); //File datatype from SD.h library
    while (folder) {
        String folderName = folder.name();

        //check from Gemini to avoid any hidden system folders (starts with ".")
        if (folder.isDirectory() && !folderName.startsWith(".") && !folderName.equalsIgnoreCase("System Volume Information")) {
            Playlist playlist;
            playlist.name = folderName;

            //open scan through this folder and add it's songs to allSongs 
            String folderPath = "/" + folderName;
            File branch = SD.open(folderPath);
            if (!branch || !branch.isDirectory()) {
                Serial.println("Failed to open sub directory");
                folder.close();
                folder = root.openNextFile();
                continue;
            }

            File song = branch.openNextFile();
            while (song) {
                String songName = song.name();

                //check from Gemini to avoid files that are not songs
                String lowerName = songName;
                lowerName.toLowerCase();
                if (!song.isDirectory() && !songName.startsWith(".") && lowerName.endsWith(".mp3")) {
                    String songPath = folderPath + "/" + songName;
                    allSongs.push_back(songPath); 

                    int newSongId = (int)allSongs.size() - 1;
                    playlist.songIds.push_back(newSongId); //add index of song
                    allPlaylists[0].songIds.push_back(newSongId); //add to masterlist of songs
                }
                song.close();
                song = branch.openNextFile();
            }
            branch.close();

            //push the playlist once all songs are loaded
            allPlaylists.push_back(playlist);
        }
        folder.close(); //frees the internal RAM buffer allocated by the SD library to read all this

        //go to next playlist
        folder = root.openNextFile();
    }
    //"prevents file-handle exhaustion and RAM leaks when scanning SD cards with many MP3s"
    root.close();

}

void getSongTitle(int songId, char* outBuf, size_t bufSize) {
    if (songId < 0 || songId >= (int)allSongs.size()) {
        snprintf(outBuf, bufSize, "Unknown");
        return;
    }

    const String& path = allSongs[songId];
    //get posistion of slash and dot so we can grab only the text in between
    int slash = path.lastIndexOf('/');
    int dot = path.lastIndexOf('.');
    String title = path.substring(slash + 1, dot);
    //copies string into outBuff and adds a '\0' at end (so ong names dont overflow)
    snprintf(outBuf, bufSize, "%s", title.c_str()); 
}