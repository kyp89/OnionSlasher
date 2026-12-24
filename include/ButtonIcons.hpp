#pragma once

#include <raylib.h>

#include <string>

// Napisy z obrazkami przycisków pada. W tekście (Lang.cpp) przycisk zapisuje się w klamrach, np.
// "PRZELADUJ: R / {square}", a gra rysuje w tym miejscu obrazek pasujący do podłączonego pada (PlayStation albo Xbox).
// Obrazki: assets/przyciski/<ps|xbox>/<nazwa>.png, wymuszenie zestawu: assets/przyciski/przyciski.ini.
// Nazwy są wspólne dla obu zestawów i pochodzą z PlayStation, więc {square} to na Xboksie X. Lista: NAMES w ButtonIcons.cpp.
namespace icons {

void Load(const std::string& iniPath);  // .ini leży w katalogu z zestawami; można wołać ponownie (F5)
void Unload();

int Measure(const char* text, int size);
void Draw(const char* text, int x, int y, int size, Color color);  // czarny kolor = cień, także obrazków

} // namespace icons
