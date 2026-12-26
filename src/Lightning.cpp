#include "Lightning.hpp"

#include "Audio.hpp"
#include "Dummy.hpp"
#include "ShockArcs.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kFlashTime = 0.16f;  // s, przez które widać piorun
constexpr float kFade = 0.8f;        // s gaśnięcia pola
constexpr float kBody = 0.25f;       // m: o tyle stopy sięgają poza środek postaci

float FlatDistance(Vector3 a, Vector3 b) { return std::hypot(a.x - b.x, a.z - b.z); }
} // namespace

float Lightning::Radius(const BossRules& r, float age)
{
    const float k = Clamp(age / std::fmax(r.fieldGrow, 0.05f), 0.0f, 1.0f);
    return Lerp(r.fieldFrom, r.fieldTo, k * (2.0f - k));
}

void Lightning::AddField(Dummy& boss, Vector3 at, const BossRules& rules)
{
    fields_.push_back({&boss, {at.x, 0.0f, at.z}, 0.0f, rules.fieldDamage * boss.Body().damageBuff});
    audio::PlayAt("pole_porazenia", at);
}

void Lightning::Obey(Dummy& boss, const BossRules& rules)
{
    for (const ShockOrder& o : boss.Brain().TakeOrders()) {
        switch (o.kind) {
            case ShockOrder::Bolt:
                bolts_.push_back({&boss, {o.at.x, 0.0f, o.at.z}, o.delay, std::fmax(o.delay, 0.05f), rules.boltDamage * boss.Body().damageBuff, o.field});
                break;
            case ShockOrder::Field: AddField(boss, o.at, rules); break;
            case ShockOrder::CancelBolts: bolts_.clear(); break;
            case ShockOrder::PowerOff:  // torba uszkodzona: wszystko gaśnie
                bolts_.clear();
                for (Field& f : fields_) f.age = std::fmax(f.age, rules.fieldLife - kFade);
                break;
        }
    }
}

std::vector<Lightning::Event> Lightning::Update(Player& player, const BossRules& rules, float dt)
{
    std::vector<Event> events;
    time_ += dt;
    for (Bolt& b : bolts_) {
        b.left -= dt;
        if (b.left > 0.0f) continue;
        flashes_.push_back({b.boss->Body().AxeHeadWorld(), b.at, 0.0f});
        audio::PlayAt("piorun", b.at);
        if (player.IsTargetable() && FlatDistance(player.Position(), b.at) <= rules.boltRadius + kBody) {
            if (player.IsEvading()) events.push_back({b.boss, Player::HitResult::None, true, false});
            else events.push_back({b.boss, player.ReceiveShot(b.at, b.damage, player.hitStun), false, false});
        }
        if (b.field) AddField(*b.boss, b.at, rules);
    }
    bolts_.erase(std::remove_if(bolts_.begin(), bolts_.end(), [](const Bolt& b) { return b.left <= 0.0f; }), bolts_.end());

    tick_ = std::fmax(0.0f, tick_ - dt);
    for (Field& f : fields_) {
        f.age += dt;
        const bool live = f.age < rules.fieldLife - kFade;
        // porażonego pole już nie rani: i tak nie może z niego wyjść
        if (!live || tick_ > 0.0f || !player.IsTargetable() || player.IsEvading() || player.IsShocked() || player.Position().y > 0.3f) continue;
        if (FlatDistance(player.Position(), f.at) > Radius(rules, f.age) + kBody * 0.5f) continue;
        tick_ = std::fmax(rules.fieldTick, 0.1f);
        events.push_back({f.boss, player.ReceiveShot(player.Position(), f.damage, 0.0f), false, true});
    }
    fields_.erase(std::remove_if(fields_.begin(), fields_.end(), [&](const Field& f) { return f.age >= rules.fieldLife; }), fields_.end());

    for (Flash& f : flashes_) f.t += dt;
    flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(), [](const Flash& f) { return f.t >= kFlashTime; }), flashes_.end());
    return events;
}

void Lightning::Draw(const BossRules& rules) const
{
    using namespace shockarcs;
    int n = 0;
    for (const Bolt& b : bolts_) {  // ostrzeżenie: okrąg wypełnia się do chwili uderzenia
        const float k = 1.0f - Clamp(b.left / b.warn, 0.0f, 1.0f), r = rules.boltRadius;
        const Vector3 at = {b.at.x, 0.03f + 0.002f * (float)n, b.at.z};
        DrawCylinder(at, r, r, 0.004f, 28, Fade(kGlow, 0.22f));
        DrawCylinder({at.x, at.y + 0.005f, at.z}, r * k, r * k, 0.004f, 28, Fade(kCore, 0.35f));
        for (int i = 0; i < 28; ++i) {
            const float a = 2.0f * PI * (float)i / 28.0f, c = a + 2.0f * PI / 28.0f;
            DrawCylinderEx({at.x + r * std::cos(a), 0.05f, at.z + r * std::sin(a)}, {at.x + r * std::cos(c), 0.05f, at.z + r * std::sin(c)}, 0.025f, 0.025f, 4, kCore);
        }
        Sparks({at.x, 0.1f, at.z}, 0.3f + 0.3f * k, time_, 2, 0.008f);
        ++n;
    }
    for (const Field& f : fields_) {
        const float r = Radius(rules, f.age), alpha = Clamp((rules.fieldLife - f.age) / kFade, 0.0f, 1.0f);
        const float y = 0.02f + 0.0015f * (float)(n % 12);
        DrawCylinder({f.at.x, y, f.at.z}, r, r, 0.004f, 36, Fade(kGlow, (0.28f + 0.05f * std::sin(time_ * 9.0f + (float)n)) * alpha));
        const int s = Step(time_) + n * 53;
        for (int i = 0; i < 9; ++i) {  // łuki po ziemi: od środka na brzeg i wzdłuż brzegu
            const float a = PI * Noise(s, i * 3), c = i < 5 ? a + 0.5f * Noise(s, i * 3 + 1) : a + 0.9f, in = i < 5 ? r * 0.25f * (1.0f + Noise(s, i * 3 + 2)) : r * 0.96f;
            shockarcs::Bolt({f.at.x + in * std::cos(a), 0.06f, f.at.z + in * std::sin(a)}, {f.at.x + r * 0.96f * std::cos(c), 0.06f, f.at.z + r * 0.96f * std::sin(c)},
                            time_, i + n * 17, 0.011f, 0.13f, alpha, 6);
        }
        ++n;
    }
    for (const Flash& f : flashes_) {
        const float alpha = 1.0f - f.t / kFlashTime;
        shockarcs::Bolt(f.from, f.to, time_, 3, 0.035f, 0.35f, alpha, 11);
        shockarcs::Bolt(f.from, f.to, time_, 8, 0.015f, 0.6f, alpha, 11);
        DrawSphereEx(f.to, 0.45f * alpha + 0.1f, 8, 12, Fade(kCore, 0.6f * alpha));
    }
}
