#include "Portal.hpp"

#include <raymath.h>
#include <rlgl.h>
#include <cmath>
#include <initializer_list>

namespace {
constexpr float kRadius = 1.25f;     // m, wnętrze pierścienia
constexpr float kCenter = 1.5f;      // m nad ziemią
constexpr float kGrow = 0.7f;        // s otwierania
constexpr float kDepth = 0.75f;      // m od płaszczyzny portalu, tak blisko to już wejście
constexpr int kSegments = 40;
constexpr Color kInner = {70, 20, 120, 255};
constexpr Color kSwirl = {175, 85, 255, 255};
constexpr Color kRim = {235, 190, 255, 255};

// Bryły portalu są w układzie: x = w bok, y = w górę, z = przód
Vector3 Ring(float angle, float r, float z) { return {r * std::cos(angle), kCenter + r * std::sin(angle), z}; }

void Quad3(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color ab, Color cd)
{
    rlColor4ub(ab.r, ab.g, ab.b, ab.a);
    rlVertex3f(a.x, a.y, a.z);
    rlVertex3f(b.x, b.y, b.z);
    rlColor4ub(cd.r, cd.g, cd.b, cd.a);
    rlVertex3f(c.x, c.y, c.z);
    rlVertex3f(d.x, d.y, d.z);
}
} // namespace

void Portal::Open(Vector3 position, float yaw)
{
    open_ = true;
    pos_ = position;
    yaw_ = yaw;
    t_ = 0.0f;
}

Vector3 Portal::Center() const { return {pos_.x, pos_.y + kCenter, pos_.z}; }

bool Portal::Update(Vector3 player, float dt)
{
    if (!open_) return false;
    t_ += dt;
    if (t_ < kGrow) return false;
    const Vector3 d = Vector3Subtract(player, pos_);
    const float front = d.x * std::sin(yaw_) + d.z * std::cos(yaw_), side = d.x * std::cos(yaw_) - d.z * std::sin(yaw_);
    return std::fabs(front) < kDepth && std::fabs(side) < kRadius;
}

void Portal::Draw() const
{
    if (!open_) return;
    const float grow = 1.0f - std::pow(1.0f - Clamp(t_ / kGrow, 0.0f, 1.0f), 3.0f);
    const float step = 2.0f * PI / (float)kSegments;

    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlPushMatrix();
    rlTranslatef(pos_.x, pos_.y, pos_.z);
    rlRotatef(yaw_ * RAD2DEG, 0.0f, 1.0f, 0.0f);

    // poświata na ziemi
    rlBegin(RL_QUADS);
    for (int i = 0; i < kSegments; ++i) {
        const float a = step * (float)i, b = a + step, r = 2.4f * grow;
        Quad3({0, 0.02f, 0}, {0, 0.02f, 0}, {r * std::cos(b), 0.02f, r * std::sin(b)}, {r * std::cos(a), 0.02f, r * std::sin(a)}, Fade(kSwirl, 0.55f), Fade(kSwirl, 0.0f));
    }
    rlEnd();

    // wnętrze i wir: ramiona zawijają się do środka
    rlBegin(RL_QUADS);
    for (int i = 0; i < kSegments; ++i) {
        const float a = step * (float)i, b = a + step;
        Quad3(Ring(a, 0, 0), Ring(b, 0, 0), Ring(b, kRadius * grow, 0), Ring(a, kRadius * grow, 0), Color{20, 5, 45, 255}, kInner);
    }
    for (int arm = 0; arm < 5; ++arm) {
        for (int i = 0; i < 14; ++i) {
            const float k0 = (float)i / 14.0f, k1 = (float)(i + 1) / 14.0f;
            const float base = 2.0f * PI * (float)arm / 5.0f + t_ * 1.6f;
            const float a0 = base + k0 * 3.2f, a1 = base + k1 * 3.2f, w0 = 0.34f * k0, w1 = 0.34f * k1;
            const float r0 = kRadius * grow * k0, r1 = kRadius * grow * k1;
            for (float z : {0.02f, -0.02f})
                Quad3(Ring(a0, r0, z), Ring(a0 + w0, r0, z), Ring(a1 + w1, r1, z), Ring(a1, r1, z), Fade(kSwirl, 0.25f + 0.65f * k0), Fade(kSwirl, 0.25f + 0.65f * k1));
        }
    }
    rlEnd();

    // pierścień z falującym brzegiem
    rlBegin(RL_QUADS);
    for (int i = 0; i < kSegments; ++i) {
        const float a = step * (float)i, b = a + step;
        const auto outer = [&](float angle) { return (kRadius + 0.13f + 0.05f * std::sin(angle * 7.0f + t_ * 5.0f)) * grow; };
        const float in = (kRadius - 0.03f) * grow;
        for (float z : {0.07f, -0.07f}) Quad3(Ring(a, in, z), Ring(b, in, z), Ring(b, outer(b), z), Ring(a, outer(a), z), kRim, kSwirl);
        Quad3(Ring(a, outer(a), -0.07f), Ring(b, outer(b), -0.07f), Ring(b, outer(b), 0.07f), Ring(a, outer(a), 0.07f), kSwirl, kSwirl);
        Quad3(Ring(a, in, -0.07f), Ring(b, in, -0.07f), Ring(b, in, 0.07f), Ring(a, in, 0.07f), kRim, kRim);
    }
    rlEnd();
    rlDrawRenderBatchActive();

    // iskry lecące do środka i słup światła, widoczny z daleka
    rlDisableDepthMask();
    rlBegin(RL_QUADS);
    for (int i = 0; i < 26; ++i) {
        const float seed = (float)i * 2.399f, life = std::fmod(t_ * 0.55f + (float)i * 0.137f, 1.0f);
        const float r = (2.1f - 1.0f * life) * grow, a = seed + life * 1.8f, s = 0.05f * (1.0f - life) + 0.015f;
        const Vector3 p = Ring(a, r, 0.5f * std::sin(seed * 3.0f) * (1.0f - life));
        const Color c = Fade(kRim, std::sin(life * PI));
        Quad3({p.x - s, p.y - s, p.z}, {p.x + s, p.y - s, p.z}, {p.x + s, p.y + s, p.z}, {p.x - s, p.y + s, p.z}, c, c);
    }
    for (int i = 0; i < 12; ++i) {
        const float a = 2.0f * PI * (float)i / 12.0f, b = a + 2.0f * PI / 12.0f, r = 0.55f * grow, top = 16.0f * grow, low = kCenter + kRadius;
        Quad3({r * std::cos(a), low, r * std::sin(a)}, {r * std::cos(b), low, r * std::sin(b)}, {r * std::cos(b), top, r * std::sin(b)}, {r * std::cos(a), top, r * std::sin(a)}, Fade(kSwirl, 0.28f), Fade(kSwirl, 0.0f));
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlPopMatrix();
    rlEnableBackfaceCulling();
}
