#include "Player.hpp"

#include "GameInput.hpp"
#include "ThirdPersonCamera.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
// Raylib próbkuje animacje glTF w 60 kl./s; Blender pracuje w 24 kl./s
constexpr float kFps = 60.0f;
constexpr float B(float blenderFrame) { return blenderFrame / 24.0f; }  // klatka Blendera -> sekundy

// Prędkość stopy po ziemi w animacjach buraka (jednostki Blendera / s przy normalnym tempie).
// Zapas, gdy nie da się jej zmierzyć z modelu (Player::MeasureStride)
constexpr float kBlenderWalk   = 1.65f;  // Chod / Chod_Tyl
constexpr float kBlenderStrafe = 1.2f;   // Chod_Lewo / Chod_Prawo
constexpr float kBlenderRun    = 6.0f;   // Bieg

constexpr float kJumpTakeoff = B(6), kJumpLand = B(19);
constexpr float kDodgeMoveStart = B(2), kDodgeMoveEnd = B(9);

const char* kNames[] = {
    "Stanie", "Chod", "Chod_Tyl", "Chod_Lewo", "Chod_Prawo", "Bieg", "Skok",
    "Atak_Stoj_1", "Atak_Stoj_2", "Atak_Lewo_1", "Atak_Lewo_2", "Atak_Prawo_1", "Atak_Prawo_2",
    "Unik_Przod", "Unik_Tyl", "Unik_Lewo", "Unik_Prawo",
    "Blok_Lewa", "Blok_LewaGora", "Blok_Prawa", "Blok_PrawaGora",
};
const char* kBlockNames[] = {"lewa", "lewa gora", "prawa", "prawa gora"};

float WrapAngle(float a)
{
    while (a >  PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}
float Saturate(float v) { return Clamp(v, 0.0f, 1.0f); }
float Approach(float v, float target, float step) { return v < target ? std::fmin(v + step, target) : std::fmax(v - step, target); }
bool StartsWith(const char* s, const char* prefix) { return std::strncmp(s, prefix, std::strlen(prefix)) == 0; }
} // namespace

bool Player::Load(const std::string& characterGlb, const Weapon* weapon, Shader shader)
{
    model_ = LoadModel(characterGlb.c_str());
    if (model_.meshCount == 0) return false;
    for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = shader;

    rawAnims_ = LoadModelAnimations(characterGlb.c_str(), &rawAnimCount_);
    if (!lib_.Build(model_, rawAnims_, rawAnimCount_)) return false;

    for (int a = 0; a < Count; ++a) {
        anim_[a] = lib_.Find(kNames[a]);
        if (anim_[a] < 0) TraceLog(LOG_WARNING, "PLAYER: brak animacji '%s'", kNames[a]);
    }

    // Każda postać może mieć inną długość kroku, więc tempo chodu bierzemy z jej animacji
    for (A a : {Walk, WalkBack}) strideSpeed_[a] = MeasureStride(a, kBlenderWalk);
    for (A a : {WalkLeft, WalkRight}) strideSpeed_[a] = MeasureStride(a, kBlenderStrafe);
    strideSpeed_[Run] = MeasureStride(Run, kBlenderRun);

    weapon_ = weapon;
    axeBone_ = lib_.BoneIndex("bron");                       // cebula, dynia (i kolejne postacie)
    if (axeBone_ < 0) axeBone_ = lib_.BoneIndex("siekiera"); // starszy burak.glb
    bodyBone_ = lib_.BoneIndex("cialo");
    OnSettingsChanged(true);

    upperMask_.assign(lib_.BoneCount(), 0.0f);
    for (int b = 0; b < lib_.BoneCount(); ++b) {
        const char* n = model_.skeleton.bones[b].name;
        if (StartsWith(n, "ramie") || StartsWith(n, "przedramie") || StartsWith(n, "dlon") || StartsWith(n, "bron") ||
            StartsWith(n, "siekiera"))
            upperMask_[b] = 1.0f;
    }

    hp_ = maxHp;
    stamina_ = maxStamina;
    TraceLog(LOG_INFO, "PLAYER: animacje: %d, kosci: %d, kosc siekiery: %d", rawAnimCount_, lib_.BoneCount(), axeBone_);
    BuildPose();
    return true;
}

void Player::Unload()
{
    if (rawAnims_) UnloadModelAnimations(rawAnims_, rawAnimCount_);
    rawAnims_ = nullptr;
    UnloadModel(model_);
    weapon_ = nullptr;
}

// ---------------------------------------------------------------------------------------------
// Broń
// ---------------------------------------------------------------------------------------------
bool Player::SetWeapon(const Weapon* weapon)
{
    if (!weapon || !alive_ || attacking_) return false;
    weapon_ = weapon;
    UpdateWeaponGrip();
    return true;
}

