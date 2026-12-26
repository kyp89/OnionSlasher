#include "EnemyPool.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kSpawnRadius = 6.0f;    // m od środka areny (tam startuje gracz)
constexpr float kSpawnSpacing = 2.4f;   // m między sąsiadami, wzdłuż łuku
constexpr float kSpawnMinDistance = 5.0f;  // m od gracza, bliżej przeciwnik się nie pojawi (mapa z Blendera)
constexpr float kLeapAfterShove = 1.0f;     // s na zaczęcie doskoku po odepchnięciu
constexpr float kLeapAfterShoveMin = 2.6f;  // m: bliżej (gracz oparł się o ścianę) nie skacze
constexpr float kLaneWidth = 0.9f;         // m od linii ataku dystansowego, bliżej nie może stać inny przeciwnik

float Rand(float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; }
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
    for (Dummy* d : Everyone()) d->Unload();
}

std::vector<Dummy*> EnemyPool::Everyone() const
{
    std::vector<Dummy*> out;
    for (auto& d : all_) out.push_back(d.get());
    for (auto& d : bosses_) out.push_back(d.get());
    return out;
}

void EnemyPool::LoadBosses(const std::vector<BossDef>& defs, const WeaponList& weapons, Shader shader)
{
    bosses_.clear();
    for (const BossDef& def : defs) {
        const Weapon* weapon = weapons.Find(def.weapon);
        auto d = std::make_unique<Dummy>();
        d->autoRespawn = false;
        if (!weapon || !d->Load(def.model, weapon, shader, {0.0f, 0.0f, kSpawnRadius}, PI)) {
            TraceLog(LOG_WARNING, "BOSSOWIE: pomijam %s (model %s, bron %s)", def.id.c_str(), def.model.c_str(), def.weapon.c_str());
            continue;
        }
        d->MakeBoss(def);
        bosses_.push_back(std::move(d));
    }
}

Dummy* EnemyPool::PickBoss() const
{
    std::vector<Dummy*> here;
    if (!bossMap_.empty()) for (auto& d : bosses_) if (d->Boss()->map == bossMap_) here.push_back(d.get());
    return here.empty() ? nullptr : here[GetRandomValue(0, (int)here.size() - 1)];
}

void EnemyPool::SetBossMap(const std::string& mapWithArena)
{
    bossMap_ = mapWithArena;
    if (gate_ == Gate::ToArena && !PickBoss()) gate_ = Gate::None;  // następna klatka zacznie zwykłą walkę
}

void EnemyPool::EnterArena(const GameMap* arena, Vector3 playerPos)
{
    Dummy* boss = PickBoss();
    if (!boss) return;
    map_ = arena;
    lastTarget_ = playerPos;
    gate_ = Gate::None;
    inArena_ = true;
    ++round_;
    boss->SetBossLevel(bossesBeaten_);
    StartActive({boss});
}

void EnemyPool::LeaveArena(const GameMap* map, Vector3 playerPos)
{
    map_ = map;
    lastTarget_ = playerPos;
    NextPool();
}

void EnemyPool::SummonPortal()
{
    if (inArena_ || gate_ != Gate::None || !PickBoss()) return;
    bool alive = false;
    for (Dummy* d : active_) alive = alive || d->Body().IsAlive();
    if (alive) --round_;  // przerwana walka nie jest wygraną rundą
    active_.clear();
    counted_.clear();
    leaper_ = nullptr;
    gate_ = Gate::ToArena;
}

void EnemyPool::OnPlayerRespawned()
{
    if (!inArena_ || bossRules_.freshAfterDeath <= 0.0f) return;
    for (Dummy* d : active_)
        if (d->Body().IsAlive()) { lastTarget_ = map_->Start().pos; StartActive({d}); return; }
}

void EnemyPool::SetBossRules(const BossRules& rules)
{
    bossRules_ = rules;
    for (auto& d : bosses_) d->SetBossStats(true, rules);
}

