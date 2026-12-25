#include "GameInput.hpp"

#include "Platform.hpp"

#include <raymath.h>
#include <cmath>

void GameInput::FindGamepad()
{
    if (gamepad_ >= 0 && IsGamepadAvailable(gamepad_)) return;
    gamepad_ = -1;
    for (int i = 0; i < 4; ++i) {
        if (IsGamepadAvailable(i)) { gamepad_ = i; break; }
    }
}

float GameInput::ApplyDeadzone(float v) const
{
    const float a = std::fabs(v);
    if (a < deadzone) return 0.0f;
    const float scaled = (a - deadzone) / (1.0f - deadzone);
    return std::copysign(std::fmin(scaled, 1.0f), v);
}

bool WheelStick::Update(Vector2 stick, bool wheel, float dt)
{
    constexpr float kMoved = 0.35f, kNeutral = 0.2f, kRelease = 0.3f;
    if (wheel) {
        if (!open_) { open_ = true; picking_ = false; start_ = stick; }
        if (std::hypot(stick.x - start_.x, stick.y - start_.y) > kMoved) picking_ = true;
        return picking_;
    }
    if (open_) { open_ = false; release_ = picking_ ? kRelease : 0.0f; }
    release_ = std::hypot(stick.x, stick.y) < kNeutral ? 0.0f : std::fmax(0.0f, release_ - dt);
    return release_ > 0.0f;
}

bool WheelButton::Update(bool down, bool wheel)
{
    const bool pressed = down && !down_ && wheel;
    down_ = down;
    taken_ = down && (taken_ || pressed);
    return pressed;
}

InputState GameInput::Poll(float dt, bool mouseCaptured, bool gun)
{
    InputState in;

    // --- Klawiatura (WSAD) ---
    if (IsKeyDown(KEY_W)) in.move.y += 1.0f;
    if (IsKeyDown(KEY_S)) in.move.y -= 1.0f;
    if (IsKeyDown(KEY_D)) in.move.x += 1.0f;
    if (IsKeyDown(KEY_A)) in.move.x -= 1.0f;
    if (Vector2Length(in.move) > 1.0f) in.move = Vector2Normalize(in.move);
    in.run = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    in.jump = IsKeyPressed(KEY_SPACE);
    in.dodge = IsKeyPressed(KEY_LEFT_CONTROL) || IsKeyPressed(KEY_C);
    (gun ? in.block : in.lock) = IsKeyDown(KEY_Q);
    in.nextWeapon = IsKeyPressed(KEY_E);
    in.reload = IsKeyPressed(KEY_R);
    in.heal = IsKeyPressed(KEY_H);
    for (int i = 0; i < 9; ++i) if (IsKeyPressed(KEY_ONE + i)) in.weaponSlot = i;

    // --- Mysz (tylko gdy przechwycona; pad działa zawsze) ---
    const platform::MouseFrame mouse = platform::PollMouse();
    if (mouseCaptured) {
        in.attack = mouse.pressed[0];
        in.attackHeld = mouse.down[0];
        if (mouse.down[1]) (gun ? in.lock : in.block) = true;
        if (mouse.down[2]) (gun ? in.block : in.lock) = true;
        in.look.x = -mouse.dx * mouseSensitivity;  // ruch w prawo = obrót w prawo
        in.look.y =  mouse.dy * mouseSensitivity;  // ruch w dół = patrzenie w dół
        in.aimMouse = {mouse.dx, -mouse.dy};
    }
    in.zoom = mouse.wheel;

    // --- Pad (PS5 DualSense / Xbox / inne) ---
    const Vector2 keyMove = in.move;
    Vector2 stick{0.0f, 0.0f};
    FindGamepad();

    // Trójkąt / F: krótko = chwyt pistoletu, dłużej = koło broni
    if (IsKeyDown(KEY_F) || (gamepad_ >= 0 && IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_UP))) {
        wheelHeld_ = wheelHeld_ < 0.0f ? 0.0f : wheelHeld_ + dt;
        in.wheel = wheelHeld_ >= wheelHoldTime;
    } else {
        in.grip = wheelHeld_ >= 0.0f && wheelHeld_ < wheelHoldTime;
        wheelHeld_ = -1.0f;
    }

    // Kółko myszy przy otwartym kole broni zmienia broń zamiast zoomu
    if (in.wheel) {
        wheelScroll_ -= mouse.wheel;
        in.wheelStep = wheelScroll_ >= 1.0f ? 1 : wheelScroll_ <= -1.0f ? -1 : 0;
        if (in.wheelStep != 0) wheelScroll_ = 0.0f;
        in.zoom = 0.0f;
    } else {
        wheelScroll_ = 0.0f;
    }

    if (gamepad_ >= 0) {
        const float lx = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_LEFT_X));
        const float ly = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_LEFT_Y));
        const float rx = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_RIGHT_X));
        const float ry = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_RIGHT_Y));
        const float r2 = GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_RIGHT_TRIGGER); // -1..1

        stick = {lx, -ly};  // gałka w górę = -Y = do przodu
        if (Vector2Length(stick) > 1.0f) stick = Vector2Normalize(stick);
        if (Vector2Length(stick) > Vector2Length(in.move)) {
            in.move = stick;
            in.usingGamepad = true;
        }

        if (rx != 0.0f || ry != 0.0f) in.usingGamepad = true;
        in.look.x += -rx * stickLookSpeed * dt;
        in.look.y +=  ry * stickLookSpeed * dt;

        // Sprint: R2 (wciśnięty mniej więcej do połowy) albo L3 (wciśnięcie lewej gałki)
        // R2/L2: na desktopie oś, w przeglądarce (Gamepad API) przycisk - sprawdzamy oba
        const bool r2Down = r2 > 0.0f || IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
        const bool r1Down = IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
        const bool l1Down = IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_TRIGGER_1);
        if (wheelNext_.Update(r1Down, in.wheel)) in.wheelStep = 1;  // koło broni: R1 następna, L1 poprzednia
        if (wheelPrev_.Update(l1Down, in.wheel)) in.wheelStep = -1;
        if (r2Down) in.run = true;
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_THUMB)) in.run = true;

        // Blok: L1, Lock: L2 (trzymany), Unik: Kółko
        const float l2 = GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_LEFT_TRIGGER);
        if (l1Down && !wheelPrev_.Taken()) in.block = true;
        if (l2 > 0.0f || IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_TRIGGER_2)) in.lock = true;
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) in.dodge = true;

        // Skok: X (Cross)   Atak: Kwadrat albo R1
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) in.jump = true;
        // Z bronią palną strzela tylko R1, a Kwadrat przeładowuje
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) in.attack = true;
        if (r1Down && !wheelNext_.Taken()) in.attackHeld = true;
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) (gun ? in.reload : in.attack) = true;
        if (!gun && IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) in.attackHeld = true;

        // Następna broń: krzyżak w górę
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_UP)) in.nextWeapon = true;

        // Apteczka: krzyżak w dół
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) in.heal = true;

        // Zoom: krzyżak prawo (bliżej) / lewo (dalej)
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) in.zoom += 4.0f * dt;
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_LEFT))  in.zoom -= 4.0f * dt;
    }

    if (wheelStick_.Update(stick, in.wheel, dt)) in.move = keyMove;
    if (wheelStick_.Picking() && Vector2Length(stick) > 0.5f) { in.aimStick = stick; in.aimStickActive = true; }

    return in;
}
