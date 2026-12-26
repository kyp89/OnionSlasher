#pragma once

#include <raylib.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Boss.hpp"
#include "Player.hpp"
#include "PressureRules.hpp"
#include "Support.hpp"
#include "ThirdPersonCamera.hpp"

// Manekin z prostą sztuczną inteligencją.
// Używa tej samej klasy postaci co gracz (siekiera, chód, combo, blok, unik),
// tylko zamiast klawiatury steruje nim AI, generując InputState.
//  - podchodzi do gracza, w zasięgu krąży na boki i co jakiś czas atakuje (czasem combo)
//  - na nadchodzący cios czasem blokuje (strona automatycznie), czasem odskakuje
//  - SKUPIENIE (0..100): im wyższe, tym częściej blokuje/odskakuje i tym trudniej przełamać mu blok.
//    Spada, gdy gracz powtarza ten sam rodzaj ataku (trochę), zmienia rodzaje ataków (coraz mocniej)
//    oraz gdy gracz skutecznie zablokuje lub uniknie jego ciosu. Odnawia się powoli w spokoju.
//  - broń dwuręczna gracza (kilof, młot): blok jednoręczny jej nie zatrzyma, więc przeciwnik odskakuje,
//    a część (twoHandChance) bierze swoją broń w obie ręce i blokuje dalej
//  - oszczędza staminę: nie atakuje, gdy zabrakłoby jej na blok
//  - ginie po 10 trafieniach (maxHp), po chwili odradza się w punkcie startowym
//  - może mieć kilka wyglądów (np. dynia, burak, burak z cygarem): przy starcie i każdym
//    odrodzeniu losuje, który się pojawi. Ustawienia [przeciwnik] dotyczą wszystkich.
class Dummy {
public:
    // --- boss: ten sam przeciwnik z większymi statystykami i atakami specjalnymi (Boss.hpp) ---
    void MakeBoss(const BossDef& def) { boss_ = def; isBoss_ = true; }
    const BossDef* Boss() const { return isBoss_ ? &boss_ : nullptr; }
    // Mnożniki bossa na wartości z [przeciwnik] i [ai]. Zdejmuje się je przed wczytaniem ustawień, a zakłada po
    void SetBossStats(bool on, const BossRules& rules);
    void SetBossLevel(int beaten);  // ilu bossów gracz już pokonał w tej grze: każdy następny jest silniejszy
    // Fazy głównego bossa. Między nimi stoi i jest nietykalny, a życie rośnie do pełna następnej
    int Phase() const { return phase_; }                 // od 0
    int PhaseCount() const { return isBoss_ && !boss_.phases.empty() ? (int)boss_.phases.size() : 1; }
    bool TakePhaseEnd() { const bool e = phaseEnded_; phaseEnded_ = false; return e; }  // gracz właśnie zbił fazę (nie ostatnią)
    // Torba: strzał w nią na jakiś czas wyłącza porażanie
    bool BagIsTarget() const { return isBoss_ && boss_.bagRadius > 0.0f && !brain_.BagBroken() && Body().IsTargetable(); }
    Vector3 BagWorld() const { return Body().BodyPointWorld(boss_.bag); }
    float BagRadius() const { return boss_.bagRadius * Body().modelScale; }
    void BreakBag();
    BossBrain& Brain() { return brain_; }
    const BossBrain& Brain() const { return brain_; }

    // --- przeszkadzajka (Support.hpp): Sanitariusz albo Rzucacz na modelu zwykłego przeciwnika ---
    // Rola, ubiór i broń na najbliższe pojawienie się. Woła się przed Spawn()
    void SetRole(Role role, const Model* gear, const Weapon* weapon);
    Role SupportRole() const { return role_; }
    // Mnożniki życia i prędkości, tak jak SetBossStats: zdejmuje się je przed wczytaniem ustawień, a zakłada po
    void SetSupportStats(bool on, const SupportRules& rules);
    void Think(const SupportView& view, float dt);
    const SupportBrain::Order& Orders() const { return order_; }
    bool IsFighting() const { return order_.kind == SupportBrain::Order::Fight; }  // false = robi swoje i unika gracza
    SupportBrain& Support() { return support_; }
    const SupportBrain& Support() const { return support_; }

