#include "EnemyPool.hpp"

#include <raymath.h>
#include <cmath>

namespace {
constexpr Vector3 kSpawn = {0.0f, 0.0f, 6.0f};
constexpr float kSpawnYaw = PI;         // twarzą do miejsca startu gracza
constexpr float kPairSpacing = 1.6f;    // m w bok od środka, gdy przychodzi dwóch
}

bool EnemyPool::Load(const std::vector<std::pair<std::string, const Weapon*>>& variants, Shader shader)
{
    bool ok = true;
    for (Dummy& d : slots_) {
        d.autoRespawn = false;  // o odrodzeniu decyduje pula
        ok = d.Load(variants, shader, kSpawn, kSpawnYaw) && ok;
    }
    return ok;
}

void EnemyPool::Unload()
{
    for (Dummy& d : slots_) d.Unload();
}

void EnemyPool::OnSettingsChanged(bool reset)
{
    for (Dummy& d : slots_) d.OnSettingsChanged(reset);
}

void EnemyPool::NextPool()
{
    count_ = 1;
    if (defeated_ >= soloCount_ && (float)GetRandomValue(0, 9999) / 100.0f < duoChance_) count_ = 2;
    for (int i = 0; i < count_; ++i) {
        const float side = (count_ == 1) ? 0.0f : (i == 0 ? -kPairSpacing : kPairSpacing);
        slots_[i].Spawn({kSpawn.x + side, kSpawn.y, kSpawn.z}, kSpawnYaw);  // wygląd losowany osobno dla każdego
        counted_[i] = false;
    }
}

void EnemyPool::Update(const Player& target, float dt)
{
    bool cleared = true;
    for (int i = 0; i < count_; ++i) {
        if (!slots_[i].Body().IsAlive() && !counted_[i]) { counted_[i] = true; ++defeated_; }
        if (OnArena(i)) cleared = false;
    }
    if (cleared) NextPool();
    for (int i = 0; i < count_; ++i) if (OnArena(i)) slots_[i].Update(target, dt);
}

void EnemyPool::ResolveCollisions(Player& player, float personalSpace)
{
    // przeciwnicy między sobą: obaj ustępują po połowie
    for (int i = 0; i < count_; ++i) {
        for (int j = i + 1; j < count_; ++j) {
            Player& a = slots_[i].Body();
            Player& b = slots_[j].Body();
            if (!a.IsAlive() || !b.IsAlive()) continue;
            const Vector3 mid = Vector3Scale(Vector3Add(a.Position(), b.Position()), 0.5f);
            a.ResolveCollision(mid, personalSpace * 0.5f);
            b.ResolveCollision(mid, personalSpace * 0.5f);
        }
    }
    if (!player.IsAlive()) return;
    for (int i = 0; i < count_; ++i)
        if (slots_[i].Body().IsAlive()) player.ResolveCollision(slots_[i].Body().Position(), personalSpace);
    for (int i = 0; i < count_; ++i)
        if (slots_[i].Body().IsAlive()) slots_[i].Body().ResolveCollision(player.Position(), personalSpace);
}

void EnemyPool::Draw() const
{
    for (int i = 0; i < count_; ++i) if (OnArena(i)) slots_[i].Draw();
}

void EnemyPool::DrawLabels(const Camera3D& cam) const
{
    for (int i = 0; i < count_; ++i) if (OnArena(i)) slots_[i].DrawLabels(cam, defeated_);
}

int EnemyPool::PickTarget(int current, Vector3 from, float cameraYaw, float range) const
{
    auto valid = [&](int i) {
        const Player& b = slots_[i].Body();
        return b.IsAlive() && Vector3Distance(from, b.Position()) < range;
    };
    if (current >= 0 && current < count_ && valid(current)) return current;

    const Vector3 look = {std::sin(cameraYaw), 0.0f, std::cos(cameraYaw)};
    int best = -1;
    float bestDot = -2.0f;
    for (int i = 0; i < count_; ++i) {
        if (!valid(i)) continue;
        const Vector3 p = slots_[i].Body().Position();
        const float dot = Vector3DotProduct(look, Vector3Normalize({p.x - from.x, 0.0f, p.z - from.z}));
        if (dot > bestDot) { bestDot = dot; best = i; }
    }
    return best;
}

int EnemyPool::Nearest(Vector3 from) const
{
    int best = -1;
    float bestDist = 0.0f;
    for (int i = 0; i < count_; ++i) {
        if (!slots_[i].Body().IsAlive()) continue;
        const float d = Vector3Distance(from, slots_[i].Body().Position());
        if (best < 0 || d < bestDist) { best = i; bestDist = d; }
    }
    return best;
}

int EnemyPool::ThreatSide() const
{
    int side = -1;
    float soonest = 0.0f;
    for (int i = 0; i < count_; ++i) {
        const Player& b = slots_[i].Body();
        const int s = b.ThreatSide();
        if (s < 0) continue;
        const float t = std::fmax(0.0f, b.TimeToHit());  // -1 = ostrze już w fazie obrażeń
        if (side < 0 || t < soonest) { side = s; soonest = t; }
    }
    return side;
}
