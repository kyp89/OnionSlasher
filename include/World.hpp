#pragma once

#include <raylib.h>
#include <vector>

#include "SeeThrough.hpp"

// Zielone podłoże w szachownicę + kilka kamieni i krzaków, żeby było widać ruch.
class World {
public:
    float size = 200.0f;

    void Load(Shader shader);
    void Unload();
    void Draw() const;
    void UpdateSeeThrough(const seethrough::Sight& sight, float opacity, float dt);  // jak w GameMap
    void DrawSeeThrough(const Camera3D& cam) const;
    void DrawGround(float y = 0.0f) const;  // samo podłoże (pod mapą z Blendera, GameMap)

private:
    struct Prop { Model* model; Vector3 pos; Vector3 scale; float yaw; Color tint; float opacity = 1.0f; };

    static void DrawProp(const Prop& p);

    Texture2D groundTex_{};
    Model ground_{};
    Model rock_{};
    Model bush_{};
    std::vector<Prop> props_;
};
