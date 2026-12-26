#include "Support.hpp"

#include "Dummy.hpp"
#include "GameMap.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kArrived = 0.7f;      // m
constexpr float kRunTimeout = 5.0f;   // s: tyle biegnie w jedno miejsce, potem szuka innego
constexpr float kMedicRepick = 2.0f;  // s
constexpr float kPassBy = 3.5f;       // m od gracza, bliżej nie przebiega
constexpr float kNewSpot = 4.0f;      // m: rzucacz co najmniej tak daleko zmienia pozycję
constexpr float kWounded = 0.97f;     // część życia, poniżej której jest kogo leczyć
constexpr float kChestY = 1.2f;

float Rand(float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; }
float Flat(Vector3 a, Vector3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

float SegmentDistance(Vector3 a, Vector3 b, Vector3 p)
{
    const Vector2 d = {b.x - a.x, b.z - a.z}, o = {p.x - a.x, p.z - a.z};
    const float t = Clamp(Vector2DotProduct(o, d) / std::fmax(Vector2LengthSqr(d), 0.01f), 0.0f, 1.0f);
    return Vector2Distance(o, Vector2Scale(d, t));
}

bool Clear(const GameMap* map, Vector3 a, Vector3 b)
{
    if (!map) return true;
    Vector3 waypoint;
    return !map->Detour(a, b, waypoint) && map->ShotClear({a.x, kChestY, a.z}, {b.x, kChestY, b.z}) >= 1.0f;
}

float HpPart(const Dummy& d) { return d.Body().Hp() / std::fmax(d.Body().maxHp, 0.01f); }
} // namespace

void SupportBrain::Reset(const SupportRules& rules)
{
    *this = SupportBrain{};
    healWait_ = rules.healEvery * Rand(0.6f, 1.0f);
}

bool SupportBrain::InHealRange(const Dummy& medic, const Dummy& ally, const SupportRules& rules)
{
    return &medic != &ally && ally.Body().IsAlive() && Flat(medic.Body().Position(), ally.Body().Position()) <= rules.healRadius;
}

RangedRules SupportBrain::BottleRules(const SupportRules& rules)
{
    RangedRules r;
    r.throwCost = 0.0f;  // seria nie męczy, ogranicza ją liczba butelek
    r.bottleSpeed = rules.bottleSpeed;
    r.bottleDamage = rules.bottleDamage;
    r.lead = rules.bottleLead;
    return r;
}

SupportBrain::Order SupportBrain::Update(Dummy& self, Role role, const SupportView& view, const SupportRules& rules, float aggression, float dt)
{
    charge_ = -1.0f;
    if (role == Role::Fighter || !self.Body().IsAlive() || !view.player->IsAlive()) return {};
    return role == Role::Medic ? Medic(self, view, rules, aggression, dt) : Thrower(self, view, rules, aggression, dt);
}

bool SupportBrain::PickSpot(const Dummy& self, const SupportView& view, Vector3 around, float nearest, float farthest, float keepAway,
                            const Dummy* ally, float allyRange)
{
    const Vector3 me = self.Body().Position(), player = view.player->Position();
    constexpr int kTries = 28;
    const float turn = Rand(0.0f, 2.0f * PI);
    float best = -1e9f;
    for (int i = 0; i < kTries; ++i) {
        const float a = turn + 2.0f * PI * (float)i / (float)kTries, r = Rand(nearest, farthest);
        Vector3 p = {around.x + r * std::sin(a), 0.0f, around.z + r * std::cos(a)};
        if (view.map) {
            const Vector3 free = view.map->PushOut(p);
            if (Flat(free, p) > 0.4f) continue;
            // za ścianą mapy byłoby poza grą; rzucacz musi stąd widzieć gracza
            if (!Clear(view.map, player, p) && !(ally && Clear(view.map, me, p))) continue;
        }
        const float away = Flat(p, player);
        if (away < keepAway) continue;
        float score = Rand(0.0f, 1.5f) + std::fmin(away, 10.0f) * 0.3f;
        const float pass = SegmentDistance(me, p, player), now = Flat(me, player);
        if (pass < std::fmin(kPassBy, now - 0.2f)) score -= 6.0f * (kPassBy - pass);  // droga obok gracza
        score -= std::fmax(0.0f, Vector3Length(p) - 40.0f) * (view.map ? 0.0f : 0.5f);  // na otwartej arenie nie ucieka w nieskończoność
        if (ally) {
            score -= std::fmax(0.0f, Flat(p, ally->Body().Position()) - allyRange) * 1.5f;
            score -= Flat(p, me) * 0.25f;
        } else {
            if (Flat(p, me) < kNewSpot) score -= 4.0f;
            if (now < farthest * 0.6f && now > 0.1f) {  // goniony biegnie prosto od gracza, bo na zakrętach by go dogonił
                const Vector2 away2 = Vector2Normalize({me.x - player.x, me.z - player.z}), run = Vector2Normalize({p.x - me.x, p.z - me.z});
                score += 6.0f * Vector2DotProduct(away2, run);
            }
        }
        for (const Dummy* d : *view.pool)
            if (d != &self && d->Body().IsAlive() && Flat(d->Body().Position(), p) < 2.0f) score -= 2.0f;
        if (score > best) { best = score; spot_ = p; }
    }
    hasSpot_ = best > -1e8f;
    stepTime_ = 0.0f;
    return hasSpot_;
}

