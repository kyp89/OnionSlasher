#pragma once

#include <raylib.h>
#include <vector>

#include "ToonShader.hpp"
#include "Weapons.hpp"

struct InputState;
class Player;

// Koło broni (przytrzymany Trójkąt / F): dwie pozycje, po lewej broń palna, po prawej biała. Pozycję wskazuje
// lewa gałka albo mysz, a R1 / R2 lub kółko myszy zmienia na niej broń w tej samej kategorii (kolejność z bronie.ini).
// Puszczenie przycisku bierze wskazaną broń do ręki. Każda pozycja pamięta ostatnią broń.
class WeaponWheel {
public:
    // Rysuje obrazki broni. Po wczytaniu listy broni i po każdym F5, poza BeginDrawing
    void Build(const WeaponList& weapons, ToonShader& toon);
    void Unload();

    // Raz na klatkę. Zwraca broń wybraną w chwili puszczenia przycisku, inaczej nullptr
    const Weapon* Update(const InputState& in, const Weapon* current);
    bool IsOpen() const { return open_; }
    // Między ui::Begin i ui::End. player: czyją amunicję pokazać pod bronią palną
    void Draw(const Player* player = nullptr) const;

private:
    struct Item { const Weapon* weapon; RenderTexture2D icon; };
    struct Slot { std::vector<Item> items; const Weapon* weapon = nullptr; int Index() const; };
    Slot guns_, melee_;
    bool open_ = false;
    Vector2 pointer_{0, 0};               // wskaźnik od środka koła, długość 0..1, y w górę
    bool left_ = false;                   // wskazana pozycja: broń palna

    void DrawSlot(bool left, const Player* player) const;
};
