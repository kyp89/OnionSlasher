#pragma once

#include <raylib.h>
#include <cmath>
#include <string>
#include <vector>

#include "AnimPose.hpp"
#include "Weapons.hpp"

struct InputState;
class ThirdPersonCamera;

// Postać z bronią (cebula z mieczem, dynia z kijem, burak z siekierą) - wspólna klasa dla gracza
// i przeciwników (przeciwnika steruje AI, patrz Dummy). Wszystkie modele mają ten sam szkielet
// i animacje co burak (kopie riga i akcji buraka z Blendera).
//  - chód 8-kierunkowy (przód / tył / boki, płynnie mieszane), postać patrzy tam, gdzie kamera
//  - bieg (sprint): postać obraca się w stronę ruchu
//  - skok, unik (odskok w 4 kierunkach)
//  - ataki i bloki tylko górną połową ciała (można je robić w ruchu)
//  - broń to osobny model, przypinany co klatkę do kości "bron" (starszy burak.glb: "siekiera");
//    pasuje do każdej postaci i można ją zmienić w trakcie gry (SetWeapon, lista w Weapons.hpp)
//  - po odrodzeniu postać wyłania się spod ziemi (appearTime), w tym czasie nie działa i jest nietykalna
class Player {
public:
    // --- strojenie ---
    float speedMultiplier = 2.0f;   // <- STAŁA DO TESTÓW: mnoży prędkość chodu, boków i biegu
    float modelScale  = 0.25f;  // model z Blendera ma ~7.8 j. wysokości -> ~2 m w grze
    float walkSpeed   = 0.75f;  // m/s (przód), przed pomnożeniem przez speedMultiplier
    float strafeSpeed = 0.6f;   // m/s (boki / tył)
    float runSpeed    = 2.4f;   // m/s
    float attackMoveFactor = 0.5f;  // spowolnienie w trakcie ataku
    float blockMoveFactor  = 0.5f;  // spowolnienie w trakcie bloku
    float acceleration = 10.0f;
    float turnSpeed   = 10.0f;  // rad/s
    float gravity     = 24.0f;  // m/s^2
    float jumpVelocity = 6.5f;  // m/s  (czas lotu ~0.54 s, dopasowany do animacji)
    float dodgeDistance = 2.2f; // m
    float dodgeHop     = 0.25f; // m, wysokość odskoku (niski doskok gracza: ustawienia.ini)
    float maxHp       = 10.0f;
    float hitRadius   = 0.6f;   // "beczka" trafienia (m)
    float hitHeightMin = 0.3f, hitHeightMax = 1.9f;
    Color tint = WHITE;         // np. inny kolor dla przeciwnika

    // --- stamina ---
    float maxStamina   = 100.0f;
    float staminaRegen = 28.0f;  // /s
    float staminaRegenDelay = 0.8f;  // s po ostatnim zużyciu
    float attackCost   = 18.0f;  // pierwszy cios
    float comboCost    = 12.0f;  // drugi cios combo
    float blockHitCost = 15.0f;  // za każdy zablokowany cios
    float blockHoldDrain = 3.0f; // /s za trzymanie bloku
    float dodgeCost    = 9.0f;   // unik (połowa kosztu ataku)
    float guardBreakStun = 0.9f; // s ogłuszenia po przełamaniu bloku
    float hitStun      = 0.25f;  // s ogłuszenia po zwykłym trafieniu (0 = brak)
    float attackBufferTime = 0.35f;  // atak wciśnięty w trakcie ogłuszenia wykona się zaraz po nim
    float blockRaiseTime = 0.06f;    // s na podniesienie bloku
    float axeScale     = 1.5f;   // powiększenie broni w grze (wokół chwytu)
    float appearTime   = 0.8f;   // s wyłaniania się spod ziemi po odrodzeniu (0 = od razu)

    // --- perfekcyjna parada (blok wciśnięty tuż przed uderzeniem) ---
    float parryWindow  = 0.15f;  // s od wciśnięcia bloku, w których trafienie = parada
    float parryStun    = 1.0f;   // s ogłuszenia atakującego po sparowaniu
    float parryLockout = 0.4f;   // s po puszczeniu bloku, zanim kolejne wciśnięcie znowu da paradę