// Chwyt broni (0,0,0) trafia w początek kości dłoni, długość broni (+Y) idzie wzdłuż kości,
// a ostrze (+Z) możliwie do przodu postaci. Liczone z pozy spoczynkowej, więc działa dla każdej postaci.
void Player::UpdateWeaponGrip()
{
    if (axeBone_ < 0 || !weapon_) return;
    const Transform& bind = model_.skeleton.bindPose[axeBone_];
    const Vector3 y = Vector3Normalize(Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, bind.rotation));
    const Vector3 fwd = {0.0f, 0.0f, 1.0f};
    const Vector3 z = Vector3Normalize(Vector3Subtract(fwd, Vector3Scale(y, Vector3DotProduct(fwd, y))));
    const Vector3 x = Vector3CrossProduct(y, z);
    const Vector3 t = bind.translation;
    const Matrix rest = {x.x, y.x, z.x, t.x,
                         x.y, y.y, z.y, t.y,
                         x.z, y.z, z.z, t.z,
                         0.0f, 0.0f, 0.0f, 1.0f};
    const float s = axeScale * weapon_->scale;
    weaponGrip_ = MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), rest), MatrixInvert(TransformToMatrix(bind)));
}

// Jak szybko stopa przesuwa się po ziemi w fazie podparcia (mediana z klatek, w których leży na ziemi)
float Player::MeasureStride(A a, float fallback) const
{
    if (anim_[a] < 0) return fallback;
    const ModelAnimation& anim = rawAnims_[anim_[a]];
    std::vector<float> speeds;
    for (const char* name : {"stopa.L", "stopa.R"}) {
        const int bone = lib_.BoneIndex(name);
        if (bone < 0) continue;
        float ground = 1e9f;
        for (int f = 0; f < anim.keyframeCount; ++f) ground = std::fmin(ground, anim.keyframePoses[f][bone].translation.y);
        for (int f = 0; f + 1 < anim.keyframeCount; ++f) {
            const Vector3 p = anim.keyframePoses[f][bone].translation, q = anim.keyframePoses[f + 1][bone].translation;
            if (p.y > ground + 0.02f || q.y > ground + 0.02f) continue;
            speeds.push_back(std::hypot(q.x - p.x, q.z - p.z) * kFps);
        }
    }
    if (speeds.empty()) return fallback;
    std::nth_element(speeds.begin(), speeds.begin() + speeds.size() / 2, speeds.end());
    const float v = speeds[speeds.size() / 2];
    return v > 0.1f ? v : fallback;
}

float Player::Seconds(A a) const { return (lib_.Length(anim_[a]) - 1.0f) / kFps; }

float Player::MaxSpeedScale() const
{
    float s = speedMultiplier;
    if (attacking_) s *= attackMoveFactor;
    if (blocking_) s *= blockMoveFactor;
    return s;
}

Matrix Player::WorldMatrix() const
{
    return MatrixMultiply(MatrixMultiply(MatrixScale(modelScale, modelScale, modelScale), MatrixRotateY(yaw_)),
                          MatrixTranslate(position_.x, position_.y, position_.z));
}

