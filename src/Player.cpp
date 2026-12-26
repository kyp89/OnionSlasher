#include "Player.hpp"

#include "DazeStars.hpp"
#include "GameInput.hpp"
#include "ShockArcs.hpp"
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
constexpr float kDashStart = B(2.5f), kDashEnd = B(7.5f);  // doskok w ciosie z boku bossa: kończy się, gdy ostrze zaczyna trafiać
constexpr float kDashShort = 1.6f;         // m przed celem, tam się zatrzymuje
constexpr float kLungeCommit = B(8.5f);    // do tej chwili kolejny unik w przód czeka, aż pchnięcie dojdzie do celu
constexpr float kKickMoveStart = B(1), kKickMoveEnd = B(6);
constexpr float kKickStep = 0.5f;         // m, krok w stronę przeciwnika
// Doskok: ile przed graczem ląduje przeciwnik i ile trwa podnoszenie się po ciosie
constexpr float kLeapShort = 1.6f, kLeapRecover = 0.6f;
constexpr float kShoveFollow = 0.22f;      // s z wyciągniętą ręką po odepchnięciu
constexpr float kShoveReach = 2.5f;        // m między postaciami
constexpr float kThrowFollow = 0.4f;       // s ruchu ręki po wypuszczeniu butelki
constexpr float kSpinBrake = 0.7f;         // s hamowania na końcu bączka
constexpr float kSpecialFadeIn = 0.08f, kSpecialFadeOut = 0.12f;
constexpr float kSwingSoundLead = 0.07f;  // s, o tyle świst broni wyprzedza fazę trafienia
constexpr float kShotBuffer = 0.25f;       // s, wciśnięty strzał poczeka tyle na podniesienie broni i koniec przerwy
constexpr float kRaiseHold = 0.7f;         // s, tyle broń zostaje podniesiona po strzale i po zatrzymaniu się
constexpr float kMaxTwist = 75.0f * DEG2RAD;     // tyle góra ciała może się skręcić względem nóg
constexpr float kBackpedal = 95.0f * DEG2RAD;    // bieg pod większym kątem do celownika = bieg tyłem
constexpr float kRaiseTime = 0.1f;         // s podnoszenia broni
constexpr float kSwayRate = 7.0f;          // rad/s kiwania się w ogłuszeniu
constexpr float kBodyFall = 0.42f;         // s po śmierci, ciało uderza o ziemię (DeathTilt)
constexpr float kStarHeight = 0.95f;       // gwiazdki ogłuszenia: 0 = barki, 1 = czubek głowy
constexpr float kStarWidth = 0.75f;        // wysokość, na której mierzona jest szerokość głowy
constexpr float kStarGap = 0.12f;          // m od głowy
constexpr float kDazeIn = 0.12f, kDazeOut = 0.2f;  // s pojawiania się i znikania
constexpr float kDodgeBuffer = 0.25f;      // s, tyle wciśnięty unik czeka, aż będzie można go zrobić
constexpr float kCutFade = 0.08f;          // s przejścia z przerwanego ruchu do bloku albo uniku
constexpr float kTurnFade = 0.12f;         // s przejścia do drugiego ciosu w inną stronę
constexpr float kStickGrace = 0.08f;       // s po wciśnięciu ataku, w których gałka może jeszcze poprawić kierunek ciosu
constexpr float kStickTilt = 0.2f;         // mniejsze wychylenie = bez kierunku
constexpr float kRollFadeIn = 0.08f, kRollFadeOut = 0.15f;
constexpr float kChopAgain = B(1), kChopRaise = B(5);  // drugi cios z góry: pominięty początek animacji i czas uniesienia broni

const char* kNames[] = {
    "Stanie", "Chod", "Chod_Tyl", "Chod_Lewo", "Chod_Prawo", "Bieg", "Skok",
    "Atak_Stoj_1", "Atak_Stoj_2", "Atak_Lewo_1", "Atak_Lewo_2", "Atak_Prawo_1", "Atak_Prawo_2",
    "Unik_Przod", "Unik_Tyl", "Unik_Lewo", "Unik_Prawo",
    "Blok_Lewa", "Blok_LewaGora", "Blok_Prawa", "Blok_PrawaGora",
    "Przewrot_Przod", "Przewrot_Tyl", "Przewrot_Lewo", "Przewrot_Prawo",
    "Wypad", "Kopniecie", "Atak_Przod", "Atak_Przod", "Doskok", "Baczek",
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
    thighBones_[0] = lib_.BoneIndex("udo.R");
    thighBones_[1] = lib_.BoneIndex("udo.L");
    shinBone_ = lib_.BoneIndex("lydka.L");
    kickBone_ = lib_.BoneIndex("stopa.L");  // kopie lewa noga
    const char* arms[2][3] = {{"ramie.R", "przedramie.R", "dlon.R"}, {"ramie.L", "przedramie.L", "dlon.L"}};
    for (int s = 0; s < 2; ++s) for (int b = 0; b < 3; ++b) armBones_[s][b] = lib_.BoneIndex(arms[s][b]);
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
    MeasureBody();
    MeasureHead();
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
    shotBuffer_ = reloadBuffer_ = 0.0f;
    raiseTime_ = 0.0f;
    reloadTime_ = -1.0f;
    return true;
}

