#include "EnemyPool.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kSpawnRadius = 6.0f;    // m od środka areny (tam startuje gracz)
constexpr float kSpawnSpacing = 2.4f;   // m między sąsiadami, wzdłuż łuku
constexpr float kSpawnMinDistance = 5.0f;  // m od gracza, bliżej przeciwnik się nie pojawi (mapa z Blendera)
}

bool EnemyPool::Load(const std::vector<std::pair<std::string, const Weapon*>>& variants, Shader shader)
{
    all_.clear();
    active_.clear();
    for (const auto& v : variants) {
        auto d = std::make_unique<Dummy>();
        d->autoRespawn = false;  // o odrodzeniu decyduje pula
        if (d->Load(v.first, v.second, shader, {0.0f, 0.0f, kSpawnRadius}, PI)) all_.push_back(std::move(d));
    }
    if (all_.empty()) return false;
    NextPool();
    return true;
}

void EnemyPool::Unload()
{
    for (auto& d : all_) d->Unload();
}

void EnemyPool::OnSettingsChanged(bool reset)
{
    for (auto& d : all_) d->OnSettingsChanged(reset);
}

void EnemyPool::NextPool()
{
    ++fight_;
    const int extra = fightsPerExtra_ > 0 ? (fight_ - 1) / fightsPerExtra_ : 0;
    const int count = std::max(1, std::min({1 + extra, maxAtOnce_, (int)all_.size()}));

    // losowi, ale każdy najwyżej raz
    active_.clear();
    for (auto& d : all_) active_.push_back(d.get());
    for (int i = 0; i < count; ++i) std::swap(active_[i], active_[GetRandomValue(i, (int)active_.size() - 1)]);
    active_.resize(count);
    counted_.assign(count, false);

    const std::vector<GameMap::Spot> spots = SpawnSpots(count);
    for (int i = 0; i < count; ++i) active_[i]->Spawn(spots[i].pos, spots[i].yaw);
}

std::vector<GameMap::Spot> EnemyPool::SpawnSpots(int count) const
{
    std::vector<GameMap::Spot> out;
    if (HasMap() && !map_->EnemySpots().empty()) {
        // znaczniki WROG najbliżej gracza, ale nie tuż przy nim; twarzą do niego
        std::vector<GameMap::Spot> spots = map_->EnemySpots();
        auto dist = [&](const GameMap::Spot& s) {
            const float d = Vector3Distance(s.pos, lastTarget_);
            return d < kSpawnMinDistance ? 1000.0f - d : d;
        };
        std::sort(spots.begin(), spots.end(), [&](const auto& a, const auto& b) { return dist(a) < dist(b); });
        for (int i = 0; i < count; ++i) {
            GameMap::Spot s = spots[i % spots.size()];
            const int lap = i / (int)spots.size();  // znaczników mniej niż przeciwników: kolejni stają obok
            if (lap > 0) s.pos = map_->PushOut({s.pos.x + kSpawnSpacing * (float)lap, 0.0f, s.pos.z});
            s.yaw = std::atan2(lastTarget_.x - s.pos.x, lastTarget_.z - s.pos.z);
            out.push_back(s);
        }
        return out;
    }
    // na łuku wokół środka areny, twarzą do niego; mapa bez znaczników: wokół startu, wzdłuż jego kierunku
    const GameMap::Spot c = HasMap() ? map_->Start() : GameMap::Spot{{0.0f, 0.0f, 0.0f}, 0.0f};
    for (int i = 0; i < count; ++i) {
        const float a = c.yaw + ((float)i - (float)(count - 1) * 0.5f) * kSpawnSpacing / kSpawnRadius;
        Vector3 p = {c.pos.x + kSpawnRadius * std::sin(a), 0.0f, c.pos.z + kSpawnRadius * std::cos(a)};
        if (HasMap()) p = map_->PushOut(p);
        out.push_back({p, a + PI});
    }
    return out;
}