// ---------------------------------------------------------------------------------------------
// Ruch
// ---------------------------------------------------------------------------------------------
void Player::UpdateLocomotion(const InputState& in, const ThirdPersonCamera& cam, float dt)
{
    const Vector3 camFwd = cam.Forward();
    const Vector3 camRight = cam.Right();
    Vector3 wish = Vector3Add(Vector3Scale(camFwd, in.move.y), Vector3Scale(camRight, in.move.x));
    const float inputMag = std::fmin(Vector3Length(wish), 1.0f);
    if (inputMag > 0.001f) wish = Vector3Scale(wish, 1.0f / Vector3Length(wish));

    sprinting_ = in.run && inputMag > 0.1f && !attacking_ && !blocking_;

    if (!dodging_) {
        float maxSpeed;
        if (sprinting_) {
            maxSpeed = runSpeed;
        } else {
            const float mlen = Vector2Length(in.move);
            const float f = (mlen > 0.001f) ? std::fmax(0.0f, in.move.y / mlen) : 0.0f;
            maxSpeed = walkSpeed * f * f + strafeSpeed * (1.0f - f * f);
        }
        maxSpeed *= MaxSpeedScale();

        const Vector3 target = Vector3Scale(wish, inputMag * maxSpeed);
        const float k = 1.0f - std::exp(-(grounded_ ? acceleration : acceleration * 0.3f) * dt);
        velocity_.x += (target.x - velocity_.x) * k;
        velocity_.z += (target.z - velocity_.z) * k;
    }
    position_.x += velocity_.x * dt;
    position_.z += velocity_.z * dt;

    // Obrót: sprint -> w stronę ruchu; chód / atak / blok -> tam, gdzie patrzy kamera
    const float speed = Speed();
    bool turn = false;
    float targetYaw = yaw_;
    if (sprinting_ && inputMag > 0.05f) { targetYaw = std::atan2(wish.x, wish.z); turn = true; }
    else if (lockOn_) {  // lock: zawsze twarzą do celu (też w trakcie uniku)
        const Vector3 to = {lockTarget_.x - position_.x, 0.0f, lockTarget_.z - position_.z};
        if (Vector3Length(to) > 0.1f) { targetYaw = std::atan2(to.x, to.z); turn = true; }
    }
    else if (!dodging_ && (inputMag > 0.05f || attacking_ || blocking_)) { targetYaw = cam.yaw; turn = true; }
    if (turn) {
        const float diff = WrapAngle(targetYaw - yaw_);
        const float step = turnSpeed * dt;
        yaw_ = WrapAngle(yaw_ + Clamp(diff, -step, step));
    }

    // Kierunek ruchu względem postaci -> wagi animacji przód / prawo / tył / lewo
    const Vector3 fwd = {std::sin(yaw_), 0.0f, std::cos(yaw_)};
    const Vector3 right = {-std::cos(yaw_), 0.0f, std::sin(yaw_)};
    const float fl = Vector3DotProduct(velocity_, fwd);
    const float rl = Vector3DotProduct(velocity_, right);
    if (speed > 0.02f) {
        const float a = std::atan2(rl, fl);
        const float w[4] = {std::fmax(0.0f, std::cos(a)), std::fmax(0.0f, std::sin(a)),
                            std::fmax(0.0f, -std::cos(a)), std::fmax(0.0f, -std::sin(a))};
        const float sum = w[0] + w[1] + w[2] + w[3];
        for (int i = 0; i < 4; ++i) dirW_[i] = w[i] / sum;
    }

    const float walkTop = walkSpeed * speedMultiplier, runTop = runSpeed * speedMultiplier;
    moveW_ = dodging_ ? 0.0f : Saturate(speed / 0.25f);
    runW_ = Saturate((speed - walkTop * 1.15f) / (runTop * 0.75f - walkTop * 1.15f));

    // Tempo kroków dopasowane do prędkości (bez ślizgania stóp)
    const float nat = modelScale * (dirW_[0] * strideSpeed_[Walk] + dirW_[1] * strideSpeed_[WalkRight] +
                                    dirW_[2] * strideSpeed_[WalkBack] + dirW_[3] * strideSpeed_[WalkLeft]);
    const float walkRate = (moveW_ > 0.01f) ? Clamp(speed / nat, 0.6f, 4.0f) : 1.0f;
    const float runRate = Clamp(speed / (strideSpeed_[Run] * modelScale), 0.8f, 4.0f);
    walkPhase_ = std::fmod(walkPhase_ + dt * walkRate / Seconds(Walk), 1.0f);
    runPhase_  = std::fmod(runPhase_  + dt * runRate  / Seconds(Run), 1.0f);
    idleTime_ += dt;
}

// ---------------------------------------------------------------------------------------------
// Skok
// ---------------------------------------------------------------------------------------------
void Player::UpdateJump(const InputState& in, float dt)
{
    if (in.jump && grounded_ && !jumping_ && !attacking_ && !dodging_) {
        jumping_ = true;
        jumpTime_ = 0.0f;
        tookOff_ = false;
    }

    if (jumping_) {
        jumpTime_ += dt;
        if (!tookOff_ && jumpTime_ >= kJumpTakeoff) {
            velocity_.y = jumpVelocity;
            grounded_ = false;
            tookOff_ = true;
        }
        if (!grounded_ && jumpTime_ > kJumpLand - 0.04f) jumpTime_ = kJumpLand - 0.04f;  // czekaj na ziemię
    }

    if (!grounded_) {
        velocity_.y -= gravity * dt;
        position_.y += velocity_.y * dt;
        if (position_.y <= 0.0f) {
            position_.y = 0.0f;
            velocity_.y = 0.0f;
            grounded_ = true;
            if (jumping_ && jumpTime_ < kJumpLand) jumpTime_ = kJumpLand;
        }
    }

    if (jumping_ && jumpTime_ >= Seconds(Jump)) jumping_ = false;
}

