#pragma once

#include <raylib.h>
#include <vector>

#include "Player.hpp"

class EnemyPool;
class GameMap;
class ThirdPersonCamera;

// Strzały gracza. O trafieniu decyduje celność (GunRules), nie to, gdzie dokładnie poleciała kula:
// gdy na linii strzału jest przeciwnik, losujemy, czy strzał trafi. Ściany mapy zatrzymują kule.
class Shooting {
public:
    struct Aim {
        int enemy = -1;             // przeciwnik na linii strzału (numer w puli), -1 = nikt
        bool bag = false;           // celownik jest na torbie bossa
        Vector3 point{0, 0, 0};     // dokąd leci kula
    };
    struct Shot {
        int enemy = -1;             // do kogo był strzał
        Player::HitResult result = Player::HitResult::None;  // None = pudło
        bool dodged = false;
        float focusLoss = 0.0f;     // skupienie, które stracił boss
        bool bag = false;           // trafił w torbę bossa: porażanie wyłączone
    };

    // Celowanie: przeciwnik pod celownikiem na środku ekranu. Bez celowania: najbliższy kierunkowi
    // patrzenia, najwyżej coneDeg stopni od niego.
    static Aim FindAim(const Player& player, const EnemyPool& pool, const GameMap& map,
                       const ThirdPersonCamera& camera, bool aiming, float coneDeg);

    Shot Fire(Player& player, EnemyPool& pool, const GameMap& map, const Aim& aim);

    void Update(float dt);
    void Draw() const;              // smugi kul i błysk z lufy (w trybie 3D)

    static Vector3 Chest(const Player& p);

private:
    struct Trail { Vector3 from, to; float t; };
    std::vector<Trail> trails_;
};
