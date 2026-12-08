#include "Engine.h"
#include "Input.h"
#include "Components.h"
#include "AssetManager.h"
#include "AudioManager.h"
#include "SaveManager.h"
#include <algorithm>
#include <cmath>

SDL_Window* Engine::window_=nullptr;
SDL_Renderer* Engine::renderer_=nullptr;
bool Engine::running_=false;
int Engine::width_=960, Engine::height_=540;
std::vector<std::unique_ptr<GameObject>> Engine::objects_;
std::vector<std::unique_ptr<GameObject>> Engine::pendingObjects_;
std::vector<GameObject*> Engine::spawnedObjects_;
std::vector<GameObject*> Engine::pendingRemovals_;
GameObject* Engine::player_=nullptr;
std::string Engine::message_="Defeat the time-touched creatures to clear the beach route.";
float Engine::deltaTime_=0.016f;
int Engine::targetFPS_ = 60;
View* Engine::view_ = nullptr;
b2WorldId Engine::physicsWorld_ = b2_nullWorldId;

bool Engine::init(const char* title, int w, int h) {
    delete view_;
    view_ = nullptr;
    width_=w; height_=h;
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS) != 0) return false;
    window_=SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_SHOWN);
    if (!window_) return false;
    renderer_=SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer_) renderer_=SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer_) return false;
    b2WorldDef worldDef = b2DefaultWorldDef();
    worldDef.gravity = {0.0f, 12.5f};
    physicsWorld_ = b2CreateWorld(&worldDef);
    const float scale = pixelsPerMeter();

    auto createPlatform = [scale](float x, float y, float width, float height) {
        b2BodyDef bodyDef = b2DefaultBodyDef();
        bodyDef.type = b2_staticBody;
        bodyDef.position = {
            (x + width / 2.0f) / scale,
            (y + height / 2.0f) / scale
        };

        b2BodyId body = b2CreateBody(physicsWorld_, &bodyDef);

        b2ShapeDef shapeDef = b2DefaultShapeDef();
        shapeDef.material.friction = 0.6f;

        b2Polygon box = b2MakeBox(
            width / (2.0f * scale),
            height / (2.0f * scale)
        );

        b2CreatePolygonShape(body, &shapeDef, &box);
    };

    createPlatform(0, 470, static_cast<float>(width_), 30);
    createPlatform(210, 370, 155, 20);
    createPlatform(475, 315, 145, 20);
    createPlatform(700, 390, 150, 20);
    createPlatform(-30, -500, 30, 1000);
    createPlatform(width_, -500, 30, 1000);
    AssetManager::loadAssets(renderer_, "assets");
    AudioManager::init("assets/sounds");
    AudioManager::playMusic("assets/Timekeeper.mp3");
    view_ = new View(w, h);
    running_=true; 
    return true;
}
SDL_Renderer* Engine::renderer(){return renderer_;}
int Engine::width(){return width_;}
int Engine::height(){return height_;}
void Engine::add(std::unique_ptr<GameObject> o){objects_.push_back(std::move(o));}
void Engine::queueAdd(std::unique_ptr<GameObject> object) {
    spawnedObjects_.push_back(object.get());
    pendingObjects_.push_back(std::move(object));
}
void Engine::queueRemoveLastSpawned() {
    if (!spawnedObjects_.empty()) {
        GameObject* object = spawnedObjects_.back();
        spawnedObjects_.pop_back();
        pendingRemovals_.push_back(object);
    }
}
std::vector<std::unique_ptr<GameObject>>& Engine::objects(){return objects_;}
GameObject* Engine::player(){return player_;}
void Engine::setPlayer(GameObject* p){player_=p;}
void Engine::setMessage(std::string m){message_=std::move(m); if(window_) SDL_SetWindowTitle(window_,message_.c_str());}
const std::string& Engine::message(){return message_;}
float Engine::deltaTime(){return deltaTime_;}
int Engine::targetFPS(){return targetFPS_;}
void Engine::setTargetFPS(int fps){
    if (fps > 0) {
        targetFPS_ = fps;
    }
}
View* Engine::view(){return view_;}
b2WorldId Engine::physicsWorld(){return physicsWorld_;}