bool Player::ToggleGrip()
{
    if (!weapon_ || weapon_->twoHandsOnly > 0.0f || !alive_ || attacking_) return false;
    bool& grip = HasGun() ? twoHanded_ : meleeTwoHanded_;
    grip = !grip;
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
    gripRot_ = QuaternionMultiply(QuaternionInvert(QuaternionFromMatrix(rest)), bind.rotation);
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

float Player::Seconds(A a) const { return a == Spin ? spinEnd_ : a == Leap ? leapLand_ + kLeapRecover : (lib_.Length(anim_[a]) - 1.0f) / kFps; }

float Player::MaxSpeedScale() const
{
    float s = MoveSpeedScale();
    if (attacking_) s *= attackMoveFactor;
    if (blocking_) s *= blockMoveFactor;
    if (IsHealing()) s *= healMoveFactor;
    if (HasGun()) s *= gun.Speed(IsTwoHanded(), aiming_, sprinting_);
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

    sprinting_ = in.run && inputMag > 0.1f && !attacking_ && !blocking_ && !aiming_ && !IsHealing();

    const bool rollMove = rolling_ && rollTime_ < kRollMoveEnd;  // prędkość i obrót ustala przewrót
    if (!dodging_ && !rollMove && !IsSpecial() && !dashing_) {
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

    // Obrót: sprint -> w stronę ruchu (z bronią palną nogi tak, góra ciała zostaje przy celowniku); chód / atak / blok -> tam, gdzie patrzy kamera
    const float speed = Speed();
    bool turn = false;
    float targetYaw = yaw_;
    if (IsSpinning()) {}  // obrót liczy UpdateSpin
    else if (IsSpecial()) { targetYaw = specialYaw_; turn = true; }
    else if (rollMove && !arcDodge_) { targetYaw = rollYaw_; turn = true; }
    else if (sprinting_ && HasGun() && !IsDodging()) {
        const float move = WrapAngle(std::atan2(wish.x, wish.z) - cam.yaw);
        const float limit = kBackpedal + (backpedal_ ? -0.2f : 0.2f);  // zapas, żeby nie przeskakiwało na granicy
        backpedal_ = std::fabs(move) > limit;
        const float want = Clamp(backpedal_ ? WrapAngle(move + PI) : move, -kMaxTwist, kMaxTwist);
        // różnica liczona od celownika, więc postać zawsze obraca się przodem do niego, nigdy plecami
        const float now = WrapAngle(yaw_ - cam.yaw);
        yaw_ = WrapAngle(cam.yaw + now + Clamp(want - now, -turnSpeed * dt, turnSpeed * dt));
    }
    else if (sprinting_ && inputMag > 0.05f && !rollMove) { targetYaw = std::atan2(wish.x, wish.z); turn = true; }
    else if (lockOn_) {  // lock: zawsze twarzą do celu (też w trakcie uniku)
        const Vector3 to = {lockTarget_.x - position_.x, 0.0f, lockTarget_.z - position_.z};
        if (Vector3Length(to) > 0.1f) { targetYaw = std::atan2(to.x, to.z); turn = true; }
    }
    else if (!dodging_ && (inputMag > 0.05f || attacking_ || blocking_ || aiming_ || raiseTime_ > 0.0f || IsShoving())) { targetYaw = cam.yaw; turn = true; }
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
    const float walkRate = (moveW_ > 0.01f) ? Clamp(speed / nat, HasGun() ? 0.3f : 0.6f, 4.0f) : 1.0f;
    const float runRate = Clamp(speed / (strideSpeed_[Run] * modelScale), 0.8f, 4.0f);
    const float walkBefore = walkPhase_, runBefore = runPhase_;
    const bool backwards = HasGun() && fl < 0.0f;  // bieg tyłem: ta sama animacja puszczona od końca
    float walkCycle = walkRate * kFps / lib_.Length(anim_[Walk]);  // cykli na sekundę
    float runCycle = runRate * kFps / lib_.Length(anim_[Run]);
    if (!backwards) {
        // Chód i bieg idą wspólnym rytmem (ta sama noga z przodu), a krok wydłuża się wraz z rozpędzaniem.
        // Inaczej przy przejściu mieszają się dwie różne fazy i nogi się plączą
        const float w = runW_ * moveW_;
        walkCycle = runCycle = 1.0f / Lerp(1.0f / walkCycle, 1.0f / runCycle, w);
        const float behind = runPhase_ - walkPhase_ - std::round(runPhase_ - walkPhase_);
        runPhase_ -= behind * (w > 0.01f ? 1.0f - std::exp(-10.0f * dt) : 1.0f);
    }
    walkPhase_ = std::fmod(walkPhase_ + dt * walkCycle, 1.0f);
    runPhase_  = std::fmod(runPhase_ + (backwards ? -1.0f : 1.0f) * dt * runCycle + 2.0f, 1.0f);
    idleTime_ += dt;

    if (grounded_ && !jumping_ && moveW_ > 0.5f && dt > 0.0f) {  // kroki słychać w rytmie animacji, która przeważa
        static const A kDirs[4] = {Walk, WalkRight, WalkBack, WalkLeft};
        if (runW_ > 0.5f) StepSounds(Run, backwards ? runPhase_ : runBefore, backwards ? runBefore : runPhase_, SndRunStep);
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

void Player::UpdateDodge(const InputState& rawIn, const ThirdPersonCamera& cam, float dt)
{
    InputState in = rawIn;
    WaitForLunge(in, cam);
    // bez defenseFirst wypadu ani kopnięcia nie da się przerwać unikiem przed końcem fazy trafienia
    const bool first = defenseFirst > 0.0f, special = IsSpecial();
    const bool committed = !first && special && atkTime_ <= atk_.hitEnd;
    if (in.dodge && grounded_ && (first || !jumping_) && !IsDodging() && !committed) {
        if (first && attacking_) CutPose(kCutFade);
        dodgeBuffer_ = 0.0f;
        jumping_ = false;  // przysiad przed skokiem albo lądowanie
        SpendOnAttack(dodgeCost, dodgeWeak_);  // jak przy ciosie: na resztce staminy unik jest pełny, w wycieńczeniu krótszy
        static const A kAnims[4] = {DodgeF, DodgeB, DodgeL, DodgeR};
        const int side = EvadeDirection(in.move, cam, dodgeDir_);
        dodgeAnim_ = kAnims[side];
        SetupArc(side >= 2);
        dodging_ = true;
        dodgeTime_ = 0.0f;
        sinceDodge_ = 0.0f;
        dodgeStart_ = position_;
        // atak wciśnięty tuż przed unikiem (albo trzymany) razem z unikiem w przód = wypad
        // (unik, który przerwał poprzedni wypad, zostaje unikiem)
        if (side == 0 && !special && (sinceAttackPress_ <= lungeWindow || in.attackHeld) && TryLunge()) return;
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
        EvadeVelocity(dodgeDistance * (dodgeWeak_ ? exhaustedDodge : 1.0f) / window * (1.5f - s));  // szybki start, wyhamowanie
        position_.y = dodgeHop * std::sin(PI * s);
    } else {
        velocity_.x *= 0.8f;
        velocity_.z *= 0.8f;
        if (grounded_) position_.y = 0.0f;
    }
    if (dodgeTime_ >= Seconds(dodgeAnim_)) dodging_ = false;
}

// Kolejny unik w przód (sam albo z atakiem) nie przerywa wypadu, zanim ten dojdzie do celu, tylko czeka.
// Unik w bok, w tył i blok to obrona, więc nadal przerywają od razu.
void Player::WaitForLunge(InputState& in, const ThirdPersonCamera& cam)
{
    if (!IsLunging() || in.block) { afterLunge_ = AfterLunge::Nothing; return; }
    if (atkTime_ < kLungeCommit) {
        Vector3 dir;
        const bool again = afterLunge_ != AfterLunge::Nothing;
        if (in.dodge && EvadeDirection(in.move, cam, dir) == 0) {
            if (!again) afterLunge_ = AfterLunge::Dodge;
            afterLungeMove_ = in.move;
            in.dodge = false;
            dodgeBuffer_ = 0.0f;
        }
        if (in.attack && afterLunge_ == AfterLunge::Dodge) {
            afterLunge_ = AfterLunge::Lunge;
            Note(AttackNote::Waits, kNames[Lunge]);
        }
        if (in.dodge) afterLunge_ = AfterLunge::Nothing;
    } else if (afterLunge_ != AfterLunge::Nothing) {
        in.dodge = true;
        in.attack = afterLunge_ == AfterLunge::Lunge;
        if (Vector2Length(in.move) <= 0.2f) in.move = afterLungeMove_;
        afterLunge_ = AfterLunge::Nothing;
    }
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
            dodgeBuffer_ = 0.0f;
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
    swingHeard_ = false;
    strikeSpeed_ = strikeDamage_ = 1.0f;
    dashMax_ = dashLength_ = 0.0f;
    dashing_ = false;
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
    if (anim_[Lunge] < 0 || HasGun()) return false;
    // zwykły cios zaczęty przed chwilą tym samym wciśnięciem zamienia się w wypad, więc jego koszt wraca
    const bool samePress = attacking_ && !IsSpecial() && atkTime_ < atk_.hitStart && sinceAttackPress_ <= lungeWindow;
    const float refund = samePress ? attackPaid_ : 0.0f;
    const float cost = lungeCost * WeaponStamina();
    if (stamina_ + refund < cost) return false;
    stamina_ += refund;
    if (refund > 0.0f) exhausted_ = false;  // zwrócony cios mógł zabrać resztę staminy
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
    kickWeak_ = !Spend(attackCost * (weapon_ ? weapon_->stamina : 1.0f));  // bez staminy kopie słabiej i bez obrażeń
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
    if ((!IsLunging() && !IsSpinning()) || !weapon_) {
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
    // pchnięcie i bączek: ostrze może już być za przeciwnikiem, więc liczy się cała broń od dłoni
    const Vector3 hand = Vector3Transform({0.0f, 0.0f, 0.0f}, MatrixMultiply(weaponXf_, WorldMatrix()));
    for (float t : {1.0f, 0.75f, 0.5f, 0.25f, 0.0f})
        if (defender.TestHit(Vector3Lerp(hand, tip, t), t == 1.0f ? r : 0.1f, true)) return true;
    return false;
}

float Player::StrikeDamage() const
{
    const float base = damageBuff * (weapon_ ? weapon_->damage * (GripBonus() && !IsKicking() ? grip.damage : 1.0f) : 1.0f);
    if (IsLunging()) return base * lungeDamage;
    if (IsKicking()) return kickWeak_ ? 0.0f : base * kickDamage;
    if (IsLeaping()) return base * leapDamage_;
    if (IsSpinning()) return base * spinDamage_;
    return strikeDamage_ * (attackWeak_ ? base * exhaustedDamage : base);
}

bool Player::AxeSwingActive() const
{
    return attacking_ && atkTime_ >= atk_.hitStart && atkTime_ <= atk_.hitEnd;
}

const Player::AttackInfo& Player::FirstStrike(A anim)
{
    //                                  anim       combo      cancel  impact  okno trafienia
    static const AttackInfo kStand1 = {AtkStand1, AtkStand2, B(12), B(10), B(8), B(12)};
    static const AttackInfo kFwd1   = {AtkFwd1,   AtkFwd2,   B(12), B(10), B(8), B(12)};
    static const AttackInfo kLeft1  = {AtkLeft1,  AtkLeft2,  B(11), B(9),  B(7), B(11)};
    static const AttackInfo kRight1 = {AtkRight1, AtkRight2, B(11), B(9),  B(7), B(11)};
    return anim == AtkFwd1 ? kFwd1 : anim == AtkLeft1 ? kLeft1 : anim == AtkRight1 ? kRight1 : kStand1;
}

Player::A Player::Family(A anim)
{
    switch (anim) {
        case AtkFwd2:   return AtkFwd1;
        case AtkStand2: return AtkStand1;
        case AtkLeft2:  return AtkLeft1;
        case AtkRight2: return AtkRight1;
        default:        return anim;
    }
}

// Pierwszy cios dla wychylenia gałki. Przód: z góry (overheadAttack), stanie i tył: ukośny, boki: płaski
Player::A Player::StrikeFor(Vector2 move) const
{
    const bool still = Vector2Length(move) <= kStickTilt;
    if (!still && std::fabs(move.x) > std::fabs(move.y) + 0.001f) return move.x > 0.0f ? AtkRight1 : AtkLeft1;
    const bool ahead = !still && move.y > 0.0f;
    const bool chop = anim_[AtkFwd1] >= 0 && ((ahead && overheadAttack > 0.5f) || (still && overheadAttack > 1.5f));
    return chop ? AtkFwd1 : AtkStand1;
}

// Drugi cios: gałka puszczona albo w tę samą stronę = dalszy ciąg combo, w inną = cios w tamtą stronę
Player::A Player::ComboFor(Vector2 move) const
{
    const A first = StrikeFor(move);
    return Vector2Length(move) <= kStickTilt || first == Family(atk_.anim) ? atk_.next : first;
}

void Player::BeginStrike(A anim)
{
    StartAttack(FirstStrike(anim));
    Note(AttackNote::Started, AttackName());
}

// Kciuk na gałce bywa o ułamek sekundy wolniejszy niż palec na przycisku. Dopóki cios ledwo się zaczął albo jeszcze
// czeka, liczy się wychylenie, które przyszło zaraz po wciśnięciu
void Player::TurnStrike(const InputState& in)
{
    if (press_ == Press::None) return;
    if (sinceAttackPress_ > kStickGrace) { press_ = Press::None; return; }
    if (in.attack || Vector2Length(in.move) < 0.5f) return;
    strikeMove_ = in.move;
    if (press_ == Press::Combo && comboQueued_) {
        const A next = ComboFor(in.move);
        if (next != comboNext_) Note(AttackNote::Turned, kNames[next]);
        comboNext_ = next;
    } else if (press_ == Press::Strike && attacking_ && !IsSpecial() && atkTime_ < atk_.hitStart * 0.6f) {
        const A anim = StrikeFor(in.move);
        if (anim == Family(atk_.anim)) return;
        const bool second = atk_.next == Count;
        atk_ = FirstStrike(anim);
        if (second) { atk_.next = Count; atk_.cancelTime = 99.0f; }
        Note(AttackNote::Turned, AttackName());
    }
}

const char* Player::AttackName() const
{
    return !attacking_ ? "" : atk_.anim == AtkFwd2 ? "Atak_Przod_2" : atk_.anim == AtkFwd1 ? "Atak_Przod_1" : kNames[atk_.anim];
}

// Dlaczego wciśnięty atak nic nie dał (rejestrator walki)
const char* Player::LostBecause(const InputState& in) const
{
    if (!alive_) return "postać leży";
    if (appear_ > 0.0f) return "postać wychodzi spod ziemi";
    if (rolling_) return "trwa przewrót";
    if (dodging_) return "trwa unik";
    if (jumping_) return "trwa skok";
    if (IsKicking()) return "trwa kopnięcie";
    if (IsLunging()) return "trwa wypad";
    if (blocking_ || in.block) return "trzymany blok";
    if (comboQueued_) return "drugi cios już czeka";
    if (attacking_) return "trwa cios";
    return "nieznany powód";
}

void Player::UpdateAttack(const InputState& in, const ThirdPersonCamera& cam, float dt)
{
    static const AttackInfo kStand2 = {AtkStand2, Count,     99.0f,  B(9),  B(7), B(11)};
    static const AttackInfo kFwd2   = {AtkFwd2,   Count,     99.0f,  B(9),  B(7), B(11)};
    static const AttackInfo kLeft2  = {AtkLeft2,  Count,     99.0f,  B(8),  B(6), B(10)};
    static const AttackInfo kRight2 = {AtkRight2, Count,     99.0f,  B(8),  B(6), B(10)};

    hitThisFrame_ = false;
    swingStarted_ = false;
    const bool stick = stickAttacks > 0.0f;
    if (!attacking_) nextWaits_ = false;  // cios przerwany (unik, blok, trafienie): czekające wciśnięcie przepada
    if (stick) TurnStrike(in);

    // trzymany blok + atak = kopnięcie (postacie bez tej animacji nie atakują z bloku)
    if (in.attack && blocking_ && grounded_ && !jumping_ && anim_[Kick] >= 0) StartKick(cam);
    else if (HasGun()) {}  // strzały: UpdateGun
    else if (in.attack && !jumping_ && !IsDodging() && !blocking_) {
        if (!attacking_) {
            attackPaid_ = SpendOnAttack(attackCost * WeaponStamina(), attackWeak_);
            Vector2 move = Vector2Length(strikeMove_) > kStickTilt ? strikeMove_ : in.move;
            if (!stick) {  // z ruchu postaci
                const Vector3 fwd = {std::sin(yaw_), 0.0f, std::cos(yaw_)};
                const Vector3 right = {-std::cos(yaw_), 0.0f, std::sin(yaw_)};
                move = Speed() < 0.15f ? Vector2{0.0f, 0.0f}
                                       : Vector2Normalize({Vector3DotProduct(velocity_, right), Vector3DotProduct(velocity_, fwd)});
            }
            BeginStrike(StrikeFor(move));
            press_ = Press::Strike;
        } else if (atk_.next != Count && (!comboQueued_ || stick)) {  // kolejne wciśnięcie może jeszcze zmienić stronę
            if (!comboQueued_) SpendOnAttack(comboCost * WeaponStamina(), comboWeak_);
            comboQueued_ = true;
            comboNext_ = stick ? ComboFor(in.move) : atk_.next;
            press_ = Press::Combo;
            Note(AttackNote::Queued, kNames[comboNext_]);
        } else if (stick && !IsSpecial()) {
            nextWaits_ = true;
            press_ = Press::Next;
            Note(AttackNote::Waits, kNames[StrikeFor(in.move)]);
        }
    }

    if (!attacking_) { dashing_ = false; return; }

    const float prev = atkTime_;
    atkTime_ += dt * AttackSpeed();
    atkFadeIn_ += dt;
    if (prev < atk_.impactTime && atkTime_ >= atk_.impactTime) hitThisFrame_ = true;
    if (prev < atk_.hitStart && atkTime_ >= atk_.hitStart) swingStarted_ = true;
    const float soundAt = atk_.hitStart - kSwingSoundLead * AttackSpeed();
    if (!swingHeard_ && atkTime_ >= soundAt) swingHeard_ = true, soundEvents_ |= IsLunging() ? SndLunge : IsKicking() ? SndKick : SndSwing;

    if (IsLeaping() && prev < leapTakeoff_ && atkTime_ >= leapTakeoff_) {  // wybicie: od teraz kierunek i długość skoku są stałe
        const Vector3 to = {leapTarget_.x - position_.x, 0.0f, leapTarget_.z - position_.z};
        specialDistance_ = Clamp(Vector3Length(to) - kLeapShort, 0.0f, leapReach_);
        const float flight = (leapLand_ - leapTakeoff_) / AttackSpeed();
        velocity_.y = 0.5f * gravity * flight;  // grawitacja (UpdateJump) sprowadzi go na ziemię dokładnie po czasie lotu
        grounded_ = false;
        soundEvents_ |= SndLeap;
    }
    if (IsLeaping() && prev < leapLand_ && atkTime_ >= leapLand_) soundEvents_ |= SndSlam;

    if (IsSpinning()) UpdateSpin(dt);
    else if (IsSpecial()) {
        const bool lunge = IsLunging(), leap = IsLeaping();
        const float a = leap ? leapTakeoff_ : lunge ? kLungeMoveStart : kKickMoveStart;
        const float b = leap ? leapLand_ : lunge ? kLungeMoveEnd : kKickMoveEnd;
        // tylko ta część klatki, która mieści się w oknie ruchu, więc dystans nie zależy od liczby klatek
        const float part = dt > 0.0f ? std::fmax(0.0f, std::fmin(atkTime_, b) - std::fmax(prev, a)) / dt : 0.0f;
        const float v = specialDistance_ / (b - a) * part;
        velocity_.x = std::sin(specialYaw_) * v;
        velocity_.z = std::cos(specialYaw_) * v;
        if (grounded_) position_.y = std::fmax(0.0f, position_.y - 1.5f * dt);  // reszta doskoku z uniku
    } else if (dashMax_ > 0.0f && atkTime_ > kDashStart && prev < kDashEnd) {
        const float part = dt > 0.0f ? (std::fmin(atkTime_, kDashEnd) - std::fmax(prev, kDashStart)) / dt : 0.0f;
        const float v = dashLength_ / (kDashEnd - kDashStart) * part;
        velocity_.x = std::sin(dashYaw_) * v;
        velocity_.z = std::cos(dashYaw_) * v;
        dashing_ = true;
    } else if (dashing_) {
        velocity_.x = velocity_.z = 0.0f;
        dashing_ = false;
    }

    if (comboQueued_ && atkTime_ >= atk_.cancelTime) {
        attackPaid_ = 0.0f;
        // wycieńczenie mogło się skończyć, gdy cios czekał: wtedy jest zwykły i płatny
        if (comboWeak_ && !exhausted_) SpendOnAttack(comboCost * WeaponStamina(), comboWeak_);
        attackWeak_ = comboWeak_;
        const A next = comboNext_;  // druga część startuje dokładnie z pozy końca pierwszej
        if (next == AtkStand2) StartAttack(kStand2);
        else if (next == AtkFwd2) { comboFrom_ = atkTime_; StartAttack(kFwd2); }
        else if (next == AtkLeft2) StartAttack(kLeft2);
        else if (next == AtkRight2) StartAttack(kRight2);
        else {  // w inną stronę: nadal drugi cios (taki sam koszt i zakończenie), ale z pełnym zamachem z tamtej strony
            CutPose(kTurnFade);
            AttackInfo turned = FirstStrike(next);
            turned.next = Count;
            turned.cancelTime = 99.0f;
            StartAttack(turned);
        }
        if (press_ == Press::Combo) press_ = Press::Strike;
        Note(AttackNote::Started, AttackName());
    } else if (atkTime_ >= Seconds(atk_.anim)) {
        attacking_ = false;
        if (nextWaits_ && !in.block) {  // wciśnięty w trakcie tego ciosu
            nextWaits_ = false;
            attackPaid_ = SpendOnAttack(attackCost * WeaponStamina(), attackWeak_);
            BeginStrike(StrikeFor(strikeMove_));
            if (press_ == Press::Next) press_ = Press::Strike;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Blok: trzymany przycisk, kierunek wybierany myszą / prawą gałką
// ---------------------------------------------------------------------------------------------
void Player::UpdateBlock(const InputState& in, float dt)
{
    // przycisk trzeba trzymać; która poza bloku - dobierane automatycznie (SetBlockHint)
    // blok przerywa własny atak: gracza w każdej chwili (defenseFirst), przeciwnika po fazie zadawania obrażeń.
    // Wypad i kopnięcie przerywa tylko nowe wciśnięcie, bo kopie się z trzymanego bloku
    const bool first = defenseFirst > 0.0f;
    const bool pressed = in.block && !blockButtonPrev_;
    blockButtonPrev_ = in.block;
    if (in.block && attacking_ && (IsSpecial() ? first && pressed : first || atkTime_ > atk_.hitEnd)) {
        if (first) CutPose(kCutFade);
        if (IsSpecial() && grounded_) position_.y = 0.0f;  // reszta doskoku z uniku
        attacking_ = false;
        comboQueued_ = false;
    }
    // unik i przewrót: blok wchodzi, gdy postać skończy się przesuwać, nie czeka na resztę animacji
    if (first && in.block && ((dodging_ && dodgeTime_ > kDodgeMoveEnd) || (rolling_ && rollTime_ >= kRollMoveEnd))) {
        CutPose(kCutFade);
        dodging_ = rolling_ = false;
    }
    if (!in.block) kickedFromBlock_ = false;
    blocking_ = in.block && !attacking_ && !IsDodging() && (first || !jumping_);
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

void Player::CutPose(float seconds)
{
    cutPose_ = basePose_;
    cutFade_ = cutTime_ = seconds;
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

// Zwykły cios i unik można zrobić zawsze. Gdy staminy jest za mało, zabiera resztę i kończy się wycieńczeniem,
// a dopiero następne ciosy są słabe i uniki krótsze. Zwraca, ile staminy naprawdę kosztował.
float Player::SpendOnAttack(float cost, bool& weak)
{
    weak = exhausted_;
    if (exhausted_) return 0.0f;  // darmowy i nie przedłuża wycieńczenia
    const float paid = std::fmin(cost, stamina_);
    if (!Spend(cost)) Exhaust();
    return paid;
}

// Trafienie w drugiej połowie uniku z wycieńczenia przerywa go
void Player::StopDodge()
{
    if (!dodging_) return;
    dodging_ = false;
    if (grounded_) position_.y = 0.0f;  // był w trakcie doskoku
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
    sinceSpend_ += dt * staminaPace;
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
    stamina_ = std::fmin(maxStamina, stamina_ + staminaRegen * boost * staminaPace * dt);
}

int Player::AttackFamily() const
{
    if (!attacking_) return -1;
    switch (atk_.anim) {
        case AtkStand1: case AtkStand2: case AtkFwd1: case AtkFwd2: return 0;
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
        case AtkFwd1:   return 1;  // znad głowy, bronią w prawej ręce
        case AtkFwd2:   return 3;  // kolejny cios trzeba zablokować z drugiej strony, jak przy ukośnym combo
        case AtkStand1: return 1;  // z naszej prawej góry -> jego lewa góra
        case AtkStand2: return 3;  // z naszej lewej góry  -> jego prawa góra
        case AtkLeft1:  return 0;  // płasko z naszej prawej -> jego lewa
        case AtkLeft2:  return 2;
        case AtkRight1: return 2;  // płasko z naszej lewej -> jego prawa
        case AtkRight2: return 0;
        case Lunge:     return 0;  // pchnięcie prawą ręką
        case Leap:      return 1;  // znad głowy
        case Spin:      return 2;  // obraca się w lewo, więc broń nadchodzi z prawej strony obrońcy
        default:        return -1;
    }
}

bool Player::TestHit(Vector3 p, float r, bool ignoreDodge) const
{
    if (!alive_ || downed_ || appear_ > 0.0f || (IsEvading() && !ignoreDodge)) return false;  // unik / wyłanianie = nietykalność
    const float dx = p.x - position_.x, dz = p.z - position_.z;
    const float y = p.y - position_.y;
    if (y < hitHeightMin - r || y > hitHeightMax + r) return false;
    return dx * dx + dz * dz <= (hitRadius + r) * (hitRadius + r);
}

Player::HitResult Player::ReceiveHit(Vector3 attackerPos, int side, float breakChance, float damage, bool heavy)
{
    if (!alive_ || downed_) return HitResult::None;
    Vector3 toAttacker = {attackerPos.x - position_.x, 0.0f, attackerPos.z - position_.z};
    const float d = Vector3Length(toAttacker);
    if (d > 0.001f) toAttacker = Vector3Scale(toAttacker, 1.0f / d);

    // Blok działa, gdy postać patrzy w stronę atakującego i poza bloku jest już ustawiona
    const bool facing = Vector3DotProduct(Forward(), toAttacker) > 0.2f;
    const int dir = (side >= 0) ? side : blockDir_;
    // Perfekcyjna parada: blok wciśnięty przed chwilą (nie liczy się, czy poza bloku już się podniosła)
    // Broni dwuręcznej jednoręczna nie zatrzyma, ani blokiem, ani paradą
    const bool pierced = heavy && !IsTwoHanded() && blocking_ && facing;
    if (blocking_ && facing && !pierced && parryEligible_ && blockHeld_ <= parryWindow) {
        parryEligible_ = false;
        return HitResult::Parried;
    }

    bool guardBroken = false;
    // gracz nie wybiera strony bloku, więc podniesiony blok zatrzymuje też drugi cios, z innej strony niż ten najbliższy
    const float raised = defenseFirst > 0.0f ? blockW_[0] + blockW_[1] + blockW_[2] + blockW_[3] : blockW_[dir];
    if (blocking_ && facing && !pierced && raised > 0.3f) {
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

    if (!guardBroken && hp_ - damage > 0.001f && (IsShoving() || ResistsStun())) {  // odpychanie i atak bossa dokańcza mimo ciosu
        hp_ -= damage;
        flash_ = 0.3f;
        return HitResult::Damaged;
    }

    StopDodge();
    hp_ -= damage;
    flash_ = 0.3f;
    healTime_ = -1.0f;
    attacking_ = false;
    comboQueued_ = false;
    velocity_.x -= toAttacker.x * 3.0f;  // odrzut
    velocity_.z -= toAttacker.z * 3.0f;
    if (hp_ <= 0.001f) return Fall();  // ułamkowe obrażenia: bez resztek z zaokrągleń
    stun_ = guardBroken ? guardBreakStun : hitStun;
    return guardBroken ? HitResult::GuardBroken : pierced ? HitResult::Pierced : HitResult::Damaged;
}

Player::HitResult Player::Fall()
{
    if (lastBreath) {
        hp_ = stun_ = 0.0f;
        downed_ = true;
        attacking_ = comboQueued_ = blocking_ = false;
        throwTime_ = shoveTime_ = -1.0f;
        return HitResult::Damaged;
    }
    Die();
    return HitResult::Killed;
}

bool Player::Shock(const ShockRules& rules)
{
    if (!IsTargetable() || shock_ > 0.0f || shockRest_ > 0.0f) return false;
    StopDodge();
    rolling_ = false;
    attacking_ = comboQueued_ = nextWaits_ = blocking_ = false;
    healTime_ = throwTime_ = shoveTime_ = -1.0f;
    attackBuffer_ = dodgeBuffer_ = 0.0f;
    Exhaust();
    shock_ = shockTime_ = Lerp(rules.timeMin, std::fmax(rules.timeMin, rules.timeMax), (float)GetRandomValue(0, 10000) / 10000.0f);
    shockRest_ = rules.rest;
    return true;
}

bool Player::TryShock(Player& target, const ShockRules& rules) const
{
    return (float)GetRandomValue(0, 9999) < ShockChance() * 100.0f && target.Shock(rules);
}

void Player::Die()
{
    hp_ = 0.0f;
    alive_ = false;
    deathTime_ = 0.0f;
    blocking_ = false;
    jumping_ = dodging_ = rolling_ = false;
    shock_ = 0.0f;
}

Player::HitResult Player::ReceiveShot(Vector3 attackerPos, float damage, float stun)
{
    if (!IsTargetable()) return HitResult::None;
    Vector3 away = {position_.x - attackerPos.x, 0.0f, position_.z - attackerPos.z};
    if (Vector3Length(away) > 0.001f) away = Vector3Normalize(away);

    hp_ -= damage;
    flash_ = 0.3f;
    velocity_.x += away.x * 1.5f;
    velocity_.z += away.z * 1.5f;
    if (stun > 0.0f && !IsShoving() && !ResistsStun()) {  // ogłuszenie przerywa cios, blok i unik
        StopDodge();
        healTime_ = -1.0f;
        attacking_ = false;
        comboQueued_ = false;
        stun_ = std::fmax(stun_, stun);
    }
    if (hp_ <= 0.001f) {
        attacking_ = comboQueued_ = false;
        return Fall();
    }
    return HitResult::Damaged;
}

Player::HitResult Player::ReceiveKick(Vector3 attackerPos, float push, float damage)
{
    if (!alive_ || downed_) return HitResult::None;
    Vector3 away = {position_.x - attackerPos.x, 0.0f, position_.z - attackerPos.z};
    const float d = Vector3Length(away);
    away = d > 0.001f ? Vector3Scale(away, 1.0f / d) : Vector3Negate(Forward());

    if (poise_ && hp_ - damage > 0.001f) {  // bossa w trakcie ataku specjalnego nie da się odepchnąć
        hp_ -= damage;
        if (damage > 0.0f) flash_ = 0.3f;
        return HitResult::Damaged;
    }

    StopDodge();
    shoveTime_ = -1.0f;
    hp_ -= damage;
    if (damage > 0.0f) flash_ = 0.3f;
    healTime_ = -1.0f;
    attacking_ = false;
    comboQueued_ = false;
    blocking_ = false;
    const bool killed = hp_ <= 0.001f;
    if (killed) {
        velocity_.x = away.x * 3.0f;
        velocity_.z = away.z * 3.0f;
        return Fall();
    }
    // prędkość gaśnie wykładniczo (przyspieszenie), więc droga = prędkość / przyspieszenie
    const float v = push * std::fmax(grounded_ ? acceleration : acceleration * 0.3f, 1.0f);
    velocity_.x = away.x * v;
    velocity_.z = away.z * v;
    if (!ResistsStun()) stun_ = std::fmax(stun_, kickStun);
    return HitResult::Damaged;
}

void Player::OnAttackBlocked()
{
    if (poise_ || IsSpinning()) return;  // blok zatrzymuje jeden cios, a nie cały atak specjalny bossa
    attacking_ = false;  // cios odbity -> krótkie ogłuszenie atakującego
    comboQueued_ = false;
    (defenseFirst > 0.0f ? recoil_ : stun_) = 0.4f;
}

void Player::OnSettingsChanged(bool reset)
{
    UpdateWeaponGrip();  // skala broni mogła się zmienić
    for (auto& [gun, a] : ammo_) {  // liczby w bronie.ini mogły się zmniejszyć
        a.loaded = std::min(a.loaded, (int)gun->magazine);
        a.reserve = std::min(a.reserve, std::max(0, (int)gun->ammo - a.loaded));
    }
    if (reset) { hp_ = maxHp; stamina_ = maxStamina; exhausted_ = false; }
    else { hp_ = std::fmin(hp_, maxHp); stamina_ = std::fmin(stamina_, maxStamina); }
}

void Player::Heal(float amount)
{
    if (alive_) hp_ = std::fmin(maxHp, hp_ + amount);
}

bool Player::TryStun(Player& target) const
{
    if (HasGun() || !target.alive_ || target.IsShoving()) return false;
    if ((float)GetRandomValue(0, 9999) >= perks.stunChance * target.stunChanceTaken * 100.0f) return false;
    target.stun_ = std::fmax(target.stun_, perks.stunTime);
    if (target.poise_) target.attacking_ = target.comboQueued_ = false;  // jedyne, co poza paradą przerywa atak specjalny bossa
    return true;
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

void Player::Place(Vector3 position, float yaw)
{
    position_ = position;
    velocity_ = {0, 0, 0};
    yaw_ = yaw;
    attacking_ = jumping_ = dodging_ = rolling_ = blocking_ = false;
    comboQueued_ = nextWaits_ = false;
    throwTime_ = shoveTime_ = healTime_ = -1.0f;
    grounded_ = true;
    springs_.Reset();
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
    stun_ = recoil_ = dodgeBuffer_ = cutFade_ = flash_ = dazeW_ = 0.0f;
    dazed_ = poise_ = downed_ = false;
    shock_ = shockRest_ = shockW_ = 0.0f;
    attacking_ = jumping_ = dodging_ = rolling_ = blocking_ = false;
    throwTime_ = shoveTime_ = healTime_ = -1.0f;
    throwW_ = shoveW_ = healW_ = 0.0f;
    sinceDodge_ = sinceAttackPress_ = 99.0f;
    comboQueued_ = nextWaits_ = false;
    attackBuffer_ = 0.0f;
    specialW_ = 0.0f;
    holdKey_ = -1;
    thrustW_ = 0.0f;
    aiming_ = shotFired_ = false;
    shotBuffer_ = raiseTime_ = gunRaise_ = 0.0f;
    RefillAmmo();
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
// Broń palna
// ---------------------------------------------------------------------------------------------
Vector3 Player::MuzzleWorld() const
{
    if (!weapon_) return position_;
    return Vector3Transform(weapon_->muzzle, MatrixMultiply(weaponXf_, WorldMatrix()));
}

Vector3 Player::BarrelDirection() const
{
    const Matrix m = MatrixMultiply(weaponXf_, WorldMatrix());
    return Vector3Normalize(Vector3Subtract(Vector3Transform({0.0f, 0.0f, 1.0f}, m), Vector3Transform({0.0f, 0.0f, 0.0f}, m)));
}

Player::Ammo Player::AmmoOf(const Weapon* gun) const
{
    if (!gun) return {};
    const auto it = ammo_.find(gun);
    if (it != ammo_.end()) return it->second;
    const int loaded = std::min((int)gun->magazine, (int)gun->ammo);
    return {loaded, std::max(0, (int)gun->ammo - loaded)};
}

float Player::ReloadProgress() const
{
    return IsReloading() && weapon_ ? Saturate(reloadTime_ / std::fmax(weapon_->reloadTime, 0.05f)) : 0.0f;
}

// Magazynek: cały zapas wchodzi naraz, niewystrzelone naboje nie przepadają.
// Po jednym (strzelba): ruch powtarza się do pełna, a strzał go przerywa.
void Player::UpdateReload(const InputState& in, bool hands, float dt)
{
    constexpr float kOut = 0.12f, kIn = 0.62f, kBolt = 0.82f;  // chwile ruchu, 0..1
    emptyClick_ = false;
    if (!hands || !HasGun() || weapon_->magazine <= 0.0f) { reloadTime_ = -1.0f; return; }

    Ammo a = AmmoOf(weapon_);
    const int size = (int)weapon_->magazine;
    const bool single = weapon_->singleRounds > 0.0f;
    if (!IsReloading()) {
        if (in.attack && a.loaded == 0) { emptyClick_ = true; soundEvents_ |= SndEmpty; }
        if (reloadBuffer_ > 0.0f && stun_ <= 0.0f && a.loaded < size && a.reserve > 0) {
            reloadTime_ = reloadBuffer_ = 0.0f;
            reloadDone_ = false;
            reloadBolt_ = a.loaded == 0;
        }
        if (stun_ <= 0.0f) reloadBuffer_ = 0.0f;
        return;
    }
    if (single && in.attack && a.loaded > 0) { reloadTime_ = -1.0f; return; }
    if (stun_ > 0.0f) return;  // trafienie wstrzymuje ruch, nie zaczyna go od nowa

    const float before = ReloadProgress();
    reloadTime_ += dt;
    const float now = ReloadProgress();
    auto passed = [&](float t) { return before < t && now >= t; };
    if (!single && passed(kOut)) soundEvents_ |= SndMagOut;
    if (!reloadDone_ && now >= kIn) {
        const int n = std::min(single ? 1 : size - a.loaded, a.reserve);
        a.loaded += n;
        a.reserve -= n;
        ammo_[weapon_] = a;
        reloadDone_ = true;
        soundEvents_ |= SndMagIn;
    }
    const bool more = single && a.loaded < size && a.reserve > 0;
    if (reloadBolt_ && !more && passed(kBolt)) soundEvents_ |= SndBolt;
    if (now < 1.0f) return;
    if (more) { reloadTime_ -= weapon_->reloadTime; reloadDone_ = false; }
    else reloadTime_ = -1.0f;
}

void Player::UpdateGun(const InputState& in, float dt)
{
    shotFired_ = false;
    sinceShot_ += dt;
    shotBuffer_ = std::fmax(0.0f, shotBuffer_ - dt);
    raiseTime_ = std::fmax(0.0f, raiseTime_ - dt);
    const bool hands = HasGun() && alive_ && appear_ <= 0.0f && !IsDodging() && !blocking_ && !attacking_ && !IsHealing();
    const bool ready = hands && stun_ <= 0.0f;
    aiming_ = aimWanted_ && hands;  // trafienie nie przerywa celowania, tylko opóźnia strzał
    UpdateReload(in, hands, dt);
    const bool loaded = weapon_ && (weapon_->magazine <= 0.0f || AmmoOf(weapon_).loaded > 0);
    if (!ready || !loaded || IsReloading()) shotBuffer_ = 0.0f;
    else if (in.attack || (in.attackHeld && weapon_->automatic > 0.0f)) shotBuffer_ = kShotBuffer;

    // w ruchu broń jest stale wycelowana tam, gdzie celownik
    if (shotBuffer_ > 0.0f || IsReloading() || (ready && Vector2Length(in.move) > 0.1f)) raiseTime_ = kRaiseHold;
    gunRaise_ = Approach(gunRaise_, hands && (aiming_ || raiseTime_ > 0.0f) ? 1.0f : 0.0f, dt / kRaiseTime);

    const float pause = weapon_ ? weapon_->shotPause / std::fmax(baseAttackSpeed * attackSpeedBuff * weapon_->speed, 0.1f) : 0.0f;
    if (dt > 0.0f && shotBuffer_ > 0.0f && gunRaise_ >= 1.0f && sinceShot_ >= pause) {
        shotFired_ = true;
        if (weapon_->magazine > 0.0f) {
            Ammo a = AmmoOf(weapon_);
            --a.loaded;
            ammo_[weapon_] = a;
        }
        shotBuffer_ = 0.0f;
        sinceShot_ = 0.0f;
        soundEvents_ |= SndShot;
    }
}

// Tułów z głową i rękami skręca się do celownika, a nogi idą dalej w swoją stronę.
// Uda są dziećmi tułowia, więc dostają obrót przeciwny. Precyzyjne celowanie nie używa skrętu
void Player::TwistToAim(float dt)
{
    twistW_ = Approach(twistW_, aiming_ ? 0.0f : 1.0f, dt / 0.15f);
    const Vector3 to = Vector3Subtract(aimPoint_, position_);
    const float raise = gunRaise_ * gunRaise_ * (3.0f - 2.0f * gunRaise_);
    const float twist = Clamp(WrapAngle(std::atan2(to.x, to.z) - yaw_), -kMaxTwist, kMaxTwist) * raise * gunW_ * twistW_;
    if (std::fabs(twist) < 0.001f) return;

    RotateTorso(QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, twist));
}

// Obrót w układzie modelu. Biodra idą za tułowiem w połowie, wtedy spodnie nie odstają od pasa
void Player::RotateTorso(Quaternion turn)
{
    lib_.ToGlobal(pose_, global_);
    const int parent = lib_.Parent(bodyBone_);
    const Quaternion parentInv = parent >= 0 ? QuaternionInvert(global_[parent].rotation) : QuaternionIdentity();
    const Quaternion body = QuaternionMultiply(turn, global_[bodyBone_].rotation);
    const Quaternion bodyInv = QuaternionInvert(body);
    const Quaternion half = QuaternionSlerp(QuaternionIdentity(), turn, 0.5f);
    const Vector3 pivot = global_[bodyBone_].translation;
    for (int b : thighBones_) {
        if (b < 0) continue;
        const Vector3 hip = Vector3RotateByQuaternion(Vector3Subtract(global_[b].translation, pivot), half);
        pose_[b].translation = Vector3RotateByQuaternion(hip, bodyInv);
        pose_[b].rotation = QuaternionMultiply(bodyInv, global_[b].rotation);
    }
    pose_[bodyBone_].rotation = QuaternionMultiply(parentInv, body);
}

Quaternion Player::ReachArm(const int* arm, Vector3 target, Vector3 pole, float stretch)
{
    const Transform* bind = model_.skeleton.bindPose;
    const LocalPose& rest = lib_.BindLocal();
    const Vector3 s = global_[arm[0]].translation;
    const float a = Vector3Length(rest[arm[1]].translation) * stretch;
    const float b = Vector3Length(rest[arm[2]].translation) * stretch + Vector3Length(rest[axeBone_].translation);  // do środka dłoni
    Vector3 d = Vector3Subtract(target, s);
    const float len = Clamp(Vector3Length(d), std::fabs(a - b) + 0.05f, a + b - 0.01f);
    d = Vector3Normalize(d);
    const float along = (a * a + len * len - b * b) / (2.0f * len);
    const Vector3 side = Vector3Normalize(Vector3Subtract(pole, Vector3Scale(d, Vector3DotProduct(pole, d))));
    const Vector3 elbow = Vector3Add(s, Vector3Add(Vector3Scale(d, along), Vector3Scale(side, std::sqrt(std::fmax(0.0f, a * a - along * along)))));
    const Vector3 hand = Vector3Add(s, Vector3Scale(d, len));
    auto aimed = [&](int bone, Vector3 dir) {  // kość z pozy spoczynkowej obrócona tak, żeby biegła w tę stronę
        const Vector3 was = Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, bind[bone].rotation);
        return QuaternionMultiply(QuaternionFromVector3ToVector3(was, Vector3Normalize(dir)), bind[bone].rotation);
    };
    const Quaternion upper = aimed(arm[0], Vector3Subtract(elbow, s));
    const Quaternion fore = aimed(arm[1], Vector3Subtract(hand, elbow));
    const Quaternion palm = aimed(arm[2], Vector3Subtract(hand, elbow));
    tmp_[arm[0]].rotation = QuaternionMultiply(QuaternionInvert(global_[lib_.Parent(arm[0])].rotation), upper);
    tmp_[arm[1]] = rest[arm[1]];
    tmp_[arm[1]].translation = Vector3Scale(tmp_[arm[1]].translation, stretch);
    tmp_[arm[1]].rotation = QuaternionMultiply(QuaternionInvert(upper), fore);
    tmp_[arm[2]] = rest[arm[2]];
    tmp_[arm[2]].translation = Vector3Scale(tmp_[arm[2]].translation, stretch);
    tmp_[arm[2]].rotation = QuaternionMultiply(QuaternionInvert(fore), palm);
    return palm;
}

// Ręce liczone na bieżąco (ramię i przedramię sięgają do chwytu), więc lufa patrzy dokładnie w cel,
// a poza działa u każdej postaci i z każdą bronią palną
void Player::ApplyGunPose(float dt)
{
    // unik, przewrót, blok i cios całym ciałem mają własne pozy
    const bool show = HasGun() && alive_ && !IsDodging() && !blocking_ && !IsSpecial();
    gunW_ = Approach(gunW_, show ? 1.0f : 0.0f, dt / 0.1f);
    gunTwoW_ = Approach(gunTwoW_, IsTwoHanded() ? 1.0f : 0.0f, dt / 0.15f);
    if (gunW_ <= 0.0f || !HasGun() || axeBone_ < 0 || bodyBone_ < 0) return;
    for (const auto& arm : armBones_) for (int b : arm) if (b < 0) return;

    TwistToAim(dt);
    lib_.ToGlobal(pose_, global_);
    const LocalPose& rest = lib_.BindLocal();
    const Vector3 shoulderR = global_[armBones_[0][0]].translation, shoulderL = global_[armBones_[1][0]].translation;
    const Vector3 mid = Vector3Scale(Vector3Add(shoulderR, shoulderL), 0.5f);
    const float width = Vector3Distance(shoulderR, shoulderL) * 0.5f;

    // kierunek lufy w układzie modelu (przód +Z, prawa -X); ręka nie sięga za plecy
    const Vector3 eye = {position_.x, position_.y + mid.y * modelScale, position_.z};
    const Vector3 to = Vector3Subtract(aimPoint_, eye);
    const float yaw = Clamp(WrapAngle(std::atan2(to.x, to.z) - yaw_), -1.7f, 1.7f);
    const float up = Clamp(std::atan2(to.y, std::hypot(to.x, to.z)), -1.0f, 1.0f);
    const float raise = gunRaise_ * gunRaise_ * (3.0f - 2.0f * gunRaise_);
    const float recoil = std::fmax(0.0f, 1.0f - sinceShot_ / 0.16f);
    // przeładowanie: broń bliżej piersi, lufą w górę, a lewa dłoń sięga do pasa po naboje i wraca do broni
    reloadW_ = Approach(reloadW_, IsReloading() ? 1.0f : 0.0f, dt / 0.15f);
    if (IsReloading()) reloadPhase_ = ReloadProgress();
    const float rw = reloadW_ * reloadW_ * (3.0f - 2.0f * reloadW_);
    const float pitch = Lerp(Lerp(-0.55f, up, raise) + 0.22f * recoil * recoil, 0.45f, rw);
    const Quaternion turn = QuaternionMultiply(QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, yaw * raise),
                                               QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, -pitch));
    auto at = [&](Vector3 base, Vector3 raised, Vector3 low) {  // raised: w układzie lufy, low: w układzie postaci
        raised.z -= 0.25f * recoil * recoil;
        return Vector3Lerp(Vector3Add(base, low), Vector3Add(base, Vector3RotateByQuaternion(raised, turn)), raise);
    };
    const bool longGun = weapon_->twoHandsOnly > 0.0f;
    const Vector3 one = at(shoulderR, {0.2f, 0.0f, 1.75f}, {0.0f, -0.95f, 1.1f});
    const Vector3 two = longGun ? at(mid, {-width * 0.35f, -0.25f, 1.05f}, {-width * 0.4f, -0.85f, 0.95f})
                                : at(mid, {-0.1f, -0.05f, 1.5f}, {-0.1f, -0.95f, 1.2f});
    const Quaternion facing = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, yaw * raise);
    auto near = [&](Vector3 v) { return Vector3Add(mid, Vector3RotateByQuaternion(v, facing)); };
    const Vector3 grip = Vector3Lerp(Vector3Lerp(one, two, gunTwoW_),
                                     near(longGun ? Vector3{-width * 0.6f, -0.5f, 0.8f} : Vector3{-width * 0.35f, -0.4f, 1.15f}), rw);

    tmp_ = pose_;
    const Quaternion palm = ReachArm(armBones_[0], grip, {-0.45f, -1.0f, 0.0f});
    tmp_[axeBone_] = rest[axeBone_];
    tmp_[axeBone_].rotation = QuaternionMultiply(QuaternionInvert(palm), QuaternionMultiply(turn, gripRot_));
    const float left = std::fmax(gunTwoW_, rw);
    if (left > 0.0f) {
        // druga dłoń sięga do broni tam, gdzie ona naprawdę jest (prawa ręka mogła nie sięgnąć celu)
        std::vector<Transform> now;
        lib_.ToGlobal(tmp_, now);
        const float s = axeScale * weapon_->scale;
        const float arm = Vector3Length(rest[armBones_[1][1]].translation) + Vector3Length(rest[armBones_[1][2]].translation) +
                          Vector3Length(rest[axeBone_].translation) - 0.02f;
        Vector3 hold;
        for (float t = 1.0f; t > 0.25f; t -= 0.05f) {  // łoże za daleko: chwyta tak daleko, jak sięga
            hold = Vector3Add(now[axeBone_].translation,
                              Vector3RotateByQuaternion({weapon_->offHand.x * s, weapon_->offHand.y * s, weapon_->offHand.z * s * t}, turn));
            if (Vector3Distance(hold, shoulderL) <= arm) break;
        }
        if (rw > 0.0f) {
            const Vector3 port = longGun ? Vector3{0.0f, -0.05f, weapon_->offHand.z * 0.5f} : Vector3{0.0f, -0.3f, 0.0f};
            const Vector3 atGun = Vector3Add(now[axeBone_].translation, Vector3RotateByQuaternion(Vector3Scale(port, s), turn));
            const Vector3 belt = near({width * 0.9f, -1.25f, 0.45f});
            // 0 = przy broni, 1 = przy pasie: dłoń zabiera magazynek, sięga po nowy i wkłada go
            const float p = reloadPhase_;
            const float down = p < 0.35f ? Saturate((p - 0.1f) / 0.25f) : 1.0f - Saturate((p - 0.35f) / 0.27f);
            hold = Vector3Lerp(hold, Vector3Lerp(atGun, belt, down * down * (3.0f - 2.0f * down)), rw);
        }
        ReachArm(armBones_[1], hold, {0.45f, -1.0f, 0.0f});
    }
    const int right[4] = {armBones_[0][0], armBones_[0][1], armBones_[0][2], axeBone_};
    std::vector<float> mask(pose_.size(), 0.0f);
    for (int b : right) mask[b] = 1.0f;
    for (int b : armBones_[1]) mask[b] = left;
    BlendPoseMasked(pose_, tmp_, gunW_, mask);
}

// ---------------------------------------------------------------------------------------------
// Biała broń oburącz
// ---------------------------------------------------------------------------------------------
namespace {
constexpr float kSwingWindup = 0.62f;       // część czasu do trafienia, w której broń idzie za plecy
constexpr float kSwingFollow = B(1.5f);     // s po fazie trafienia, w których zamach dobiega do końca
constexpr float kSwingBack = 125.0f * DEG2RAD, kSwingBackLight = 105.0f * DEG2RAD;  // cofnięcie: broń dwuręczna i jednoręczna
constexpr float kSwingThrough = 100.0f * DEG2RAD;
constexpr float kHoldReturn = 0.35f;        // s powrotu do postawy
constexpr float kHandGap = 0.3f;            // jednostki modelu między ciałem a dłońmi
float Smooth(float t) { t = Saturate(t); return t * t * (3.0f - 2.0f * t); }

// Cios z góry jedną ręką: kąt broni od poziomu (90 = pionowo w górę, więcej = za głową) w kolejnych klatkach Atak_Przod
float ChopAngle(float time)
{
    static const Vector2 kKeys[] = {{0, 72}, {3, 95}, {6.5f, 145}, {7.5f, 138}, {8.6f, 82}, {9.3f, 45}, {10, 8}, {11, -35}, {13.5f, -35}, {16.5f, 30}, {19, 72}};
    constexpr int n = sizeof(kKeys) / sizeof(kKeys[0]);
    const float f = Clamp(time * 24.0f, 0.0f, kKeys[n - 1].x);
    int i = 0;
    while (i < n - 2 && f > kKeys[i + 1].x) ++i;
    auto slope = [&](int k) {  // gładko przez klucze, bez wychodzenia poza skrajne kąty
        if (k == 0 || k == n - 1) return 0.0f;
        const float a = (kKeys[k].y - kKeys[k - 1].y) / (kKeys[k].x - kKeys[k - 1].x), b = (kKeys[k + 1].y - kKeys[k].y) / (kKeys[k + 1].x - kKeys[k].x);
        return a * b <= 0.0f ? 0.0f : 2.0f * a * b / (a + b);
    };
    const float h = kKeys[i + 1].x - kKeys[i].x, t = (f - kKeys[i].x) / h, t2 = t * t, t3 = t2 * t;
    return DEG2RAD * ((2 * t3 - 3 * t2 + 1) * kKeys[i].y + (t3 - 2 * t2 + t) * h * slope(i) + (3 * t2 - 2 * t3) * kKeys[i + 1].y + (t3 - t2) * h * slope(i + 1));
}
} // namespace

// Promień ciała na wysokości rąk i głowy. Brzuch, czapka czy cygaro mają się mieścić za dłońmi
void Player::MeasureBody()
{
    bodyRadius_ = 1.0f;
    if (bodyBone_ < 0 || armBones_[0][0] < 0) return;
    const Transform* bind = model_.skeleton.bindPose;
    const float shoulder = bind[armBones_[0][0]].translation.y;
    std::vector<float> r;
    for (int m = 0; m < model_.meshCount; ++m) {
        const Mesh& mesh = model_.meshes[m];
        if (!mesh.boneIndices || !mesh.boneWeights) continue;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            const float x = mesh.vertices[v * 3], y = mesh.vertices[v * 3 + 1], z = mesh.vertices[v * 3 + 2];
            if (mesh.boneIndices[v * 4] != bodyBone_ || mesh.boneWeights[v * 4] < 0.5f) continue;
            if (z > 0.0f && y > shoulder - 1.4f && y < shoulder + 0.6f) r.push_back(std::hypot(x, z));
        }
    }
    if (r.empty()) return;
    // 95. centyl: pojedyncze wystające detale nie odsuwają rąk
    std::nth_element(r.begin(), r.begin() + r.size() * 95 / 100, r.end());
    bodyRadius_ = Clamp(r[r.size() * 95 / 100], 0.6f, 2.2f);
}

// Gwiazdki krążą przy czubku głowy, żeby nie zasłaniać oczu, i tuż za jej obrysem (z kapeluszem, bez liści)
void Player::MeasureHead()
{
    if (bodyBone_ < 0 || armBones_[0][0] < 0) return;
    const Transform* bind = model_.skeleton.bindPose;
    const int hat = lib_.BoneIndex("kapelusz");
    std::vector<Vector3> head;
    float shoulder = bind[armBones_[0][0]].translation.y, top = shoulder;
    for (int m = 0; m < model_.meshCount; ++m) {
        const Mesh& mesh = model_.meshes[m];
        if (!mesh.boneIndices || !mesh.boneWeights) continue;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            const int bone = mesh.boneIndices[v * 4];
            const Vector3 p = {mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]};
            if ((bone != bodyBone_ && bone != hat) || mesh.boneWeights[v * 4] < 0.5f || p.y < shoulder) continue;
            head.push_back(p);
            top = std::fmax(top, p.y);
        }
    }
    if (head.empty()) return;
    const float y = Lerp(shoulder, top, kStarWidth), band = (top - shoulder) * 0.12f;
    float radius = 0.0f;
    for (const Vector3& p : head) if (std::fabs(p.y - y) < band) radius = std::fmax(radius, std::hypot(p.x, p.z));
    crown_ = {0.0f, Lerp(shoulder, top, kStarHeight), 0.0f};
    crownRadius_ = radius + kStarGap / modelScale;
}

Player::Hold Player::MakeHold(Vector3 pos, Vector3 along, Vector3 edge, float twist, float lean)
{
    const Vector3 y = Vector3Normalize(along);
    const Vector3 z = Vector3Normalize(Vector3Subtract(edge, Vector3Scale(y, Vector3DotProduct(edge, y))));
    const Vector3 x = Vector3CrossProduct(y, z);
    const Matrix m = {x.x, y.x, z.x, 0.0f,
                      x.y, y.y, z.y, 0.0f,
                      x.z, y.z, z.z, 0.0f,
                      0.0f, 0.0f, 0.0f, 1.0f};
    return {pos, QuaternionFromMatrix(m), twist, lean};
}

Player::Hold Player::BlendHold(const Hold& a, const Hold& b, float t)
{
    return {Vector3Lerp(a.pos, b.pos, t), QuaternionSlerp(a.rot, b.rot, t), Lerp(a.twist, b.twist, t), Lerp(a.lean, b.lean, t)};
}

// Postawa: broń na ukos przed sobą, głowicą w górę. pos.y liczone od barków
Player::Hold Player::RestHold() const
{
    return MakeHold({-0.25f, -0.75f, bodyRadius_ + kHandGap}, {-0.3f, 0.85f, 0.5f}, {0.0f, -0.4f, 1.0f}, -0.12f, 0.0f);
}

// Blok trzonkiem w poprzek drogi ciosu (0 lewa, 1 lewa góra, 2 prawa, 3 prawa góra)
Player::Hold Player::BlockHold(int dir) const
{
    const float z = bodyRadius_ + kHandGap + 0.15f;
    switch (dir) {
        case 0:  return MakeHold({0.45f, -0.5f, z}, {0.15f, 1.0f, 0.1f}, {0.3f, 0.0f, 1.0f}, 0.3f, 0.0f);
        case 1:  return MakeHold({-0.35f, 0.25f, z}, {0.9f, 0.4f, 0.15f}, {0.0f, 0.3f, 1.0f}, 0.1f, -0.05f);
        case 2:  return MakeHold({-0.7f, -0.5f, z}, {-0.15f, 1.0f, 0.1f}, {-0.3f, 0.0f, 1.0f}, -0.3f, 0.0f);
        default: return MakeHold({0.2f, 0.25f, z}, {-0.9f, 0.4f, 0.15f}, {0.0f, 0.3f, 1.0f}, -0.1f, -0.05f);
    }
}

// Zamach: broń krąży w jednej płaszczyźnie wokół tułowia, a tułów skręca się razem z nią.
// k: -1 = cofnięta za plecy, 0 = na wprost, 1 = koniec zamachu
Player::Hold Player::SwingHold(float k) const
{
    if (IsOverhead()) return ChopHold((k + 1.0f) * 0.5f, Lerp(-0.15f, 0.4f, (k + 1.0f) * 0.5f));
    const bool flat = atk_.anim != AtkStand1 && atk_.anim != AtkStand2;
    const bool fromRight = atk_.anim == AtkStand1 || atk_.anim == AtkLeft1 || atk_.anim == AtkRight2;
    const float side = fromRight ? 1.0f : -1.0f;  // +1: z prawej w lewo

    const Vector3 ahead = Vector3Normalize({0.0f, flat ? 0.02f : 0.12f, 1.0f});
    Vector3 across = flat ? Vector3{side, -0.08f, 0.0f} : Vector3{0.75f * side, -0.66f, 0.0f};
    across = Vector3Normalize(Vector3Subtract(across, Vector3Scale(ahead, Vector3DotProduct(across, ahead))));
    const float a = k < 0.0f ? k * (IsHeavy() ? kSwingBack : kSwingBackLight) : k * kSwingThrough;
    const Vector3 along = Vector3Add(Vector3Scale(ahead, std::cos(a)), Vector3Scale(across, std::sin(a)));
    const Vector3 edge = Vector3Add(Vector3Scale(ahead, -std::sin(a)), Vector3Scale(across, std::cos(a)));

    const float yaw = side * k * 0.8f, r = bodyRadius_ + kHandGap + 0.3f * (1.0f - std::fabs(k));
    const float y = flat ? -0.55f : k < 0.0f ? Lerp(-0.5f, 0.5f, -k) : Lerp(-0.5f, -1.1f, k);
    const float power = IsHeavy() ? 1.0f : 0.8f;
    return MakeHold({std::sin(yaw) * r, y, std::cos(yaw) * r}, along, edge, side * k * 0.8f * power,
                    (k < 0.0f ? 0.12f * k : 0.0f) + (flat ? 0.08f : 0.26f) * power * Saturate(k + 0.4f));
}

// Pionowy cios: fall 0 = broń nad głową i za nią, 1 = na dole przed postacią
Player::Hold Player::ChopHold(float fall, float lean) const
{
    constexpr float kRaised = 125.0f * DEG2RAD, kDown = -30.0f * DEG2RAD;  // kąt broni od poziomu
    const float a = Lerp(kRaised, kDown, fall);
    const float r = bodyRadius_ + kHandGap;
    const Vector3 raised = {-0.1f, 1.5f, 0.75f * r}, front = {-0.1f, 0.2f, r + 0.5f}, down = {-0.1f, -0.9f, r + 0.2f};
    const Vector3 pos = fall < 0.5f ? Vector3Lerp(raised, front, fall * 2.0f) : Vector3Lerp(front, down, fall * 2.0f - 1.0f);
    return MakeHold(pos, {0.0f, std::sin(a), std::cos(a)}, {0.0f, -std::cos(a), std::sin(a)}, 0.0f, lean);
}

// Doskok: broń idzie nad głowę, a tuż przed lądowaniem spada pionowo w dół
Player::Hold Player::LeapHold(float t) const
{
    const float fall = Smooth((t - (leapLand_ - 0.16f)) / 0.2f);
    const float up = Smooth(t / std::fmax(leapTakeoff_ * 0.7f, 0.05f));
    const Hold hold = ChopHold(fall, Lerp(-0.22f * up, 0.4f, fall));
    const float rest = Smooth((t - leapLand_ - 0.25f) / (kLeapRecover - 0.25f));  // powrót do postawy
    return rest > 0.0f ? BlendHold(hold, RestHold(), rest) : hold;
}

// Bączek: najpierw broń cofnięta za plecy, potem poziomo na całą długość rąk. Tułów odchyla się, żeby ją zrównoważyć
Player::Hold Player::SpinHold() const
{
    const Hold out = MakeHold({-0.1f, -0.25f, bodyRadius_ + 1.6f}, {0.0f, 0.02f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.0f, -0.16f);
    const float r = bodyRadius_ + kHandGap;
    const Hold back = MakeHold({-0.75f * r, -0.4f, 0.65f * r}, {-0.92f, 0.1f, -0.35f}, {-0.35f, 0.0f, 0.92f}, -0.8f, 0.0f);
    const float w = spinWindup_;
    if (atkTime_ < w) return BlendHold(back, out, Smooth((atkTime_ - w * 0.65f) / (w * 0.35f)));
    const float rest = Smooth((atkTime_ - (spinEnd_ - 0.35f)) / 0.35f);
    return rest > 0.0f ? BlendHold(out, RestHold(), rest) : out;
}

// Wypad: broń leży poziomo, cofa się do prawego biodra, a potem obie ręce wypychają ją prosto w tors przeciwnika.
// Położenie, skręt i pochylenie względem kierunku wypadu (thrustW_), a nie tułowia z animacji
Player::Hold Player::LungeHold(float t) const
{
    const float back = atk_.hitStart * 0.6f, out = kLungeMoveEnd - B(0.5f);
    const float behind = std::fmax(0.0f, -weapon_->offHand.y) * axeScale * weapon_->scale;  // druga dłoń z tyłu musi się zmieścić przed ciałem
    const float z = bodyRadius_ + kHandGap;
    const Hold drawn = MakeHold({-0.75f, -0.95f, z}, {0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, -0.6f, 0.05f);
    const Hold thrust = MakeHold({-0.1f, 0.1f, z + behind + 1.2f}, {0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}, 0.1f, 0.3f);
    if (t < back) return drawn;
    const float k = Saturate((t - back) / (out - back));
    const Hold hold = BlendHold(drawn, thrust, 1.0f - (1.0f - k) * (1.0f - k));  // od razu szybko, na końcu wyhamowuje
    const float rest = Smooth((t - B(12)) / B(8));
    return rest > 0.0f ? BlendHold(hold, RestHold(), rest) : hold;
}

// Głowica nie wchodzi w ziemię: broń unosi się wokół prawej dłoni (pos i rot w układzie modelu).
// ahead: zawsze przed postać. Broń skierowana prosto w dół nie ma własnej strony i skakałaby na boki
Quaternion Player::AboveGround(Vector3 pos, Quaternion rot, bool ahead) const
{
    const Vector3 head = Vector3RotateByQuaternion({0.0f, weapon_->hitPoint.y * axeScale * weapon_->scale * 1.2f, 0.0f}, rot);
    const float low = 0.45f - pos.y;
    if (jumping_ || IsDodging() || head.y >= low) return rot;
    const float len = Vector3Length(head), flat = std::hypot(head.x, head.z);
    if (std::fabs(low) >= len || (!ahead && flat <= 0.01f)) return rot;
    const float reach = std::sqrt(len * len - low * low);
    Vector3 to = {head.x * reach / std::fmax(flat, 0.01f), low, head.z * reach / std::fmax(flat, 0.01f)};
    if (ahead) {
        const float x = Clamp(head.x, -reach, reach);
        to = {x, low, std::sqrt(reach * reach - x * x)};
    }
    return QuaternionMultiply(QuaternionFromVector3ToVector3(Vector3Normalize(head), Vector3Normalize(to)), rot);
}

void Player::ApplyTwoHandPose(float dt)
{
    const bool show = weapon_ && !HasGun() && (IsTwoHanded() || IsLeaping() || IsSpinning());  // doskok i bączek zawsze oburącz
    holdW_ = Approach(holdW_, show ? 1.0f : 0.0f, dt / 0.15f);
    if (holdW_ <= 0.0f) { holdKey_ = -1; return; }
    if (!weapon_ || HasGun() || axeBone_ < 0 || bodyBone_ < 0) return;
    for (const auto& arm : armBones_) for (int b : arm) if (b < 0) return;

    // 1) Dokąd idzie broń. Każda zmiana ruchu zaczyna się tam, gdzie broń właśnie jest
    const bool swing = attacking_ && !IsKicking();
    const int key = IsSpinning() ? 99 : swing ? 100 + swingId_ :  // kolejne obroty bączka to jeden ruch
                     blocking_ ? 1 + blockDir_ : 0;
    if (key != holdKey_) {
        holdBlend_ = holdKey_ < 0 ? 0.0f : blocking_ ? 0.1f : holdKey_ >= 99 ? kHoldReturn : 0.2f;
        holdFrom_ = hold_;
        holdKey_ = key;
        holdTime_ = 0.0f;
    }
    holdTime_ += dt;
    if (IsSpinning()) {
        hold_ = BlendHold(holdFrom_, SpinHold(), Smooth(atkTime_ / std::fmin(0.3f, spinWindup_ * 0.6f)));
    } else if (IsLeaping()) {
        hold_ = BlendHold(holdFrom_, LeapHold(atkTime_), holdBlend_ > 0.0f ? Smooth(holdTime_ / holdBlend_) : 1.0f);
    } else if (swing && !IsLunging()) {
        const float back = atk_.hitStart * kSwingWindup, end = atk_.hitEnd + kSwingFollow;
        if (atkTime_ < back) hold_ = BlendHold(holdFrom_, SwingHold(-1.0f), Smooth(atkTime_ / back));
        else hold_ = SwingHold(Lerp(-1.0f, 1.0f, Smooth((atkTime_ - back) / (end - back))));
    } else {
        const Hold to = swing ? LungeHold(atkTime_) : blocking_ ? BlockHold(blockDir_) : RestHold();
        hold_ = BlendHold(holdFrom_, to, holdBlend_ > 0.0f && !IsLunging() ? Smooth(holdTime_ / holdBlend_)
                                                                          : IsLunging() ? Smooth(atkTime_ / (atk_.hitStart * 0.6f)) : 1.0f);
    }

    // W wypadzie tułów z animacji jest mocno skręcony (cios jedną ręką). Broń w obu rękach poszłaby z nim w bok
    if (IsLunging()) thrustW_ = std::fmax(thrustW_, Smooth(atkTime_ / (atk_.hitStart * 0.6f))) * (1.0f - Smooth((atkTime_ - B(12)) / B(8)));
    else thrustW_ = Approach(thrustW_, 0.0f, dt / kSpecialFadeOut);

    // 2) Tułów: najpierw skręt, potem pochylenie w stronę, w którą patrzy
    const float w = Smooth(holdW_);
    const Quaternion twist = QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, hold_.twist * w);
    Quaternion turn = QuaternionMultiply(twist, QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, hold_.lean * w));
    if (thrustW_ > 0.0f) {
        lib_.ToGlobal(pose_, global_);
        const Quaternion now = QuaternionMultiply(global_[bodyBone_].rotation, QuaternionInvert(model_.skeleton.bindPose[bodyBone_].rotation));
        turn = QuaternionSlerp(turn, QuaternionMultiply(turn, QuaternionInvert(now)), thrustW_ * w);
    }
    RotateTorso(turn);

    // 3) Barki wysuwają się do przodu, tym bardziej, im szersza postać (inaczej dłonie nie spotkają się przed brzuchem)
    const Transform* bind = model_.skeleton.bindPose;
    const LocalPose& rest = lib_.BindLocal();
    const Vector3 bodyBind = bind[bodyBone_].translation;
    tmp_ = pose_;
    const float width = std::fabs(bind[armBones_[0][0]].translation.x);
    const float forward = Clamp((width - 0.8f) * 0.75f, 0.0f, 0.8f);
    for (int s = 0; s < 2; ++s) {
        const int b = armBones_[s][0];
        const Vector3 at = Vector3Subtract(bind[b].translation, bodyBind);
        const Vector3 moved = Vector3RotateByAxisAngle(at, {0.0f, 1.0f, 0.0f}, s == 0 ? forward : -forward);
        tmp_[b].translation = Vector3RotateByQuaternion(moved, QuaternionInvert(bind[bodyBone_].rotation));
    }
    lib_.ToGlobal(tmp_, global_);

    // 4) Broń z układu tułowia do układu modelu
    const Quaternion torso = QuaternionMultiply(global_[bodyBone_].rotation, QuaternionInvert(bind[bodyBone_].rotation));
    const Quaternion frame = QuaternionSlerp(torso, QuaternionIdentity(), thrustW_);
    const float shoulderY = bind[armBones_[0][0]].translation.y;
    Vector3 pos = Vector3Add(global_[bodyBone_].translation,
                             Vector3RotateByQuaternion({hold_.pos.x, hold_.pos.y + shoulderY - bodyBind.y, hold_.pos.z}, frame));
    Quaternion rot = QuaternionMultiply(frame, hold_.rot);
    const float scale = axeScale * weapon_->scale;

    // 5) Obie dłonie muszą dosięgnąć trzonka: broń przysuwa się do barków, resztę dokłada lekko wydłużone ramię
    constexpr float kStretch = 1.12f;
    const Vector3 shoulders[2] = {global_[armBones_[0][0]].translation, global_[armBones_[1][0]].translation};
    const float arm = (Vector3Length(rest[armBones_[0][1]].translation) + Vector3Length(rest[armBones_[0][2]].translation)) * kStretch +
                      Vector3Length(rest[axeBone_].translation) - 0.02f;
    const Vector3 off = Vector3RotateByQuaternion(Vector3Scale(weapon_->offHand, scale), rot);
    for (int i = 0; i < 12; ++i) {
        for (int s = 0; s < 2; ++s) {
            const Vector3 hand = s == 0 ? pos : Vector3Add(pos, off);
            const Vector3 d = Vector3Subtract(shoulders[s], hand);
            const float len = Vector3Length(d);
            if (len > arm) pos = Vector3Add(pos, Vector3Scale(d, (len - arm) / len));
        }
    }
    rot = AboveGround(pos, rot);

    // 6) Ręce i broń
    auto pole = [&](float x) { return Vector3RotateByQuaternion({x, -1.0f, -0.1f}, torso); };
    auto stretch = [&](Vector3 hand, Vector3 shoulder) {
        const float natural = arm / kStretch;
        return Clamp(Vector3Distance(hand, shoulder) / natural, 1.0f, kStretch);
    };
    const Quaternion palm = ReachArm(armBones_[0], pos, pole(-0.7f), stretch(pos, shoulders[0]));
    tmp_[axeBone_] = rest[axeBone_];
    tmp_[axeBone_].rotation = QuaternionMultiply(QuaternionInvert(palm), QuaternionMultiply(rot, gripRot_));
    std::vector<Transform> now;
    lib_.ToGlobal(tmp_, now);
    const Vector3 second = Vector3Add(now[axeBone_].translation, Vector3RotateByQuaternion(Vector3Scale(weapon_->offHand, scale), rot));
    ReachArm(armBones_[1], second, pole(0.7f), stretch(second, shoulders[1]));

    std::vector<float> mask(pose_.size(), 0.0f);
    for (const auto& a : armBones_) for (int b : a) mask[b] = 1.0f;
    mask[axeBone_] = 1.0f;
    BlendPoseMasked(pose_, tmp_, w, mask);
}

// ---------------------------------------------------------------------------------------------
// Ataki dystansowe przeciwników
// ---------------------------------------------------------------------------------------------
bool Player::StartLeap(const RangedRules& rules)
{
    if (!IsTargetable() || !weapon_ || HasGun() || (attacking_ && !(poise_ && StrikeLanded())) || IsThrowing() || IsShoving() || IsDodging() || jumping_ || !grounded_ || stun_ > 0.0f) return false;
    if (stamina_ < rules.leapCost) return false;
    Spend(rules.leapCost);
    leapTakeoff_ = std::fmax(rules.leapWindup, 0.1f);
    leapLand_ = leapTakeoff_ + std::fmax(rules.leapFlight, 0.1f);
    leapDamage_ = rules.leapDamage;
    leapPierces_ = rules.leapPierces > 0.0f;
    leapReach_ = rules.leapMax;
    leapTarget_ = Vector3Add(position_, Forward());
    blocking_ = false;
    StartSpecial({Leap, Count, 99.0f, leapLand_, leapLand_ - 0.05f, leapLand_ + 0.08f}, yaw_, 0.0f);
    return true;
}

void Player::AimLeap(Vector3 target)
{
    if (!IsLeaping() || atkTime_ >= leapTakeoff_) return;
    leapTarget_ = target;
    if (Vector2Distance({target.x, target.z}, {position_.x, position_.z}) > 0.1f)
        specialYaw_ = std::atan2(target.x - position_.x, target.z - position_.z);
}

bool Player::StartThrow(const RangedRules& rules, bool again)
{
    if (!IsTargetable() || attacking_ || (IsThrowing() && !(again && throwTime_ > throwWindup_)) || IsShoving() || IsDodging() || jumping_ || stun_ > 0.0f) return false;
    if (bodyBone_ < 0 || armBones_[1][2] < 0 || axeBone_ < 0 || stamina_ < rules.throwCost) return false;
    Spend(rules.throwCost);
    throwWindup_ = std::fmax(rules.throwWindup, 0.1f);
    casting_ = false;
    throwAgain_ = again && IsThrowing();
    throwTime_ = 0.0f;
    if (!again) soundEvents_ |= SndThrowReady;
    return true;
}

bool Player::StartCast(float windup, bool again, bool quiet)
{
    const unsigned before = soundEvents_;
    RangedRules rules;
    rules.throwWindup = windup;
    rules.throwCost = 0.0f;
    if (!StartThrow(rules, again)) return false;
    if (quiet) soundEvents_ = before;
    casting_ = true;
    return true;
}

void Player::UpdateThrow(float dt)
{
    threw_ = false;
    if (!IsThrowing()) return;
    if (!alive_ || stun_ > 0.0f || attacking_) { throwTime_ = -1.0f; return; }  // trafiony w zamachu
    const float prev = throwTime_;
    throwTime_ += dt;
    if (prev < throwWindup_ && throwTime_ >= throwWindup_) {
        threw_ = true;
        if (!casting_) soundEvents_ |= SndThrow;
    }
    if (throwTime_ >= throwWindup_ + kThrowFollow) throwTime_ = -1.0f;
}

// Lewa ręka: do tyłu nad bark, potem szybko w przód. Prawa z bronią zostaje, jak była
void Player::ApplyThrowPose(float dt)
{
    throwW_ = Approach(throwW_, IsThrowing() ? 1.0f : 0.0f, dt / 0.15f);
    if (throwW_ <= 0.0f || bodyBone_ < 0 || axeBone_ < 0) return;
    for (int b : armBones_[casting_ ? 0 : 1]) if (b < 0) return;
    // 0 = ręka z tyłu, 1 = wyciągnięta w przód (butelka wylatuje w połowie), po rzucie opada
    constexpr float kSnap = 0.12f;
    float k = IsThrowing() ? Smooth((throwTime_ - throwWindup_ + kSnap * 0.5f) / kSnap) : 1.0f;
    if (IsThrowing() && throwAgain_) k = std::fmax(k, 1.0f - Smooth(throwTime_ / (throwWindup_ * 0.6f)));  // z wyprostu wraca nad bark
    const float w = Smooth(throwW_);
    if (casting_) { ApplyCastPose(k, w); return; }
    RotateTorso(QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, Lerp(0.6f, -0.45f, k) * w));

    tmp_ = pose_;
    lib_.ToGlobal(tmp_, global_);
    const Transform* bind = model_.skeleton.bindPose;
    const Quaternion torso = QuaternionMultiply(global_[bodyBone_].rotation, QuaternionInvert(bind[bodyBone_].rotation));
    const Vector3 shoulder = global_[armBones_[1][0]].translation;
    const Vector3 back = {0.9f, 1.5f, -0.9f}, front = {0.1f, 0.5f, 2.6f};
    Vector3 reach = Vector3Lerp(back, front, k);
    reach.y += 0.8f * std::sin(k * PI);  // łukiem nad barkiem
    ReachArm(armBones_[1], Vector3Add(shoulder, Vector3RotateByQuaternion(reach, torso)),
             Vector3RotateByQuaternion({1.0f, -0.3f, -0.2f}, torso));
    std::vector<float> mask(pose_.size(), 0.0f);
    for (int b : armBones_[1]) mask[b] = 1.0f;
    BlendPoseMasked(pose_, tmp_, w, mask);
}

// Piorun: broń nad głowę, potem szybko prosto w cel. Lewa ręka zostaje, jak była
void Player::ApplyCastPose(float k, float w)
{
    RotateTorso(QuaternionMultiply(QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, Lerp(-0.35f, 0.4f, k) * w),
                                   QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, Lerp(-0.15f, 0.15f, k) * w)));
    tmp_ = pose_;
    lib_.ToGlobal(tmp_, global_);
    const Transform* bind = model_.skeleton.bindPose;
    const Quaternion torso = QuaternionMultiply(global_[bodyBone_].rotation, QuaternionInvert(bind[bodyBone_].rotation));
    const Vector3 raised = {-0.7f, 1.9f, 0.4f}, front = {0.1f, 0.35f, 2.6f};
    const Vector3 reach = Vector3Lerp(raised, front, k);
    const Quaternion palm = ReachArm(armBones_[0], Vector3Add(global_[armBones_[0][0]].translation, Vector3RotateByQuaternion(reach, torso)),
                                     Vector3RotateByQuaternion({-1.0f, -0.5f, -0.2f}, torso));
    const float a = Lerp(100.0f, 5.0f, k) * DEG2RAD;  // kąt broni od poziomu
    const Quaternion rot = MakeHold({}, {0.0f, std::sin(a), std::cos(a)}, {0.0f, -std::cos(a), std::sin(a)}, 0.0f, 0.0f).rot;
    tmp_[axeBone_].rotation = QuaternionMultiply(QuaternionInvert(palm), QuaternionMultiply(rot, gripRot_));
    std::vector<float> mask(pose_.size(), 0.0f);
    for (int b : armBones_[0]) mask[b] = 1.0f;
    mask[axeBone_] = 1.0f;
    BlendPoseMasked(pose_, tmp_, w, mask);
}

// ---------------------------------------------------------------------------------------------
// Ataki bossów
// ---------------------------------------------------------------------------------------------
bool Player::StartChop(float speed, float damage)
{
    if (!IsTargetable() || HasGun() || IsThrowing() || IsShoving() || IsDodging() || jumping_ || stun_ > 0.0f) return false;
    if (attacking_ && !StrikeLanded()) return false;
    blocking_ = false;
    attackWeak_ = false;
    StartAttack(FirstStrike(anim_[AtkFwd1] >= 0 ? AtkFwd1 : AtkStand1));
    strikeSpeed_ = std::fmax(speed, 0.1f);
    strikeDamage_ = damage;
    return true;
}

bool Player::StartSlash(bool fromLeft, float speed, float damage, float dash)
{
    if (!StartChop(speed, damage)) return false;
    StartAttack(FirstStrike(fromLeft ? AtkRight1 : AtkLeft1));  // AtkLeft1 idzie z prawej strony w lewo
    strikeSpeed_ = std::fmax(speed, 0.1f);
    strikeDamage_ = damage;
    dashMax_ = std::fmax(dash, 0.0f);
    return true;
}

void Player::AimDash(Vector3 target)
{
    if (!attacking_ || dashMax_ <= 0.0f || atkTime_ > kDashStart) return;
    const Vector3 to = {target.x - position_.x, 0.0f, target.z - position_.z};
    dashLength_ = Clamp(Vector3Length(to) - kDashShort, 0.0f, dashMax_);
    if (Vector3Length(to) > 0.1f) dashYaw_ = std::atan2(to.x, to.z);
}

bool Player::StartSpin(const BossRules& rules, float seconds)
{
    if (!IsTargetable() || !weapon_ || HasGun() || attacking_ || IsThrowing() || IsShoving() || IsDodging() || jumping_ || stun_ > 0.0f) return false;
    spinWindup_ = std::fmax(rules.spinWindup, 0.2f);
    spinEnd_ = spinWindup_ + std::fmax(seconds, kSpinBrake + 0.3f);
    spinTurn_ = std::fmax(rules.spinTurn, 0.2f);
    spinSpeed_ = rules.spinSpeed;
    spinDamage_ = rules.spinDamage;
    spinAngle_ = 0.0f;
    spinTarget_ = position_;
    blocking_ = false;
    StartSpecial({Spin, Count, 99.0f, spinWindup_, spinWindup_, spinEnd_ - kSpinBrake * 0.5f}, yaw_, 0.0f);
    return true;
}

void Player::StopSpin()
{
    if (!IsSpinning() || atkTime_ >= spinEnd_ - kSpinBrake) return;
    spinEnd_ = std::fmax(atkTime_, spinWindup_) + kSpinBrake;
    atk_.hitEnd = spinEnd_ - kSpinBrake * 0.5f;
}

float Player::SpinRate() const
{
    return Smooth((atkTime_ - spinWindup_ * 0.8f) / 0.35f) * (1.0f - Smooth((atkTime_ - (spinEnd_ - kSpinBrake)) / kSpinBrake));
}

void Player::UpdateSpin(float dt)
{
    const float rate = SpinRate();
    const float step = 2.0f * PI / spinTurn_ * rate * dt;
    yaw_ = specialYaw_ = WrapAngle(yaw_ + step);
    spinAngle_ += step;
    if (spinAngle_ >= 2.0f * PI) {  // nowy obrót = nowy zamach, może trafić jeszcze raz
        spinAngle_ -= 2.0f * PI;
        if (AxeSwingActive()) { ++swingId_; soundEvents_ |= SndSwing; }
    }
    // idzie za celem, ale skręca powoli, więc da się go wyminąć
    Vector3 to = {spinTarget_.x - position_.x, 0.0f, spinTarget_.z - position_.z};
    const float dist = Vector3Length(to);
    const float want = spinSpeed_ * rate * Saturate(dist / 0.8f);
    if (dist > 0.01f) to = Vector3Scale(to, want / dist);
    const float k = 1.0f - std::exp(-2.5f * dt);
    velocity_.x += (to.x - velocity_.x) * k;
    velocity_.z += (to.z - velocity_.z) * k;
}

// ---------------------------------------------------------------------------------------------
// Odepchnięcie: lewa ręka cofa się do barku, a potem razem z tułowiem wystrzela w przód
// ---------------------------------------------------------------------------------------------
bool Player::StartShove(const PressRules& rules)
{
    if (!IsTargetable() || attacking_ || IsThrowing() || IsShoving() || IsDodging() || jumping_ || dazed_) return false;
    if (stun_ > std::fmax(hitStun, 0.0f)) return false;  // po zwykłym trafieniu może, po kopnięciu i dłuższych nie
    stun_ = 0.0f;
    blocking_ = false;
    shoveWindup_ = std::fmax(rules.windup, 0.05f);
    shoveTime_ = 0.0f;
    soundEvents_ |= SndShove;
    return true;
}

bool Player::ShoveReaches(const Player& target) const
{
    const Vector3 to = {target.position_.x - position_.x, 0.0f, target.position_.z - position_.z};
    const float d = Vector3Length(to);
    return target.IsTargetable() && d < kShoveReach && Vector3DotProduct(Forward(), to) > 0.5f * d;
}

void Player::UpdateShove(float dt)
{
    shoved_ = false;
    if (!IsShoving()) return;
    if (!alive_ || attacking_) { shoveTime_ = -1.0f; return; }
    const float prev = shoveTime_;
    shoveTime_ += dt;
    if (prev < shoveWindup_ && shoveTime_ >= shoveWindup_) shoved_ = true;
    if (shoveTime_ >= shoveWindup_ + kShoveFollow) shoveTime_ = -1.0f;
}

void Player::ApplyShovePose(float dt)
{
    shoveW_ = Approach(shoveW_, IsShoving() ? 1.0f : 0.0f, dt / 0.12f);
    if (shoveW_ <= 0.0f || bodyBone_ < 0 || axeBone_ < 0) return;
    for (int b : armBones_[1]) if (b < 0) return;
    constexpr float kSnap = 0.1f;
    const float k = IsShoving() ? Smooth((shoveTime_ - shoveWindup_ + kSnap) / kSnap) : 1.0f;
    const float w = Smooth(shoveW_);
    RotateTorso(QuaternionMultiply(QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, Lerp(0.5f, -0.6f, k) * w),
                                   QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, Lerp(-0.12f, 0.3f, k) * w)));

    tmp_ = pose_;
    lib_.ToGlobal(tmp_, global_);
    const Transform* bind = model_.skeleton.bindPose;
    const Quaternion torso = QuaternionMultiply(global_[bodyBone_].rotation, QuaternionInvert(bind[bodyBone_].rotation));
    const Vector3 shoulder = global_[armBones_[1][0]].translation;
    const Vector3 reach = Vector3Lerp({0.7f, -0.2f, 0.7f}, {0.9f, 0.3f, 3.0f}, k);  // tułów jest skręcony, więc dłoń trafia przed środek ciała
    ReachArm(armBones_[1], Vector3Add(shoulder, Vector3RotateByQuaternion(reach, torso)),
             Vector3RotateByQuaternion({1.0f, -0.6f, -0.2f}, torso));
    std::vector<float> mask(pose_.size(), 0.0f);
    for (int b : armBones_[1]) mask[b] = 1.0f;
    BlendPoseMasked(pose_, tmp_, w, mask);
}

