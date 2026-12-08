#include "AudioManager.h"
#include <SDL.h>
#include <filesystem>
#include <iostream>

std::map<std::string, Mix_Chunk*> AudioManager::sounds_;
bool AudioManager::open_ = false;

bool AudioManager::init(const std::string& folder) {
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) != 0) {
        std::cerr << "Audio unavailable: " << Mix_GetError() << '\n';
        return false;
    }
    open_ = true;

    if (!std::filesystem::exists(folder)) {
        std::cerr << "Sound folder not found: " << folder << '\n';
        return false;
    }

    // Each .wav is stored by its filename, like AssetManager does for images.
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() != ".wav") continue;

        Mix_Chunk* sound = Mix_LoadWAV(entry.path().string().c_str());
        if (sound) {
            sounds_[entry.path().stem().string()] = sound;
        } else {
            std::cerr << "Failed to load sound: " << Mix_GetError() << '\n';
        }
    }
    return true;
}

void AudioManager::play(const std::string& name) {
    auto it = sounds_.find(name);
    if (it != sounds_.end()) {
        Mix_PlayChannel(-1, it->second, 0);   // -1 = any free channel, 0 = no repeat
    }
}

void AudioManager::clear() {
    for (auto& sound : sounds_) Mix_FreeChunk(sound.second);
    sounds_.clear();
    if (open_) Mix_CloseAudio();
    open_ = false;
}
