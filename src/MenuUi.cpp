#include "MenuUi.hpp"

#include "Audio.hpp"

namespace menu {

namespace {
int FirstGamepad()
{
    for (int i = 0; i < 4; ++i) if (IsGamepadAvailable(i)) return i;
    return -1;
}
} // namespace

void DrawCentered(const char* text, int y, int size, Color color)
{
    DrawText(text, GetScreenWidth() / 2 - MeasureText(text, size) / 2, y, size, color);
}

bool UpdateSelection(int& selected, const Rectangle* fields, int count)
{
    const int before = selected;
    const int pad = FirstGamepad();
    auto padPressed = [pad](int button) { return pad >= 0 && IsGamepadButtonPressed(pad, button); };

    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_A) ||
        padPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_UP))
        selected = (selected + count - 1) % count;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_D) ||
        padPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
        selected = (selected + 1) % count;
    for (int i = 0; i < count && i < 9; ++i) if (IsKeyPressed(KEY_ONE + i)) selected = i;
    bool confirmed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                     padPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || padPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);

    // Mysz: najechanie zaznacza, kliknięcie zatwierdza
    const Vector2 mouse = GetMousePosition();
    const Vector2 md = GetMouseDelta();
    for (int i = 0; i < count; ++i) {
        if (!CheckCollisionPointRec(mouse, fields[i])) continue;
        if (md.x != 0.0f || md.y != 0.0f) selected = i;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { selected = i; confirmed = true; }
    }
    if (confirmed) audio::Play("menu_ok");
    else if (selected != before) audio::Play("menu_wybor");
    return confirmed;
}

} // namespace menu
