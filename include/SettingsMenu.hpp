#pragma once

#include <functional>

// Menu ustawień (Esc / Options): rozdzielczość, tryb ekranu, język, lista sterowania i wyjście z gry.
// Zmiany działają od razu i są zapisywane. Gra pod menu stoi.
//  - inGame: napis "Wróć do gry" zamiast "Wróć",
//  - drawScene: rysuje tło (świat gry); bez niego tło jest jednolite.
// Zwraca false, gdy gracz wybrał wyjście z gry albo zamknął okno.
bool RunSettingsMenu(bool inGame, const std::function<void()>& drawScene = {});