// ---------------------------------------------------------------------------------------------
// Unik: odskok w kierunku wciśniętym (bez kierunku = do tyłu)
// ---------------------------------------------------------------------------------------------
void Player::UpdateDodge(const InputState& in, float dt)
{
    if (in.dodge && grounded_ && !jumping_ && !dodging_ && Spend(dodgeCost)) {
        const float mlen = Vector2Length(in.move);
        Vector2 m = (mlen > 0.2f) ? Vector2Scale(in.move, 1.0f / mlen) : Vector2{0.0f, -1.0f};
        // przy chodzeniu postać patrzy jak kamera, więc ruch w osiach kamery = w osiach postaci
        const Vector3 fwd = {std::sin(yaw_), 0.0f, std::cos(yaw_)};
        const Vector3 right = {-std::cos(yaw_), 0.0f, std::sin(yaw_)};
        if (std::fabs(m.y) >= std::fabs(m.x)) dodgeAnim_ = (m.y > 0.0f) ? DodgeF : DodgeB;
        else dodgeAnim_ = (m.x > 0.0f) ? DodgeR : DodgeL;
        dodgeDir_ = Vector3Normalize(Vector3Add(Vector3Scale(fwd, m.y), Vector3Scale(right, m.x)));
        // przy locku unik w bok = łuk wokół celu
        arcDodge_ = false;
        if (lockOn_ && (dodgeAnim_ == DodgeL || dodgeAnim_ == DodgeR)) {
            const Vector3 rel = {position_.x - lockTarget_.x, 0.0f, position_.z - lockTarget_.z};
            const float r = Vector3Length(rel);
            if (r > 0.5f) {
                arcDodge_ = true;
                arcCenter_ = lockTarget_;
                arcRadius_ = r;
                const Vector3 tangent = {rel.z / r, 0.0f, -rel.x / r};
                arcSign_ = (Vector3DotProduct(tangent, dodgeDir_) >= 0.0f) ? 1.0f : -1.0f;
            }
        }
        dodging_ = true;
        dodgeTime_ = 0.0f;
        attacking_ = false;  // unik przerywa atak
        comboQueued_ = false;
    }
    if (!dodging_) return;

    dodgeTime_ += dt;
    if (dodgeTime_ >= kDodgeMoveStart && dodgeTime_ <= kDodgeMoveEnd) {
        const float window = kDodgeMoveEnd - kDodgeMoveStart;
        const float s = (dodgeTime_ - kDodgeMoveStart) / window;
        const float v = dodgeDistance / window * (1.5f - s);  // szybki start, wyhamowanie
        if (arcDodge_) {
            const Vector3 rel = {position_.x - arcCenter_.x, 0.0f, position_.z - arcCenter_.z};
            const float r = std::fmax(Vector3Length(rel), 0.01f);
            const Vector3 tangent = {arcSign_ * rel.z / r, 0.0f, -arcSign_ * rel.x / r};
            const float radial = (arcRadius_ - r) * 10.0f;  // trzymaj stały promień
            velocity_.x = tangent.x * v + rel.x / r * radial;
            velocity_.z = tangent.z * v + rel.z / r * radial;
        } else {
            velocity_.x = dodgeDir_.x * v;
            velocity_.z = dodgeDir_.z * v;
        }
        position_.y = dodgeHop * std::sin(PI * s);
    } else {
        velocity_.x *= 0.8f;
        velocity_.z *= 0.8f;
        if (grounded_) position_.y = 0.0f;
    }
    if (dodgeTime_ >= Seconds(dodgeAnim_)) dodging_ = false;
}

// ---------------------------------------------------------------------------------------------
// Atak
// ---------------------------------------------------------------------------------------------
void Player::StartAttack(const AttackInfo& info)
{
    atk_ = info;
    atkTime_ = 0.0f;
    comboQueued_ = false;
    if (!attacking_) atkFadeIn_ = 0.0f;
    attacking_ = true;
    ++swingId_;
}

bool Player::AxeSwingActive() const
{
    return attacking_ && atkTime_ >= atk_.hitStart && atkTime_ <= atk_.hitEnd;
}

