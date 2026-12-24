#pragma once

#include <functional>

enum class MenuResult {
    Back,      // powrót tam, skąd menu otwarto
    Restart,   // gra od pierwszej walki, ta sama postać
    MainMenu,  // koniec rozgrywki, ekran wyboru postaci
    Quit,      // wyjście z gry albo zamknięte okno
};

// Menu ustawień (Esc / Options): rozdzielczość, tryb ekranu, język, lista sterowania i wyjście z gry.
// Zmiany działają od razu i są zapisywane. Gra pod menu stoi.
//  - inGame: menu w trakcie gry, dodatkowo "Zacznij od nowa" i "Powrót do menu" (Restart, MainMenu),
//  - drawScene: rysuje tło (świat gry); bez niego tło jest jednolite.
MenuResult RunSettingsMenu(bool inGame, const std::function<void()>& drawScene = {});
