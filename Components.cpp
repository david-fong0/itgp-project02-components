#include "Components.h"
#include "GameObject.h"
#include "Engine.h"
#include "Input.h"
#include "AssetManager.h"
#include "AudioManager.h"
#include "BossComponent.h"
#include <algorithm>
#include <cmath>
#include <vector>

BodyComponent::BodyComponent(
    GameObject& p,
    float px,
    float py,
    float width,
    float height,
    float rotation
) : Component(p),
    x(px), y(py), angle(rotation), w(width), h(height)
{
    b2WorldId world = Engine::physicsWorld();
    if (!b2World_IsValid(world)) return;

    const float scale = Engine::pixelsPerMeter();

    b2BodyDef bodyDef = b2DefaultBodyDef();
    bodyDef.type = b2_dynamicBody;
    bodyDef.position = {
        (x + w / 2.0f) / scale,
        (y + h / 2.0f) / scale
    };
    bodyDef.fixedRotation = true;
    bodyDef.userData = &p;

    bodyId = b2CreateBody(world, &bodyDef);

    b2ShapeDef shapeDef = b2DefaultShapeDef();
    shapeDef.density = 1.0f;
    shapeDef.material.friction = 0.3f;

    b2Polygon box = b2MakeBox(
        (w / 2.0f) / scale,
        (h / 2.0f) / scale
    );

    b2CreatePolygonShape(bodyId, &shapeDef, &box);
}

BodyComponent::~BodyComponent() {
    if (b2Body_IsValid(bodyId)) {
        b2DestroyBody(bodyId);
        bodyId = b2_nullBodyId;
    }
}

static SDL_Rect rectFor(const BodyComponent& b) {
    return {int(b.x),int(b.y),int(b.w),int(b.h)};
}
void BodyComponent::update() {
    if (!b2Body_IsValid(bodyId)) return;

    const float scale = Engine::pixelsPerMeter();
    b2Vec2 position = b2Body_GetPosition(bodyId);
    b2Vec2 velocity = b2Body_GetLinearVelocity(bodyId);

    x = position.x * scale - w / 2.0f;
    y = position.y * scale - h / 2.0f;
    vx = velocity.x * scale;
    vy = velocity.y * scale;

    grounded = false;

    int capacity = b2Body_GetContactCapacity(bodyId);
    if (capacity > 0) {
        std::vector<b2ContactData> contacts(capacity);
        int count = b2Body_GetContactData(bodyId, contacts.data(), capacity);

        for (int i = 0; i < count; ++i) {
            const auto& contact = contacts[i];

            bool thisIsA =
                b2Body_GetUserData(b2Shape_GetBody(contact.shapeIdA)) == &parent();

            bool thisIsB =
                b2Body_GetUserData(b2Shape_GetBody(contact.shapeIdB)) == &parent();

            if ((thisIsA && contact.manifold.normal.y > 0.5f) ||
                (thisIsB && contact.manifold.normal.y < -0.5f)) {
                grounded = true;
                break;
            }
        }
    }
}

