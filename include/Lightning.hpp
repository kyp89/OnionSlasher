#pragma once

#include <raylib.h>
#include <vector>

#include "BossRules.hpp"
#include "Player.hpp"

class Dummy;

// Pioruny bossa i pola porażenia, które po nich zostają (kto i kiedy strzela: Boss.cpp).
// Piorun uderza w miejsce zaznaczone na ziemi, więc wystarczy z niego zejść. Blok go nie zatrzymuje, unik tak.
// Pole rośnie, a potem gaśnie. Kto w nim stoi, co chwilę obrywa i za każdym razem może zostać porażony.
class Lightning {
public:
    struct Event {
        Dummy* boss;
        Player::HitResult result;
        bool dodged;
        bool field;   // od pola, a nie od pioruna
    };

    void Clear() { bolts_.clear(); fields_.clear(); flashes_.clear(); }
    // Rozkazy z ostatniej klatki bossa (BossBrain::TakeOrders)
    void Obey(Dummy& boss, const BossRules& rules);
    std::vector<Event> Update(Player& player, const BossRules& rules, float dt);
    void Draw(const BossRules& rules) const;

    int Pending() const { return (int)bolts_.size(); }
    int Fields() const { return (int)fields_.size(); }
    Vector3 FieldAt(int i) const { return fields_[i].at; }
    static float Radius(const BossRules& rules, float age);  // pola w tym wieku

private:
    struct Bolt { Dummy* boss; Vector3 at; float left, warn, damage; bool field; };
    struct Field { Dummy* boss; Vector3 at; float age, damage; };
    struct Flash { Vector3 from, to; float t; };
    std::vector<Bolt> bolts_;
    std::vector<Field> fields_;
    std::vector<Flash> flashes_;
    float tick_ = 0.0f;   // s do następnego obrażenia od pól, wspólne dla wszystkich
    float time_ = 0.0f;
    void AddField(Dummy& boss, Vector3 at, const BossRules& rules);
};
