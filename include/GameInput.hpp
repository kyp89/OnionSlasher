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
    bool lock = false;          // trzymany: lock na przeciwniku, z bronią palną celowanie
    bool nextWeapon = false;    // wciśnięty w tej klatce: następna broń
    bool reload = false;        // R / Kwadrat (tylko z bronią palną): przeładowanie
    bool heal = false;          // H / krzyżak w dół wciśnięty w tej klatce: apteczka
    bool grip = false;          // Trójkąt / F puszczony szybko: broń w jednej albo w obu rękach
    bool wheel = false;         // Trójkąt / F trzymany: koło broni
    int wheelStep = 0;          // przy otwartym kole broni: 1 = następna broń (R1, kółko w dół), -1 = poprzednia (L1, kółko w górę)
    int weaponSlot = -1;        // 0..8 = wybrana broń z listy (klawisze 1-9), -1 = brak
    Vector2 aimMouse{0.0f, 0.0f};  // ruch myszy w tej klatce (piksele, y w górę)
    Vector2 aimStick{0.0f, 0.0f};  // lewa gałka w kole broni (y w górę)
    bool aimStickActive = false;
    bool usingGamepad = false;  // czy w tej klatce coś przyszło z pada
};

// Lewa gałka przy kole broni: raz chodzenie, raz wybór. Kto otwiera koło w marszu, idzie dalej i niczego
// jeszcze nie wybiera, dopóki nie ruszy gałką. Po wyborze postać rusza dopiero, gdy gałka wróci do środka
// albo minie chwila, więc wychylenie na broń nie zamienia się w krok.
class WheelStick {
public:
    // true = gałka wybiera broń (albo jeszcze nie wróciła po wyborze), więc nie rusza postacią
    bool Update(Vector2 stick, bool wheel, float dt);
    bool Picking() const { return open_ && picking_; }

private:
    bool open_ = false, picking_ = false;
    Vector2 start_{0.0f, 0.0f};
    float release_ = 0.0f;
};

// R1 / L1 przy kole broni. Przycisk wciśnięty przy otwartym kole zmienia broń i aż do puszczenia nie strzela
// ani nie blokuje, także po zamknięciu koła. Przytrzymany już wcześniej nie zmienia broni.
class WheelButton {
public:
    bool Update(bool down, bool wheel);  // true = wciśnięty w tej klatce przy otwartym kole
    bool Taken() const { return taken_; }

private:
    bool down_ = false, taken_ = false;
};

class GameInput {
public:
    float mouseSensitivity = 0.0035f;  // rad / piksel
    float stickLookSpeed   = 3.0f;     // rad / s przy pełnym wychyleniu prawej gałki
    float deadzone         = 0.15f;
    float wheelHoldTime    = 0.22f;    // s: krótsze przytrzymanie Trójkąta / F zmienia chwyt, dłuższe otwiera koło broni

    // gun: gracz trzyma broń palną, wtedy na myszce prawy przycisk celuje, a blok jest pod Q / środkowym
    InputState Poll(float dt, bool mouseCaptured, bool gun);

    int ActiveGamepad() const { return gamepad_; }

private:
    int gamepad_ = -1;
    WheelStick wheelStick_;
    WheelButton wheelNext_, wheelPrev_;
    float wheelScroll_ = 0.0f;  // niepełne kroki kółka myszy (touchpad)
    float wheelHeld_ = -1.0f;  // s od wciśnięcia Trójkąta / F, -1 = puszczony
    void FindGamepad();
    float ApplyDeadzone(float v) const;
};