void EnemyPool::OnSettingsChanged(bool reset)
{
    for (Dummy* d : Everyone()) d->OnSettingsChanged(reset);
}

void EnemyPool::NextPool()
{
    ++fight_;
    ++round_;
    gate_ = Gate::None;
    inArena_ = false;
    const int extra = fightsPerExtra_ > 0 ? (fight_ - 1) / fightsPerExtra_ : 0;
    const int count = std::max(1, std::min({1 + extra, maxAtOnce_, (int)all_.size()}));

    // losowi, ale każdy najwyżej raz
    std::vector<Dummy*> next;
    for (auto& d : all_) next.push_back(d.get());
    for (int i = 0; i < count; ++i) std::swap(next[i], next[GetRandomValue(i, (int)next.size() - 1)]);
    next.resize(count);
    StartActive(next);
}

void EnemyPool::StartActive(const std::vector<Dummy*>& enemies)
{
    const int count = (int)enemies.size();
    active_ = enemies;
    counted_.assign(count, false);

    const std::vector<GameMap::Spot> spots = SpawnSpots(count);
    for (int i = 0; i < count; ++i) active_[i]->Spawn(spots[i].pos, spots[i].yaw);
    rangedTimer_ = Rand(0.2f, 0.6f) * ranged_.pauseMax;  // walka nie zaczyna się od razu od butelki
    rangedSecond_ = false;
    rangedWait_ = 0.0f;
    leaper_ = nullptr;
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
    if (cleared && gate_ == Gate::None) {
        if (inArena_) { gate_ = Gate::Back; ++bossesBeaten_; }
        else if ((int)bossRules_.fightsPerPortal > 0 && fight_ % (int)bossRules_.fightsPerPortal == 0 && PickBoss()) gate_ = Gate::ToArena;
        else NextPool();
    }
    if (!inArena_) {  // boss ma własne ataki specjalne
        UpdateShove(target, dt);
        UpdateRanged(target, dt);
    }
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

bool EnemyPool::LaneClear(int from, Vector3 to) const
{
    const Vector3 a = active_[from]->Body().Position();
    if (HasMap()) {
        Vector3 waypoint;
        if (map_->Detour(a, to, waypoint) || map_->ShotClear({a.x, 1.2f, a.z}, {to.x, 1.2f, to.z}) < 1.0f) return false;
    }
    const Vector2 d = {to.x - a.x, to.z - a.z};
    for (int i = 0; i < Count(); ++i) {
        const Player& other = active_[i]->Body();
        if (i == from || !other.IsAlive()) continue;
        const Vector2 o = {other.Position().x - a.x, other.Position().z - a.z};
        const float t = Clamp(Vector2DotProduct(o, d) / std::fmax(Vector2LengthSqr(d), 0.01f), 0.0f, 1.0f);
        if (Vector2Distance(o, Vector2Scale(d, t)) < kLaneWidth) return false;
    }
    return true;
}

void EnemyPool::OnShoveLanded(int i)
{
    for (Dummy* d : active_) d->ForgetPress();  // gracz jest już dalej od wszystkich
    if (Rand(0.0f, 99.99f) >= press_.leapChance) return;
    leaper_ = active_[i];
    leaperTime_ = kLeapAfterShove;
}

void EnemyPool::UpdateShove(const Player& target, float dt)
{
    bool busy = false;
    for (Dummy* d : active_) {
        d->TrackPress(target, press_, dt);
        busy = busy || d->Body().IsShoving() || d->Body().IsLeaping();
    }

    if (leaper_) {
        leaperTime_ -= dt;
        const Player& body = leaper_->Body();
        if (leaperTime_ <= 0.0f || !body.IsAlive() || !target.IsAlive()) { leaper_ = nullptr; return; }
        const int i = (int)(std::find(active_.begin(), active_.end(), leaper_) - active_.begin());
        const float dist = std::hypot(target.Position().x - body.Position().x, target.Position().z - body.Position().z);
        if (body.IsShoving() || dist < kLeapAfterShoveMin || !LaneClear(i, target.Position())) return;
        RangedRules rules = ranged_;
        rules.leapCost = 0.0f;  // pod naporem rzadko ma na to staminę
        if (!leaper_->Leap(rules)) return;
        leaper_ = nullptr;
        rangedTimer_ = std::fmax(rangedTimer_, ranged_.pauseMin);  // zaraz potem nie leci jeszcze butelka
        return;
    }
    if (busy || !target.IsTargetable()) return;  // jeden naraz
    for (Dummy* d : active_) if (d->WantsShove(press_) && d->Shove(press_)) return;
}

// Kto teraz zaatakuje z daleka. Zwykle jeden naraz; gracz musi go mieć przed sobą, żeby zobaczyć zamach
void EnemyPool::UpdateRanged(const Player& target, float dt)
{
    rangedTimer_ -= dt;
    if (rangedTimer_ > 0.0f || leaper_ || !target.IsTargetable()) return;
    if (!rangedSecond_)
        for (const Dummy* d : active_) if (d->Body().IsLeaping() || d->Body().IsThrowing() || d->Body().IsShoving()) return;

    struct Option { int enemy; bool leap; };
    std::vector<Option> options;
    std::vector<int> close;  // za blisko na atak z daleka, ale mogą odejść
    for (int i = 0; i < Count(); ++i) {
        const Player& body = active_[i]->Body();
        if (!body.IsTargetable() || body.IsAttacking() || body.IsThrowing() || body.IsStunned() || body.IsDodging() || body.IsBlocking()) continue;
        const Vector3 to = Vector3Subtract(body.Position(), target.Position());
        const float dist = std::hypot(to.x, to.z);
        if (Vector3DotProduct(target.Forward(), to) <= 0.0f) continue;
        const bool leap = dist >= ranged_.leapMin && dist <= ranged_.leapMax && body.Stamina() >= ranged_.leapCost;
        const bool bottle = dist >= ranged_.throwMin && dist <= ranged_.throwMax && body.Stamina() >= ranged_.throwCost;
        const float nearest = std::fmin(ranged_.leapMin, ranged_.throwMin);
        if (dist < nearest && !body.IsLeaping() && LaneClear(i, target.Position())) close.push_back(i);
        if ((!leap && !bottle) || !LaneClear(i, target.Position())) continue;
        options.push_back({i, leap && (!bottle || Rand(0.0f, 100.0f) < ranged_.leapChance)});
    }
    if (options.empty()) {
        for (const Dummy* d : active_) if (d->IsBackingOff()) return;
        rangedWait_ += dt;
        if (ranged_.backOffAfter <= 0.0f || rangedWait_ < ranged_.backOffAfter || close.empty()) return;
        rangedWait_ = 0.0f;
        active_[close[GetRandomValue(0, (int)close.size() - 1)]]->BackOff(4.0f, std::fmin(ranged_.leapMin, ranged_.throwMin) + 0.4f);
        return;
    }
    rangedWait_ = 0.0f;
    const Option pick = options[GetRandomValue(0, (int)options.size() - 1)];
    if (!(pick.leap ? active_[pick.enemy]->Leap(ranged_) : active_[pick.enemy]->Throw(ranged_))) return;

    rangedSecond_ = !rangedSecond_ && Rand(0.0f, 100.0f) < ranged_.secondChance;  // najwyżej dwóch pod rząd
    rangedTimer_ = rangedSecond_ ? Rand(0.2f, 0.6f) : Rand(ranged_.pauseMin, std::fmax(ranged_.pauseMin, ranged_.pauseMax));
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
    for (int i = 0; i < Count(); ++i) if (OnArena(i) && !active_[i]->Boss()) active_[i]->DrawLabels(cam, defeated_, testInfo);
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
