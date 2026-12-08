#pragma once
#include <SDL_mixer.h>
#include <map>
#include <string>

class AudioManager {
public:
    static bool init(const std::string& folder);
    static void play(const std::string& name);
    static void clear();

private:
    static std::map<std::string, Mix_Chunk*> sounds_;
    static bool open_;
};