void Engine::drawWorld() {
    auto* r=renderer_;
    SDL_SetRenderDrawColor(r, 15, 25, 48, 255); SDL_RenderClear(r);
    // distant sky and ruins
    SDL_Rect moon{760,65,70,70}; SDL_SetRenderDrawColor(r,220,220,190,255); SDL_RenderFillRect(r,&moon);
    SDL_SetRenderDrawColor(r,27,43,67,255);
    for(int i=0;i<9;i++){
        SDL_Rect ruin = view_
            ? view_->worldToScreen(
                i*125-25,
                245-(i%3)*24,
                78,
                170+(i%3)*24
                )
            : SDL_Rect{i*125-25, 245-(i%3)*24, 78, 170+(i%3)*24};

        SDL_RenderFillRect(r,&ruin);
    }
    SDL_SetRenderDrawColor(r,49,65,79,255);
    SDL_Rect ground = view_
        ? view_->worldToScreen(0,470,width_,70)
        : SDL_Rect{0,470,width_,70};
    SDL_RenderFillRect(r,&ground);
    SDL_SetRenderDrawColor(r,105,118,104,255);
    for(int i=0;i<width_;i+=48){
    SDL_Rect stone = view_
        ? view_->worldToScreen(i,470,44,5)
        : SDL_Rect{i,470,44,5};
    SDL_RenderFillRect(r,&stone);
    }
    // platforms
    SDL_SetRenderDrawColor(r,75,86,93,255);
    SDL_Rect p1 = view_ ? view_->worldToScreen(210,370,155,18) : SDL_Rect{210,370,155,18};
    SDL_Rect p2 = view_ ? view_->worldToScreen(475,315,145,18) : SDL_Rect{475,315,145,18};
    SDL_Rect p3 = view_ ? view_->worldToScreen(700,390,150,18) : SDL_Rect{700,390,150,18};
    SDL_RenderFillRect(r,&p1); 
    SDL_RenderFillRect(r,&p2); 
    SDL_RenderFillRect(r,&p3);
    for(auto& o:objects_) o->draw();
    // basic HUD drawn with bars (no font dependency)
    if(player_) if(auto* c=player_->get<CombatComponent>()){
        SDL_Rect panel{18,18,132,18}; SDL_SetRenderDrawColor(r,20,20,28,230); SDL_RenderFillRect(r,&panel);
        SDL_Rect hp{22,22,std::max(0,c->health)*40,10}; SDL_SetRenderDrawColor(r,205,75,83,255); SDL_RenderFillRect(r,&hp);
    }
    SDL_Rect instruction{18,50,290,5}; SDL_SetRenderDrawColor(r,170,184,192,255); SDL_RenderFillRect(r,&instruction);
    SDL_RenderPresent(r);
}
void Engine::resetObjects(){
    objects_.clear();
    pendingObjects_.clear();
    spawnedObjects_.clear();
    pendingRemovals_.clear();
    player_=nullptr;
}
void Engine::removeDeadObjects(){
    const auto before=objects_.size();
    objects_.erase(std::remove_if(objects_.begin(),objects_.end(),[](const auto& o){
        auto* c=o->template get<CombatComponent>(); return c && !c->alive() && !c->player;
    }),objects_.end());
    bool anyEnemy=false;
    for(const auto& o:objects_) {
        auto* c=o->get<CombatComponent>();
        if(c && !c->player && c->alive()) { anyEnemy=true; break; }
    }
    if(!anyEnemy && objects_.size()<before) AudioManager::play("win");
    if(!anyEnemy) setMessage("Area clear! You defeated the time creatures!");
}
void Engine::run(){
    Uint64 last=SDL_GetPerformanceCounter();
    while(running_){
        Uint64 frameStart = SDL_GetPerformanceCounter();
        SDL_Event e; while(SDL_PollEvent(&e)){ if(e.type==SDL_QUIT) running_=false; Input::processEvent(e); }
        if(Input::pressed(SDL_SCANCODE_ESCAPE)) running_=false;
        if(Input::pressed(SDL_SCANCODE_F5)) SaveManager::save("savegame.yaml");
        if(Input::pressed(SDL_SCANCODE_F9)) SaveManager::load("assets/level1.yaml","savegame.yaml");
        if(Input::pressed(SDL_SCANCODE_R)) SaveManager::restart("assets/level1.yaml");
        float dt = std::min(
            0.1f,
            float(frameStart - last) / SDL_GetPerformanceFrequency()
        );
        last = frameStart;
        deltaTime_ = dt;
        for(auto& o:objects_) o->update();
        if (b2World_IsValid(physicsWorld_)) {
            b2World_Step(physicsWorld_, dt, 4);
        }
        for (auto& o : objects_) {
            if (auto* body = o->get<BodyComponent>()) {
                body->update();
            }
        }
        for (auto& object : pendingObjects_) {
            objects_.push_back(std::move(object));
        }
        for (GameObject* object : pendingRemovals_) {
            auto it = std::find_if(
                objects_.begin(),
                objects_.end(),
                [object](const std::unique_ptr<GameObject>& current) {
                    return current.get() == object;
                }
            );

            if (it != objects_.end()) {
                objects_.erase(it);
            }
        }
        pendingRemovals_.clear();
        pendingObjects_.clear();
        if (player_ && view_) {
            if (auto* body = player_->get<BodyComponent>()) {
                view_->follow(
                    body->x + body->w / 2.0f,
                    body->y + body->h / 2.0f
                );
            }
        }
        removeDeadObjects();
        drawWorld();

        // Limit the frame rate if processing finishes early.
        Uint64 frameEnd = SDL_GetPerformanceCounter();
        Uint64 elapsed = frameEnd - frameStart;
        Uint64 targetTicks = SDL_GetPerformanceFrequency() / targetFPS_;

        if (elapsed < targetTicks) {
            Uint32 delayMs = static_cast<Uint32>(
                (targetTicks - elapsed) * 1000 /
                SDL_GetPerformanceFrequency()
            );

            if (delayMs > 0) {
                SDL_Delay(delayMs);
            }
        }

        Input::endFrame();
    }
}
void Engine::shutdown(){
    objects_.clear();
    player_ = nullptr;
    if (b2World_IsValid(physicsWorld_)) {
        b2DestroyWorld(physicsWorld_);
        physicsWorld_ = b2_nullWorldId;
    }
    
    delete view_;
    view_ = nullptr;

    AssetManager::clear();
    AudioManager::clear();

    if(renderer_) SDL_DestroyRenderer(renderer_);
    if(window_) SDL_DestroyWindow(window_);

    renderer_ = nullptr;
    window_ = nullptr;

    SDL_Quit();
}
