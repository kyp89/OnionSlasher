#include "LanguageMenu.hpp"

#include "Lang.hpp"
#include "Platform.hpp"

#include <raylib.h>

namespace {

constexpr Color BACKGROUND = {22, 30, 22, 255};
constexpr Color BUTTON = {45, 55, 45, 255};
constexpr Color SELECTED = {140, 25, 45, 255};  // buraczkowy
constexpr Color ACCENT = {255, 200, 40, 255};

constexpr float BUTTON_WIDTH = 280.0f;
constexpr float BUTTON_HEIGHT = 110.0f;
constexpr float BUTTON_GAP = 40.0f;

struct Option {
    Language language;
    const char* label;
};
constexpr Option OPTIONS[] = {{Language::Polish, "Polski"}, {Language::English, "English"}};
constexpr int OPTION_COUNT = 2;

Rectangle ButtonRect(int index)
{
    const float total = OPTION_COUNT * BUTTON_WIDTH + (OPTION_COUNT - 1) * BUTTON_GAP;
    const float x = ((float)GetScreenWidth() - total) * 0.5f + (float)index * (BUTTON_WIDTH + BUTTON_GAP);
    const float y = (float)GetScreenHeight() * 0.5f - BUTTON_HEIGHT * 0.5f + 20.0f;
    return {x, y, BUTTON_WIDTH, BUTTON_HEIGHT};
}

void DrawCentered(const char* text, int y, int size, Color color)
{
    DrawText(text, GetScreenWidth() / 2 - MeasureText(text, size) / 2, y, size, color);
}

int FirstGamepad()
{
    for (int i = 0; i < 4; ++i) if (IsGamepadAvailable(i)) return i;
    return -1;
}

} // namespace

bool RunLanguageMenu()
{
    int selected = CurrentLanguage() == Language::Polish ? 0 : 1;
    platform::UnlockCursor();

    while (platform::NextFrame()) {
        const int pad = FirstGamepad();
        auto padPressed = [pad](int button) { return pad >= 0 && IsGamepadButtonPressed(pad, button); };

        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_A) ||
            padPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_UP))
            selected = (selected + OPTION_COUNT - 1) % OPTION_COUNT;
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_D) ||
            padPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || padPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
            selected = (selected + 1) % OPTION_COUNT;
        if (IsKeyPressed(KEY_ONE)) selected = 0;
        if (IsKeyPressed(KEY_TWO)) selected = 1;
        bool confirmed = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                         padPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || padPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);

        // Mysz: najechanie zaznacza, kliknięcie zatwierdza
        const Vector2 mouse = GetMousePosition();
        const Vector2 md = GetMouseDelta();
        for (int i = 0; i < OPTION_COUNT; ++i) {
            if (CheckCollisionPointRec(mouse, ButtonRect(i))) {
                if (md.x != 0.0f || md.y != 0.0f) selected = i;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { selected = i; confirmed = true; }
            }
        }

        // podpowiedź w języku aktualnie zaznaczonym
        SetLanguage(OPTIONS[selected].language);

        BeginDrawing();
        ClearBackground(BACKGROUND);
        const int cy = GetScreenHeight() / 2;
        DrawCentered("Onion Slasher", cy - 200, 64, ACCENT);
        DrawCentered("Wybierz jezyk / Choose language", cy - 110, 26, LIGHTGRAY);

        for (int i = 0; i < OPTION_COUNT; ++i) {
            const Rectangle r = ButtonRect(i);
            const bool sel = i == selected;
            DrawRectangleRec(r, sel ? SELECTED : BUTTON);
            DrawRectangleLinesEx(r, sel ? 4.0f : 2.0f, sel ? ACCENT : Fade(WHITE, 0.25f));
            const int size = 40;
            DrawText(OPTIONS[i].label, (int)(r.x + (r.width - (float)MeasureText(OPTIONS[i].label, size)) * 0.5f),
                     (int)(r.y + (r.height - (float)size) * 0.5f), size, WHITE);
            DrawText(TextFormat("[%d]", i + 1), (int)r.x + 10, (int)r.y + 8, 18, Fade(WHITE, 0.5f));
        }
        DrawCentered(Tr().menuHint, cy + 130, 20, GRAY);
        EndDrawing();

        if (confirmed) {
            SaveLanguageSetting();
            platform::LockCursor();  // dalej mysz steruje kamerą
            return true;
        }
    }
    return false;
}