SupportBrain::Order SupportBrain::Medic(Dummy& self, const SupportView& view, const SupportRules& rules, float aggression, float dt)
{
    Player& body = self.Body();
    const Vector3 me = body.Position(), player = view.player->Position();
    const float dist = Flat(me, player);

    // Komu pomaga: najbardziej ranny, a gdy wszyscy zdrowi, najbliższy. Sanitariusze pomagają też sobie nawzajem
    Dummy *patient = nullptr, *nearest = nullptr;
    bool fighters = false;
    for (Dummy* d : *view.pool) {
        if (d == &self || !d->Body().IsAlive()) continue;
        fighters = fighters || d->SupportRole() != Role::Medic;
        if (!nearest || Flat(me, d->Body().Position()) < Flat(me, nearest->Body().Position())) nearest = d;
        if (HpPart(*d) < kWounded && (!patient || HpPart(*d) < HpPart(*patient))) patient = d;
    }
    healWait_ -= dt * aggression;
    fight_ -= dt;
    stepTime_ += dt;

    // Leczenie w toku: stoi z bronią w górze, trafienie je przerywa
    if (body.IsCasting() || body.CastThisFrame()) {
        charge_ = body.CastProgress();
        if (body.CastThisFrame()) { healed_ = true; charge_ = 1.0f; }
        return {Order::Hold, patient ? patient->Body().Position() : player};
    }

    // Ostateczność: został sam albo gracz go dopadł
    if (!fighters) return {};
    const bool hurt = body.Hp() < lastHp_ - 0.01f;
    lastHp_ = body.Hp();
    caught_ = dist < rules.medicFight ? caught_ + dt : 0.0f;
    if (dist < rules.medicFight + 0.6f && (hurt || caught_ > 0.8f) && fight_ < -1.5f) fight_ = rules.medicFightTime;
    if (fight_ > 0.0f && dist < rules.medicFlee) return {};

    // Leczy, gdy ma kogo w promieniu, a gracz nie stoi tuż obok
    if (healWait_ <= 0.0f && dist > rules.medicFight && patient) {
        bool anyone = false;
        for (Dummy* d : *view.pool) anyone = anyone || (InHealRange(self, *d, rules) && HpPart(*d) < kWounded);
        if (anyone && body.StartCast(rules.healWindup, false, /*quiet*/ true)) {
            healWait_ = rules.healEvery;
            return {Order::Hold, patient->Body().Position()};
        }
    }

    // Ruch: przy rannym, ale z dala od gracza
    Dummy* ally = patient ? patient : nearest;
    const float reach = rules.healRadius * 0.75f;
    const bool fine = dist >= rules.medicFlee && Flat(me, ally->Body().Position()) <= rules.healRadius * 0.9f;
    if (hasSpot_ && (Flat(me, spot_) < kArrived || stepTime_ > kMedicRepick || Flat(spot_, player) < rules.medicFlee)) hasSpot_ = false;
    if (!hasSpot_) {
        if (fine) return {Order::Hold, player};
        const bool found = PickSpot(self, view, ally->Body().Position(), 1.5f, reach, rules.medicFlee + 0.8f, ally, reach) ||
                           PickSpot(self, view, player, rules.medicFlee + 1.0f, rules.medicFlee + 5.0f, rules.medicFlee, ally, reach);
        if (!found) return dist < rules.medicFight ? Order{} : Order{Order::Hold, player};
    }
    return {Order::Go, spot_};
}