    // --- strojenie AI ---
    float aggression = 1.0f;       // tyle razy częściej atakuje (przerwy między atakami biegną szybciej)
    float Aggression() const;      // razem z mnożnikiem swojego typu i presją
    void SetPressure(int level, const PressureRules& rules) { pressure_ = level; pressureRules_ = rules; }
    bool IsPunishing() const { return punish_ > 0.0f; }  // rzuca się na zajętego gracza
    float engageDistance = 2.0f;   // poniżej tej odległości przestaje podchodzić (zasięg siekiery ~1.3 m)
    float tooCloseDistance = 1.7f; // poniżej - cofa się
    float runDistance = 7.0f;      // powyżej - biegnie
    float blockChanceMax = 75.0f;  // % szans na blok przy pełnym skupieniu
    float dodgeChanceMax = 20.0f;  // % szans na unik przy pełnym skupieniu
    float parryChanceMax = 25.0f;  // % szans, że zamiast zwykłego bloku spróbuje parady (przy pełnym skupieniu)
    float staminaReserve = 15.0f;  // tyle staminy AI zostawia sobie na bloki

    // --- skupienie ---
    float maxFocus = 50.0f;
    float focusLossRepeat = 3.0f;     // ten sam rodzaj ataku co poprzednio
    float focusLossVariety = 6.0f;    // zmiana rodzaju: 6, 12, 18... (rośnie z każdą kolejną zmianą)
    float focusLossVarietyMax = 24.0f;
    float focusLossDefended = 10.0f;  // gracz zablokował / uniknął ciosu manekina
    float focusLossParried = 18.0f;   // gracz sparował cios manekina
    float focusRegen = 5.0f;          // /s
    float focusRegenDelay = 2.0f;     // s spokoju przed odnawianiem
    float maxBlockBreak = 0.6f;       // szansa przełamania bloku przy skupieniu 0
    float comboChance = 60.0f;     // % szans na drugi cios combo
    float attackCooldownMin = 1.2f, attackCooldownMax = 2.6f;
    float respawnDelay = 4.0f;     // s po śmierci
    bool autoRespawn = true;       // false: czeka na Spawn() (o odrodzeniu decyduje EnemyPool)
    float twoHandChance = 50.0f;   // % przeciwników, którzy na broń dwuręczną gracza odpowiadają chwytem oburącz
    float gripReactionDelay = 0.8f;  // s, po których zmieniają chwyt
    float dodgeReactionDelay = 0.5f;  // s: po uniku gracza manekin dopiero po tym czasie obraca się za nim

    // Lista wariantów: para (model postaci .glb, broń z WeaponList). Warianty, których nie da się
    // wczytać, są pomijane; false tylko gdy nie wczytał się żaden.
    bool Load(const std::vector<std::pair<std::string, const Weapon*>>& variants, Shader shader, Vector3 spawn, float yaw);
    bool Load(const std::string& characterGlb, const Weapon* weapon, Shader shader, Vector3 spawn, float yaw)
    {
        return Load({{characterGlb, weapon}}, shader, spawn, yaw);
    }
    void Unload();
    // Dodatkowa broń tego przeciwnika: przy każdym pojawieniu się losuje jedną ze swoich
    void AddWeapon(const Weapon* weapon) { if (weapon) weapons_.push_back(weapon); }
    const std::string& ModelPath() const { return models_[cur_]; }
    void Spawn(Vector3 position, float yaw);  // nowy przeciwnik w tym miejscu, wygląd losowy

    // waypoint: dokąd iść, gdy droga do celu jest zasłonięta (nullptr = droga wolna)
    void Update(const Player& target, float dt, const Vector3* waypoint = nullptr);
    // Ataki dystansowe, zleca je EnemyPool. false = nie teraz (w trakcie ciosu, bloku, bez staminy)
    bool Leap(const RangedRules& rules);
    bool Throw(const RangedRules& rules);
    // Odepchnięcie gracza, który za długo napiera (też zleca EnemyPool)
    void TrackPress(const Player& target, const PressRules& rules, float dt);
    bool WantsShove(const PressRules& rules) const { return rules.full > 0.0f && press_ > 0.0f && press_ >= shoveAt_ && sincePressed_ <= rules.gap; }
    bool Shove(const PressRules& rules);
    void ForgetPress() { press_ = 0.0f; }
    float Press() const { return press_; }  // s napierania
    // Przez ten czas odchodzi od gracza na podaną odległość, zamiast atakować z bliska. Nadal się broni
    void BackOff(float seconds, float distance) { backOff_ = seconds; backOffDistance_ = distance; }
    bool IsBackingOff() const { return backOff_ > 0.0f; }
    void Draw() const;
    void DrawLabels(const Camera3D& cam, int defeated, bool testInfo = true) const;  // defeated: licznik pokonanych na etykiecie