    bool Load(const std::string& characterGlb, const Weapon* weapon, Shader shader);
    void Unload();

    // Broń należy do WeaponList (postać jej nie zwalnia). false = nie teraz (w trakcie ciosu, martwy)
    bool SetWeapon(const Weapon* weapon);
    const Weapon* CurrentWeapon() const { return weapon_; }

    void Update(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void Draw() const;

    // Wypycha postać z okręgu (prosta kolizja z innymi postaciami)
    void ResolveCollision(Vector3 center, float radius);
    void Respawn(Vector3 position, float yaw);
    // Po zmianie ustawień (plik ustawienia.ini). reset = pełne życie i stamina
    void OnSettingsChanged(bool reset);
    void Heal(float amount);

    // Lock na przeciwniku: postać patrzy na cel, unik w bok idzie po okręgu wokół celu
    void SetLock(bool on, Vector3 target) { lockOn_ = on; lockTarget_ = target; }
    bool IsLocked() const { return lockOn_; }

    // --- walka ---
    enum class HitResult { None, Parried, Blocked, GuardBroken, Damaged, Killed };
    // Blok: strona dobiera się automatycznie z podpowiedzi (kierunek nadchodzącego ciosu)
    void SetBlockHint(int side) { if (side >= 0) blockHint_ = side; }
    bool TestHit(Vector3 p, float r, bool ignoreDodge = false) const;  // czy punkt trafia w postać
    // breakChance: dodatkowa szansa (0..1) na przełamanie bloku (np. z niskiego skupienia)
    HitResult ReceiveHit(Vector3 attackerPos, int side, float breakChance = 0.0f, float damage = 1.0f);
    void OnAttackBlocked();                           // nasz cios zablokowany -> odbicie
    void OnAttackParried();                           // nasz cios sparowany -> długie ogłuszenie
    // Ile s do wejścia ostrza w fazę obrażeń (-1 = nie atakuje / już po) - dla AI
    float TimeToHit() const;
    // Z której strony obrońcy nadchodzi nasz cios (0 lewa, 1 lewa góra, 2 prawa, 3 prawa góra), -1 = brak
    int ThreatSide() const;
    bool IsAttacking() const { return attacking_; }
    // Rodzaj bieżącego ataku: 0 prosty (ukośne combo), 1 z lewej (płaskie w lewo), 2 z prawej; -1 brak
    int AttackFamily() const;
    float Stamina() const { return stamina_; }
    bool IsStunned() const { return stun_ > 0.0f; }
    bool IsAlive() const { return alive_; }
    float Hp() const { return hp_; }
    float DeathTime() const { return deathTime_; }

    Vector3 Position() const { return position_; }
    float Yaw() const { return yaw_; }
    float Speed() const { return std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z); }
    bool IsBlocking() const { return blocking_; }
    Vector3 Forward() const { return {std::sin(yaw_), 0.0f, std::cos(yaw_)}; }
    bool IsDodging() const { return dodging_; }
    std::string DebugState() const;

    // --- trafienia ---
    bool AttackHitThisFrame() const { return hitThisFrame_; }  // moment uderzenia (dźwięk itp.)
    bool SwingStartedThisFrame() const { return swingStarted_; }  // ostrze weszło w fazę zadawania obrażeń
    bool AxeSwingActive() const;    // ostrze jest w fazie zadawania obrażeń
    int SwingId() const { return swingId_; }  // rośnie z każdym zamachem (1 trafienie na zamach)
    Vector3 AxeHeadWorld() const;   // środek ostrza w świecie

private:
    enum A {
        Idle, Walk, WalkBack, WalkLeft, WalkRight, Run, Jump,
        AtkStand1, AtkStand2, AtkLeft1, AtkLeft2, AtkRight1, AtkRight2,
        DodgeF, DodgeB, DodgeL, DodgeR,
        BlockL, BlockLHigh, BlockR, BlockRHigh,
        Count
    };
    struct AttackInfo { A anim; A next; float cancelTime; float impactTime; float hitStart; float hitEnd; };

