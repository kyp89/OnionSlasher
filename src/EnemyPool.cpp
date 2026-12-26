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

constexpr float kPulseTime = 0.9f;         // s, tyle widać skutek leczenia
constexpr Color kHealColor = {70, 235, 110, 255};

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
    for (Model* m : {&medicGear_, &throwerGear_}) {
        if (m->meshCount > 0) UnloadModel(*m);
        *m = Model{};
    }
}

std::vector<Dummy*> EnemyPool::Everyone() const
{
    std::vector<Dummy*> out;
    for (auto& d : all_) out.push_back(d.get());
    for (auto& d : helpers_) out.push_back(d.get());
    for (auto& d : bosses_) out.push_back(d.get());
    return out;
}

bool EnemyPool::LoadSupport(const std::vector<std::string>& looks, const std::string& medicGear, const std::string& throwerGear,
                            const Weapon* medicWeapon, const Weapon* throwerWeapon, Shader shader)
{
    helpers_.clear();
    medicGear_ = LoadModel(medicGear.c_str());
    throwerGear_ = LoadModel(throwerGear.c_str());
    for (Model* m : {&medicGear_, &throwerGear_})
        for (int i = 0; i < m->materialCount; ++i) m->materials[i].shader = shader;
    if (medicGear_.meshCount == 0 || throwerGear_.meshCount == 0) return false;  // bez czapki nikt by go nie poznał
    medicWeapon_ = medicWeapon;
    throwerWeapon_ = throwerWeapon;
    for (const std::string& glb : looks) {
        auto d = std::make_unique<Dummy>();
        d->autoRespawn = false;
        if (d->Load(glb, medicWeapon, shader, {0.0f, 0.0f, kSpawnRadius}, PI)) helpers_.push_back(std::move(d));
    }
    return !helpers_.empty();
}

void EnemyPool::SetSupport(const SupportRules& rules)
{
    support_ = rules;
    for (auto& d : helpers_) d->SetSupportStats(true, rules);
}

void EnemyPool::SummonSupport(Vector3 playerPos)
{
    if (inArena_ || gate_ != Gate::None) return;
    supportTest_ = true;
    Restart(playerPos);
    supportTest_ = false;
}

int EnemyPool::Stage() const
{
    for (const auto& d : bosses_) if (d->Boss()->map == bossMap_ && !d->Boss()->isMain) return bossesBeaten_;
    // Mapa bez areny nie ma mini bossów, więc liczą się walki, po których by przyszli
    const int every = (int)bossRules_.fightsPerPortal;
    return every > 0 ? (fight_ - 1) / every : 0;
}

int EnemyPool::Pressure() const
{
    return std::clamp(forcedPressure_ >= 0 ? forcedPressure_ : Stage(), 0, std::max(0, (int)pressure_.maxLevel));
}

void EnemyPool::CyclePressure()
{
    const int next = Pressure() + 1;
    forcedPressure_ = next > (int)pressure_.maxLevel ? 0 : next;
}

int EnemyPool::SupportCount() const
{
    if (helpers_.empty()) return 0;
    const int bosses = supportTest_ ? 2 : Stage();
    if (bosses <= 0) return 0;
    if (!supportTest_ && Rand(0.0f, 99.99f) >= support_.chance) return 0;
    const int most = (int)std::lround(bosses == 1 ? support_.afterFirst : support_.afterSecond);
    const int count = bosses == 1 || most < 1 ? most : GetRandomValue(1, most);
    return std::max(0, std::min({count, (int)helpers_.size(), maxAtOnce_ - 1}));  // zawsze jest z nimi ktoś, komu pomagają
}

// Rozkazy na tę klatkę i skutki leczenia
void EnemyPool::UpdateSupport(const Player& target, float dt)
{
    for (Pulse& p : pulses_) p.t += dt;
    pulses_.erase(std::remove_if(pulses_.begin(), pulses_.end(), [](const Pulse& p) { return p.t >= kPulseTime; }), pulses_.end());
    SupportView view;
    view.player = &target;
    view.pool = &active_;
    view.map = HasMap() ? map_ : nullptr;
    view.playerCanShoot = playerCanShoot_;
    for (Dummy* medic : active_) {
        if (medic->SupportRole() == Role::Fighter) continue;
        medic->Think(view, dt);
        if (!medic->Support().TakeHeal()) continue;
        pulses_.push_back({medic->Body().Position(), 0.0f, true});
        for (Dummy* d : active_) {
            if (!SupportBrain::InHealRange(*medic, *d, support_)) continue;
            const float before = d->Body().Hp();
            d->Body().Heal(d->Body().maxHp * support_.healAmount);
            if (d->Body().Hp() - before < 0.01f) continue;
            heals_.push_back({d, d->Body().Hp() - before});
            pulses_.push_back({d->Body().Position(), 0.0f, false});
        }
    }
}

