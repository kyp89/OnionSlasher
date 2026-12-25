#include "Medkits.hpp"

#include "Audio.hpp"
#include "GameMap.hpp"
#include "Player.hpp"

#include <raymath.h>
#include <cmath>

namespace {
constexpr float kFlight = 0.55f;       // s od przeciwnika do ziemi, dopiero potem można ją podnieść
constexpr float kFlightHeight = 1.0f;  // m, wysokość łuku
constexpr float kDropDistance = 0.9f;  // m od pokonanego, żeby nie leżała pod nim
constexpr float kPickup = 1.0f;        // m od środka postaci
constexpr float kHover = 0.42f;        // m nad ziemią
constexpr float kSpin = 1.6f;          // rad/s
constexpr Color kGlow = {90, 235, 120, 255};
} // namespace

bool Medkits::Load(const std::string& glb, Shader shader)
{
    model_ = LoadModel(glb.c_str());
    for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = shader;
    return model_.meshCount > 0;
}

void Medkits::Unload()
{
    if (model_.meshCount > 0) UnloadModel(model_);
    model_ = Model{};
    Clear();
}

bool Medkits::TryDrop(Vector3 body, const GameMap& map, float chance)
{
    if ((float)GetRandomValue(0, 9999) >= chance * 100.0f) return false;
    const float a = (float)GetRandomValue(0, 359) * DEG2RAD;
    const Vector3 ground = {body.x, 0.0f, body.z};
    Kit k;
    k.from = {body.x, 1.0f, body.z};
    k.to = map.Move(ground, {ground.x + std::sin(a) * kDropDistance, 0.0f, ground.z + std::cos(a) * kDropDistance});  // nie w ścianie
    kits_.push_back(k);
    return true;
}

Medkits::Event Medkits::Update(Player& player, float heal, float dt)
{
    Event event = Event::None;
    for (size_t i = 0; i < kits_.size();) {
        Kit& k = kits_[i];
        k.t += dt;
        if (!k.landed && k.t >= kFlight) {
            k.landed = true;
            audio::PlayAt("apteczka_spada", k.to);
        }
        const Vector3 p = player.Position();
        const bool onIt = k.landed && player.IsAlive() && std::hypot(p.x - k.to.x, p.z - k.to.z) < kPickup;
        if (onIt && player.Hp() < player.maxHp) {
            player.Heal(player.maxHp * heal);
            audio::PlayAt("apteczka", k.to);
            kits_.erase(kits_.begin() + (std::ptrdiff_t)i);
            event = Event::Healed;
            continue;
        }
        if (onIt && !k.touched && event == Event::None) event = Event::FullHealth;
        k.touched = onIt;
        ++i;
    }
    return event;
}

void Medkits::Draw() const
{
    if (model_.meshCount == 0) return;
    for (const Kit& k : kits_) {
        const float f = std::fmin(k.t / kFlight, 1.0f);
        Vector3 at = Vector3Lerp(k.from, {k.to.x, kHover, k.to.z}, f);
        at.y += 4.0f * kFlightHeight * f * (1.0f - f);
        if (k.landed) at.y += 0.06f * std::sin((k.t - kFlight) * 2.5f);
        Model m = model_;
        m.transform = MatrixMultiply(MatrixRotateY(k.t * kSpin), MatrixTranslate(at.x, at.y, at.z));
        DrawModel(m, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
        if (!k.landed) continue;
        // pulsująca zielona plama: widać ją z daleka i między przeciwnikami
        const float r = 0.5f + 0.05f * std::sin(k.t * 4.0f);
        DrawCylinder({k.to.x, 0.012f, k.to.z}, r, r, 0.004f, 28, Fade(kGlow, 0.35f));
    }
}