    Model model_{};
    const Weapon* weapon_ = nullptr;
    Matrix weaponXf_ = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};  // układ broni -> przestrzeń modelu (bieżąca poza)
    ModelAnimation* rawAnims_ = nullptr;
    int rawAnimCount_ = 0;
    AnimLibrary lib_;
    int anim_[Count];
    int axeBone_ = -1, bodyBone_ = -1;
    std::vector<float> upperMask_;  // 1 = kość brana z ataku / bloku (ręce, siekiera)

    // ruch
    Vector3 position_{0, 0, 0};
    Vector3 velocity_{0, 0, 0};
    float yaw_ = 0.0f;
    bool grounded_ = true;
    bool sprinting_ = false;
    float walkPhase_ = 0.0f, runPhase_ = 0.0f, idleTime_ = 0.0f;
    float moveW_ = 0.0f, runW_ = 0.0f;
    float dirW_[4] = {1, 0, 0, 0};  // przód, prawo, tył, lewo

    // skok
    bool jumping_ = false;
    float jumpTime_ = 0.0f;
    bool tookOff_ = false;

    // unik
    bool dodging_ = false;
    float dodgeTime_ = 0.0f;
    Vector3 dodgeDir_{0, 0, 0};
    A dodgeAnim_ = DodgeB;
    bool arcDodge_ = false;       // unik po okręgu (przy locku)
    Vector3 arcCenter_{0, 0, 0};
    float arcRadius_ = 2.0f, arcSign_ = 1.0f;

    // lock
    bool lockOn_ = false;
    Vector3 lockTarget_{0, 0, 0};
    float attackBuffer_ = 0.0f;
    Matrix weaponGrip_ = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};  // układ broni -> kość dłoni (ze skalą)

    // atak
    bool attacking_ = false;
    AttackInfo atk_{};
    float atkTime_ = 0.0f;
    bool comboQueued_ = false;
    bool hitThisFrame_ = false;
    bool swingStarted_ = false;
    float atkFadeIn_ = 1.0f;
    int swingId_ = 0;

    // blok
    bool blocking_ = false;
    int blockHint_ = 3;             // podpowiedź z zewnątrz (kierunek ciosu przeciwnika)
    int blockDir_ = 3;              // 0 lewa, 1 lewa góra, 2 prawa, 3 prawa góra
    bool blockInputPrev_ = false;
    float blockHeld_ = 99.0f;       // s od wciśnięcia bloku
    float sinceBlockRelease_ = 99.0f;
    bool parryEligible_ = false;    // to wciśnięcie może dać paradę

    // zdrowie / trafienia
    float hp_ = 10.0f;
    bool alive_ = true;
    float deathTime_ = 0.0f;
    float appear_ = 0.0f;  // s do końca wyłaniania się spod ziemi
    float stun_ = 0.0f;   // s, ogłuszenie po trafieniu / odbiciu
    float flash_ = 0.0f;  // s, czerwony błysk

    // stamina
    float stamina_ = 100.0f;
    float sinceSpend_ = 10.0f;
    bool Spend(float cost);
    float blockW_[4] = {0, 0, 0, 0};

    // bufory
    LocalPose pose_, tmp_, tmp2_;
    std::vector<Transform> global_;

    float strideSpeed_[Count] = {};  // prędkość stopy po ziemi w animacji (jednostki Blendera / s), z modelu

    float Seconds(A a) const;
    float MeasureStride(A a, float fallback) const;
    float AttackSpeed() const { return weapon_ ? weapon_->speed : 1.0f; }
    void UpdateWeaponGrip();
    float MaxSpeedScale() const;
    void StartAttack(const AttackInfo& info);
    void UpdateLocomotion(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void UpdateJump(const InputState& in, float dt);
    void UpdateDodge(const InputState& in, float dt);
    void UpdateAttack(const InputState& in, float dt);
    void UpdateBlock(const InputState& in, float dt);
    void ApplyUpperBody(const LocalPose& src, float w);
    void BuildPose();
    Matrix WorldMatrix() const;
};