void Player::UpdateAttack(const InputState& in, float dt)
{
    //                                  anim       combo      cancel  impact  okno trafienia
    static const AttackInfo kStand1 = {AtkStand1, AtkStand2, B(12), B(10), B(8), B(12)};
    static const AttackInfo kStand2 = {AtkStand2, Count,     99.0f,  B(9),  B(7), B(11)};
    static const AttackInfo kLeft1  = {AtkLeft1,  AtkLeft2,  B(11), B(9),  B(7), B(11)};
    static const AttackInfo kLeft2  = {AtkLeft2,  Count,     99.0f,  B(8),  B(6), B(10)};
    static const AttackInfo kRight1 = {AtkRight1, AtkRight2, B(11), B(9),  B(7), B(11)};
    static const AttackInfo kRight2 = {AtkRight2, Count,     99.0f,  B(8),  B(6), B(10)};

    hitThisFrame_ = false;
    swingStarted_ = false;

    if (in.attack && !jumping_ && !dodging_ && !blocking_) {
        if (!attacking_ && Spend(attackCost * (weapon_ ? weapon_->stamina : 1.0f))) {
            const Vector3 fwd = {std::sin(yaw_), 0.0f, std::cos(yaw_)};
            const Vector3 right = {-std::cos(yaw_), 0.0f, std::sin(yaw_)};
            const float fl = Vector3DotProduct(velocity_, fwd);
            const float rl = Vector3DotProduct(velocity_, right);
            // stanie, przód i tył: ukośne combo; boki: płaskie combo
            if (Speed() < 0.15f || std::fabs(fl) >= std::fabs(rl)) StartAttack(kStand1);
            else if (rl > 0.0f) StartAttack(kRight1);
            else                StartAttack(kLeft1);
        } else if (attacking_ && atk_.next != Count && !comboQueued_) {
            comboQueued_ = Spend(comboCost * (weapon_ ? weapon_->stamina : 1.0f));  // combo tylko, jeśli starczy staminy
        }
    }

    if (!attacking_) return;

    const float prev = atkTime_;
    atkTime_ += dt * AttackSpeed();
    atkFadeIn_ += dt;
    if (prev < atk_.impactTime && atkTime_ >= atk_.impactTime) hitThisFrame_ = true;
    if (prev < atk_.hitStart && atkTime_ >= atk_.hitStart) swingStarted_ = true;

    if (comboQueued_ && atkTime_ >= atk_.cancelTime) {
        const A next = atk_.next;  // druga część startuje dokładnie z pozy końca pierwszej
        if (next == AtkStand2) StartAttack(kStand2);
        else if (next == AtkLeft2) StartAttack(kLeft2);
        else if (next == AtkRight2) StartAttack(kRight2);
    } else if (atkTime_ >= Seconds(atk_.anim)) {
        attacking_ = false;
    }
}

// ---------------------------------------------------------------------------------------------
// Blok: trzymany przycisk, kierunek wybierany myszą / prawą gałką
// ---------------------------------------------------------------------------------------------
void Player::UpdateBlock(const InputState& in, float dt)
{
    // przycisk trzeba trzymać; która poza bloku - dobierane automatycznie (SetBlockHint)
    // blok przerywa końcówkę własnego ataku (po fazie zadawania obrażeń)
    if (in.block && attacking_ && atkTime_ > atk_.hitEnd) { attacking_ = false; comboQueued_ = false; }
    blocking_ = in.block && !attacking_ && !dodging_ && !jumping_;
    if (blocking_) blockDir_ = blockHint_;

    // Parada: liczy się czas od wciśnięcia; ciągłe klikanie blokuje paradę na parryLockout
    if (blocking_ && !blockInputPrev_) {
        blockHeld_ = 0.0f;
        parryEligible_ = sinceBlockRelease_ >= parryLockout;
    }
    if (blocking_) blockHeld_ += dt;
    else if (blockInputPrev_) sinceBlockRelease_ = 0.0f;
    if (!blocking_) sinceBlockRelease_ += dt;
    blockInputPrev_ = blocking_;
    const float step = dt / blockRaiseTime;
    for (int i = 0; i < 4; ++i) blockW_[i] = Approach(blockW_[i], (blocking_ && i == blockDir_) ? 1.0f : 0.0f, step);
}

// ---------------------------------------------------------------------------------------------
// Stamina
// ---------------------------------------------------------------------------------------------
bool Player::Spend(float cost)
{
    if (cost <= 0.0f) return true;
    if (stamina_ < cost) return false;
    stamina_ -= cost;
    sinceSpend_ = 0.0f;
    return true;
}

int Player::AttackFamily() const
{
    if (!attacking_) return -1;
    switch (atk_.anim) {
        case AtkStand1: case AtkStand2: return 0;
        case AtkLeft1:  case AtkLeft2:  return 1;
        case AtkRight1: case AtkRight2: return 2;
        default: return -1;
    }
}

// ---------------------------------------------------------------------------------------------
// Walka
// ---------------------------------------------------------------------------------------------
int Player::ThreatSide() const
{
    if (!attacking_ || atkTime_ > atk_.hitEnd) return -1;
    // Strona z punktu widzenia obrońcy (stoi twarzą do nas, więc nasza prawa = jego lewa)
    switch (atk_.anim) {
        case AtkStand1: return 1;  // z naszej prawej góry -> jego lewa góra
        case AtkStand2: return 3;  // z naszej lewej góry  -> jego prawa góra
        case AtkLeft1:  return 0;  // płasko z naszej prawej -> jego lewa
        case AtkLeft2:  return 2;
        case AtkRight1: return 2;  // płasko z naszej lewej -> jego prawa
        case AtkRight2: return 0;
        default:        return -1;
    }
}