void EnemyPool::DrawSupport() const
{
    const auto ring = [](Vector3 c, float r, float w, Color color) {
        constexpr int n = 56;
        for (int i = 0; i < n; ++i) {
            const float a = 2.0f * PI * (float)i / n, b = 2.0f * PI * (float)(i + 1) / n;
            const auto at = [&](float ang, float rr) { return Vector3{c.x + rr * std::sin(ang), 0.035f, c.z + rr * std::cos(ang)}; };
            DrawTriangle3D(at(a, r - w), at(a, r), at(b, r), color);
            DrawTriangle3D(at(a, r - w), at(b, r), at(b, r - w), color);
        }
    };
    for (int i = 0; i < Count(); ++i) {
        const Dummy& d = *active_[i];
        if (d.SupportRole() == Role::Fighter || !d.Body().IsTargetable()) continue;
        const Vector3 p = d.Body().Position();
        if (d.SupportRole() == Role::Thrower) { ring(p, 0.85f, 0.10f, Color{255, 150, 40, 210}); continue; }
        // krąg leczenia widać cały czas, a w trakcie zamachu wypełnia się od środka
        ring(p, support_.healRadius, 0.10f, Fade(kHealColor, 0.55f));
        ring(p, 0.85f, 0.10f, Fade(kHealColor, 0.85f));
        const float charge = d.Support().HealCharge();
        if (charge > 0.0f) ring(p, support_.healRadius * charge, std::fmin(0.5f, support_.healRadius * charge), Fade(kHealColor, 0.45f));
    }
    for (const Pulse& p : pulses_) {
        const float k = p.t / kPulseTime;
        if (p.ring) { ring(p.at, support_.healRadius, support_.healRadius * (1.0f - k) * 0.35f, Fade(kHealColor, 0.35f * (1.0f - k))); continue; }
        for (int i = 0; i < 5; ++i) {
            const float a = 2.0f * PI * (float)i / 5.0f + k * 1.5f, y = 0.5f + 1.7f * k + 0.18f * (float)(i % 3);
            const Vector3 c = {p.at.x + 0.62f * std::sin(a), y, p.at.z + 0.62f * std::cos(a)};
            const float s = 0.20f * (1.0f - k);
            DrawCubeV(c, {s * 0.34f, s, s * 0.34f}, kHealColor);
            DrawCubeV(c, {s, s * 0.34f, s * 0.35f}, kHealColor);
        }
    }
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
    if (!bossMap_.empty()) for (auto& d : bosses_) if (d->Boss()->map == bossMap_ && !d->Boss()->isMain) here.push_back(d.get());
    return here.empty() ? nullptr : here[GetRandomValue(0, (int)here.size() - 1)];
}

Dummy* EnemyPool::MainBoss() const
{
    if (!bossMap_.empty()) for (auto& d : bosses_) if (d->Boss()->map == bossMap_ && d->Boss()->isMain) return d.get();
    return nullptr;
}

void EnemyPool::StartMainBoss()
{
    mainNext_ = false;
    mainStarted_ = true;
    gate_ = Gate::None;
    ++round_;
    StartActive({MainBoss()});
}

void EnemyPool::SetBossMap(const std::string& mapWithArena)
{
    bossMap_ = mapWithArena;
    if (gate_ == Gate::ToArena && !PickBoss()) gate_ = Gate::None;  // następna klatka zacznie zwykłą walkę
}

void EnemyPool::EnterArena(const GameMap* arena, Vector3 playerPos)
{
    Dummy* boss = PickBoss();
    if (!boss && !(mainNext_ && MainBoss())) return;
    map_ = arena;
    lastTarget_ = playerPos;
    gate_ = Gate::None;
    inArena_ = true;
    if (mainNext_) { StartMainBoss(); return; }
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
    mainNext_ = false;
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
    // przeszkadzajki przychodzą dodatkowo, a gdy zabrakłoby miejsca (maxAtOnce), zamiast zwykłych przeciwników
    const int helpers = SupportCount();
    const int count = std::max(1, std::min({1 + extra, maxAtOnce_ - helpers, (int)all_.size()}));

    // losowi, ale każdy najwyżej raz
    std::vector<Dummy*> next;
    for (auto& d : all_) next.push_back(d.get());
    for (int i = 0; i < count; ++i) std::swap(next[i], next[GetRandomValue(i, (int)next.size() - 1)]);
    next.resize(count);

    // te mogą się powtarzać, np. dwóch leczących i jeden rzucający
    std::vector<Dummy*> extras;
    for (auto& d : helpers_) extras.push_back(d.get());
    for (int i = 0; i < helpers; ++i) {
        std::swap(extras[i], extras[GetRandomValue(i, (int)extras.size() - 1)]);
        const bool medic = GetRandomValue(0, 1) == 0;
        extras[i]->SetRole(medic ? Role::Medic : Role::Thrower, medic ? &medicGear_ : &throwerGear_, medic ? medicWeapon_ : throwerWeapon_);
        next.push_back(extras[i]);
    }
    StartActive(next);
}

