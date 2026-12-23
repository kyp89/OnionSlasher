#pragma once

#include <raylib.h>

// Zunifikowane wejście: klawiatura + mysz oraz pad (PS5 / dowolny obsługiwany przez GLFW)
struct InputState {
    Vector2 move{0.0f, 0.0f};   // x = prawo/lewo, y = przód/tył, długość 0..1
    Vector2 look{0.0f, 0.0f};   // obrót kamery w radianach w tej klatce (x = yaw, y = pitch)
    float zoom = 0.0f;          // >0 przybliż, <0 oddal
    bool run = false;           // sprint
    bool jump = false;          // wciśnięty w tej klatce
    bool attack = false;        // wciśnięty w tej klatce
    bool attackHeld = false;    // trzymany
    bool dodge = false;         // wciśnięty w tej klatce
    bool block = false;         // trzymany
    bool lock = false;          // trzymany: lock na przeciwniku
    bool nextWeapon = false;    // wciśnięty w tej klatce: następna broń
    int weaponSlot = -1;        // 0..8 = wybrana broń z listy (klawisze 1-9), -1 = brak
    Vector2 aimMouse{0.0f, 0.0f};  // ruch myszy w tej klatce (piksele, y w górę)
    Vector2 aimStick{0.0f, 0.0f};  // prawa gałka (y w górę)
    bool aimStickActive = false;
    bool usingGamepad = false;  // czy w tej klatce coś przyszło z pada
};

class GameInput {
public:
    float mouseSensitivity = 0.0035f;  // rad / piksel
    float stickLookSpeed   = 3.0f;     // rad / s przy pełnym wychyleniu prawej gałki
    float deadzone         = 0.15f;

    InputState Poll(float dt, bool mouseCaptured);

    int ActiveGamepad() const { return gamepad_; }

private:
    int gamepad_ = -1;
    void FindGamepad();
    float ApplyDeadzone(float v) const;
};