bool Player::TestHit(Vector3 p, float r, bool ignoreDodge) const
{
    if (!alive_ || appear_ > 0.0f || (dodging_ && !ignoreDodge)) return false;  // unik / wyłanianie = nietykalność
    const float dx = p.x - position_.x, dz = p.z - position_.z;
    const float y = p.y - position_.y;
    if (y < hitHeightMin - r || y > hitHeightMax + r) return false;
    return dx * dx + dz * dz <= (hitRadius + r) * (hitRadius + r);
}

Player::HitResult Player::ReceiveHit(Vector3 attackerPos, int side, float breakChance, float damage)
{
    if (!alive_) return HitResult::None;
    Vector3 toAttacker = {attackerPos.x - position_.x, 0.0f, attackerPos.z - position_.z};
    const float d = Vector3Length(toAttacker);
    if (d > 0.001f) toAttacker = Vector3Scale(toAttacker, 1.0f / d);

    // Blok działa, gdy postać patrzy w stronę atakującego i poza bloku jest już ustawiona
    const bool facing = Vector3DotProduct(Forward(), toAttacker) > 0.2f;
    const int dir = (side >= 0) ? side : blockDir_;
    // Perfekcyjna parada: blok wciśnięty przed chwilą (nie liczy się, czy poza bloku już się podniosła)
    if (blocking_ && facing && parryEligible_ && blockHeld_ <= parryWindow) {
        parryEligible_ = false;
        return HitResult::Parried;
    }

    bool guardBroken = false;
    if (blocking_ && facing && blockW_[dir] > 0.3f) {
        const bool lucky = breakChance > 0.0f && GetRandomValue(0, 9999) < (int)(breakChance * 10000.0f);
        if (!lucky && Spend(blockHitCost)) {
            velocity_.x -= toAttacker.x * 1.5f;  // lekkie odepchnięcie
            velocity_.z -= toAttacker.z * 1.5f;
            return HitResult::Blocked;
        }
        // brak staminy albo pech -> blok przełamany: cios wchodzi + długie ogłuszenie
        guardBroken = true;
        stamina_ = 0.0f;
        sinceSpend_ = 0.0f;
        blocking_ = false;
    }

    hp_ -= damage;
    flash_ = 0.3f;
    attacking_ = false;
    comboQueued_ = false;
    velocity_.x -= toAttacker.x * 3.0f;  // odrzut
    velocity_.z -= toAttacker.z * 3.0f;
    if (hp_ <= 0.001f) {  // ułamkowe obrażenia: bez resztek z zaokrągleń
        hp_ = 0.0f;
        alive_ = false;
        deathTime_ = 0.0f;
        blocking_ = false;
        jumping_ = dodging_ = false;
        return HitResult::Killed;
    }
    stun_ = guardBroken ? guardBreakStun : hitStun;
    return guardBroken ? HitResult::GuardBroken : HitResult::Damaged;
}

void Player::OnAttackBlocked()
{
    attacking_ = false;  // cios odbity -> krótkie ogłuszenie atakującego
    comboQueued_ = false;
    stun_ = 0.4f;
}

void Player::OnSettingsChanged(bool reset)
{
    UpdateWeaponGrip();  // skala broni mogła się zmienić
    if (reset) { hp_ = maxHp; stamina_ = maxStamina; }
    else { hp_ = std::fmin(hp_, maxHp); stamina_ = std::fmin(stamina_, maxStamina); }
}

void Player::Heal(float amount)
{
    if (alive_) hp_ = std::fmin(maxHp, hp_ + amount);
}

void Player::OnAttackParried()
{
    attacking_ = false;
    comboQueued_ = false;
    stun_ = parryStun;
}

float Player::TimeToHit() const
{
    if (!attacking_ || atkTime_ > atk_.hitStart) return -1.0f;
    return (atk_.hitStart - atkTime_) / AttackSpeed();
}

void Player::Respawn(Vector3 position, float yaw)
{
    position_ = position;
    velocity_ = {0, 0, 0};
    yaw_ = yaw;
    hp_ = maxHp;
    stamina_ = maxStamina;
    alive_ = true;
    deathTime_ = 0.0f;
    appear_ = appearTime;
    stun_ = flash_ = 0.0f;
    attacking_ = jumping_ = dodging_ = blocking_ = false;
    grounded_ = true;
}

void Player::ResolveCollision(Vector3 center, float radius)
{
    Vector3 d = {position_.x - center.x, 0.0f, position_.z - center.z};
    const float len = Vector3Length(d);
    if (len < radius && len > 0.0001f) {
        d = Vector3Scale(d, radius / len);
        position_.x = center.x + d.x;
        position_.z = center.z + d.z;
    }
}

