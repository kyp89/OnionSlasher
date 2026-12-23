#include "Player.hpp"

#include "GameInput.hpp"
#include "ThirdPersonCamera.hpp"
#include "ToonShader.hpp"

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
constexpr float kRollMoveEnd = B(14);     // potem postać już stoi na nogach i można nią ruszyć
// Wypad i kopnięcie: kiedy postać się przesuwa (czas animacji) i jak szybko wchodzi w pozę
constexpr float kLungeMoveStart = B(3), kLungeMoveEnd = B(8);
constexpr float kKickMoveStart = B(1), kKickMoveEnd = B(6);
constexpr float kKickStep = 0.5f;         // m, krok w stronę przeciwnika
constexpr float kSpecialFadeIn = 0.08f, kSpecialFadeOut = 0.12f;
constexpr float kSwingSoundLead = 0.07f;  // s, o tyle świst broni wyprzedza fazę trafienia
constexpr float kBodyFall = 0.42f;         // s po śmierci, ciało uderza o ziemię (DeathTilt)
constexpr float kRollFadeIn = 0.08f, kRollFadeOut = 0.15f;

const char* kNames[] = {
    "Stanie", "Chod", "Chod_Tyl", "Chod_Lewo", "Chod_Prawo", "Bieg", "Skok",
    "Atak_Stoj_1", "Atak_Stoj_2", "Atak_Lewo_1", "Atak_Lewo_2", "Atak_Prawo_1", "Atak_Prawo_2",
    "Unik_Przod", "Unik_Tyl", "Unik_Lewo", "Unik_Prawo",
    "Blok_Lewa", "Blok_LewaGora", "Blok_Prawa", "Blok_PrawaGora",
    "Przewrot_Przod", "Przewrot_Tyl", "Przewrot_Lewo", "Przewrot_Prawo",
    "Wypad", "Kopniecie",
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
    if (lib_.BoneCount() > ToonShader::MAX_BONES)
        TraceLog(LOG_ERROR, "PLAYER: %s ma %d kosci, shader obsluguje %d", characterGlb.c_str(), lib_.BoneCount(), ToonShader::MAX_BONES);

    for (int a = 0; a < Count; ++a) {
        anim_[a] = lib_.Find(kNames[a]);
        // przewroty, wypad i kopnięcie mają na razie tylko bohaterowie, reszta postaci działa bez nich
        if (anim_[a] < 0 && a < RollF) TraceLog(LOG_WARNING, "PLAYER: brak animacji '%s'", kNames[a]);
    }

    for (A a : {Idle, Walk, WalkBack, WalkLeft, WalkRight, Run}) lib_.MakeLoop(anim_[a]);

    // Każda postać może mieć inną długość kroku, więc tempo chodu bierzemy z jej animacji
    for (A a : {Walk, WalkBack}) strideSpeed_[a] = MeasureStride(a, kBlenderWalk);
    for (A a : {WalkLeft, WalkRight}) strideSpeed_[a] = MeasureStride(a, kBlenderStrafe);
    strideSpeed_[Run] = MeasureStride(Run, kBlenderRun);
    for (A a : {Walk, WalkBack, WalkLeft, WalkRight, Run}) FindSteps(a);

    weapon_ = weapon;
    axeBone_ = lib_.BoneIndex("bron");                       // cebula, dynia (i kolejne postacie)
    if (axeBone_ < 0) axeBone_ = lib_.BoneIndex("siekiera"); // starszy burak.glb
    bodyBone_ = lib_.BoneIndex("cialo");
    kickBone_ = lib_.BoneIndex("stopa.L");  // kopie lewa noga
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
    springs_.Build(model_, lib_);
    BuildPose(0.0f);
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

// Momenty kroków do dźwięku: stopa schodzi z góry do ostatnich 15% swojej wysokości nad ziemią
void Player::FindSteps(A a)
{
    stepPhases_[a].clear();
    if (anim_[a] < 0) return;
    const ModelAnimation& anim = rawAnims_[anim_[a]];
    const int n = lib_.Length(anim_[a]);
    for (const char* name : {"stopa.L", "stopa.R"}) {
        const int bone = lib_.BoneIndex(name);
        if (bone < 0 || n < 2 || n > anim.keyframeCount) continue;
        float low = 1e9f, high = -1e9f;
        for (int f = 0; f < n; ++f) {
            const float y = anim.keyframePoses[f][bone].translation.y;
            low = std::fmin(low, y);
            high = std::fmax(high, y);
        }
        const float down = low + (high - low) * 0.15f, up = low + (high - low) * 0.4f;
        bool raised = false;  // dwa progi, żeby drżenie stopy nie dało dwóch kroków
        for (int i = 0; i < 2 * n; ++i) {
            const float y = anim.keyframePoses[i % n][bone].translation.y;
            if (y > up) raised = true;
            else if (raised && y <= down) {
                raised = false;
                if (i >= n) stepPhases_[a].push_back((float)(i - n) / (float)n);
            }
        }
    }
}

void Player::StepSounds(A a, float before, float after, SoundEvent event)
{
    for (float s : stepPhases_[a]) {
        const bool crossed = before <= after ? (s > before && s <= after) : (s > before || s <= after);
        if (crossed) soundEvents_ |= event;
    }
}

float Player::Seconds(A a) const { return (lib_.Length(anim_[a]) - 1.0f) / kFps; }

float Player::MaxSpeedScale() const
{
    float s = MoveSpeedScale();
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

    const bool rollMove = rolling_ && rollTime_ < kRollMoveEnd;  // prędkość i obrót ustala przewrót
    if (!dodging_ && !rollMove && !IsSpecial()) {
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
    if (IsSpecial()) { targetYaw = specialYaw_; turn = true; }
    else if (rollMove && !arcDodge_) { targetYaw = rollYaw_; turn = true; }
    else if (sprinting_ && inputMag > 0.05f && !rollMove) { targetYaw = std::atan2(wish.x, wish.z); turn = true; }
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

    const float walkTop = walkSpeed * MoveSpeedScale(), runTop = runSpeed * MoveSpeedScale();
    moveW_ = (dodging_ || rollMove || IsSpecial()) ? 0.0f : Saturate(speed / 0.25f);
    runW_ = Saturate((speed - walkTop * 1.15f) / (runTop * 0.75f - walkTop * 1.15f));

    // Tempo kroków dopasowane do prędkości (bez ślizgania stóp)
    const float nat = modelScale * (dirW_[0] * strideSpeed_[Walk] + dirW_[1] * strideSpeed_[WalkRight] +
                                    dirW_[2] * strideSpeed_[WalkBack] + dirW_[3] * strideSpeed_[WalkLeft]);
    const float walkRate = (moveW_ > 0.01f) ? Clamp(speed / nat, 0.6f, 4.0f) : 1.0f;
    const float runRate = Clamp(speed / (strideSpeed_[Run] * modelScale), 0.8f, 4.0f);
    const float walkBefore = walkPhase_, runBefore = runPhase_;
    walkPhase_ = std::fmod(walkPhase_ + dt * walkRate * kFps / lib_.Length(anim_[Walk]), 1.0f);
    runPhase_  = std::fmod(runPhase_  + dt * runRate * kFps / lib_.Length(anim_[Run]), 1.0f);
    idleTime_ += dt;

    if (grounded_ && !jumping_ && moveW_ > 0.5f && dt > 0.0f) {  // kroki słychać w rytmie animacji, która przeważa
        static const A kDirs[4] = {Walk, WalkRight, WalkBack, WalkLeft};
        if (runW_ > 0.5f) StepSounds(Run, runBefore, runPhase_, SndRunStep);
        else StepSounds(kDirs[std::max_element(dirW_, dirW_ + 4) - dirW_], walkBefore, walkPhase_, SndStep);
    }
}

// ---------------------------------------------------------------------------------------------
// Skok
// ---------------------------------------------------------------------------------------------
void Player::UpdateJump(const InputState& in, float dt)
{
    if (in.jump && grounded_ && !jumping_ && !attacking_ && !IsDodging()) {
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
            soundEvents_ |= SndJump;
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
            soundEvents_ |= SndLand;
            if (jumping_ && jumpTime_ < kJumpLand) jumpTime_ = kJumpLand;
        }
    }

    if (jumping_ && jumpTime_ >= Seconds(Jump)) jumping_ = false;
}

// ---------------------------------------------------------------------------------------------
// Unik: odskok w kierunku wciśniętym (bez kierunku = do tyłu)
// ---------------------------------------------------------------------------------------------
int Player::EvadeDirection(Vector2 move, const ThirdPersonCamera& cam, Vector3& dir) const
{
    const Vector3 fwd = Forward();
    const Vector3 right = {-std::cos(yaw_), 0.0f, std::sin(yaw_)};
    if (Vector2Length(move) > 0.2f)
        dir = Vector3Normalize(Vector3Add(Vector3Scale(cam.Forward(), move.y), Vector3Scale(cam.Right(), move.x)));
    else dir = Vector3Negate(fwd);
    const float f = Vector3DotProduct(dir, fwd), r = Vector3DotProduct(dir, right);
    if (std::fabs(f) >= std::fabs(r) - 0.001f) return f > 0.0f ? 0 : 1;
    return r < 0.0f ? 2 : 3;
}

// Przy locku ruch w bok idzie po łuku wokół celu
void Player::SetupArc(bool sideways)
{
    arcDodge_ = false;
    if (!lockOn_ || !sideways) return;
    const Vector3 rel = {position_.x - lockTarget_.x, 0.0f, position_.z - lockTarget_.z};
    const float r = Vector3Length(rel);
    if (r <= 0.5f) return;
    arcDodge_ = true;
    arcCenter_ = lockTarget_;
    arcRadius_ = r;
    const Vector3 tangent = {rel.z / r, 0.0f, -rel.x / r};
    arcSign_ = (Vector3DotProduct(tangent, dodgeDir_) >= 0.0f) ? 1.0f : -1.0f;
}

void Player::EvadeVelocity(float v)
{
    if (!arcDodge_) {
        velocity_.x = dodgeDir_.x * v;
        velocity_.z = dodgeDir_.z * v;
        return;
    }
    const Vector3 rel = {position_.x - arcCenter_.x, 0.0f, position_.z - arcCenter_.z};
    const float r = std::fmax(Vector3Length(rel), 0.01f);
    const Vector3 tangent = {arcSign_ * rel.z / r, 0.0f, -arcSign_ * rel.x / r};
    const float radial = (arcRadius_ - r) * 10.0f;  // trzymaj stały promień
    velocity_.x = tangent.x * v + rel.x / r * radial;
    velocity_.z = tangent.z * v + rel.z / r * radial;
}

void Player::UpdateDodge(const InputState& in, const ThirdPersonCamera& cam, float dt)
{
    // wypadu ani kopnięcia nie da się przerwać unikiem przed końcem fazy trafienia
    const bool committed = IsSpecial() && atkTime_ <= atk_.hitEnd;
    if (in.dodge && grounded_ && !jumping_ && !IsDodging() && !committed && Spend(dodgeCost)) {
        static const A kAnims[4] = {DodgeF, DodgeB, DodgeL, DodgeR};
        const int side = EvadeDirection(in.move, cam, dodgeDir_);
        dodgeAnim_ = kAnims[side];
        SetupArc(side >= 2);
        dodging_ = true;
        dodgeTime_ = 0.0f;
        sinceDodge_ = 0.0f;
        dodgeStart_ = position_;
        // atak wciśnięty tuż przed unikiem (albo trzymany) razem z unikiem w przód = wypad
        if (side == 0 && (sinceAttackPress_ <= lungeWindow || in.attackHeld) && TryLunge()) return;
        soundEvents_ |= SndDodge;
        attacking_ = false;  // unik przerywa atak
        comboQueued_ = false;
    }
    if (!dodging_) return;
    // atak wciśnięty tuż po uniku w przód
    if (in.attack && dodgeAnim_ == DodgeF && dodgeTime_ <= lungeWindow && TryLunge()) return;

    dodgeTime_ += dt;
    if (dodgeTime_ >= kDodgeMoveStart && dodgeTime_ <= kDodgeMoveEnd) {
        const float window = kDodgeMoveEnd - kDodgeMoveStart;
        const float s = (dodgeTime_ - kDodgeMoveStart) / window;
        EvadeVelocity(dodgeDistance / window * (1.5f - s));  // szybki start, wyhamowanie
        position_.y = dodgeHop * std::sin(PI * s);
    } else {
        velocity_.x *= 0.8f;
        velocity_.z *= 0.8f;
        if (grounded_) position_.y = 0.0f;
    }
    if (dodgeTime_ >= Seconds(dodgeAnim_)) dodging_ = false;
}

// ---------------------------------------------------------------------------------------------
// Przewrót: drugi unik tuż po pierwszym, z wychylonym kierunkiem. Przerywa trwający unik.
// ---------------------------------------------------------------------------------------------
void Player::UpdateRoll(const InputState& in, const ThirdPersonCamera& cam, float dt)
{
    // Wołane przed UpdateDodge, więc pierwsze wciśnięcie nie liczy się jako drugie
    sinceDodge_ += dt;
    if (in.dodge && !rolling_ && sinceDodge_ <= rollWindow && grounded_ && !jumping_ && Vector2Length(in.move) > 0.2f) {
        static const A kAnims[4] = {RollF, RollB, RollL, RollR};
        static const float kAnimYaw[4] = {0.0f, PI, -PI * 0.5f, PI * 0.5f};
        Vector3 dir;
        const int side = EvadeDirection(in.move, cam, dir);
        if (anim_[kAnims[side]] >= 0 && Spend(rollCost)) {
            rollAnim_ = kAnims[side];
            dodgeDir_ = dir;
            rollYaw_ = std::atan2(dir.x, dir.z) + kAnimYaw[side];
            SetupArc(side >= 2);
            rolling_ = true;
            soundEvents_ |= SndRoll;
            rollTime_ = 0.0f;
            sinceDodge_ = 99.0f;
            dodging_ = attacking_ = comboQueued_ = false;
        }
    }
    if (!rolling_) return;

    rollTime_ += dt;
    if (rollTime_ < kRollMoveEnd) {
        const float s = rollTime_ / kRollMoveEnd;
        const float v = s < 0.6f ? 1.0f : Lerp(1.0f, 0.25f, (s - 0.6f) / 0.4f);  // toczy się równo, potem hamuje
        EvadeVelocity(rollDistance / kRollMoveEnd * v / 0.85f);                  // 0.85 = średnia z v
    }
    position_.y = std::fmax(0.0f, position_.y - 1.5f * dt);  // reszta doskoku z uniku
    if (rollTime_ >= Seconds(rollAnim_)) rolling_ = false;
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

// ---------------------------------------------------------------------------------------------
// Wypad i kopnięcie: ciosy całym ciałem, z własnym przesunięciem postaci
// ---------------------------------------------------------------------------------------------
void Player::StartSpecial(const AttackInfo& info, float yaw, float distance)
{
    fromPose_ = basePose_;  // płynne wejście z dowolnej pozy (unik, blok, zamach)
    attackWeak_ = false;    // wypad wymaga staminy, a kopnięcie ma własną słabszą wersję
    specialAnim_ = info.anim;
    specialYaw_ = yaw;
    specialDistance_ = distance;
    StartAttack(info);
    atkFadeIn_ = 0.0f;
    dodging_ = false;
    sinceDodge_ = 99.0f;    // kolejny unik nie zrobi z tego przewrotu
}

// Unik w przód już trwa (albo właśnie się zaczął). Bez staminy albo animacji zostaje samym unikiem.
bool Player::TryLunge()
{
    static const AttackInfo kLunge = {Lunge, Count, 99.0f, B(7), B(6), B(10.5f)};
    if (anim_[Lunge] < 0) return false;
    // zwykły cios zaczęty przed chwilą tym samym wciśnięciem zamienia się w wypad, więc jego koszt wraca
    const bool samePress = attacking_ && !IsSpecial() && atkTime_ < atk_.hitStart && sinceAttackPress_ <= lungeWindow;
    const float refund = samePress ? attackPaid_ : 0.0f;
    const float cost = lungeCost * WeaponStamina();
    if (stamina_ + refund < cost) return false;
    stamina_ += refund;
    Spend(cost);

    float yaw = std::atan2(dodgeDir_.x, dodgeDir_.z);
    if (lockOn_) yaw = std::atan2(lockTarget_.x - position_.x, lockTarget_.z - position_.z);
    const float done = Vector2Distance({position_.x, position_.z}, {dodgeStart_.x, dodgeStart_.z});
    StartSpecial(kLunge, yaw, std::fmax(0.0f, lungeDistance - done));
    sinceAttackPress_ = 99.0f;
    return true;
}

void Player::StartKick(const ThirdPersonCamera& cam)
{
    static const AttackInfo kKick = {Kick, Count, 99.0f, B(6), B(6), B(9)};
    kickWeak_ = !Spend(attackCost * WeaponStamina());  // bez staminy kopie słabiej i bez obrażeń
    float yaw = cam.yaw;
    if (lockOn_) yaw = std::atan2(lockTarget_.x - position_.x, lockTarget_.z - position_.z);
    StartSpecial(kKick, yaw, kKickStep);
    blocking_ = false;
    kickedFromBlock_ = true;
}

bool Player::StrikeTouches(const Player& defender, float r) const
{
    if (IsKicking()) {
        if (kickBone_ < 0) return false;
        const Vector3 foot = Vector3Transform(global_[kickBone_].translation, WorldMatrix());
        return defender.TestHit(foot, r, /*ignoreDodge*/ true);
    }
    const Vector3 tip = AxeHeadWorld();
    if (!IsLunging() || !weapon_) {
        // szybki cios przy małej liczbie klatek: ostrze nie może przeskoczyć celu między klatkami
        if (!swingStarted_) {
            const Vector3 pivot = {position_.x, position_.y + 1.2f, position_.z};  // ostrze idzie łukiem wokół barków
            const Vector3 a = Vector3Subtract(tipPrev_, pivot), b = Vector3Subtract(tip, pivot);
            for (float t : {0.25f, 0.5f, 0.75f}) {
                const Vector3 dir = Vector3Normalize(Vector3Lerp(Vector3Normalize(a), Vector3Normalize(b), t));
                const Vector3 p = Vector3Add(pivot, Vector3Scale(dir, Lerp(Vector3Length(a), Vector3Length(b), t)));
                if (defender.TestHit(p, r, true)) return true;
            }
        }
        return defender.TestHit(tip, r, true);
    }
    // pchnięcie: ostrze może już być za przeciwnikiem, więc liczy się cała broń od dłoni
    const Vector3 hand = Vector3Transform({0.0f, 0.0f, 0.0f}, MatrixMultiply(weaponXf_, WorldMatrix()));
    for (float t : {1.0f, 0.75f, 0.5f, 0.25f, 0.0f})
        if (defender.TestHit(Vector3Lerp(hand, tip, t), t == 1.0f ? r : 0.1f, true)) return true;
    return false;
}

float Player::StrikeDamage() const
{
    const float base = weapon_ ? weapon_->damage : 1.0f;
    if (IsLunging()) return base * lungeDamage;
    if (IsKicking()) return kickWeak_ ? 0.0f : base * kickDamage;
    return attackWeak_ ? base * exhaustedDamage : base;
}

bool Player::AxeSwingActive() const
{
    return attacking_ && atkTime_ >= atk_.hitStart && atkTime_ <= atk_.hitEnd;
}

void Player::UpdateAttack(const InputState& in, const ThirdPersonCamera& cam, float dt)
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

    // trzymany blok + atak = kopnięcie (postacie bez tej animacji nie atakują z bloku)
    if (in.attack && blocking_ && grounded_ && anim_[Kick] >= 0) StartKick(cam);
    else if (in.attack && !jumping_ && !IsDodging() && !blocking_) {
        if (!attacking_) {
            attackPaid_ = SpendOnAttack(attackCost * WeaponStamina(), attackWeak_);
            const Vector3 fwd = {std::sin(yaw_), 0.0f, std::cos(yaw_)};
            const Vector3 right = {-std::cos(yaw_), 0.0f, std::sin(yaw_)};
            const float fl = Vector3DotProduct(velocity_, fwd);
            const float rl = Vector3DotProduct(velocity_, right);
            // stanie, przód i tył: ukośne combo; boki: płaskie combo
            if (Speed() < 0.15f || std::fabs(fl) >= std::fabs(rl)) StartAttack(kStand1);
            else if (rl > 0.0f) StartAttack(kRight1);
            else                StartAttack(kLeft1);
        } else if (atk_.next != Count && !comboQueued_) {
            SpendOnAttack(comboCost * WeaponStamina(), comboWeak_);
            comboQueued_ = true;
        }
    }

    if (!attacking_) return;

    const float prev = atkTime_;
    atkTime_ += dt * AttackSpeed();
    atkFadeIn_ += dt;
    if (prev < atk_.impactTime && atkTime_ >= atk_.impactTime) hitThisFrame_ = true;
    if (prev < atk_.hitStart && atkTime_ >= atk_.hitStart) swingStarted_ = true;
    const float soundAt = atk_.hitStart - kSwingSoundLead * AttackSpeed();
    if (prev < soundAt && atkTime_ >= soundAt) soundEvents_ |= IsLunging() ? SndLunge : IsKicking() ? SndKick : SndSwing;

    if (IsSpecial()) {
        const bool lunge = IsLunging();
        const float a = lunge ? kLungeMoveStart : kKickMoveStart, b = lunge ? kLungeMoveEnd : kKickMoveEnd;
        // tylko ta część klatki, która mieści się w oknie ruchu, więc dystans nie zależy od liczby klatek
        const float part = dt > 0.0f ? std::fmax(0.0f, std::fmin(atkTime_, b) - std::fmax(prev, a)) / dt : 0.0f;
        const float v = specialDistance_ / (b - a) * part;
        velocity_.x = std::sin(specialYaw_) * v;
        velocity_.z = std::cos(specialYaw_) * v;
        if (grounded_) position_.y = std::fmax(0.0f, position_.y - 1.5f * dt);  // reszta doskoku z uniku
    }

    if (comboQueued_ && atkTime_ >= atk_.cancelTime) {
        attackPaid_ = 0.0f;
        attackWeak_ = comboWeak_;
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
    if (in.block && attacking_ && !IsSpecial() && atkTime_ > atk_.hitEnd) { attacking_ = false; comboQueued_ = false; }
    if (!in.block) kickedFromBlock_ = false;
    blocking_ = in.block && !attacking_ && !IsDodging() && !jumping_;
    if (blocking_) blockDir_ = blockHint_;

    // Parada: liczy się czas od wciśnięcia; ciągłe klikanie blokuje paradę na parryLockout
    if (blocking_ && !blockInputPrev_) {
        blockHeld_ = 0.0f;
        parryEligible_ = sinceBlockRelease_ >= parryLockout && !kickedFromBlock_;  // blok wracający po kopnięciu to nie parada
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
    if (stamina_ <= 0.001f) Exhaust();
    return true;
}

// Zwykły cios można zadać zawsze. Gdy staminy jest za mało, zabiera resztę i kończy się wycieńczeniem,
// a dopiero następne ciosy są słabe. Zwraca, ile staminy naprawdę kosztował.
float Player::SpendOnAttack(float cost, bool& weak)
{
    weak = exhausted_;
    if (exhausted_) return 0.0f;  // darmowy i nie przedłuża wycieńczenia
    const float paid = std::fmin(cost, stamina_);
    if (!Spend(cost)) Exhaust();
    return paid;
}

void Player::Exhaust()
{
    stamina_ = 0.0f;
    sinceSpend_ = 0.0f;
    exhausted_ = true;
}

// Odnawia się po chwili bez wysiłku, nie w trakcie ataku i bloku. Im niższa, tym szybciej.
// Słaby cios nic nie kosztuje, więc niczego nie wstrzymuje: klikanie w tłumie nie przedłuża wycieńczenia
void Player::UpdateStamina(float dt)
{
    sinceSpend_ += dt;
    if (blocking_) {
        if (exhausted_ || blockHoldDrain <= 0.0f) return;
        stamina_ -= blockHoldDrain * dt;
        if (stamina_ <= 0.0f) Exhaust();
        return;
    }
    if ((attacking_ && !attackWeak_) || !alive_ || sinceSpend_ < (exhausted_ ? exhaustedDelay : staminaRegenDelay)) return;
    exhausted_ = false;
    const float level = maxStamina > 0.0f ? stamina_ / maxStamina : 1.0f;
    const float boost = level < 1.0f / 3.0f ? staminaRegenLow : level < 2.0f / 3.0f ? staminaRegenMid : 1.0f;
    stamina_ = std::fmin(maxStamina, stamina_ + staminaRegen * boost * dt);
}

int Player::AttackFamily() const
{
    if (!attacking_) return -1;
    switch (atk_.anim) {
        case AtkStand1: case AtkStand2: return 0;
        case AtkLeft1:  case AtkLeft2:  return 1;
        case AtkRight1: case AtkRight2: return 2;
        case Lunge: return 3;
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
        case Lunge:     return 0;  // pchnięcie prawą ręką
        default:        return -1;
    }
}

bool Player::TestHit(Vector3 p, float r, bool ignoreDodge) const
{
    if (!alive_ || appear_ > 0.0f || (IsDodging() && !ignoreDodge)) return false;  // unik / wyłanianie = nietykalność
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
        if (!exhausted_) Exhaust();  // kolejne przełamania nie zaczynają odliczania od nowa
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
        jumping_ = dodging_ = rolling_ = false;
        return HitResult::Killed;
    }
    stun_ = guardBroken ? guardBreakStun : hitStun;
    return guardBroken ? HitResult::GuardBroken : HitResult::Damaged;
}

Player::HitResult Player::ReceiveKick(Vector3 attackerPos, float push, float damage)
{
    if (!alive_) return HitResult::None;
    Vector3 away = {position_.x - attackerPos.x, 0.0f, position_.z - attackerPos.z};
    const float d = Vector3Length(away);
    away = d > 0.001f ? Vector3Scale(away, 1.0f / d) : Vector3Negate(Forward());

    hp_ -= damage;
    if (damage > 0.0f) flash_ = 0.3f;
    attacking_ = false;
    comboQueued_ = false;
    blocking_ = false;
    const bool killed = hp_ <= 0.001f;
    if (killed) {
        hp_ = 0.0f;
        alive_ = false;
        deathTime_ = 0.0f;
        jumping_ = dodging_ = rolling_ = false;
        velocity_.x = away.x * 3.0f;
        velocity_.z = away.z * 3.0f;
        return HitResult::Killed;
    }
    // prędkość gaśnie wykładniczo (przyspieszenie), więc droga = prędkość / przyspieszenie
    const float v = push * std::fmax(grounded_ ? acceleration : acceleration * 0.3f, 1.0f);
    velocity_.x = away.x * v;
    velocity_.z = away.z * v;
    stun_ = std::fmax(stun_, kickStun);
    return HitResult::Damaged;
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
    if (reset) { hp_ = maxHp; stamina_ = maxStamina; exhausted_ = false; }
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
    exhausted_ = false;
    alive_ = true;
    deathTime_ = 0.0f;
    appear_ = appearTime;
    if (appearTime > 0.0f) soundEvents_ |= SndAppear;
    stun_ = flash_ = 0.0f;
    attacking_ = jumping_ = dodging_ = rolling_ = blocking_ = false;
    sinceDodge_ = sinceAttackPress_ = 99.0f;
    specialW_ = 0.0f;
    grounded_ = true;
    springs_.Reset();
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

void Player::BuildPose(float dt)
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

    // 3) Skok / unik / przewrót - całe ciało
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

    if (rolling_) {
        if (rollTime_ < kRollFadeIn) {  // płynne przejście z pozy uniku, który przewrót przerwał
            lib_.Sample(anim_[dodgeAnim_], (dodgeTime_ + rollTime_) * kFps, false, tmp_);
            BlendPose(pose_, tmp_, Saturate(dodgeTime_ / 0.05f) * Saturate((Seconds(dodgeAnim_) - dodgeTime_) / 0.1f));
        }
        const float w = Saturate(rollTime_ / kRollFadeIn) * Saturate((Seconds(rollAnim_) - rollTime_) / kRollFadeOut);
        lib_.Sample(anim_[rollAnim_], rollTime_ * kFps, false, tmp_);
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
    if (attacking_ && !IsSpecial()) {
        const float w = Saturate(atkFadeIn_ / 0.06f) * Saturate((Seconds(atk_.anim) - atkTime_) / 0.2f);
        lib_.Sample(anim_[atk_.anim], atkTime_ * kFps, false, tmp_);
        ApplyUpperBody(tmp_, w);
    }

    // 6) Wypad i kopnięcie - całe ciało. Po przerwaniu poza gaśnie, zamiast przeskoczyć
    if (IsSpecial()) {
        specialTime_ = atkTime_;
        specialW_ = Saturate((Seconds(atk_.anim) - atkTime_) / kSpecialFadeOut);
    } else {
        specialW_ = Approach(specialW_, 0.0f, dt / kSpecialFadeOut);
    }
    if (specialW_ > 0.0f) {
        lib_.Sample(anim_[specialAnim_], specialTime_ * kFps, false, tmp_);
        if (IsSpecial() && atkFadeIn_ < kSpecialFadeIn && fromPose_.size() == tmp_.size()) {
            tmp2_ = fromPose_;
            BlendPose(tmp2_, tmp_, atkFadeIn_ / kSpecialFadeIn);
            tmp_ = tmp2_;
        }
        BlendPose(pose_, tmp_, specialW_);
    }
    basePose_ = pose_;

    // 7) Luźne elementy (kości fiz_*)
    if (!springs_.Empty()) {
        const Vector3 p = DrawPosition();
        const Matrix world = MatrixMultiply(MatrixMultiply(MatrixScale(modelScale, modelScale, modelScale), MatrixRotateY(yaw_)),
                                            MatrixTranslate(p.x, p.y, p.z));
        springs_.Update(lib_, MatrixMultiply(DeathTilt(), world), dt, pose_);
    }

    // 8) Lokalne -> globalne -> raylib (jednoklatkowa "animacja" z gotową pozą)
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

    UpdateStamina(dt);

    // Martwy / ogłuszony: ignoruj sterowanie
    InputState in = rawIn;
    attackBuffer_ = std::fmax(0.0f, attackBuffer_ - dt);
    if (alive_ && stun_ > 0.0f && rawIn.attack) attackBuffer_ = attackBufferTime;  // zapamiętaj atak z ogłuszenia
    if (!alive_ || stun_ > 0.0f || appear_ > 0.0f) in = InputState{};
    else if (attackBuffer_ > 0.0f && !attacking_) { in.attack = true; attackBuffer_ = 0.0f; }
    if (!alive_) {
        if (deathTime_ < kBodyFall && deathTime_ + dt >= kBodyFall) soundEvents_ |= SndFall;
        deathTime_ += dt;
        velocity_.x *= 0.9f;
        velocity_.z *= 0.9f;
    }

    sinceAttackPress_ = in.attack ? 0.0f : sinceAttackPress_ + dt;

    UpdateRoll(in, cam, dt);
    UpdateDodge(in, cam, dt);
    UpdateBlock(in, dt);
    UpdateAttack(in, cam, dt);
    UpdateJump(in, dt);
    UpdateLocomotion(in, cam, dt);
    BuildPose(dt);
    tipPrev_ = tip_;
    tip_ = AxeHeadWorld();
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
    if (exhausted_) s += "Wycienczony ";
    if (rolling_) s += kNames[rollAnim_];
    else if (dodging_) s += kNames[dodgeAnim_];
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

// Śmierć: przewraca się do tyłu, po chwili zapada się pod ziemię
Matrix Player::DeathTilt() const
{
    const float t = alive_ ? 0.0f : Saturate(deathTime_ / 0.5f);
    return MatrixRotateX(-t * t * (PI * 0.5f));  // w przestrzeni modelu: góra leci do tyłu (-Z)
}

Vector3 Player::DrawPosition() const
{
    const float sink = alive_ ? 0.0f : std::fmax(0.0f, deathTime_ - 2.0f) * 0.6f;
    // Odrodzenie: wyłania się spod ziemi (szybko na początku, łagodnie na końcu)
    const float a = (appearTime > 0.0f) ? Saturate(appear_ / appearTime) : 0.0f;
    return {position_.x, position_.y - sink - a * a * 2.2f, position_.z};
}

void Player::Draw() const
{

    const float r = 0.75f / (1.0f + position_.y * 0.8f);
    if (alive_ || deathTime_ < 2.5f) DrawCylinder({position_.x, 0.01f, position_.z}, r, r, 0.01f, 32, Fade(BLACK, 0.3f));

    const Matrix tilt = DeathTilt();
    const float f = flash_ / 0.3f;
    const Color c = {(unsigned char)tint.r,
                     (unsigned char)(tint.g * (1.0f - 0.75f * f)),
                     (unsigned char)(tint.b * (1.0f - 0.75f * f)), 255};
    const Vector3 pos = DrawPosition();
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
