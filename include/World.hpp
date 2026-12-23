#pragma once

#include <raylib.h>
#include <vector>

// Zielone podłoże w szachownicę + kilka kamieni i krzaków, żeby było widać ruch.
class World {
public:
    float size = 200.0f;

    void Load(Shader shader);
    void Unload();
    void Draw() const;
    void DrawGround(float y = 0.0f) const;  // samo podłoże (pod mapą z Blendera, GameMap)

private:
    struct Prop { Model* model; Vector3 pos; Vector3 scale; float yaw; Color tint; };

    Texture2D groundTex_{};
    Model ground_{};
    Model rock_{};
    Model bush_{};
    std::vector<Prop> props_;
};
