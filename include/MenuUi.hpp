#pragma once

#include <raylib.h>

// Wspólny wygląd i sterowanie ekranów przed startem gry (język, postać)
namespace menu {

constexpr Color BACKGROUND = {22, 30, 22, 255};
constexpr Color BUTTON = {45, 55, 45, 255};
constexpr Color SELECTED = {140, 25, 45, 255};  // buraczkowy
constexpr Color ACCENT = {255, 200, 40, 255};

void DrawCentered(const char* text, int y, int size, Color color);

// Klawiatura, pad i mysz: zmienia zaznaczenie (selected) spośród count pól.
// Zwraca true, gdy gracz zatwierdził wybór w tej klatce.
bool UpdateSelection(int& selected, const Rectangle* fields, int count);

} // namespace menu