// ---------------------------------------------------------------------------------------------
// Poza końcowa
// ---------------------------------------------------------------------------------------------
void Player::ApplyUpperBody(const LocalPose& src, float w)
{
    BlendPoseMasked(pose_, src, w, upperMask_);
    if (bodyBone_ >= 0) {  // tułów: dodaj skręt / pochylenie z animacji do ruchu nóg
        const Quaternion bind = lib_.BindLocal()[bodyBone_].rotation;
        const Quaternion delta = QuaternionMultiply(src[bodyBone_].rotation, QuaternionInvert(bind));
        const Quaternion loco = pose_[bodyBone_].rotation;
        pose_[bodyBone_].rotation = QuaternionSlerp(loco, QuaternionNormalize(QuaternionMultiply(delta, loco)), w);
    }
}

void Player::BuildPose()
{
    // 1) Stanie
    lib_.Sample(anim_[Idle], idleTime_ * kFps, true, pose_);

    // 2) Chód w 4 kierunkach + bieg
    if (moveW_ > 0.0f) {
        const A dirs[4] = {Walk, WalkRight, WalkBack, WalkLeft};
        float acc = 0.0f;
        for (int i = 0; i < 4; ++i) {
            if (dirW_[i] <= 0.0f) continue;
            lib_.Sample(anim_[dirs[i]], walkPhase_ * lib_.Length(anim_[dirs[i]]), true, tmp_);
            if (acc == 0.0f) tmp2_ = tmp_;
            else BlendPose(tmp2_, tmp_, dirW_[i] / (acc + dirW_[i]));
            acc += dirW_[i];
        }
        if (runW_ > 0.0f) {
            lib_.Sample(anim_[Run], runPhase_ * lib_.Length(anim_[Run]), true, tmp_);
            BlendPose(tmp2_, tmp_, runW_);
        }
        BlendPose(pose_, tmp2_, moveW_);
    }

    // 3) Skok / unik - całe ciało
    if (jumping_) {
        const float w = Saturate(jumpTime_ / 0.06f) * Saturate((Seconds(Jump) - jumpTime_) / 0.15f);
        lib_.Sample(anim_[Jump], jumpTime_ * kFps, false, tmp_);
        BlendPose(pose_, tmp_, w);
    }
    if (dodging_) {
        const float w = Saturate(dodgeTime_ / 0.05f) * Saturate((Seconds(dodgeAnim_) - dodgeTime_) / 0.1f);
        lib_.Sample(anim_[dodgeAnim_], dodgeTime_ * kFps, false, tmp_);
        BlendPose(pose_, tmp_, w);
    }

    // 4) Blok - ręce + skręt tułowia, mieszanie między 4 pozami
    float bsum = 0.0f;
    for (int i = 0; i < 4; ++i) bsum += blockW_[i];
    if (bsum > 0.0f) {
        const A dirs[4] = {BlockL, BlockLHigh, BlockR, BlockRHigh};
        float acc = 0.0f;
        for (int i = 0; i < 4; ++i) {
            if (blockW_[i] <= 0.0f) continue;
            lib_.Sample(anim_[dirs[i]], lib_.Length(anim_[dirs[i]]) - 1.0f, false, tmp_);  // poza docelowa
            if (acc == 0.0f) tmp2_ = tmp_;
            else BlendPose(tmp2_, tmp_, blockW_[i] / (acc + blockW_[i]));
            acc += blockW_[i];
        }
        ApplyUpperBody(tmp2_, Saturate(bsum));
    }

    // 5) Atak - ręce + skręt tułowia
    if (attacking_) {
        const float w = Saturate(atkFadeIn_ / 0.06f) * Saturate((Seconds(atk_.anim) - atkTime_) / 0.2f);
        lib_.Sample(anim_[atk_.anim], atkTime_ * kFps, false, tmp_);
        ApplyUpperBody(tmp_, w);
    }

    // 6) Lokalne -> globalne -> raylib (jednoklatkowa "animacja" z gotową pozą)
    lib_.ToGlobal(pose_, global_);
    Transform* frame = global_.data();
    ModelAnimation one{};
    one.boneCount = (unsigned int)lib_.BoneCount();
    one.keyframeCount = 1;
    one.keyframePoses = &frame;
    UpdateModelAnimation(model_, one, 0.0f);

    if (axeBone_ >= 0) weaponXf_ = MatrixMultiply(weaponGrip_, TransformToMatrix(global_[axeBone_]));
}

