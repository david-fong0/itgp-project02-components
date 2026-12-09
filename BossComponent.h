#pragma once
#include "Component.h"
#include <vector>

// Boss AI: approach -> telegraph (warning) -> attack -> recover (open to hits).
class BossComponent : public Component {
public:
    explicit BossComponent(GameObject& p) : Component(p) {}
    void update() override;
    void draw() override;

private:
    enum class State { Approach, Telegraph, Attack, Recover };
    enum class Move { Slam, Dash, Orbs };
    struct Orb { float x, y, vx, vy, life; };

    State state_{State::Approach};
    Move move_{Move::Orbs};
    int repeats_{0};          // how many times in a row move_ has been used
    float timer_{1.5f};
    float playerSafe_{0};     // short invulnerability after the player is hit
    float shockwave_{0};      // how long to show the slam impact
    float impactX_{0};
    float direction_{1};
    std::vector<Orb> orbs_;

    bool enraged() const;     // true at half health: faster warnings
    void chooseMove(bool playerOnPlatform);
    void recover();
    void hurtPlayer();
};
