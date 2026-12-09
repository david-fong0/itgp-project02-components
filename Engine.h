#pragma once
#include "GameObject.h"
#include "View.h"
#include <SDL.h>
#include <memory>
#include <string>
#include <vector>
#include <box2d/box2d.h>

class Engine {
public:
    static bool init(const char* title, int width, int height);
    static void run();
    static void shutdown();
    static SDL_Renderer* renderer();
    static int width(), height();
    static void add(std::unique_ptr<GameObject> object);
    static void queueAdd(std::unique_ptr<GameObject> object);
    static void queueRemoveLastSpawned();
    static std::vector<std::unique_ptr<GameObject>>& objects();
    static GameObject* player();
    static void setPlayer(GameObject* p);
    static void removeDeadObjects();
    static void resetObjects();
    static void spawnBoss();
    static bool bossSpawned();
    static void setBossSpawned(bool spawned);
    static void drawWorld();
    static void setMessage(std::string message);
    static float deltaTime();
    static int targetFPS();
    static void setTargetFPS(int fps);
    static const std::string& message();
    static View* view();
    static b2WorldId physicsWorld();
    static constexpr float pixelsPerMeter() { return 100.0f; }
private:
    static SDL_Window* window_;
    static SDL_Renderer* renderer_;
    static bool running_;
    static int width_, height_;
    static std::vector<std::unique_ptr<GameObject>> objects_;
    static std::vector<std::unique_ptr<GameObject>> pendingObjects_;
    static std::vector<GameObject*> spawnedObjects_;
static std::vector<GameObject*> pendingRemovals_;
    static GameObject* player_;
    static std::string message_;
    static float deltaTime_;
    static int targetFPS_;
    static View* view_;
    static b2WorldId physicsWorld_;
};
