#include "LanguageMenu.hpp"

#include "Lang.hpp"
#include "MenuUi.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "SettingsMenu.hpp"
#include "Ui.hpp"

#include <raylib.h>

namespace {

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
    const float x = ((float)ui::Width() - total) * 0.5f + (float)index * (BUTTON_WIDTH + BUTTON_GAP);
    const float y = (float)ui::Height() * 0.5f - BUTTON_HEIGHT * 0.5f + 20.0f;
    return {x, y, BUTTON_WIDTH, BUTTON_HEIGHT};
}

} // namespace

bool RunLanguageMenu()
{
    int selected = CurrentLanguage() == Language::Polish ? 0 : 1;
    platform::UnlockCursor();

    while (platform::NextFrame()) {
        music::Update(GetFrameTime());
        if (menu::SettingsRequested()) {
            if (RunSettingsMenu(false) == MenuResult::Quit) return false;
            selected = CurrentLanguage() == Language::Polish ? 0 : 1;  // język można zmienić też w ustawieniach
            continue;
        }
        Rectangle buttons[OPTION_COUNT];
        for (int i = 0; i < OPTION_COUNT; ++i) buttons[i] = ButtonRect(i);
        const bool confirmed = menu::UpdateSelection(selected, buttons, OPTION_COUNT);

        // podpowiedź w języku aktualnie zaznaczonym
        SetLanguage(OPTIONS[selected].language);

        BeginDrawing();
        ClearBackground(menu::BACKGROUND);
        ui::Begin();
        const int cy = ui::Height() / 2;
        menu::DrawCentered("Onion Slasher", cy - 200, 64, menu::ACCENT);
        menu::DrawCentered("Wybierz jezyk / Choose language", cy - 110, 26, LIGHTGRAY);

        for (int i = 0; i < OPTION_COUNT; ++i) {
            const Rectangle& r = buttons[i];
            const bool sel = i == selected;
            DrawRectangleRec(r, sel ? menu::SELECTED : menu::BUTTON);
            DrawRectangleLinesEx(r, sel ? 4.0f : 2.0f, sel ? menu::ACCENT : Fade(WHITE, 0.25f));
            const int size = 40;
            DrawText(OPTIONS[i].label, (int)(r.x + (r.width - (float)MeasureText(OPTIONS[i].label, size)) * 0.5f),
                     (int)(r.y + (r.height - (float)size) * 0.5f), size, WHITE);
            DrawText(TextFormat("[%d]", i + 1), (int)r.x + 10, (int)r.y + 8, 18, Fade(WHITE, 0.5f));
        }
        menu::DrawCentered(Tr().menuHint, cy + 130, 20, GRAY);
        menu::DrawSettingsButton();
        ui::End();
        EndDrawing();

        if (confirmed) {
            SaveLanguageSetting();
            return true;
        }
    }
    return false;
}
