#pragma once

#include <raylib.h>

#include <array>
#include <functional>

// Obiekty zasłaniające gracza robią się półprzezroczyste. Mapa (GameMap) i zielona arena (World) sprawdzają,
// co przecina linie od kamery do gracza, i rysują to osobno, po postaciach.
namespace seethrough {

// Linie od kamery do kilku punktów postaci: jedna linia do środka pomijałaby obiekt zasłaniający pół gracza
struct Sight {
    Vector3 from;
    std::array<Vector3, 5> to;
};
Sight LinesTo(const Camera3D& cam, Vector3 feet);

// Krycie (1 = zwykły obiekt) w następnej klatce: szybko znika, wolniej wraca, żeby nie migało w walce
float Step(float opacity, bool hides, float hiddenOpacity, float dt);

// Rysuje półprzezroczysty obiekt tak, że widać tylko jego przód, bez własnych ścian w środku.
// Obiekty podawaj od najdalszego, po wszystkim, co ma być przez nie widać
void Draw(const std::function<void()>& drawObject);

} // namespace seethrough
