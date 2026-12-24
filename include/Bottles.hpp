#pragma once

#include <raylib.h>
#include <string>
#include <vector>

#include "Player.hpp"
#include "RangedRules.hpp"

class Dummy;
class EnemyPool;
class GameMap;

// Butelki rzucane przez przeciwników. Leci tam, gdzie gracz stał w chwili rzutu, więc wystarczy zejść z drogi.
// Unik ją przepuszcza, blok i parada rozbijają ją o broń, ściany mapy zatrzymują. Innych przeciwników mija.
class Bottles {
public:
    // Co butelka zrobiła graczowi w tej klatce
    struct Event {
        Dummy* thrower;
        Player::HitResult result;
        bool dodged;                // przeleciała przez unik
    };

    bool Load(const std::string& glb, Shader shader);
    void Unload();
    void Clear() { bottles_.clear(); shards_.clear(); }

    void Throw(Dummy& thrower, const Player& target, const RangedRules& rules);
    std::vector<Event> Update(Player& player, const GameMap& map, float dt);
    void Draw(const EnemyPool& pool) const;  // także butelki w dłoniach
    void DrawHeld(const Dummy& thrower) const;
    int InFlight() const { return (int)bottles_.size(); }

private:
    struct Bottle {
        Dummy* thrower;
        Vector3 pos, vel, from;
        Vector3 axis;               // wokół czego się obraca
        float angle = 0.0f, damage = 0.0f, age = 0.0f;
        bool dodged = false;
    };
    struct Shard { Vector3 pos, vel, axis; float angle, spin, size, t; };

    Model model_{};
    std::vector<Bottle> bottles_;
    std::vector<Shard> shards_;

    void Smash(Vector3 at, Vector3 vel);
    void DrawBottle(const Matrix& at) const;
};