Matrix Player::ThrowHandWorld() const
{
    const int hand = armBones_[1][2];
    if (hand < 0 || axeBone_ < 0) return MatrixTranslate(position_.x, position_.y + 1.5f, position_.z);
    const Transform& t = global_[hand];
    const Vector3 along = Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, t.rotation);
    const Vector3 palm = Vector3Add(t.translation, Vector3Scale(along, Vector3Length(lib_.BindLocal()[axeBone_].translation)));
    const Matrix world = WorldMatrix();
    // skala postaci nie dotyczy butelki, więc z macierzy biorę tylko punkt i kierunek
    const Vector3 at = Vector3Transform(palm, world);
    const Vector3 y = Vector3Normalize(Vector3Subtract(Vector3Transform(Vector3Add(palm, along), world), at));
    return MatrixMultiply(QuaternionToMatrix(QuaternionFromVector3ToVector3({0.0f, 1.0f, 0.0f}, y)), MatrixTranslate(at.x, at.y, at.z));
}

// ---------------------------------------------------------------------------------------------
// Apteczka: zastrzyk w udo
// ---------------------------------------------------------------------------------------------
namespace {
constexpr float kInject = 0.30f, kPullOut = 0.88f;  // chwile ruchu, 0..1: igła w nodze i wyciąganie
constexpr float kNeedle = 1.35f;                     // jednostki modelu od środka dłoni do czubka igły
constexpr float kThighSkin = 0.42f;                  // od kości uda do skóry
constexpr float kHealLean = 0.30f;                   // rad, pochylenie tułowia przy zastrzyku
} // namespace