SupportBrain::Order SupportBrain::Thrower(Dummy& self, const SupportView& view, const SupportRules& rules, float aggression, float dt)
{
    Player& body = self.Body();
    const Vector3 me = body.Position(), player = view.player->Position();
    const float dist = Flat(me, player);
    stepTime_ += dt;
    if (!view.playerCanShoot) { step_ = Step::Run; hasSpot_ = false; return {}; }

    const bool threat = dist < rules.throwerFlee;
    if (step_ != Step::Run && (threat || body.IsStunned() || body.IsDodging())) { step_ = Step::Run; hasSpot_ = false; }

    if (step_ == Step::Aim) {
        if (stepTime_ < rules.throwerPause / std::fmax(aggression, 0.05f)) return {Order::Hold, player};
        const bool good = dist <= rules.throwerFar + 4.0f && view.player->IsTargetable() && Clear(view.map, me, player);
        RangedRules r = BottleRules(rules);
        if (good && body.StartThrow(r)) {
            step_ = Step::Throw;
            stepTime_ = 0.0f;
            const int lo = std::max(1, (int)std::lround(rules.bottlesMin));
            left_ = GetRandomValue(lo, std::max(lo, (int)std::lround(rules.bottlesMax)));
            threw_ = false;
            sinceThrow_ = 0.0f;
            return {Order::Hold, player};
        }
        step_ = Step::Run;
        hasSpot_ = false;
    }
    if (step_ == Step::Throw) {
        sinceThrow_ += dt;
        if (body.ThrewThisFrame()) { threw_ = true; sinceThrow_ = 0.0f; stepTime_ = 0.0f; --left_; }
        const bool stuck = stepTime_ > 2.5f || (!threw_ && !body.IsThrowing());
        if ((left_ > 0 && !stuck) || (body.IsThrowing() && !stuck)) {
            const float every = rules.bottleEvery / std::fmax(aggression, 0.05f);
            RangedRules r = BottleRules(rules);
            r.throwWindup = Clamp(every * 0.7f, 0.12f, 0.6f);
            if (left_ > 0 && threw_ && !body.HoldsBottle() && sinceThrow_ + r.throwWindup >= every) body.StartThrow(r, /*again*/ true);
            return {Order::Hold, player};
        }
        step_ = Step::Run;
        hasSpot_ = false;
    }

    // Bieg na nowe miejsce. Gdy gracz do niego podszedł, wybiera następne po drodze
    if (hasSpot_ && Flat(me, spot_) < kArrived) {
        hasSpot_ = false;
        const float d = Flat(me, player);
        if (d >= rules.throwerFlee && d <= rules.throwerFar + 3.0f && Clear(view.map, me, player)) {
            step_ = Step::Aim;
            stepTime_ = 0.0f;
            return {Order::Hold, player};
        }
    }
    if (hasSpot_ && (stepTime_ > kRunTimeout || (stepTime_ > 0.4f && (Flat(spot_, player) < rules.throwerFlee || SegmentDistance(me, spot_, player) < std::fmin(2.0f, dist - 0.3f)))))
        hasSpot_ = false;
    // Goniony biegnie dalej, żeby zdążyć rzucić, zanim gracz dojdzie
    if (!hasSpot_ && !PickSpot(self, view, player, rules.throwerNear, rules.throwerFar + (threat ? 4.0f : 0.0f), rules.throwerFlee, nullptr, 0.0f))
        return dist < 2.5f ? Order{} : Order{Order::Hold, player};  // zapędzony w róg
    return {Order::Go, spot_};
}
