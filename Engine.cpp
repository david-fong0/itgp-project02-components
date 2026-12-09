#include "Engine.h"
#include "Input.h"
#include "Components.h"
#include "AssetManager.h"
#include "AudioManager.h"
#include "SaveManager.h"
#include "BossComponent.h"
#include "ComponentFactory.h"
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

// Level layout. Physics and drawing both read from here.
static const int LEVEL_WIDTH = 2880;
static bool bossSpawned_ = false;
static const SDL_Rect PLATFORMS[] = {
    // x, y, width, height
    {210, 370, 155, 20}, {475, 315, 145, 20}, {700, 390, 150, 20},
    {1040, 380, 140, 20}, {1230, 300, 130, 20}, {1430, 230, 170, 20}, {1680, 320, 130, 20},
    {1900, 385, 120, 20}, {2090, 300, 120, 20}, {2280, 220, 140, 20}, {2520, 380, 180, 20}
};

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

    auto createPlatform = [scale](float x, float y, float width, float height, uint64_t category = 1) {
        b2BodyDef bodyDef = b2DefaultBodyDef();
        bodyDef.type = b2_staticBody;
        bodyDef.position = {
            (x + width / 2.0f) / scale,
            (y + height / 2.0f) / scale
        };

        b2BodyId body = b2CreateBody(physicsWorld_, &bodyDef);

        b2ShapeDef shapeDef = b2DefaultShapeDef();
        shapeDef.material.friction = 0.6f;
        shapeDef.filter.categoryBits = category;

        b2Polygon box = b2MakeBox(
            width / (2.0f * scale),
            height / (2.0f * scale)
        );

        b2CreatePolygonShape(body, &shapeDef, &box);
    };

    createPlatform(0, 470, LEVEL_WIDTH, 30);
    for (const SDL_Rect& p : PLATFORMS) createPlatform(p.x, p.y, p.w, p.h, 2);   // 2 = floating
    createPlatform(-30, -500, 30, 1000);          // left wall
    createPlatform(LEVEL_WIDTH, -500, 30, 1000);  // right wall
    AssetManager::loadAssets(renderer_, "assets");
    AudioManager::init("assets/sounds");
    AudioManager::playMusic("assets/Buried Treasure.mp3");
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
    if (SDL_Texture* bg = AssetManager::get("background")) {
    SDL_SetTextureColorMod(bg, 200, 200, 200);
    const float zoom = 1.4f;        // bigger number = bigger picture
    const float speedX = 0.3f;      // sideways parallax
    const float speedY = 0.3f;      // up and down parallax

    int texW, texH;
    SDL_QueryTexture(bg, nullptr, nullptr, &texW, &texH);
    int drawH = static_cast<int>(height_ * zoom);
    int drawW = texW * drawH / texH;

    SDL_Rect camera = view_ ? view_->worldToScreen(0,0,0,0) : SDL_Rect{0,0,0,0};

    int start = static_cast<int>(camera.x * speedX) % drawW;
    if (start > 0) start -= drawW;

    // 446 is the player's center height when standing on the ground
    int lift = camera.y - (height_ / 2 - 446);
    int y = height_ - drawH + static_cast<int>(lift * speedY);
    if (y > 0) y = 0;               // never leaves a gap at the top

    for (int x = start; x < width_; x += drawW) {
        SDL_Rect dst{x, y, drawW, drawH};
        SDL_RenderCopy(r, bg, nullptr, &dst);
    }
}
    SDL_SetRenderDrawColor(r,49,65,79,255);
    SDL_Rect ground = view_
        ? view_->worldToScreen(0,470,LEVEL_WIDTH,70)
        : SDL_Rect{0,470,LEVEL_WIDTH,70};
    SDL_RenderFillRect(r,&ground);
    SDL_SetRenderDrawColor(r,105,118,104,255);
    for(int i=0;i<LEVEL_WIDTH;i+=48){
    SDL_Rect stone = view_
        ? view_->worldToScreen(i,470,44,5)
        : SDL_Rect{i,470,44,5};
    SDL_RenderFillRect(r,&stone);
    }
    // platforms
    SDL_SetRenderDrawColor(r,75,86,93,255);
    for (const SDL_Rect& p : PLATFORMS) {
        SDL_Rect platform = view_ ? view_->worldToScreen(p.x,p.y,p.w,p.h) : p;
        SDL_RenderFillRect(r,&platform);
    }
    for(auto& o:objects_) o->draw();
    // basic HUD drawn with bars (no font dependency)
    if(player_) if(auto* c=player_->get<CombatComponent>()){
        SDL_Rect panel{18,18,c->maxHealth*40+12,18}; SDL_SetRenderDrawColor(r,20,20,28,230); SDL_RenderFillRect(r,&panel);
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
    bossSpawned_=false;
}
bool Engine::bossSpawned(){return bossSpawned_;}
void Engine::setBossSpawned(bool spawned){bossSpawned_=spawned;}

// The boss passes through floating platforms and the player, so its
// attacks can't get stuck on geometry or shove the player around.
static void setFilter(GameObject& object, uint64_t mask) {
    auto* body = object.get<BodyComponent>();
    if (!body) return;
    b2ShapeId shape;
    if (b2Body_GetShapes(body->bodyId, &shape, 1) != 1) return;
    b2Filter filter = b2Shape_GetFilter(shape);
    filter.maskBits = mask;
    filter.groupIndex = -1;          // same negative group never collides
    b2Shape_SetFilter(shape, filter);
}

void Engine::spawnBoss(){
    if (!player_) return;
    ComponentFactory factory;
    auto objects = factory.load("assets/boss.yaml");
    auto& boss = objects.at(0);
    auto* body = boss->get<BodyComponent>();
    auto* pb = player_->get<BodyComponent>();

    // Appear a short way from the player, toward the middle of the level.
    float x = pb->x + (pb->x < LEVEL_WIDTH / 2 ? 350.0f : -350.0f);
    b2Body_SetTransform(body->bodyId,
        {(x + body->w / 2) / pixelsPerMeter(), (470 - body->h / 2) / pixelsPerMeter()},
        b2Rot_identity);
    body->update();

    setFilter(*boss, 1);             // ground and walls only
    setFilter(*player_, ~0ULL);      // player still lands on everything

    if (auto* c = player_->get<CombatComponent>()) c->health = c->maxHealth;
    objects_.push_back(std::move(boss));
    bossSpawned_ = true;
    AudioManager::playMusic("assets/Timekeeper.mp3");
    setMessage("The Timekeeper appears!");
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
    if(anyEnemy) return;

    auto* pc = player_ ? player_->get<CombatComponent>() : nullptr;
    if(!bossSpawned_) {
        if(pc && pc->alive()) spawnBoss();
    } else if(objects_.size()<before) {
        AudioManager::stopMusic();
        AudioManager::play("win");
        setMessage("Victory! The Timekeeper is defeated.");
    }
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
                    std::clamp(body->x + body->w / 2.0f,
                               width_ / 2.0f, LEVEL_WIDTH - width_ / 2.0f),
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
