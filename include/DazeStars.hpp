#pragma once

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <cmath>

// Gwiazdki krążące wokół głowy ogłuszonej postaci. Zawsze zwrócone do kamery, a głowa zasłania te z tyłu.
// Rysować między BeginMode3D i EndMode3D: kierunek kamery bierze z bieżącego widoku.
namespace dazestars {

constexpr int kCount = 5;
constexpr float kSize = 0.13f;      // m, od środka do czubka
constexpr float kOrbit = 5.5f;      // rad/s
constexpr Color kGold = {255, 214, 40, 255}, kEdge = {70, 40, 10, 255};

inline void Star(Vector3 at, Vector3 right, Vector3 up, float size, float angle, Color c)
{
    const auto rim = [&](int i) {
        const float a = angle + (float)i * PI / 5.0f, r = (i % 2) ? size * 0.5f : size;
        return Vector3Add(at, Vector3Add(Vector3Scale(right, std::sin(a) * r), Vector3Scale(up, std::cos(a) * r)));
    };
    for (int i = 0; i < 10; ++i) DrawTriangle3D(at, rim(i + 1), rim(i), c);
}

// center i up: środek i oś okręgu, amount 0..1: pojawianie się i znikanie
inline void Draw(Vector3 center, Vector3 up, float radius, float time, float amount)
{
    if (amount <= 0.0f) return;
    const Matrix view = rlGetMatrixModelview();
    const Vector3 camRight = {view.m0, view.m4, view.m8}, camUp = {view.m1, view.m5, view.m9}, toCam = {view.m2, view.m6, view.m10};
    const Vector3 side = Vector3Normalize(Vector3CrossProduct(up, {0.0f, 0.0f, 1.0f}));
    const Vector3 front = Vector3CrossProduct(side, up);
    for (int i = 0; i < kCount; ++i) {
        const float a = time * kOrbit + (float)i * 2.0f * PI / (float)kCount;
        const float r = radius * (0.6f + 0.4f * amount);  // wylatują z głowy
        Vector3 at = Vector3Add(center, Vector3Add(Vector3Scale(side, std::cos(a) * r), Vector3Scale(front, std::sin(a) * r)));
        at = Vector3Add(at, Vector3Scale(up, 0.05f * std::sin(a * 2.0f + time * 3.0f)));
        const float size = kSize * amount, tilt = 0.35f * std::sin(time * 6.0f + (float)i * 1.7f);
        Star(at, camRight, camUp, size * 1.35f, tilt, kEdge);  // ciemny obrys, żeby było je widać też na jasnym tle
        Star(Vector3Add(at, Vector3Scale(toCam, 0.015f)), camRight, camUp, size, tilt, kGold);
    }
}

} // namespace dazestars
