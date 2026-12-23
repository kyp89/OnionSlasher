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

InputState GameInput::Poll(float dt, bool mouseCaptured)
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
    in.lock = IsKeyDown(KEY_Q);
    in.nextWeapon = IsKeyPressed(KEY_E);
    for (int i = 0; i < 9; ++i) if (IsKeyPressed(KEY_ONE + i)) in.weaponSlot = i;

    // --- Mysz (tylko gdy przechwycona; pad działa zawsze) ---
    const platform::MouseFrame mouse = platform::PollMouse();
    if (mouseCaptured) {
        in.attack = mouse.pressed[0];
        in.attackHeld = mouse.down[0];
        in.block = mouse.down[1];
        if (mouse.down[2]) in.lock = true;
        in.look.x = -mouse.dx * mouseSensitivity;  // ruch w prawo = obrót w prawo
        in.look.y =  mouse.dy * mouseSensitivity;  // ruch w dół = patrzenie w dół
        in.aimMouse = {mouse.dx, -mouse.dy};
    }
    in.zoom = mouse.wheel;

    // --- Pad (PS5 DualSense / Xbox / inne) ---
    FindGamepad();
    if (gamepad_ >= 0) {
        const float lx = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_LEFT_X));
        const float ly = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_LEFT_Y));
        const float rx = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_RIGHT_X));
        const float ry = ApplyDeadzone(GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_RIGHT_Y));
        const float r2 = GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_RIGHT_TRIGGER); // -1..1

        Vector2 stick{lx, -ly};  // gałka w górę = -Y = do przodu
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
        if (r2 > 0.0f || IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_TRIGGER_2)) in.run = true;
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_THUMB)) in.run = true;

        // Blok: L1, Lock: L2 (trzymany), Unik: Kółko
        const float l2 = GetGamepadAxisMovement(gamepad_, GAMEPAD_AXIS_LEFT_TRIGGER);
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) in.block = true;
        if (l2 > 0.0f || IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_TRIGGER_2)) in.lock = true;
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) in.dodge = true;
        if (rx * rx + ry * ry > 0.25f) { in.aimStick = {rx, -ry}; in.aimStickActive = true; }

        // Skok: X (Cross)   Atak: Kwadrat albo R1
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) in.jump = true;
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
            IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) in.attack = true;
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
            IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) in.attackHeld = true;

        // Następna broń: krzyżak w górę
        if (IsGamepadButtonPressed(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_UP)) in.nextWeapon = true;

        // Zoom: krzyżak prawo (bliżej) / lewo (dalej)
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) in.zoom += 4.0f * dt;
        if (IsGamepadButtonDown(gamepad_, GAMEPAD_BUTTON_LEFT_FACE_LEFT))  in.zoom -= 4.0f * dt;
    }

    return in;
}
