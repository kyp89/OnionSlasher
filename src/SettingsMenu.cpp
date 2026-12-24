#include "SettingsMenu.hpp"

#include "Audio.hpp"
#include "ButtonIcons.hpp"
#include "Display.hpp"
#include "Lang.hpp"
#include "MenuUi.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "Ui.hpp"

#include <raylib.h>

#include <algorithm>
#include <string>
#include <vector>

namespace {

enum class Row { Resolution, Screen, Language, Back, Restart, MainMenu, Quit };

constexpr float ROW_WIDTH = 760.0f, ROW_HEIGHT = 42.0f, ROW_GAP = 5.0f;
constexpr float REST_HEIGHT = 371.0f;  // tytuł, sterowanie i podpowiedź, bez pól
constexpr float VALUE_X = 0.42f;     // gdzie w polu zaczyna się wartość (część szerokości)

bool HasValue(Row row) { return row == Row::Resolution || row == Row::Screen || row == Row::Language; }

std::vector<Row> Rows(bool inGame)
{
    std::vector<Row> rows;
    // W przeglądarce rozmiar ustala strona, a kartę zamyka przeglądarka
    if (!platform::WEB) rows = {Row::Resolution, Row::Screen};
    rows.insert(rows.end(), {Row::Language, Row::Back});
    if (inGame) rows.insert(rows.end(), {Row::Restart, Row::MainMenu});
    if (!platform::WEB) rows.push_back(Row::Quit);
    return rows;
}

const char* Label(Row row, bool inGame)
{
    const Strings& t = Tr();
    switch (row) {
        case Row::Resolution: return t.resolution;
        case Row::Screen:     return t.screenMode;
        case Row::Language:   return t.language;
        case Row::Back:       return inGame ? t.backToGame : t.back;
        case Row::Restart:    return t.restart;
        case Row::MainMenu:   return t.mainMenu;
        default:              return t.quitGame;
    }
}

std::string Value(Row row)
{
    const Strings& t = Tr();
    if (row == Row::Screen) return display::IsFullscreen() ? t.fullscreen : t.windowed;
    if (row == Row::Language) return t.languageName;
    const display::Resolution r = display::Current();
    std::string text = TextFormat("%d x %d", r.width, r.height);
    if (display::IsFullscreen() && r == display::Monitor()) text += t.nativeMark;
    return text;
}

void Change(Row row, int step)
{
    if (row == Row::Screen) display::SetFullscreen(!display::IsFullscreen());
    if (row == Row::Language) ToggleLanguage();
    if (row != Row::Resolution) return;
    const std::vector<display::Resolution> options = display::Options();
    const int count = (int)options.size();
    const int now = (int)(std::find(options.begin(), options.end(), display::Current()) - options.begin());
    display::SetResolution(options[(now + step + count) % count]);
}

Rectangle RowRect(int i, int count)
{
    const float height = REST_HEIGHT + (float)count * (ROW_HEIGHT + ROW_GAP);
    const float top = ((float)ui::Height() - height) * 0.5f + 78.0f;
    return {((float)ui::Width() - ROW_WIDTH) * 0.5f, top + (float)i * (ROW_HEIGHT + ROW_GAP), ROW_WIDTH, ROW_HEIGHT};
}

void DrawRow(Row row, const Rectangle& r, bool selected, bool inGame)
{
    const int size = 24;
    const int y = (int)(r.y + (r.height - (float)size) * 0.5f);
    DrawRectangleRec(r, selected ? menu::SELECTED : menu::BUTTON);
    DrawRectangleLinesEx(r, selected ? 4.0f : 2.0f, selected ? menu::ACCENT : Fade(WHITE, 0.25f));
    const char* label = Label(row, inGame);
    if (!HasValue(row)) {
        menu::DrawCentered(label, y, size, WHITE);
        return;
    }
    DrawText(label, (int)r.x + 20, y, size, WHITE);
    const float left = r.x + r.width * VALUE_X, right = r.x + r.width - 20.0f;
    const Color arrows = selected ? menu::ACCENT : GRAY;
    DrawText("<", (int)left, y, size, arrows);
    DrawText(">", (int)right - MeasureText(">", size), y, size, arrows);
    const std::string value = Value(row);
    DrawText(value.c_str(), (int)((left + right - (float)MeasureText(value.c_str(), size)) * 0.5f), y, size, WHITE);
}

void Draw(const std::vector<Row>& rows, int selected, bool inGame, const std::function<void()>& drawScene)
{
    const Strings& t = Tr();
    const int count = (int)rows.size();
    BeginDrawing();
    ClearBackground(menu::BACKGROUND);
    if (drawScene) drawScene();
    ui::Begin();
    if (drawScene) DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(BLACK, 0.6f));
    menu::DrawCentered(t.settings, (int)RowRect(0, count).y - 68, 44, menu::ACCENT);
    for (int i = 0; i < count; ++i) DrawRow(rows[i], RowRect(i, count), i == selected, inGame);

