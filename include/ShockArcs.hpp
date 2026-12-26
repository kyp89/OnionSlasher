#pragma once

#include <raylib.h>
#include <raymath.h>
#include <cmath>

// Łuki elektryczne: na porażonej postaci, na kablu i torbie bossa, w polach porażenia i jako pioruny.
// Kształt zmienia się kilkanaście razy na sekundę i zależy tylko od czasu i ziarna, więc nie ma tu żadnego stanu.
// Rysować między BeginMode3D i EndMode3D.
namespace shockarcs {

constexpr float kRate = 16.0f;  // nowych kształtów na sekundę
constexpr Color kCore = {240, 252, 255, 255}, kGlow = {70, 170, 255, 255};

// Powtarzalna liczba "losowa" -1..1
inline float Noise(int a, int b)
{
    unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 32767.5f - 1.0f;
}

inline int Step(float time) { return (int)std::floor(time * kRate); }

// Łamana od from do to. bend: m, o ile odchyla się na boki
inline void Bolt(Vector3 from, Vector3 to, float time, int seed, float width, float bend, float alpha = 1.0f, int parts = 7)
{
    const int s = Step(time) * 31 + seed * 977;
    Vector3 last = from;
    for (int i = 1; i <= parts; ++i) {
        const float k = (float)i / (float)parts, off = i == parts ? 0.0f : bend;
        const Vector3 p = Vector3Add(Vector3Lerp(from, to, k), {Noise(s, i * 3) * off, Noise(s, i * 3 + 1) * off, Noise(s, i * 3 + 2) * off});
        DrawCylinderEx(last, p, width, width, 4, Fade(kCore, alpha));
        DrawCylinderEx(last, p, width * 2.6f, width * 2.6f, 5, Fade(kGlow, 0.35f * alpha));
        last = p;
    }
}

// Krótkie łuki skaczące po walcu, np. po porażonej postaci
inline void Around(Vector3 feet, float radius, float height, float time, int count, float width)
{
    const int s = Step(time);
    for (int i = 0; i < count; ++i) {
        const float a = PI * Noise(s, i * 7 + 1), b = a + 0.9f * Noise(s, i * 7 + 2);
        const float y0 = height * (0.5f + 0.5f * Noise(s, i * 7 + 3)), y1 = Clamp(y0 + 0.4f * height * Noise(s, i * 7 + 4), 0.05f, height);
        Bolt({feet.x + radius * std::cos(a), feet.y + y0, feet.z + radius * std::sin(a)},
             {feet.x + radius * std::cos(b), feet.y + y1, feet.z + radius * std::sin(b)}, time, i, width, 0.12f, 1.0f, 5);
    }
}

// Iskry wokół punktu (koniec kabla, torba)
inline void Sparks(Vector3 at, float radius, float time, int count, float width)
{
    const int s = Step(time);
    for (int i = 0; i < count; ++i)
        Bolt(at, Vector3Add(at, {radius * Noise(s, i * 5 + 1), radius * Noise(s, i * 5 + 2), radius * Noise(s, i * 5 + 3)}), time, i + 40, width, radius * 0.3f, 1.0f, 4);
}

} // namespace shockarcs
