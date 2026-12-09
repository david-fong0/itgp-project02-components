#include "BossComponent.h"
#include "AudioManager.h"
#include "Components.h"
#include "Engine.h"
#include "GameObject.h"
#include <algorithm>
#include <cmath>
#include <random>

static const float GROUND_Y = 470.0f;
static const float HOVER_Y = 110.0f;
static const float SLAM_RADIUS = 140.0f;

// Teleport the boss's physics body so its top-left corner is at (x, y).
static void place(BodyComponent& b, float x, float y) {
    const float s = Engine::pixelsPerMeter();
    b2Body_SetTransform(b.bodyId, {(x + b.w / 2) / s, (y + b.h / 2) / s}, b2Rot_identity);
    b.x = x;
    b.y = y;
}

static void setVelocity(BodyComponent& b, float vx, float vy) {
    const float s = Engine::pixelsPerMeter();
    b2Body_SetLinearVelocity(b.bodyId, {vx / s, vy / s});
    b2Body_SetAwake(b.bodyId, true);
}

bool BossComponent::enraged() const {
    auto* c = parent().get<CombatComponent>();
    return c && c->health <= c->maxHealth / 2;
}

void BossComponent::hurtPlayer() {
    auto* p = Engine::player();
    auto* c = p ? p->get<CombatComponent>() : nullptr;
    if (!c || !c->alive() || playerSafe_ > 0) return;
    c->damage();
    playerSafe_ = 0.8f;
    AudioManager::play(c->alive() ? "hurt" : "lose");
    if (!c->alive()) {
        AudioManager::stopMusic();
        Engine::setMessage("The knight has fallen. Press R to retry.");
    }
}

// Random attack, but never the same one more than 3 times in a row.
void BossComponent::chooseMove(bool playerOnPlatform) {
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<int> pick(0, 2);

    Move next;
    do {
        next = static_cast<Move>(pick(rng));
        // Extra chance of orbs if the player is up on a platform.
        if (playerOnPlatform && pick(rng) == 0) next = Move::Orbs;
    } while (next == move_ && repeats_ >= 3);

    repeats_ = (next == move_) ? repeats_ + 1 : 1;
    move_ = next;
}

void BossComponent::recover() {
    state_ = State::Recover;
    timer_ = enraged() ? 0.6f : 1.1f;
}

void BossComponent::update() {
    const float dt = Engine::deltaTime();
    auto* b = parent().get<BodyComponent>();
    auto* player = Engine::player();
    auto* pb = player ? player->get<BodyComponent>() : nullptr;
    auto* pc = player ? player->get<CombatComponent>() : nullptr;
    if (!b || !pb || !pc || !b2Body_IsValid(b->bodyId)) return;

    timer_ -= dt;
    playerSafe_ = std::max(0.0f, playerSafe_ - dt);
    shockwave_ = std::max(0.0f, shockwave_ - dt);

    // Orbs keep flying no matter what the boss is doing.
    for (auto& orb : orbs_) {
        orb.x += orb.vx * dt;
        orb.y += orb.vy * dt;
        orb.life -= dt;
        if (orb.x > pb->x - 8 && orb.x < pb->x + pb->w + 8 &&
            orb.y > pb->y - 8 && orb.y < pb->y + pb->h + 8) {
            hurtPlayer();
            orb.life = 0;
        }
    }
    orbs_.erase(std::remove_if(orbs_.begin(), orbs_.end(),
        [](const Orb& o) { return o.life <= 0; }), orbs_.end());

    if (!pc->alive()) {
        b2Body_SetGravityScale(b->bodyId, 1);
        setVelocity(*b, 0, b->vy);
        return;
    }

    const float bossX = b->x + b->w / 2;
    const float playerX = pb->x + pb->w / 2;
    const float dx = playerX - bossX;
    if (std::abs(dx) < (b->w + pb->w) / 2 &&
        pb->y + pb->h > b->y && pb->y < b->y + b->h) {
        hurtPlayer();
    }

    switch (state_) {
    case State::Approach:
        setVelocity(*b, dx > 0 ? 70.0f : -70.0f, b->vy);
        if (timer_ <= 0) {
            chooseMove(pb->y + pb->h < GROUND_Y - 50);
            state_ = State::Telegraph;
            timer_ = enraged() ? 0.55f : 0.85f;
            direction_ = dx > 0 ? 1.0f : -1.0f;
            if (move_ == Move::Slam) {            // vanish and reappear overhead
                impactX_ = playerX;
                b2Body_SetGravityScale(b->bodyId, 0);
                place(*b, impactX_ - b->w / 2, HOVER_Y);
                setVelocity(*b, 0, 0);
            }
        }
        break;

    case State::Telegraph:
        setVelocity(*b, 0, move_ == Move::Slam ? 0 : b->vy);
        if (timer_ <= 0) {
            state_ = State::Attack;
            if (move_ == Move::Slam) {
                timer_ = 1.0f;
            } else if (move_ == Move::Dash) {
                timer_ = 0.55f;
                AudioManager::play("swing");
            } else {                              // fire a spread of orbs
                const float ox = bossX, oy = b->y - 20;
                const float aim = std::atan2(pb->y + pb->h / 2 - oy, playerX - ox);
                const int spread = enraged() ? 2 : 1;
                for (int i = -spread; i <= spread; ++i) {
                    const float a = aim + i * 0.25f;
                    orbs_.push_back({ox, oy, std::cos(a) * 340, std::sin(a) * 340, 3.0f});
                }
                AudioManager::play("jump");
                recover();
            }
        }
        break;

    case State::Attack:
        if (move_ == Move::Slam) {
            setVelocity(*b, 0, 1300);
            if (b->y + b->h >= GROUND_Y - 4 || timer_ <= 0) {
                b2Body_SetGravityScale(b->bodyId, 1);
                setVelocity(*b, 0, 0);
                shockwave_ = 0.25f;
                AudioManager::play("enemy_die");
                // Jumping over the shockwave or moving away avoids it.
                if (std::abs(dx) < SLAM_RADIUS && pb->y + pb->h > GROUND_Y - 25) hurtPlayer();
                recover();
            }
        } else {                                  // dash
            setVelocity(*b, direction_ * 900, b->vy);
            if (std::abs(dx) < (b->w + pb->w) / 2 &&
                pb->y + pb->h > b->y && pb->y < b->y + b->h) hurtPlayer();
            if (timer_ <= 0) recover();
        }
        break;

    case State::Recover:
        setVelocity(*b, 0, b->vy);
        if (timer_ <= 0) {
            state_ = State::Approach;
            timer_ = enraged() ? 0.6f : 1.1f;
        }
        break;
    }
}

