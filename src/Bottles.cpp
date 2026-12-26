#include "Bottles.hpp"

#include "Audio.hpp"
#include "Dummy.hpp"
#include "EnemyPool.hpp"
#include "GameMap.hpp"

#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kGravity = 9.8f;
constexpr float kSpin = 14.0f;        // rad/s
constexpr float kRadius = 0.12f;      // m
constexpr float kStep = 0.15f;        // m, najdłuższy odcinek sprawdzany naraz
constexpr float kMaxAge = 4.0f;       // s
constexpr float kShardTime = 0.7f;    // s

float Rand(float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; }
} // namespace

bool Bottles::Load(const std::string& glb, Shader shader, const Kind& kind)
{
    kind_ = kind;
    model_ = LoadModel(glb.c_str());
    for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = shader;
    return model_.meshCount > 0;
}

void Bottles::Unload()
{
    if (model_.meshCount > 0) UnloadModel(model_);
    model_ = Model{};
    Clear();
}

void Bottles::Throw(Dummy& thrower, const Player& target, const RangedRules& rules)
{
    Bottle b{};
    b.thrower = &thrower;
    b.pos = b.from = Vector3Transform({0.0f, 0.0f, 0.0f}, thrower.Body().ThrowHandWorld());
    b.damage = rules.bottleDamage;
    Vector3 aim = Vector3Add(target.Position(), {0.0f, 1.2f, 0.0f});
    if (rules.lead > 0.0f && !target.IsDodging())
        aim = Vector3Add(aim, Vector3Scale(target.Velocity(), rules.lead * Vector3Distance(aim, b.pos) / std::fmax(rules.bottleSpeed, 1.0f)));
    const Vector3 to = Vector3Subtract(aim, b.pos);
    const float flat = std::hypot(to.x, to.z);
    const float t = std::fmax(flat / std::fmax(rules.bottleSpeed, 1.0f), 0.1f);
    b.vel = {to.x / t, to.y / t + 0.5f * kGravity * t, to.z / t};
    b.axis = flat > 0.01f ? Vector3{to.z / flat, 0.0f, -to.x / flat} : Vector3{1.0f, 0.0f, 0.0f};
    bottles_.push_back(b);
}

std::vector<Bottles::Event> Bottles::Update(Player& player, const GameMap& map, float dt)
{
    std::vector<Event> events;
    for (Bottle& b : bottles_) {
        b.age += dt;
        b.angle += kSpin * dt;
        b.vel.y -= kGravity * dt;
        const Vector3 move = Vector3Scale(b.vel, dt);
        const int steps = std::max(1, (int)std::ceil(Vector3Length(move) / kStep));
        for (int i = 0; i < steps && b.age < kMaxAge; ++i) {
            const Vector3 next = Vector3Add(b.pos, Vector3Scale(move, 1.0f / (float)steps));
            if (next.y <= 0.03f || map.ShotClear(b.pos, next) < 1.0f) {
                Smash(b.pos, b.vel);
                b.age = kMaxAge;
                break;
            }
            b.pos = next;
            if (!player.TestHit(b.pos, kRadius, /*ignoreDodge*/ true)) continue;
            if (player.IsEvading()) {
                if (!b.dodged) events.push_back({b.thrower, Player::HitResult::None, true});
                b.dodged = true;
                continue;
            }
            if (b.dodged) continue;  // unik się skończył, ale butelka już go minęła
            events.push_back({b.thrower, player.ReceiveHit(b.from, -1, 0.0f, b.damage), false});
            Smash(b.pos, Vector3Scale(b.vel, -0.25f));
            b.age = kMaxAge;
        }
    }
    bottles_.erase(std::remove_if(bottles_.begin(), bottles_.end(), [](const Bottle& b) { return b.age >= kMaxAge; }), bottles_.end());

    for (Shard& s : shards_) {
        s.t += dt;
        s.vel.y -= kGravity * dt;
        s.pos = Vector3Add(s.pos, Vector3Scale(s.vel, dt));
        s.angle += s.spin * dt;
        if (s.pos.y < 0.02f) {
            s.pos.y = 0.02f;
            s.vel = {s.vel.x * 0.4f, -s.vel.y * 0.3f, s.vel.z * 0.4f};
            s.spin *= 0.4f;
        }
    }
    shards_.erase(std::remove_if(shards_.begin(), shards_.end(), [](const Shard& s) { return s.t >= kShardTime; }), shards_.end());
    return events;
}

void Bottles::Smash(Vector3 at, Vector3 vel)
{
    audio::PlayAt(kind_.smashSound, at);
    for (int i = 0; i < 16; ++i) {
        const Vector3 out = {Rand(-2.2f, 2.2f), Rand(0.6f, 3.2f), Rand(-2.2f, 2.2f)};
        shards_.push_back({at, Vector3Add(out, Vector3Scale({vel.x, 0.0f, vel.z}, 0.15f)),
                           Vector3Normalize({Rand(-1, 1), Rand(-1, 1), Rand(0.1f, 1)}), Rand(0, 2 * PI), Rand(-20, 20), Rand(0.03f, 0.08f), 0.0f});
    }
}

void Bottles::DrawBottle(const Matrix& at) const
{
    Model m = model_;
    m.transform = MatrixMultiply(MatrixScale(kind_.scale, kind_.scale, kind_.scale), at);
    DrawModel(m, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
}

void Bottles::DrawHeld(const Dummy& thrower) const
{
    if (thrower.Body().HoldsBottle() && (thrower.Boss() != nullptr) == kind_.boss) DrawBottle(thrower.Body().ThrowHandWorld());
}

void Bottles::Draw(const EnemyPool& pool) const
{
    if (model_.meshCount == 0) return;
    for (int i = 0; i < pool.Count(); ++i)
        DrawHeld(pool[i]);
    for (const Bottle& b : bottles_) {
        // obrót wokół środka butelki, a nie wokół szyjki, za którą trzymała dłoń
        const Matrix spin = MatrixMultiply(MatrixTranslate(0.0f, -0.05f * kind_.scale, 0.0f), MatrixRotate(b.axis, b.angle));
        DrawBottle(MatrixMultiply(spin, MatrixTranslate(b.pos.x, b.pos.y, b.pos.z)));
        DrawCylinder({b.pos.x, 0.012f, b.pos.z}, 0.14f, 0.14f, 0.005f, 12, Fade(BLACK, 0.3f));  // cień pokazuje, gdzie jest
    }
    rlDisableBackfaceCulling();
    for (const Shard& s : shards_) {
        const Matrix r = MatrixRotate(s.axis, s.angle);
        const float k = s.size * (1.0f - 0.6f * s.t / kShardTime);
        const Vector3 a = Vector3Add(s.pos, Vector3Transform({-k, -k * 0.6f, 0.0f}, r));
        const Vector3 b = Vector3Add(s.pos, Vector3Transform({k, -k * 0.3f, 0.0f}, r));
        const Vector3 c = Vector3Add(s.pos, Vector3Transform({0.0f, k, 0.0f}, r));
        DrawTriangle3D(a, b, c, kind_.shards);
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
