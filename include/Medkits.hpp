#pragma once

#include <raylib.h>
#include <string>
#include <vector>

class GameMap;
class Player;

// Apteczki, które czasem wypadają z pokonanych przeciwników ([gra] apteczka_* w ustawienia.ini).
// Leżą, aż gracz na nie wejdzie. Przy pełnym życiu zostają na później.
class Medkits {
public:
    enum class Event { None, Healed, FullHealth };  // FullHealth: gracz właśnie wszedł na apteczkę, ale jej nie potrzebuje

    bool Load(const std::string& glb, Shader shader);
    void Unload();
    void Clear() { kits_.clear(); }

    // Losuje, czy przeciwnik pokonany w tym miejscu coś upuści. chance: %
    bool TryDrop(Vector3 body, const GameMap& map, float chance);
    // heal: część maks. życia, którą oddaje jedna apteczka
    Event Update(Player& player, float heal, float dt);
    void Draw() const;
    int Count() const { return (int)kits_.size(); }
    Vector3 Position(int i) const { return kits_[i].to; }

private:
    struct Kit {
        Vector3 from, to;       // wyskakuje z przeciwnika i ląduje obok
        float t = 0.0f;         // s od upuszczenia
        bool touched = false;   // gracz stoi na niej z pełnym życiem
        bool landed = false;
    };
    Model model_{};
    std::vector<Kit> kits_;
};
