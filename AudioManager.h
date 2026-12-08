#pragma once
#include <SDL_mixer.h>
#include <map>
#include <string>

class AudioManager {
public:
    static bool init(const std::string& folder);
    static void play(const std::string& name);
    static void playMusic(const std::string& path);
    static void stopMusic();
    static void clear();

private:
    static std::map<std::string, Mix_Chunk*> sounds_;
    static Mix_Music* music_;
    static bool open_;
};
