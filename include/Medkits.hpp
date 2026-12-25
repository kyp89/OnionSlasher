#pragma once

#include <raylib.h>
#include <string>
#include <vector>

class GameMap;
class Player;

// Apteczki, które czasem wypadają z pokonanych przeciwników ([gra] apteczka_* w ustawienia.ini).
// Gracz zbiera je do zapasu, wchodząc na nie, a leczy się nimi sam (Player::StartHeal). Nieruszone znikają.
class Medkits {
public:
    enum class Event { None, Picked, Full };  // Full: gracz właśnie wszedł na apteczkę, ale ma już komplet

    bool Load(const std::string& glb, const std::string& syringeGlb, Shader shader);
    void Unload();
    void Clear() { kits_.clear(); }

    // Losuje, czy przeciwnik pokonany w tym miejscu coś upuści. chance: %
    bool TryDrop(Vector3 body, const GameMap& map, float chance);
    // carry: ile gracz może nosić, life: s, po których leżąca apteczka znika (0 = nigdy)
    Event Update(Player& player, int carry, float life, float dt);
    void Draw(const Player& player) const;  // leżące i strzykawka w dłoni gracza
    int Count() const { return (int)kits_.size(); }
    Vector3 Position(int i) const { return kits_[i].to; }

private:
    struct Kit {
        Vector3 from, to;       // wyskakuje z przeciwnika i ląduje obok
        float t = 0.0f;         // s od upuszczenia
        float left = 1e9f;      // s do zniknięcia
        bool touched = false;   // gracz stoi na niej z kompletem
        bool landed = false;
    };
    Model model_{};
    Model syringe_{};
    std::vector<Kit> kits_;
};