bool Player::StartHeal()
{
    if (medkits_ <= 0 || hp_ >= maxHp || IsHealing() || !IsTargetable() || IsStunned()) return false;
    if (attacking_ || blocking_ || IsDodging() || jumping_ || !grounded_ || IsThrowing()) return false;
    healTime_ = healPhase_ = 0.0f;
    soundEvents_ |= SndHealStart;
    return true;
}

// Przerwany zastrzyk nie zużywa apteczki, ale trzeba go zacząć od nowa
void Player::UpdateHeal(const InputState& in, float dt)
{
    healed_ = false;
    if (!IsHealing()) return;
    const bool busy = attacking_ || blocking_ || IsDodging() || jumping_ || in.attack || in.jump;
    if (busy || !alive_ || stun_ > 0.0f || hp_ >= maxHp) { healTime_ = -1.0f; return; }
    const float before = HealProgress();
    healTime_ += dt * std::fmax(healSpeedBuff, 0.05f);
    healPhase_ = HealProgress();
    if (before < kInject && healPhase_ >= kInject) soundEvents_ |= SndInject;
    if (healPhase_ < 1.0f) return;
    healTime_ = -1.0f;
    healed_ = true;
    --medkits_;
}

// Lewa ręka unosi strzykawkę, wbija ją w zewnętrzną stronę uda, trzyma i wyciąga. Dłoń idzie za nogą, więc
// działa też w marszu. Prawa z bronią zostaje, jak była
void Player::ApplyHealPose(float dt)
{
    healW_ = Approach(healW_, IsHealing() ? 1.0f : 0.0f, dt / 0.2f);
    if (healW_ <= 0.0f || bodyBone_ < 0 || axeBone_ < 0 || thighBones_[1] < 0 || shinBone_ < 0) return;
    for (int b : armBones_[1]) if (b < 0) return;
    const float p = healPhase_, w = Smooth(healW_);
    const float in = Smooth((p - kInject + 0.05f) / 0.05f) * (1.0f - Smooth((p - kPullOut) / 0.07f));  // 1 = igła w nodze
    const float lean = Smooth(p / kInject) * (1.0f - Smooth((p - kPullOut) / (1.0f - kPullOut)));
    RotateTorso(QuaternionMultiply(QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, 0.25f * lean * w),
                                   QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, kHealLean * lean * w)));

    tmp_ = pose_;
    lib_.ToGlobal(tmp_, global_);
    const Vector3 shoulder = global_[armBones_[1][0]].translation;
    const Vector3 thigh = Vector3Lerp(global_[thighBones_[1]].translation, global_[shinBone_].translation, 0.6f);
    const Vector3 side = Vector3Normalize({0.70f, 0.75f, 0.40f});  // od nogi na zewnątrz i w górę
    const float press = 0.05f * std::sin(p * 90.0f) * in;           // drżenie przy wciskaniu tłoka
    const Vector3 stab = Vector3Add(thigh, Vector3Scale(side, kThighSkin + kNeedle - 0.25f + press));
    const Vector3 raised = Vector3Add(shoulder, {0.75f, 0.35f, 1.35f});  // przed twarzą, zanim uderzy
    const float turn = Smooth((p - 0.12f) / 0.12f);  // igłą w górę, potem przodem w dół
    needle_ = Vector3Lerp({0.15f, 1.0f, 0.1f}, Vector3Negate(side), turn);
    needle_ = Vector3Normalize(Vector3Add(needle_, {0.0f, 0.0f, std::sin(turn * PI)}));
    ReachArm(armBones_[1], Vector3Lerp(raised, stab, in), {1.0f, 0.1f, -0.5f}, 1.0f);
    std::vector<float> mask(pose_.size(), 0.0f);
    for (int b : armBones_[1]) mask[b] = 1.0f;
    BlendPoseMasked(pose_, tmp_, w, mask);
}

