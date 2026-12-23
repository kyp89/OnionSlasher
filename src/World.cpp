#include "World.hpp"

#include <raymath.h>
#include <ctime>

void World::Load(Shader shader)
{
    // --- Podłoże: dwa odcienie zieleni w szachownicę ---
    Image img = GenImageChecked(256, 256, 128, 128, Color{86, 160, 64, 255}, Color{74, 145, 56, 255});
    groundTex_ = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&groundTex_);
    SetTextureFilter(groundTex_, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(groundTex_, TEXTURE_WRAP_REPEAT);

    Mesh plane = GenMeshPlane(size, size, 1, 1);
    const float tiling = size / 4.0f;  // jedna kratka = 2 m
    for (int i = 0; i < plane.vertexCount * 2; ++i) plane.texcoords[i] *= tiling;
    UpdateMeshBuffer(plane, 1, plane.texcoords, plane.vertexCount * 2 * sizeof(float), 0);

    ground_ = LoadModelFromMesh(plane);
    ground_.materials[0].shader = shader;
    SetMaterialTexture(&ground_.materials[0], MATERIAL_MAP_DIFFUSE, groundTex_);

    // --- Dekoracje ---
    rock_ = LoadModelFromMesh(GenMeshSphere(1.0f, 8, 10));
    rock_.materials[0].shader = shader;
    bush_ = LoadModelFromMesh(GenMeshSphere(1.0f, 10, 12));
    bush_.materials[0].shader = shader;

    SetRandomSeed(1337);
    auto rnd = [](float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; };
    for (int i = 0; i < 120; ++i) {
        Vector3 p = {rnd(-80.0f, 80.0f), 0.0f, rnd(-80.0f, 80.0f)};
        if (Vector3Length(p) < 6.0f) continue;  // nie zastawiaj miejsca startu
        if (i % 3 == 0) {
            const float s = rnd(0.5f, 1.2f);
            props_.push_back({&bush_, {p.x, s * 0.45f, p.z}, {s, s * 0.8f, s}, 0.0f, Color{40, 110, 40, 255}});
        } else {
            const float s = rnd(0.25f, 0.9f);
            const unsigned char g = (unsigned char)GetRandomValue(110, 150);
            props_.push_back({&rock_, {p.x, s * 0.2f, p.z}, {s * 1.3f, s * 0.6f, s}, rnd(0.0f, 360.0f), Color{g, g, (unsigned char)(g - 8), 255}});
        }
    }
    // stały seed jest tylko dla dekoracji; przeciwnicy i AI mają losować inaczej w każdej grze
    SetRandomSeed((unsigned int)std::time(nullptr));
}

void World::Unload()
{
    UnloadModel(ground_);
    UnloadModel(rock_);
    UnloadModel(bush_);
    UnloadTexture(groundTex_);
}

void World::DrawGround(float y) const { DrawModel(ground_, {0.0f, y, 0.0f}, 1.0f, WHITE); }

void World::Draw() const
{
    DrawGround();
    for (const Prop& p : props_) {
        DrawModelEx(*p.model, p.pos, {0.0f, 1.0f, 0.0f}, p.yaw, p.scale, p.tint);
    }
}
