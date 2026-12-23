#include "Ui.hpp"

#include <algorithm>

namespace ui {

float Scale()
{
    return std::max(std::min((float)GetScreenWidth() / 1280.0f, (float)GetScreenHeight() / 720.0f), 0.1f);
}

int Width() { return (int)((float)GetScreenWidth() / Scale() + 0.5f); }
int Height() { return (int)((float)GetScreenHeight() / Scale() + 0.5f); }

void Begin() { BeginMode2D({{0.0f, 0.0f}, {0.0f, 0.0f}, 0.0f, Scale()}); }
void End() { EndMode2D(); }

Vector2 Mouse()
{
    const Vector2 m = GetMousePosition();
    return {m.x / Scale(), m.y / Scale()};
}

Vector2 WorldToScreen(Vector3 p, const Camera3D& cam)
{
    const Vector2 s = GetWorldToScreen(p, cam);
    return {s.x / Scale(), s.y / Scale()};
}

} // namespace ui