Matrix Player::SyringeWorld() const
{
    const int hand = armBones_[1][2];
    if (hand < 0 || axeBone_ < 0) return MatrixTranslate(position_.x, position_.y + 1.0f, position_.z);
    const Transform& t = global_[hand];
    const Vector3 along = Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, t.rotation);
    const Vector3 palm = Vector3Add(t.translation, Vector3Scale(along, Vector3Length(lib_.BindLocal()[axeBone_].translation)));
    const Matrix world = WorldMatrix();
    const Vector3 at = Vector3Transform(palm, world);  // jak ThrowHandWorld: bez skali postaci
    const Vector3 y = Vector3Normalize(Vector3Subtract(Vector3Transform(Vector3Add(palm, needle_), world), at));
    return MatrixMultiply(QuaternionToMatrix(QuaternionFromVector3ToVector3({0.0f, 1.0f, 0.0f}, y)), MatrixTranslate(at.x, at.y, at.z));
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

void Player::SampleSpecial()
{
    if (specialAnim_ == Spin) { lib_.Sample(anim_[Idle], idleTime_ * kFps, true, tmp_); return; }
    if (specialAnim_ != Leap) { lib_.Sample(anim_[specialAnim_], specialTime_ * kFps, false, tmp_); return; }
    // nogi z animacji skoku, rozciągniętej na przysiad, lot i podnoszenie się
    const float t = specialTime_;
    const float jump = t < leapTakeoff_ ? kJumpTakeoff * t / leapTakeoff_
                     : t < leapLand_ ? Lerp(kJumpTakeoff, kJumpLand, (t - leapTakeoff_) / (leapLand_ - leapTakeoff_))
                                     : Lerp(kJumpLand, Seconds(Jump), Saturate((t - leapLand_) / kLeapRecover));
    lib_.Sample(anim_[Jump], jump * kFps, false, tmp_);
}

