#pragma once

#include <raylib.h>
#include <vector>

#include "RangedRules.hpp"
#include "SupportRules.hpp"

class Dummy;
class GameMap;
class Player;

enum class Role { Fighter, Medic, Thrower };

// Co widzi przeszkadzajka. Składa to EnemyPool co klatkę
struct SupportView {
    const Player* player = nullptr;
    const std::vector<Dummy*>* pool = nullptr;  // cała pula, razem z nią samą
    const GameMap* map = nullptr;               // nullptr = arena bez ścian
    bool playerCanShoot = true;                 // false: skończyła mu się amunicja
};

// Głowa Sanitariusza i Rzucacza. Mówi tylko, dokąd iść i kiedy leczyć albo rzucać. Chodzenie, obronę i zwykłą
// walkę (Order::Fight) robi Dummy, a ruchy rąk Player.
//  - Sanitariusz trzyma się blisko rannych, a daleko od gracza, i co kilka sekund leczy wszystkich w promieniu.
//    Walczy, gdy gracz go dopadnie albo gdy zostali sami sanitariusze.
//  - Rzucacz staje w pewnej odległości, rzuca serię butelek i biegnie w inne miejsce. Walczy tylko wtedy,
//    gdy nie ma dokąd uciec albo gdy graczowi skończyła się amunicja (inaczej nie dałoby się go pokonać).
class SupportBrain {
public:
    struct Order {
        enum Kind { Fight, Go, Hold } kind = Fight;
        Vector3 to{0, 0, 0};    // Go: dokąd biegnie, Hold: na co patrzy
    };
    struct Healed { Dummy* who; float amount; };

    void Reset(const SupportRules& rules);
    Order Update(Dummy& self, Role role, const SupportView& view, const SupportRules& rules, float aggression, float dt);

    bool TakeHeal() { const bool h = healed_; healed_ = false; return h; }  // leczenie właśnie zadziałało
    float HealCharge() const { return charge_; }                             // 0..1 zamachu, -1 = nie leczy
    static bool InHealRange(const Dummy& medic, const Dummy& ally, const SupportRules& rules);
    static RangedRules BottleRules(const SupportRules& rules);

private:
    bool healed_ = false;
    float charge_ = -1.0f;
    float healWait_ = 0.0f;
    float fight_ = 0.0f;        // s, przez które jeszcze walczy
    float caught_ = 0.0f;       // s, od ilu gracz jest tuż obok
    float lastHp_ = 0.0f;

    enum class Step { Run, Aim, Throw } step_ = Step::Run;
    bool hasSpot_ = false;
    Vector3 spot_{0, 0, 0};
    float stepTime_ = 0.0f;
    int left_ = 0;              // butelek do końca serii
    bool threw_ = false;        // pierwsza już poleciała
    float sinceThrow_ = 0.0f;

    Order Medic(Dummy& self, const SupportView& view, const SupportRules& rules, float aggression, float dt);
    Order Thrower(Dummy& self, const SupportView& view, const SupportRules& rules, float aggression, float dt);
    // Miejsce w podanej odległości od punktu around, do którego nie trzeba biec obok gracza. false = nie ma
    bool PickSpot(const Dummy& self, const SupportView& view, Vector3 around, float nearest, float farthest, float keepAway,
                  const Dummy* ally, float allyRange);
};