void SpriteComponent::draw() {
    auto* body=parent().get<BodyComponent>(); if(!body) return;
    SDL_Rect dst=rectFor(*body);
    if (Engine::view()) {
    dst = Engine::view()->worldToScreen(
        body->x, body->y, dst.w, dst.h
        );
    }
    SDL_Texture* texture = (shape == "player")
        ? AssetManager::get("player")
        : nullptr;

    if (texture) {
        SDL_RenderCopy(Engine::renderer(), texture, nullptr, &dst);
    } else {
        SDL_SetRenderDrawColor(Engine::renderer(), color.r, color.g, color.b, 255);
        SDL_RenderFillRect(Engine::renderer(), &dst);
    }
    // simple face/armor detail gives the primitive sprites character
    SDL_SetRenderDrawColor(Engine::renderer(),20,25,34,255);
    SDL_Rect eye{dst.x+(dst.w/2),dst.y+10,5,5}; SDL_RenderFillRect(Engine::renderer(),&eye);
    if(shape=="player"){
        SDL_SetRenderDrawColor(Engine::renderer(),205,210,218,255);
        SDL_Rect blade{body->angle==0 ? dst.x+dst.w-2 : dst.x-16, dst.y+20, 18, 5};
        SDL_RenderFillRect(Engine::renderer(),&blade);
        if (auto* combat=parent().get<CombatComponent>(); combat && combat->attackFlash>0) {
            SDL_SetRenderDrawColor(Engine::renderer(),245,235,160,255);
            SDL_Rect slash{body->angle==0 ? dst.x+dst.w : dst.x-64, dst.y+8, 64, 30};
            SDL_RenderDrawRect(Engine::renderer(),&slash);
        }
    }
}
void ControllerComponent::update() {
    const float dt=Engine::deltaTime();
    auto* b=parent().get<BodyComponent>(); if(!b) return;
    if (auto* c=parent().get<CombatComponent>(); c && c->health<=0) { b->vx=0; return; }
    float axis=0;
    if(Input::down(SDL_SCANCODE_A)||Input::down(SDL_SCANCODE_LEFT)) axis-=1;
    if(Input::down(SDL_SCANCODE_D)||Input::down(SDL_SCANCODE_RIGHT)) axis+=1;
    if (b2Body_IsValid(b->bodyId)) {
        b2Vec2 velocity = b2Body_GetLinearVelocity(b->bodyId);

        if (axis != 0) {
            velocity.x = axis * speed / Engine::pixelsPerMeter();
        } else {
            velocity.x *= 0.80f;
        }

        if ((Input::pressed(SDL_SCANCODE_SPACE) ||
            Input::pressed(SDL_SCANCODE_W) ||
            Input::pressed(SDL_SCANCODE_UP)) && b->grounded) {
            velocity.y = -jumpSpeed / Engine::pixelsPerMeter();
            b->grounded = false;
            AudioManager::play("jump");
        }

        b2Body_SetLinearVelocity(b->bodyId, velocity);
    }

    if (axis != 0) b->angle = axis > 0 ? 0 : 180;
    if (Input::pressed(SDL_SCANCODE_K) && b2Body_IsValid(b->bodyId)) {
        b2Body_ApplyForceToCenter(
            b->bodyId,
            {100.0f, 0.0f},
            true
        );
    }
    if (Input::pressed(SDL_SCANCODE_L) &&
    b2Body_IsValid(b->bodyId) &&
    b2World_IsValid(Engine::physicsWorld())) {

        const float scale = Engine::pixelsPerMeter();
        b2Vec2 position = b2Body_GetPosition(b->bodyId);

        b2Vec2 origin = {
            position.x,
            position.y + (b->h / 2.0f - 2.0f) / scale
        };

        b2RayResult result = b2World_CastRayClosest(
            Engine::physicsWorld(),
            origin,
            {0.0f, 0.75f},
            b2DefaultQueryFilter()
        );

        if (result.hit) {
            SDL_Log("Raycast detected a surface below the player!");
        } else {
            SDL_Log("Raycast detected no surface.");
        }
    }
    if (Input::pressed(SDL_SCANCODE_E)) {
        auto object = std::make_unique<GameObject>();

        object->add<BodyComponent>(
            b->x + b->w + 10,
            b->y - 60,
            24,
            24
        );

        object->add<SpriteComponent>(
            SDL_Color{255, 180, 50, 255}
        );

        Engine::queueAdd(std::move(object));
    }
    if (Input::pressed(SDL_SCANCODE_X)) {
        Engine::queueRemoveLastSpawned();
    }
    if(Input::pressed(SDL_SCANCODE_J) && Engine::player()==&parent()){
        auto* combat=parent().get<CombatComponent>();
        if(combat && combat->attackCooldown<=0){
            combat->attackCooldown=0.32f; combat->attackFlash=0.13f;
            AudioManager::play("swing");
            // The attack is resolved immediately against nearby enemies, including while moving.
            for(auto& object:Engine::objects()){
                if(object.get()==&parent()) continue;
                auto* enemyBody=object->get<BodyComponent>(); auto* enemy=object->get<CombatComponent>();
                if(!enemyBody||!enemy||enemy->player||!enemy->alive()) continue;
                float dx=(enemyBody->x+enemyBody->w/2)-(b->x+b->w/2);
                float dy=std::abs((enemyBody->y+enemyBody->h/2)-(b->y+b->h/2));
                bool facing=(b->angle==0?dx>=-5:dx<=5);
                if(facing && std::abs(dx)<75+enemyBody->w/2 && dy<31+enemyBody->h/2) {
                    enemy->damage();
                    AudioManager::play(enemy->alive() ? "hit" : "enemy_die");
                }
            }
        }
    }
}
void PatrolComponent::update() {
    auto* b=parent().get<BodyComponent>(); if(!b) return;
    if(b->x<left){b->x=left;direction=1;}
    if(b->x+b->w>right){b->x=right-b->w;direction=-1;}
    if (b2Body_IsValid(b->bodyId)) {
        b2Vec2 velocity = b2Body_GetLinearVelocity(b->bodyId);
        velocity.x = direction * speed / Engine::pixelsPerMeter();
        b2Body_SetLinearVelocity(b->bodyId, velocity);
    }
}
void ChaseComponent::update() {
    auto* b=parent().get<BodyComponent>(); auto* p=Engine::player()?Engine::player()->get<BodyComponent>():nullptr;
    if(!b||!p) return;
    float dx=(p->x+p->w/2)-(b->x+b->w/2);
    if (b2Body_IsValid(b->bodyId)) {
        b2Vec2 velocity = b2Body_GetLinearVelocity(b->bodyId);
        velocity.x = 0.0f;

        if (std::abs(dx) < range && std::abs(p->y - b->y) < 100) {
            velocity.x = (dx > 0 ? 1.0f : -1.0f) * speed / Engine::pixelsPerMeter();
            b->angle = dx > 0 ? 0 : 180;
        }

        b2Body_SetLinearVelocity(b->bodyId, velocity);
    }
}
void CombatComponent::update() {
    const float dt=Engine::deltaTime();
    attackCooldown=std::max(0.0f,attackCooldown-dt);
    attackFlash=std::max(0.0f,attackFlash-dt);
    auto* b=parent().get<BodyComponent>(); if(!b||player||!alive()) return;
    if(parent().get<BossComponent>()) return;   // the boss deals damage through its attacks
    auto* p=Engine::player(); if(!p) return;
    auto* pb=p->get<BodyComponent>(); auto* pc=p->get<CombatComponent>();
    if(pb&&pc&&pc->alive()&&std::abs((pb->x+pb->w/2)-(b->x+b->w/2))<(pb->w+b->w)/2+6&&std::abs(pb->y-b->y)<48&&attackCooldown<=0){
        pc->damage(); attackCooldown=0.9f;
        AudioManager::play(pc->alive() ? "hurt" : "lose");
        if (!pc->alive()) AudioManager::stopMusic();
        if(pc->health<=0) Engine::setMessage("The knight has fallen. Close the game and run again to retry.");
    }
    if(health<=0) Engine::setMessage("Enemy defeated! Keep moving toward the relic.");
}