// Każde ogłuszenie od dazeFrom w górę, skądkolwiek przyszło. Trwa do końca ogłuszenia, także gdy cios je skróci
void Player::UpdateDaze(float dt)
{
    if (shock_ > 0.0f) dazed_ = false;  // porażony drga, a nie się kiwa
    else if (stun_ > 0.0f && stun_ >= dazeFrom) {
        if (!dazed_ && dazeW_ <= 0.0f) dazeTime_ = 0.0f;
        dazed_ = true;
    }
    if (stun_ <= dt || !alive_) dazed_ = false;
    dazeTime_ += dt;
    dazeW_ = Approach(dazeW_, IsDazed() ? 1.0f : 0.0f, dt / (IsDazed() ? kDazeIn : kDazeOut));
}

// Tułów z głową i rękami zatacza małe koło i lekko opada do przodu, stopy stoją
void Player::ApplyDazePose()
{
    if (dazeW_ <= 0.0f || bodyBone_ < 0) return;
    const float a = dazeSway * DEG2RAD * Smooth(dazeW_), t = dazeTime_ * kSwayRate;
    RotateTorso(QuaternionMultiply(QuaternionFromAxisAngle({0.0f, 0.0f, 1.0f}, a * std::sin(t)),
                                   QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, a * (0.4f + 0.6f * std::cos(t)))));
}