    // Sterowanie: wspólny lewy brzeg, całość na środku
    int width = 0;
    for (const char* line : t.help) width = std::max(width, icons::Measure(line, 16));
    int y = (int)RowRect(count, count).y + 14;
    for (const char* line : t.help) {
        icons::Draw(line, (ui::Width() - width) / 2, y, 16, LIGHTGRAY);
        y += 21;
    }
    menu::DrawCentered(t.settingsHint, y + 14, 18, GRAY);
    ui::End();
    EndDrawing();
}

} // namespace

MenuResult RunSettingsMenu(bool inGame, const std::function<void()>& drawScene)
{
    const std::vector<Row> rows = Rows(inGame);
    const int count = (int)rows.size();
    int selected = 0;
    bool stay = true;
    MenuResult result = MenuResult::Back;
    platform::UnlockCursor();
    audio::Play("menu_ok");

    // Najpierw klatka, potem wejście: klawisz, który otworzył menu, już go nie zamknie
    while (stay) {
        if (!platform::NextFrame()) { result = MenuResult::Quit; break; }
        music::Update(GetFrameTime());
        Draw(rows, selected, inGame, drawScene);

        const menu::Keys keys = menu::ReadKeys();
        const int before = selected;
        if (keys.up) selected = (selected + count - 1) % count;
        if (keys.down) selected = (selected + 1) % count;
        int step = keys.right ? 1 : keys.left ? -1 : 0;
        bool confirmed = keys.confirm;

        // Mysz: najechanie zaznacza, kliknięcie zatwierdza (strzałka w lewo = poprzednia wartość)
        const Vector2 mouse = ui::Mouse();
        const Vector2 moved = GetMouseDelta();
        for (int i = 0; i < count; ++i) {
            const Rectangle r = RowRect(i, count);
            if (!CheckCollisionPointRec(mouse, r)) continue;
            if (moved.x != 0.0f || moved.y != 0.0f) selected = i;
            if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) continue;
            selected = i;
            confirmed = true;
            const float value = r.x + r.width * VALUE_X;
            if (HasValue(rows[i]) && mouse.x > value && mouse.x < value + 80.0f) step = -1;
        }

        const Row row = rows[selected];
        if (HasValue(row)) {
            if (confirmed && step == 0) step = 1;
            if (step != 0) Change(row, step);
        } else if (confirmed) {
            stay = false;
            if (row == Row::Restart) result = MenuResult::Restart;
            if (row == Row::MainMenu) result = MenuResult::MainMenu;
            if (row == Row::Quit) result = MenuResult::Quit;
        }
        if (keys.back || keys.start) stay = false;

        if (!stay) audio::Play("menu_ok");
        else if (step != 0 || selected != before) audio::Play("menu_wybor");
    }
    PollInputEvents();  // klawisz, który zamknął menu, nie działa już w grze
    return result;
}