static void fill(float x, float y, int w, int h, Uint8 r, Uint8 g, Uint8 bl, Uint8 a = 255) {
    SDL_Rect rect = Engine::view()->worldToScreen(x, y, w, h);
    SDL_SetRenderDrawBlendMode(Engine::renderer(), SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(Engine::renderer(), r, g, bl, a);
    SDL_RenderFillRect(Engine::renderer(), &rect);
}

void BossComponent::draw() {
    auto* b = parent().get<BodyComponent>();
    auto* c = parent().get<CombatComponent>();
    if (!b || !c || !Engine::view()) return;

    const bool blink = static_cast<int>(timer_ * 12) % 2 == 0;

    if (state_ == State::Telegraph) {
        if (move_ == Move::Slam) {                // red zone on the ground
            fill(impactX_ - SLAM_RADIUS, GROUND_Y - 10, int(SLAM_RADIUS * 2), 10, 235, 60, 60);
            if (blink) fill(b->x, b->y, int(b->w), int(b->h), 235, 60, 60, 160);
        } else if (move_ == Move::Dash) {         // red lane showing the path
            const float start = direction_ > 0 ? b->x + b->w : b->x - 480;
            fill(start, b->y, 480, int(b->h), 235, 60, 60, 70);
            if (blink) fill(b->x, b->y, int(b->w), int(b->h), 250, 220, 80, 180);
        } else {                                  // orbs charging overhead
            const int size = 12 + static_cast<int>((0.85f - timer_) * 25);
            for (int i = -1; i <= 1; ++i)
                fill(b->x + b->w / 2 + i * 34 - size / 2, b->y - 20 - size / 2,
                     size, size, 120, 220, 255);
        }
    }
    if (state_ == State::Recover)                 // dimmed: safe to attack
        fill(b->x, b->y, int(b->w), int(b->h), 20, 20, 30, 120);
    if (shockwave_ > 0)
        fill(impactX_ - SLAM_RADIUS, GROUND_Y - 25, int(SLAM_RADIUS * 2), 25, 255, 190, 90, 200);
    for (const auto& orb : orbs_)
        fill(orb.x - 8, orb.y - 8, 16, 16, 120, 220, 255);

    // Boss health bar at the top right of the screen.
    SDL_Rect back{Engine::width() - 322, 18, 304, 18};
    SDL_Rect bar{back.x + 2, 20, 300 * std::max(0, c->health) / c->maxHealth, 14};
    SDL_SetRenderDrawColor(Engine::renderer(), 20, 20, 28, 255);
    SDL_RenderFillRect(Engine::renderer(), &back);
    SDL_SetRenderDrawColor(Engine::renderer(), 190, 90, 220, 255);
    SDL_RenderFillRect(Engine::renderer(), &bar);
}