// Sztywne ręce i cała góra ciała drżą, co klatkę trochę inaczej
void Player::ApplyShockPose(float dt)
{
    shockW_ = Approach(shockW_, IsShocked() ? 1.0f : 0.0f, dt / 0.1f);
    shockClock_ += dt;
    if (shockW_ <= 0.0f || bodyBone_ < 0 || axeBone_ < 0) return;
    const float w = Smooth(shockW_), t = shockClock_;
    const float x = std::sin(t * 71.0f) + 0.6f * std::sin(t * 113.0f + 1.0f), y = std::sin(t * 83.0f + 2.0f) + 0.6f * std::sin(t * 47.0f);
    RotateTorso(QuaternionMultiply(QuaternionFromAxisAngle({0.0f, 0.0f, 1.0f}, 0.045f * x * w),
                                   QuaternionFromAxisAngle({1.0f, 0.0f, 0.0f}, (-0.12f + 0.045f * y) * w)));
    for (const auto& arm : armBones_) for (int b : arm) if (b < 0) return;
    tmp_ = pose_;
    lib_.ToGlobal(tmp_, global_);
    std::vector<float> mask(pose_.size(), 0.0f);
    for (int s = 0; s < 2; ++s) {
        const float side = s == 0 ? -1.0f : 1.0f;
        const Vector3 reach = {side * (1.15f + 0.12f * y), -1.25f + 0.16f * x * side, 0.75f + 0.12f * y};
        ReachArm(armBones_[s], Vector3Add(global_[armBones_[s][0]].translation, reach), {side, -0.2f, -0.6f});
        for (int b : armBones_[s]) mask[b] = 1.0f;
    }
    BlendPoseMasked(pose_, tmp_, w, mask);
}

