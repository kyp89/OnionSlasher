#pragma once

#include <raylib.h>
#include <raymath.h>
#include <algorithm>
#include <string>
#include <vector>

#include "ButtonIcons.hpp"
#include "Ui.hpp"

// Napisy w świecie ("TRAFIONY!", "BLOK!") unoszące się i znikające
class FloatingTexts {
public:
    void Add(Vector3 worldPos, const std::string& text, Color color, int size = 30)
    {
        items_.push_back({worldPos, text, color, size, 0.0f});
    }

    void Update(float dt)
    {
        for (auto& it : items_) it.t += dt;
        items_.erase(std::remove_if(items_.begin(), items_.end(), [](const Item& it) { return it.t >= kLife; }), items_.end());
    }

    void Draw(const Camera3D& cam) const
    {
        const Vector3 look = Vector3Subtract(cam.target, cam.position);
        for (const auto& it : items_) {
            const float k = it.t / kLife;
            const Vector3 p = {it.pos.x, it.pos.y + 0.8f * k, it.pos.z};
            if (Vector3DotProduct(Vector3Subtract(p, cam.position), look) <= 0.0f) continue;
            const Vector2 s = ui::WorldToScreen(p, cam);
            const float a = 1.0f - k * k;
            const int x = (int)s.x - icons::Measure(it.text.c_str(), it.size) / 2;
            icons::Draw(it.text.c_str(), x + 2, (int)s.y + 2, it.size, Fade(BLACK, a));
            icons::Draw(it.text.c_str(), x, (int)s.y, it.size, Fade(it.color, a));
        }
    }

private:
    static constexpr float kLife = 0.9f;
    struct Item { Vector3 pos; std::string text; Color color; int size; float t; };
    std::vector<Item> items_;
};