void EnemyPool::Update(const Player& target, float dt)
{
    if (all_.empty()) return;
    lastTarget_ = target.Position();
    bool cleared = true;
    for (int i = 0; i < Count(); ++i) {
        if (!active_[i]->Body().IsAlive() && !counted_[i]) { counted_[i] = true; ++defeated_; }
        if (OnArena(i)) cleared = false;
    }
    if (cleared) NextPool();
    for (int i = 0; i < Count(); ++i) {
        if (!OnArena(i)) continue;
        if (!HasMap()) { active_[i]->Update(target, dt); continue; }
        Player& body = active_[i]->Body();
        const Vector3 before = body.Position();
        Vector3 waypoint;
        const bool detour = body.IsAlive() && map_->Detour(before, target.Position(), waypoint);
        active_[i]->Update(target, dt, detour ? &waypoint : nullptr);
        body.SetGroundPosition(map_->Move(before, body.Position()));
    }
}

void EnemyPool::ResolveCollisions(Player& player, float personalSpace)
{
    // przeciwnicy między sobą: obaj ustępują po połowie
    for (int i = 0; i < Count(); ++i) {
        for (int j = i + 1; j < Count(); ++j) {
            Player& a = active_[i]->Body();
            Player& b = active_[j]->Body();
            if (!a.IsAlive() || !b.IsAlive()) continue;
            const Vector3 mid = Vector3Scale(Vector3Add(a.Position(), b.Position()), 0.5f);
            a.ResolveCollision(mid, personalSpace * 0.5f);
            b.ResolveCollision(mid, personalSpace * 0.5f);
        }
    }
    if (player.IsAlive()) for (int i = 0; i < Count(); ++i)
        if (active_[i]->Body().IsAlive()) player.ResolveCollision(active_[i]->Body().Position(), personalSpace);
    if (player.IsAlive()) for (int i = 0; i < Count(); ++i)
        if (active_[i]->Body().IsAlive()) active_[i]->Body().ResolveCollision(player.Position(), personalSpace);
    if (!HasMap()) return;  // ściany na końcu: postać nie może wepchnąć drugiej w mur
    for (int i = 0; i < Count(); ++i) active_[i]->Body().SetGroundPosition(map_->PushOut(active_[i]->Body().Position()));
}

void EnemyPool::Draw() const
{
    for (int i = 0; i < Count(); ++i) if (OnArena(i)) active_[i]->Draw();
}

void EnemyPool::DrawLabels(const Camera3D& cam, bool testInfo) const
{
    for (int i = 0; i < Count(); ++i) if (OnArena(i)) active_[i]->DrawLabels(cam, defeated_, testInfo);
}

int EnemyPool::PickTarget(int current, Vector3 from, float cameraYaw, float range) const
{
    auto valid = [&](int i) {
        const Player& b = active_[i]->Body();
        return b.IsAlive() && Vector3Distance(from, b.Position()) < range;
    };
    if (current >= 0 && current < Count() && valid(current)) return current;

    const Vector3 look = {std::sin(cameraYaw), 0.0f, std::cos(cameraYaw)};
    int best = -1;
    float bestDot = -2.0f;
    for (int i = 0; i < Count(); ++i) {
        if (!valid(i)) continue;
        const Vector3 p = active_[i]->Body().Position();
        const float dot = Vector3DotProduct(look, Vector3Normalize({p.x - from.x, 0.0f, p.z - from.z}));
        if (dot > bestDot) { bestDot = dot; best = i; }
    }
    return best;
}

int EnemyPool::Nearest(Vector3 from) const
{
    int best = -1;
    float bestDist = 0.0f;
    for (int i = 0; i < Count(); ++i) {
        if (!active_[i]->Body().IsAlive()) continue;
        const float d = Vector3Distance(from, active_[i]->Body().Position());
        if (best < 0 || d < bestDist) { best = i; bestDist = d; }
    }
    return best;
}

int EnemyPool::ThreatSide() const
{
    int side = -1;
    float soonest = 0.0f;
    for (int i = 0; i < Count(); ++i) {
        const Player& b = active_[i]->Body();
        const int s = b.ThreatSide();
        if (s < 0) continue;
        const float t = std::fmax(0.0f, b.TimeToHit());  // -1 = ostrze już w fazie obrażeń
        if (side < 0 || t < soonest) { side = s; soonest = t; }
    }
    return side;
}
