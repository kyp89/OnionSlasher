#include "ToonShader.hpp"

#include <raymath.h>

namespace {
// Przeglądarka (WebGL 1 / OpenGL ES 2): GLSL 100. Windows (OpenGL 3.3): GLSL 330.
#if defined(__EMSCRIPTEN__)
const char* kVs = R"(#version 100
precision highp float;
attribute vec3 vertexPosition;
attribute vec2 vertexTexCoord;
attribute vec3 vertexNormal;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

varying vec2 fragTexCoord;
varying vec3 fragNormal;
varying vec3 fragWorldPos;

void main()
{
    fragTexCoord = vertexTexCoord;
    fragWorldPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal   = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position  = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kFs = R"(#version 100
precision mediump float;
varying vec2 fragTexCoord;
varying vec3 fragNormal;
varying vec3 fragWorldPos;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 lightDir;   // kierunek OD światła
uniform vec3 viewPos;
uniform vec4 fogColor;
uniform vec2 fogRange;   // start, koniec

void main()
{
    vec4 base = texture2D(texture0, fragTexCoord) * colDiffuse;
    vec3 n = normalize(fragNormal);
    vec3 v = normalize(viewPos - fragWorldPos);
    if (dot(n, v) < 0.0) n = -n;

    float d = dot(n, -normalize(lightDir));
    float light = d > 0.55 ? 1.0 : (d > 0.1 ? 0.75 : 0.5);

    float rim = 1.0 - max(dot(n, v), 0.0);
    rim = smoothstep(0.72, 0.8, rim) * step(0.1, d) * 0.18;

    vec3 col = base.rgb * light + rim;

    float dist = length(viewPos - fragWorldPos);
    float fog = clamp((dist - fogRange.x) / (fogRange.y - fogRange.x), 0.0, 1.0);
    col = mix(col, fogColor.rgb, fog);

    gl_FragColor = vec4(col, base.a);
}
)";
#else
// Animację szkieletu liczy karta graficzna: raylib widzi atrybuty vertexBone* i sam wysyła macierze kości,
// zamiast co klatkę przeliczać na procesorze wszystkie wierzchołki każdej postaci. Najwyżej 64 kości
// (ToonShader::MAX_BONES). Przeglądarka nie ma tych atrybutów, więc tam zostaje liczenie na procesorze.
const char* kVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 boneMatrices[64];

out vec2 fragTexCoord;
out vec3 fragNormal;
out vec3 fragWorldPos;

void main()
{
    vec4 pos = vec4(vertexPosition, 1.0);
    vec4 nrm = vec4(vertexNormal, 0.0);
    // Broń i teren nie mają kości: dostają wagi domyślne OpenGL (0,0,0,1). Postacie mają największą wagę w x.
    if (vertexBoneWeights.x > 0.0) {
        mat4 skin = vertexBoneWeights.x * boneMatrices[int(vertexBoneIndices.x)]
                  + vertexBoneWeights.y * boneMatrices[int(vertexBoneIndices.y)]
                  + vertexBoneWeights.z * boneMatrices[int(vertexBoneIndices.z)]
                  + vertexBoneWeights.w * boneMatrices[int(vertexBoneIndices.w)];
        pos = vec4((skin * pos).xyz, 1.0);
        nrm = vec4((skin * nrm).xyz, 0.0);
    }

    fragTexCoord = vertexTexCoord;
    fragWorldPos = vec3(matModel * pos);
    fragNormal   = normalize(vec3(matNormal * nrm));
    gl_Position  = mvp * pos;
}
)";

const char* kFs = R"(#version 330
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 fragWorldPos;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 lightDir;   // kierunek OD światła
uniform vec3 viewPos;
uniform vec4 fogColor;
uniform vec2 fogRange;   // start, koniec

out vec4 finalColor;

void main()
{
    vec4 base = texture(texture0, fragTexCoord) * colDiffuse;
    vec3 n = normalize(fragNormal);
    vec3 v = normalize(viewPos - fragWorldPos);
    if (dot(n, v) < 0.0) n = -n;               // cienkie elementy widoczne z obu stron

    float d = dot(n, -normalize(lightDir));
    float light = d > 0.55 ? 1.0 : (d > 0.1 ? 0.75 : 0.5);

    float rim = 1.0 - max(dot(n, v), 0.0);
    rim = smoothstep(0.72, 0.8, rim) * step(0.1, d) * 0.18;

    vec3 col = base.rgb * light + rim;

    float dist = length(viewPos - fragWorldPos);
    float fog = clamp((dist - fogRange.x) / (fogRange.y - fogRange.x), 0.0, 1.0);
    col = mix(col, fogColor.rgb, fog);

    finalColor = vec4(col, base.a);
}
)";
#endif
} // namespace

bool ToonShader::Load()
{
    shader_ = LoadShaderFromMemory(kVs, kFs);
    if (!IsShaderValid(shader_)) return false;

    shader_.locs[SHADER_LOC_MATRIX_MVP]    = GetShaderLocation(shader_, "mvp");
    shader_.locs[SHADER_LOC_MATRIX_MODEL]  = GetShaderLocation(shader_, "matModel");
    shader_.locs[SHADER_LOC_MATRIX_NORMAL] = GetShaderLocation(shader_, "matNormal");
    shader_.locs[SHADER_LOC_COLOR_DIFFUSE] = GetShaderLocation(shader_, "colDiffuse");
    shader_.locs[SHADER_LOC_VECTOR_VIEW]   = GetShaderLocation(shader_, "viewPos");

    locLightDir_ = GetShaderLocation(shader_, "lightDir");
    locViewPos_  = shader_.locs[SHADER_LOC_VECTOR_VIEW];
    locFogColor_ = GetShaderLocation(shader_, "fogColor");
    locFogRange_ = GetShaderLocation(shader_, "fogRange");

    SetLight({-0.5f, -1.0f, 0.35f});
    SetFog(SKYBLUE, 40.0f, 95.0f);
    return true;
}

void ToonShader::Unload() { UnloadShader(shader_); }

void ToonShader::SetLight(Vector3 dir)
{
    const Vector3 d = Vector3Normalize(dir);
    SetShaderValue(shader_, locLightDir_, &d, SHADER_UNIFORM_VEC3);
}

void ToonShader::SetView(Vector3 cameraPos)
{
    SetShaderValue(shader_, locViewPos_, &cameraPos, SHADER_UNIFORM_VEC3);
}

void ToonShader::SetFog(Color c, float start, float end)
{
    const Vector4 col = ColorNormalize(c);
    const Vector2 range = {start, end};
    SetShaderValue(shader_, locFogColor_, &col, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader_, locFogRange_, &range, SHADER_UNIFORM_VEC2);
}
