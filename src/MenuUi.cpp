#include "MenuUi.hpp"

#include "Audio.hpp"
#include "ButtonIcons.hpp"
#include "Lang.hpp"
#include "Ui.hpp"

namespace menu {

namespace {
int FirstGamepad()
{
    for (int i = 0; i < 4; ++i) if (IsGamepadAvailable(i)) return i;
    return -1;
}

Rectangle SettingsButton() { return {(float)ui::Width() - 230.0f, 16.0f, 214.0f, 40.0f}; }
} // namespace

void DrawCentered(const char* text, int y, int size, Color color)
{
    icons::Draw(text, ui::Width() / 2 - icons::Measure(text, size) / 2, y, size, color);
}

Keys ReadKeys()
{
    const int pad = FirstGamepad();
    auto padPressed = [pad](int button) { return pad >= 0 && IsGamepadButtonPressed(pad, button); };
    Keys k;
    k.left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    k.right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    k.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
    k.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    k.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                padPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    k.start = padPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
    k.back = IsKeyPressed(KEY_ESCAPE) || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    k.settings = IsKeyPressed(KEY_ESCAPE) || padPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
    return k;
}

bool UpdateSelection(int& selected, const Rectangle* fields, int count, bool vertical, bool click)
{
    const int before = selected;
    const Keys keys = ReadKeys();
    if (keys.left || (vertical && keys.up)) selected = (selected + count - 1) % count;
    if (keys.right || (vertical && keys.down)) selected = (selected + 1) % count;
    for (int i = 0; i < count && i < 9; ++i) if (IsKeyPressed(KEY_ONE + i)) selected = i;
    bool confirmed = keys.confirm || keys.start;

    // Mysz: najechanie zaznacza, kliknięcie zatwierdza
    const Vector2 mouse = ui::Mouse();
    const Vector2 md = GetMouseDelta();
    for (int i = 0; i < count; ++i) {
        if (!CheckCollisionPointRec(mouse, fields[i])) continue;
        if (md.x != 0.0f || md.y != 0.0f) selected = i;
        if (click && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { selected = i; confirmed = true; }
    }
    if (confirmed) audio::Play("menu_ok");
    else if (selected != before) audio::Play("menu_wybor");
    return confirmed;
}

void DrawSettingsButton()
{
    const Rectangle r = SettingsButton();
    const bool hover = CheckCollisionPointRec(ui::Mouse(), r);
    DrawRectangleRec(r, BUTTON);
    DrawRectangleLinesEx(r, 2.0f, hover ? ACCENT : Fade(WHITE, 0.25f));
    const char* text = Tr().settingsButton;
    DrawText(text, (int)(r.x + (r.width - (float)MeasureText(text, 20)) * 0.5f), (int)r.y + 10, 20, hover ? WHITE : LIGHTGRAY);
}

bool SettingsRequested()
{
    return ReadKeys().settings ||
           (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(ui::Mouse(), SettingsButton()));
}

} // namespace menu