Vector3 Player::BodyPointWorld(Vector3 point) const
{
    if (bodyBone_ < 0 || global_.empty()) return Vector3Transform(point, WorldMatrix());
    const Transform& bind = model_.skeleton.bindPose[bodyBone_];
    const Transform& now = global_[bodyBone_];
    const Quaternion turn = QuaternionMultiply(now.rotation, QuaternionInvert(bind.rotation));
    return Vector3Transform(Vector3Add(now.translation, Vector3RotateByQuaternion(Vector3Subtract(point, bind.translation), turn)), WorldMatrix());
}

void Player::DrawDazeStars() const
{
    if (dazeW_ <= 0.0f || !alive_ || bodyBone_ < 0) return;
    const Transform& bind = model_.skeleton.bindPose[bodyBone_];
    const Transform& now = global_[bodyBone_];
    const Quaternion turn = QuaternionMultiply(now.rotation, QuaternionInvert(bind.rotation));
    const Vector3 up = Vector3RotateByQuaternion(Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, turn), QuaternionFromAxisAngle({0.0f, 1.0f, 0.0f}, yaw_));
    dazestars::Draw(BodyPointWorld(crown_), up, crownRadius_ * modelScale, dazeTime_, Smooth(dazeW_));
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

    // Broń palna trzymana w dłoniach; blok i kopnięcie są ważniejsze
    ApplyGunPose(dt);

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
        ApplyUpperBody(tmp2_, Saturate(bsum) * (1.0f - holdW_));
    }

    // 5) Atak - ręce + skręt tułowia
    if (attacking_ && !IsSpecial()) {
        const float w = Saturate(atkFadeIn_ / 0.06f) * Saturate((Seconds(atk_.anim) - atkTime_) / 0.2f);
        lib_.Sample(anim_[atk_.anim], (atkTime_ + (atk_.anim == AtkFwd2 ? kChopAgain : 0.0f)) * kFps, false, tmp_);
        if (atk_.anim == AtkFwd2 && atkTime_ < kChopRaise) {  // broń wraca nad głowę z miejsca, w którym skończył pierwszy cios
            lib_.Sample(anim_[AtkFwd1], comboFrom_ * kFps, false, tmp2_);
            BlendPose(tmp2_, tmp_, Smooth(atkTime_ / kChopRaise));
            tmp_ = tmp2_;
        }
        ApplyUpperBody(tmp_, w * (1.0f - holdW_));
        if (IsOverhead() && weapon_ && axeBone_ >= 0) {
            // Rękę prowadzi animacja, a broń liczona jest tutaj: krąży w pionowej płaszczyźnie, ostrzem w stronę ruchu.
            // W samej animacji broń obraca się wokół trzonka, czego nie widać przy mieczu, a widać przy siekierze
            float angle = ChopAngle(atkTime_);
            if (atk_.anim == AtkFwd2) angle = Lerp(ChopAngle(comboFrom_), ChopAngle(atkTime_ + kChopAgain), Smooth(atkTime_ / kChopRaise));
            const float s = std::sin(angle), c = std::cos(angle);
            lib_.ToGlobal(pose_, global_);
            const Transform& hand = global_[axeBone_];
            const Quaternion now = QuaternionMultiply(hand.rotation, QuaternionInvert(gripRot_));
            const Quaternion chop = AboveGround(hand.translation, MakeHold({}, {0.0f, s, c}, {0.0f, -c, s}, 0.0f, 0.0f).rot, true);
            const Quaternion turned = QuaternionSlerp(now, chop, w);
            pose_[axeBone_].rotation = QuaternionMultiply(QuaternionInvert(global_[lib_.Parent(axeBone_)].rotation), QuaternionMultiply(turned, gripRot_));
        }
    }

    // 6) Wypad i kopnięcie - całe ciało. Po przerwaniu poza gaśnie, zamiast przeskoczyć
    if (IsSpecial()) {
        specialTime_ = atkTime_;
        specialW_ = Saturate((Seconds(atk_.anim) - atkTime_) / kSpecialFadeOut);
    } else {
        specialW_ = Approach(specialW_, 0.0f, dt / kSpecialFadeOut);
    }
    if (specialW_ > 0.0f) {
        SampleSpecial();
        if (IsSpecial() && atkFadeIn_ < kSpecialFadeIn && fromPose_.size() == tmp_.size()) {
            tmp2_ = fromPose_;
            BlendPose(tmp2_, tmp_, atkFadeIn_ / kSpecialFadeIn);
            tmp_ = tmp2_;
        }
        BlendPose(pose_, tmp_, specialW_);
    }

    // Biała broń w obu rękach: postawa, blok i zamachy zamiast tych z animacji
    ApplyTwoHandPose(dt);
    ApplyThrowPose(dt);
    ApplyShovePose(dt);
    ApplyHealPose(dt);
    ApplyDazePose();
    ApplyShockPose(dt);
    if (cutFade_ > 0.0f && cutPose_.size() == pose_.size()) {
        cutFade_ = std::fmax(0.0f, cutFade_ - dt);
        BlendPose(pose_, cutPose_, cutFade_ / cutTime_);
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
    UpdateDaze(dt);
    stun_ = std::fmax(0.0f, stun_ - dt);
    if (shock_ > 0.0f) {  // porażenie trwa swoje, trafienie go nie skraca
        shock_ = std::fmax(0.0f, shock_ - dt);
        stun_ = std::fmax(stun_, shock_);
        sinceSpend_ = 0.0f;
    } else shockRest_ = std::fmax(0.0f, shockRest_ - dt);
    recoil_ = std::fmax(0.0f, recoil_ - dt);
    appear_ = std::fmax(0.0f, appear_ - dt);

    UpdateStamina(dt);

    // Martwy / ogłuszony: ignoruj sterowanie
    InputState in = rawIn;
    attackBuffer_ = std::fmax(0.0f, attackBuffer_ - dt);
    reloadBuffer_ = rawIn.reload ? 0.6f : std::fmax(0.0f, reloadBuffer_ - dt);
    if (rawIn.attack) strikeMove_ = rawIn.move;
    if (alive_ && IsStunned() && rawIn.attack) {  // zapamiętaj atak z ogłuszenia
        attackBuffer_ = attackBufferTime;
        Note(AttackNote::Buffered, "");
    }
    if (!alive_ || stun_ > 0.0f || appear_ > 0.0f) in = InputState{};
    else if (recoil_ > 0.0f) {  // cios odbity od bloku: bronić się można od razu, reszta czeka
        if (!in.block && !in.dodge && dodgeBuffer_ <= 0.0f) in = InputState{};
        in.attack = in.attackHeld = in.jump = false;
    }
    else if (attackBuffer_ > 0.0f && !attacking_) { in.attack = true; attackBuffer_ = 0.0f; }
    if (!alive_) {
        if (deathTime_ < kBodyFall && deathTime_ + dt >= kBodyFall) soundEvents_ |= SndFall;
        deathTime_ += dt;
        velocity_.x *= 0.9f;
        velocity_.z *= 0.9f;
    }

    // Unik wciśnięty, gdy akurat nie można go zrobić, nie przepada
    dodgeBuffer_ = std::fmax(0.0f, dodgeBuffer_ - dt);
    if (defenseFirst > 0.0f && rawIn.dodge && alive_) { dodgeBuffer_ = kDodgeBuffer; dodgeMove_ = rawIn.move; }
    if (dodgeBuffer_ > 0.0f && !rawIn.dodge && alive_ && stun_ <= 0.0f && appear_ <= 0.0f && grounded_ && !IsDodging()) {
        in.dodge = true;
        if (Vector2Length(in.move) <= 0.2f) in.move = dodgeMove_;
    }

    sinceAttackPress_ = in.attack ? 0.0f : sinceAttackPress_ + dt;

    const int swingBefore = swingId_;
    UpdateRoll(in, cam, dt);
    UpdateDodge(in, cam, dt);
    UpdateBlock(in, dt);
    UpdateAttack(in, cam, dt);
    if (recordAttacks && rawIn.attack && !HasGun()) {
        if (IsSpecial() && swingId_ != swingBefore) Note(AttackNote::Started, AttackName());
        else if (attackNotes_.empty()) Note(AttackNote::Lost, LostBecause(in));
    }
    UpdateThrow(dt);
    UpdateShove(dt);
    UpdateHeal(in, dt);
    UpdateGun(in, dt);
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
    if (attacking_) { s += " + "; s += AttackName(); }
    if (blocking_) { s += " + Blok "; s += kBlockNames[blockDir_]; }
    if (HasGun() || IsTwoHanded()) s += IsTwoHanded() ? " + oburacz" : " + jednoracz";
    if (aiming_) s += " + celuje";
    if (IsReloading()) s += " + przeladowuje";
    if (IsHealing()) s += " + apteczka";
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
    if (gear_ && bodyBone_ >= 0) {
        const Transform& bind = model_.skeleton.bindPose[bodyBone_];
        const Transform& now = global_[bodyBone_];
        const Quaternion turn = QuaternionMultiply(now.rotation, QuaternionInvert(bind.rotation));
        Model g = *gear_;
        g.transform = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(-bind.translation.x, -bind.translation.y, -bind.translation.z), QuaternionToMatrix(turn)),
                                                    MatrixTranslate(now.translation.x, now.translation.y, now.translation.z)), tilt);
        DrawModelEx(g, pos, {0.0f, 1.0f, 0.0f}, yaw_ * RAD2DEG, s, c);
    }
    DrawDazeStars();
    if (IsShocked()) shockarcs::Around(DrawPosition(), hitRadius * 0.85f, hitHeightMax * 1.05f, shockClock_, 7, 0.011f);
    if (alive_ && appear_ <= 0.0f && ShockChance() > 0.0f) shockarcs::Sparks(AxeHeadWorld(), 0.22f, shockClock_, 4, 0.009f);
}
