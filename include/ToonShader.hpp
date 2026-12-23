#pragma once

#include <raylib.h>

// Prosty cel-shading (kilka progów światła + poświata krawędzi + mgła w oddali),
// żeby burak wyglądał podobnie jak z Toon BSDF w Blenderze.
class ToonShader {
public:
    static constexpr int MAX_BONES = 64;  // najwięcej kości jednej postaci (tablica boneMatrices w shaderze)

    bool Load();
    void Unload();

    void SetLight(Vector3 directionFromLight);
    void SetView(Vector3 cameraPos);
    void SetFog(Color fogColor, float start, float end);

    Shader Get() const { return shader_; }

private:
    Shader shader_{};
    int locLightDir_ = -1, locViewPos_ = -1, locFogColor_ = -1, locFogRange_ = -1;
};
