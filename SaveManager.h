#pragma once
#include <string>

class SaveManager {
public:
    static bool save(const std::string& path);
    static bool load(const std::string& levelPath, const std::string& savePath);
    static void restart(const std::string& levelPath);
};
