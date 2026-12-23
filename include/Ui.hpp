#pragma once

#include <raylib.h>

// Interfejs w umownych jednostkach, żeby napisy i menu miały ten sam rozmiar względem ekranu w każdej
// rozdzielczości: ekran ma zawsze co najmniej 1280 x 720 jednostek (dokładnie tyle przy 16:9).
// Napisy i ramki 2D rysuje się między Begin i End, a pozycje liczy z Width() i Height().
namespace ui {

float Scale();  // ile pikseli ma jednostka
int Width();
int Height();

void Begin();
void End();

Vector2 Mouse();                                         // położenie myszy
Vector2 WorldToScreen(Vector3 p, const Camera3D& cam);   // punkt świata 3D

} // namespace ui
