#pragma once

#include <raylib.h>

// Wspólny wygląd i sterowanie menu (język, postać, ustawienia)
namespace menu {

constexpr Color BACKGROUND = {22, 30, 22, 255};
constexpr Color BUTTON = {45, 55, 45, 255};
constexpr Color SELECTED = {140, 25, 45, 255};  // buraczkowy
constexpr Color ACCENT = {255, 200, 40, 255};

void DrawCentered(const char* text, int y, int size, Color color);

// Klawiatura i pad, wciśnięte w tej klatce
struct Keys {
    bool left = false, right = false, up = false, down = false;
    bool confirm = false;   // Enter, Spacja, Krzyżyk
    bool start = false;     // Options / Start
    bool back = false;      // Esc, Kółko
    bool settings = false;  // Esc, Trójkąt
};
Keys ReadKeys();

// Klawiatura, pad i mysz: zmienia zaznaczenie (selected) spośród count pól.
// Zwraca true, gdy gracz zatwierdził wybór w tej klatce.
// vertical: góra / dół też zmienia zaznaczenie. click: kliknięcie w pole zatwierdza.
bool UpdateSelection(int& selected, const Rectangle* fields, int count, bool vertical = true, bool click = true);

// Przycisk "Ustawienia" w prawym górnym rogu ekranów przed startem gry
void DrawSettingsButton();
bool SettingsRequested();  // przycisk, Esc albo Trójkąt

} // namespace menu