void EnemyPool::StartActive(const std::vector<Dummy*>& enemies)
{
    const int count = (int)enemies.size();
    active_ = enemies;
    counted_.assign(count, false);

    const std::vector<GameMap::Spot> spots = SpawnSpots(count);
    for (int i = 0; i < count; ++i) active_[i]->Spawn(spots[i].pos, spots[i].yaw);
    rangedTimer_ = backOffTimer_ = Rand(0.2f, 0.6f) * ranged_.pauseMax;  // walka nie zaczyna się od razu od butelki
    rangedSecond_ = false;
    rangedWait_ = 0.0f;
    leaper_ = nullptr;
    heals_.clear();
    pulses_.clear();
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
        if (inArena_ && active_[0]->Boss()->isMain) { gate_ = Gate::Back; ++mainBeaten_; }
        else if (inArena_) {
            ++bossesBeaten_;
            if (MainDue() && MainBoss()) StartMainBoss();
            else gate_ = Gate::Back;
        }
        else if ((int)bossRules_.fightsPerPortal > 0 && fight_ % (int)bossRules_.fightsPerPortal == 0 && PickBoss()) gate_ = Gate::ToArena;
        else NextPool();
    }
    for (auto* list : {&all_, &helpers_}) for (auto& d : *list) d->SetPressure(Pressure(), pressure_);
    for (auto& d : bosses_) d->SetPressure(d->Boss()->isMain ? 0 : Pressure(), pressure_);
    UpdateSupport(target, dt);
    if (!inArena_) {  // boss ma własne ataki specjalne
        UpdateShove(target, dt);
        UpdateRanged(target, dt);
    } else {
        for (Dummy* d : active_) {
            if (!d->Boss()->repel) continue;
            d->TrackPress(target, press_, dt);
            const bool pressed = d->WantsShove(press_);
            d->Brain().SetPressed(pressed, press_);
            if (d->Brain().Current() == BossBrain::Move::Repel) d->ForgetPress();
        }
    }
    for (int i = 0; i < Count(); ++i) {
        if (!OnArena(i)) continue;
        if (!HasMap()) { active_[i]->Update(target, dt); continue; }
        Player& body = active_[i]->Body();
        const Vector3 before = body.Position();
        Vector3 waypoint;
        const bool detour = body.IsAlive() && map_->Detour(before, active_[i]->Orders().kind == SupportBrain::Order::Go ? active_[i]->Orders().to : target.Position(), waypoint);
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
    if (inArena_ || Rand(0.0f, 99.99f) >= press_.leapChance) return;  // co po odepchnięciu robi boss, wie BossBrain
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
    for (Dummy* d : active_) if (d->IsFighting() && d->WantsShove(press_) && d->Shove(press_)) return;
}

// Kto teraz zaatakuje z daleka. Zwykle jeden naraz; gracz musi go mieć przed sobą, żeby zobaczyć zamach
void EnemyPool::UpdateRanged(const Player& target, float dt)
{
    rangedTimer_ -= dt * all_[0]->Aggression();
    backOffTimer_ -= dt;
    if (rangedTimer_ > 0.0f || leaper_ || !target.IsTargetable()) return;
    if (!rangedSecond_)
        for (const Dummy* d : active_) if (d->SupportRole() == Role::Fighter) if (d->Body().IsLeaping() || d->Body().IsThrowing() || d->Body().IsShoving()) return;

    struct Option { int enemy; bool leap; };
    std::vector<Option> options;
    std::vector<int> close;  // za blisko na atak z daleka, ale mogą odejść
    for (int i = 0; i < Count(); ++i) {
        const Player& body = active_[i]->Body();
        if (active_[i]->SupportRole() != Role::Fighter) continue;  // ma własne zajęcie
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
        // agresja tego nie przyspiesza: odchodząc, przeciwnik nie bije, więc atakowałby rzadziej zamiast częściej
        if (backOffTimer_ > 0.0f) return;
        rangedWait_ += dt;
        if (ranged_.backOffAfter <= 0.0f || rangedWait_ < ranged_.backOffAfter || close.empty()) return;
        rangedWait_ = 0.0f;
        active_[close[GetRandomValue(0, (int)close.size() - 1)]]->BackOff(4.0f, std::fmin(ranged_.leapMin, ranged_.throwMin) + 0.4f);
        return;
    }
    rangedWait_ = 0.0f;
    const Option pick = options[GetRandomValue(0, (int)options.size() - 1)];
    if (!(pick.leap ? active_[pick.enemy]->Leap(ranged_) : active_[pick.enemy]->Throw(ranged_))) return;

    rangedSecond_ = !rangedSecond_ && Rand(0.0f, 100.0f) < ranged_.secondChance + pressure_.together * (float)Pressure();  // najwyżej dwóch pod rząd
    rangedTimer_ = backOffTimer_ = rangedSecond_ ? Rand(0.2f, 0.6f) : Rand(ranged_.pauseMin, std::fmax(ranged_.pauseMin, ranged_.pauseMax));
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
    DrawSupport();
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
