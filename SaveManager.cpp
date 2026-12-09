#include "SaveManager.h"
#include "AudioManager.h"
#include "ComponentFactory.h"
#include "Components.h"
#include "Engine.h"
#include <yaml-cpp/yaml.h>
#include <fstream>
#include <iostream>

bool SaveManager::save(const std::string& path) {
    // Don't overwrite a good save after the player has died.
    auto* player = Engine::player();
    if (!player || !player->get<CombatComponent>()->alive()) return false;

    YAML::Node root;
    for (auto& object : Engine::objects()) {
        auto* body = object->get<BodyComponent>();
        auto* combat = object->get<CombatComponent>();
        if (object->id.empty() || !body || !combat || !combat->alive()) continue;

        YAML::Node entry;
        entry["x"] = body->x;
        entry["y"] = body->y;
        entry["health"] = combat->health;
        root["objects"][object->id] = entry;
    }

    root["bossSpawned"] = Engine::bossSpawned();

    std::ofstream file(path);
    file << root;
    return file.good();
}

void SaveManager::restart(const std::string& levelPath) {
    ComponentFactory factory;
    auto objects = factory.load(levelPath);   // load first, then replace

    Engine::resetObjects();
    for (auto& object : objects) {
        if (auto* combat = object->get<CombatComponent>(); combat && combat->player)
            Engine::setPlayer(object.get());
        Engine::add(std::move(object));
    }
    Engine::setMessage("Defeat the creatures to clear the route.");
    AudioManager::playMusic("assets/Buried Treasure.mp3");
}

bool SaveManager::load(const std::string& levelPath, const std::string& savePath) {
    try {
        const YAML::Node file = YAML::LoadFile(savePath);
        const YAML::Node saved = file["objects"];
        if (!saved) return false;

        restart(levelPath);   // fresh level, then apply the saved values

        if (saved["boss"]) Engine::spawnBoss();
        else Engine::setBossSpawned(file["bossSpawned"].as<bool>(false));

        for (auto& object : Engine::objects()) {
            auto* body = object->get<BodyComponent>();
            auto* combat = object->get<CombatComponent>();
            if (!body || !combat) continue;

            const YAML::Node entry = saved[object->id];
            if (!entry) {            // not in the save, so it was already defeated
                combat->health = 0;
                continue;
            }
            combat->health = entry["health"].as<int>();

            const float scale = Engine::pixelsPerMeter();
            b2Vec2 position = {
                (entry["x"].as<float>() + body->w / 2.0f) / scale,
                (entry["y"].as<float>() + body->h / 2.0f) / scale
            };
            b2Body_SetTransform(body->bodyId, position, b2Rot_identity);
            body->update();
        }
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Could not load save: " << e.what() << '\n';
        return false;
    }
}