    // --- skupienie (wywołuje logika walki) ---
    float OnPlayerAttack(int family, float strength = 1.0f);  // gracz wyprowadził cios w pobliżu; zwraca spadek
    float OnPlayerDefended();           // gracz zablokował / uniknął ciosu manekina; zwraca spadek
    float OnPlayerParried();            // gracz sparował cios manekina; zwraca spadek
    float OnShot(float seconds);        // trafiony kulą; seconds: ile ognia był wart strzał. Tylko boss, zwraca spadek
    float Focus() const { return focus_; }
    float BlockBreakChance() const { return maxBlockBreak * (1.0f - focus_ / maxFocus); }

    // Po zmianie ustawień (plik ustawienia.ini). reset = pełne wartości (start gry)
    void OnSettingsChanged(bool reset);

    Player& Body() { return *bodies_[cur_]; }
    const Player& Body() const { return *bodies_[cur_]; }
    int Variant() const { return cur_; }                 // który wariant jest teraz na arenie
    int VariantCount() const { return (int)bodies_.size(); }
    int Kills() const { return deaths_; }

private:
    int pressure_ = 0;
    PressureRules pressureRules_;
    float punish_ = 0.0f;           // s do końca zrywu
    bool targetWasBusy_ = false;
    float OwnAggression() const;    // bez presji
    Role role_ = Role::Fighter;
    SupportRules supportRules_;
    SupportBrain support_;
    SupportBrain::Order order_;
    bool supportStats_ = false;
    bool isBoss_ = false, bossStats_ = false;
    int bossLevel_ = 0;
    int phase_ = 0;
    bool phaseEnded_ = false;
    float recharge_ = -1.0f;                      // s od końca fazy, -1 = walczy
    float plainHp_ = 10.0f;                       // życie z pliku, bez faz bossa
    void SetPhase(int phase);
    BossDef boss_;
    BossRules bossRules_;
    BossBrain brain_;
    std::vector<std::unique_ptr<Player>> bodies_;
    std::vector<std::string> models_;             // plik .glb każdego wariantu
    std::vector<const Weapon*> ownWeapons_;       // broń każdego wariantu z listy
    std::vector<const Weapon*> weapons_;          // dodatkowe (AddWeapon)
    bool gripsBack_ = false;                      // ten przeciwnik odpowie chwytem oburącz
    float gripTimer_ = 0.0f;
    int cur_ = 0;
    ThirdPersonCamera view_;  // "kamera" AI: patrzy na gracza, względem niej liczony jest ruch
    Vector3 spawn_{0, 0, 0};
    float spawnYaw_ = 0.0f;
    int deaths_ = 0;

    float attackCooldown_ = 1.5f;
    float comboTimer_ = -1.0f;     // >0: odliczanie do drugiego kliknięcia combo
    float backOff_ = 0.0f, backOffDistance_ = 0.0f;
    float press_ = 0.0f;           // s, od ilu gracz napiera
    float shoveAt_ = 0.0f;         // s, przy tylu odepchnie; losowane na początku każdego napierania
    float sincePressed_ = 99.0f;   // s od ostatniego ciosu gracza z bliska
    int pressSwing_ = -1;
    float strafeTimer_ = 0.0f;
    float strafeDir_ = 1.0f;
    int decidedSwing_ = -1;        // dla którego ciosu gracza podjęto już decyzję obronną
    bool holdBlock_ = false;
    bool parryPlan_ = false;       // blok wciśnie dopiero tuż przed uderzeniem (parada)
    bool pendingDodge_ = false;
    bool targetWasDodging_ = false;
    float lookFreeze_ = 0.0f;      // >0: manekin nie odwraca się za graczem (zgubił go po uniku)

    float focus_ = 50.0f;
    float sinceFocusLoss_ = 10.0f;
    int lastFamily_ = -1;
    int varietyStreak_ = 0;
    float LoseFocus(float amount);

    static float Rand(float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; }
};