void Player::Update(const InputState& rawIn, const ThirdPersonCamera& cam, float dt)
{
    flash_ = std::fmax(0.0f, flash_ - dt);
    stun_ = std::fmax(0.0f, stun_ - dt);
    appear_ = std::fmax(0.0f, appear_ - dt);

    // Stamina: odnawia się po chwili bez wysiłku (nie w trakcie ataku / bloku)
    sinceSpend_ += dt;
    if (blocking_) { stamina_ = std::fmax(0.0f, stamina_ - blockHoldDrain * dt); }
    else if (!attacking_ && sinceSpend_ >= staminaRegenDelay) stamina_ = std::fmin(maxStamina, stamina_ + staminaRegen * dt);

    // Martwy / ogłuszony: ignoruj sterowanie
    InputState in = rawIn;
    attackBuffer_ = std::fmax(0.0f, attackBuffer_ - dt);
    if (alive_ && stun_ > 0.0f && rawIn.attack) attackBuffer_ = attackBufferTime;  // zapamiętaj atak z ogłuszenia
    if (!alive_ || stun_ > 0.0f || appear_ > 0.0f) in = InputState{};
    else if (attackBuffer_ > 0.0f && !attacking_) { in.attack = true; attackBuffer_ = 0.0f; }
    if (!alive_) {
        deathTime_ += dt;
        velocity_.x *= 0.9f;
        velocity_.z *= 0.9f;
    }

    UpdateDodge(in, dt);
    UpdateBlock(in, dt);
    UpdateAttack(in, dt);
    UpdateJump(in, dt);
    UpdateLocomotion(in, cam, dt);
    BuildPose();
}

Vector3 Player::AxeHeadWorld() const
{
    if (!weapon_) return position_;
    const Vector3 p = {weapon_->hitPoint.x, weapon_->hitPoint.y * weapon_->reach, weapon_->hitPoint.z};
    return Vector3Transform(p, MatrixMultiply(weaponXf_, WorldMatrix()));
}

std::string Player::DebugState() const
{
    std::string s;
    if (!alive_) return "Martwy";
    if (stun_ > 0.0f) s = "Ogluszony ";
    if (dodging_) s += kNames[dodgeAnim_];
    else if (jumping_) s += "Skok";
    else if (moveW_ < 0.05f) s += "Stanie";
    else if (runW_ > 0.5f) s += "Bieg";
    else {
        const char* d[4] = {"Chod", "Chod_Prawo", "Chod_Tyl", "Chod_Lewo"};
        int best = 0;
        for (int i = 1; i < 4; ++i) if (dirW_[i] > dirW_[best]) best = i;
        s += d[best];
    }
    if (attacking_) { s += " + "; s += kNames[atk_.anim]; }
    if (blocking_) { s += " + Blok "; s += kBlockNames[blockDir_]; }
    if (lockOn_) s += "  [LOCK]";
    return s;
}

void Player::Draw() const
{
    // Śmierć: przewraca się do tyłu, po chwili zapada się pod ziemię
    float fall = 0.0f, sink = 0.0f;
    if (!alive_) {
        const float t = Saturate(deathTime_ / 0.5f);
        fall = t * t * (PI * 0.5f);
        sink = std::fmax(0.0f, deathTime_ - 2.0f) * 0.6f;
    }

    const float r = 0.75f / (1.0f + position_.y * 0.8f);
    if (sink < 0.3f) DrawCylinder({position_.x, 0.01f, position_.z}, r, r, 0.01f, 32, Fade(BLACK, 0.3f));

    const Matrix tilt = MatrixRotateX(-fall);  // w przestrzeni modelu: góra leci do tyłu (-Z)
    const float f = flash_ / 0.3f;
    const Color c = {(unsigned char)tint.r,
                     (unsigned char)(tint.g * (1.0f - 0.75f * f)),
                     (unsigned char)(tint.b * (1.0f - 0.75f * f)), 255};
    // Odrodzenie: wyłania się spod ziemi (szybko na początku, łagodnie na końcu)
    const float a = (appearTime > 0.0f) ? Saturate(appear_ / appearTime) : 0.0f;
    const float rise = a * a * 2.2f;
    const Vector3 pos = {position_.x, position_.y - sink - rise, position_.z};
    const Vector3 s = {modelScale, modelScale, modelScale};

    Model m = model_;
    m.transform = tilt;
    DrawModelEx(m, pos, {0.0f, 1.0f, 0.0f}, yaw_ * RAD2DEG, s, c);
    if (axeBone_ >= 0 && weapon_) {
        Model a = weapon_->model;
        a.transform = MatrixMultiply(weaponXf_, tilt);
        DrawModelEx(a, pos, {0.0f, 1.0f, 0.0f}, yaw_ * RAD2DEG, s, WHITE);
    }
}
