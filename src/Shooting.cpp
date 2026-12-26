#include "Shooting.hpp"

#include "EnemyPool.hpp"
#include "GameMap.hpp"
#include "ThirdPersonCamera.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kTrailTime = 0.09f;  // s
constexpr float kFlashTime = 0.05f;
constexpr float kAimMargin = 0.1f;   // m, o tyle cel jest większy dla celownika

// Odległość, w której promień (kierunek znormalizowany) wchodzi w walec postaci; -1 = mija
float HitDistance(const Player& p, Vector3 from, Vector3 dir)
{
    const Vector3 c = p.Position();
    const float r = p.hitRadius + kAimMargin;
    const float ox = from.x - c.x, oz = from.z - c.z;
    const float A = dir.x * dir.x + dir.z * dir.z, B = ox * dir.x + oz * dir.z, C = ox * ox + oz * oz - r * r;
    const float disc = B * B - A * C;
    if (A < 1e-6f || disc < 0.0f) return -1.0f;
    const float t = std::fmax((-B - std::sqrt(disc)) / A, 0.0f);
    if ((-B + std::sqrt(disc)) / A < 0.0f) return -1.0f;  // za plecami
    const float y = from.y + dir.y * t - c.y;
    return y >= 0.0f && y <= p.hitHeightMax + 0.35f ? t : -1.0f;
}

Vector3 Along(Vector3 from, Vector3 dir, float t) { return Vector3Add(from, Vector3Scale(dir, t)); }
} // namespace

Vector3 Shooting::Chest(const Player& p) { return Vector3Add(p.Position(), {0.0f, 1.2f, 0.0f}); }

Shooting::Aim Shooting::FindAim(const Player& player, const EnemyPool& pool, const GameMap& map,
                                const ThirdPersonCamera& camera, bool aiming, float coneDeg)
{
    const Weapon* gun = player.CurrentWeapon();
    const float range = gun ? gun->shotRange : 0.0f;
    const Vector3 chest = Chest(player);
    Aim aim;

    if (aiming) {
        const Camera3D& cam = camera.Get();
        const Vector3 dir = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
        // to, co jest między kamerą a graczem, się nie liczy
        const float start = std::fmax(0.0f, Vector3DotProduct(Vector3Subtract(chest, cam.position), dir));
        const Vector3 from = Along(cam.position, dir, start);
        float best = range;
        if (dir.y < -0.001f) best = std::fmin(best, from.y / -dir.y);
        best *= map.ShotClear(from, Along(from, dir, best));
        for (int i = 0; i < pool.Count(); ++i) {
            const Player& body = pool[i].Body();
            if (!body.IsTargetable()) continue;
            const float t = HitDistance(body, from, dir);
            if (t >= 0.0f && t < best) { best = t; aim.enemy = i; aim.bag = false; }
            // torba bossa: tylko gdy celownik jest na niej i nie zasłania jej ciało
            if (!pool[i].BagIsTarget()) continue;
            const Vector3 bag = pool[i].BagWorld();
            const float along = Vector3DotProduct(Vector3Subtract(bag, from), dir), r = pool[i].BagRadius() + kAimMargin * 0.5f;
            const Vector3 side = {bag.x - body.Position().x, 0.0f, bag.z - body.Position().z};
            const bool front = Vector3DotProduct(side, {dir.x, 0.0f, dir.z}) < 0.5f * Vector3Length(side);  // nie wisi za bossem
            if (front && along > 0.0f && along < range && Vector3Distance(Along(from, dir, along), bag) < r && (aim.enemy == i || along < best)) {
                best = along;
                aim.enemy = i;
                aim.bag = true;
            }
        }
        aim.point = Along(from, dir, best);
    } else {
        const Vector3 dir = camera.Forward();
        aim.point = Along(chest, dir, range);
        float best = std::cos(coneDeg * DEG2RAD);
        for (int i = 0; i < pool.Count(); ++i) {
            const Player& body = pool[i].Body();
            if (!body.IsTargetable()) continue;
            const Vector3 to = Vector3Subtract(Chest(body), chest);
            const float dot = Vector3DotProduct(dir, Vector3Normalize({to.x, 0.0f, to.z}));
            if (Vector3Length(to) > range || dot < best || map.ShotClear(chest, Chest(body)) < 1.0f) continue;
            best = dot;
            aim.enemy = i;
            aim.point = Chest(body);
        }
    }
    // celownik widzi zza ramienia więcej niż lufa: ściana przy samym graczu zatrzymuje strzał
    const float clear = map.ShotClear(chest, aim.point);
    if (clear < 1.0f) {
        aim.enemy = -1;
        aim.bag = false;
        aim.point = Vector3Lerp(chest, aim.point, clear);
    }
    return aim;
}

