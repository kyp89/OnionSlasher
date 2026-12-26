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
// Tak samo latają cegły bossa (Kind). Unik ją przepuszcza, blok i parada rozbijają ją o broń, ściany mapy zatrzymują. Innych przeciwników mija.
class Bottles {
public:
    // Co butelka zrobiła graczowi w tej klatce
    struct Event {
        Dummy* thrower;
        Player::HitResult result;
        bool dodged;                // przeleciała przez unik
    };

    // Czym się różnią butelka i cegła
    struct Kind {
        float scale = 1.35f;                     // butelka 0,29 m wygląda w dłoni buraka jak zabawka
        Color shards = {120, 68, 28, 255};
        const char* smashSound = "butelka_rozbicie";
        bool boss = false;                       // w dłoni trzyma ją boss, a nie zwykły przeciwnik
    };
    bool Load(const std::string& glb, Shader shader, const Kind& kind);
    bool Load(const std::string& glb, Shader shader) { return Load(glb, shader, Kind{}); }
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
    Kind kind_;
    std::vector<Bottle> bottles_;
    std::vector<Shard> shards_;

    void Smash(Vector3 at, Vector3 vel);
    void DrawBottle(const Matrix& at) const;
};