Shooting::Shot Shooting::Fire(Player& player, EnemyPool& pool, const GameMap& map, const Aim& aim)
{
    Shot shot;
    const Weapon* gun = player.CurrentWeapon();
    if (!gun) return shot;
    const Vector3 muzzle = player.MuzzleWorld(), chest = Chest(player);
    const Vector3 dir = Vector3Normalize(Vector3Subtract(aim.point, chest));
    Player* body = aim.enemy >= 0 ? &pool[aim.enemy].Body() : nullptr;
    shot.enemy = aim.enemy;

    const float accuracy = player.Accuracy();
    const int pellets = std::max(1, (int)gun->pellets);
    int hits = 0;
    for (int i = 0; i < pellets; ++i) {
        const float spread = (float)GetRandomValue(-100, 100) / 100.0f, lift = (float)GetRandomValue(-100, 100) / 100.0f;
        Vector3 end = aim.point;
        if (body && (float)GetRandomValue(0, 9999) < accuracy * 100.0f) {
            ++hits;
            if (pellets > 1) end = Vector3Add(end, {spread * 0.2f, lift * 0.3f, 0.0f});
        } else if (body) {  // pudło: kula mija przeciwnika z boku i leci dalej
            const Vector3 side = Vector3Normalize({dir.z, 0.0f, -dir.x});
            const float miss = std::copysign(body->hitRadius + 0.15f + 0.5f * std::fabs(spread), spread);
            end = Vector3Add(aim.point, Vector3Add(Vector3Scale(side, miss), {0.0f, 0.3f * lift, 0.0f}));
            end = Along(chest, Vector3Normalize(Vector3Subtract(end, chest)), gun->shotRange);
            end = Vector3Lerp(chest, end, map.ShotClear(chest, end));
        } else if (pellets > 1) {
            end = Vector3Add(end, Vector3Scale({spread, lift, -spread}, 0.05f * Vector3Distance(chest, end)));
        }
        trails_.push_back({muzzle, end, 0.0f});
    }
    if (hits == 0) return shot;
    if (body->IsEvading()) { shot.dodged = true; return shot; }
    if (aim.bag && pool[aim.enemy].BagIsTarget()) { shot.bag = true; pool[aim.enemy].BreakBag(); }
    const bool tough = body->bulletHealth > 0.0f;  // boss: kule ledwo go drasną
    const float damage = tough ? body->maxHp * body->bulletHealth * (float)hits / (float)pellets : gun->damage * player.damageBuff * (float)hits / (float)pellets;
    shot.result = body->ReceiveShot(player.Position(), damage, tough ? 0.0f : gun->shotStun);
    if (shot.result == Player::HitResult::Damaged) shot.focusLoss = pool[aim.enemy].OnShot(gun->shotPause * (float)hits / (float)pellets);
    return shot;
}

void Shooting::Update(float dt)
{
    for (Trail& t : trails_) t.t += dt;
    trails_.erase(std::remove_if(trails_.begin(), trails_.end(), [](const Trail& t) { return t.t >= kTrailTime; }), trails_.end());
}

void Shooting::Draw() const
{
    for (const Trail& t : trails_) {
        const float a = 1.0f - t.t / kTrailTime;
        DrawCylinderEx(t.from, t.to, 0.012f, 0.012f, 5, Fade(Color{255, 235, 150, 255}, 0.8f * a));
        if (t.t < kFlashTime) DrawSphereEx(t.from, 0.05f * (1.0f - t.t / kFlashTime) + 0.02f, 6, 8, Color{255, 210, 90, 255});
    }
}
