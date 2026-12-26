#pragma once

#include <raylib.h>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "AnimPose.hpp"
#include "BossRules.hpp"
#include "GripRules.hpp"
#include "GunRules.hpp"
#include "PressRules.hpp"
#include "RangedRules.hpp"
#include "ShockRules.hpp"
#include "SpringBones.hpp"
#include "Weapons.hpp"

struct InputState;
class ThirdPersonCamera;

// Postać z bronią (cebula z mieczem, dynia z kijem, burak z siekierą) - wspólna klasa dla gracza
// i przeciwników (przeciwnika steruje AI, patrz Dummy). Wszystkie modele mają ten sam szkielet
// i animacje co burak (kopie riga i akcji buraka z Blendera).
//  - chód 8-kierunkowy (przód / tył / boki, płynnie mieszane), postać patrzy tam, gdzie kamera
//  - bieg (sprint): postać obraca się w stronę ruchu; z bronią palną tylko nogi, a góra ciała zostaje
//    zwrócona do celownika, więc wycofując się biegnie tyłem
//  - skok, unik (odskok w 4 kierunkach), drugi szybki unik z wychylonym kierunkiem = przewrót
//    (tylko postacie z animacjami Przewrot_*)
//  - wypad (unik w przód + atak) i kopnięcie (trzymany blok + atak) całym ciałem
//    (tylko postacie z animacjami Wypad i Kopniecie)
//  - ataki i bloki tylko górną połową ciała (można je robić w ruchu)
//  - broń to osobny model, przypinany co klatkę do kości "bron" (starszy burak.glb: "siekiera");
//    pasuje do każdej postaci i można ją zmienić w trakcie gry (SetWeapon, lista w Weapons.hpp)
//  - broń palna: strzały zamiast ciosów, jednorącz albo oburącz, celowanie (SetAim). Pozę rąk liczy
//    ApplyGunPose, więc nie potrzeba do niej animacji. O trafieniu decyduje Shooting.hpp
//  - biała broń oburącz: kilof, łopata i młot zawsze, pozostałe po zmianie chwytu. Pozy i zamachy liczy
//    ApplyTwoHandPose (bez animacji), a o liczbach decydują bronie.ini i GripRules.hpp
//  - ataki dystansowe przeciwników: atak z doskoku i rzut butelką (StartLeap, StartThrow). Pozy też liczy
//    gra, więc działają u każdej postaci i z każdą bronią
//  - ataki bossów: szybka seria rzutów, cios z góry o wybranym tempie i bączek (StartThrow z again, StartChop, StartSpin),
//    o ich kolejności decyduje Boss.cpp
//  - przeciwnik, na którego gracz za długo napiera, odpycha go ręką (StartShove, liczby w PressRules.hpp)
//  - apteczka z zapasu: zastrzyk lewą ręką w udo (StartHeal), pozę też liczy gra. Leczy dopiero na końcu, a
//    obrona, atak, skok i trafienie przerywają go bez straty apteczki
//  - ogłuszona na dłużej (sparowany cios, przełamany blok) kiwa się i ma gwiazdki wokół głowy, patrz DazeStars.hpp
//  - porażona prądem stoi, drga i ma wokół siebie łuki, a stamina spada jej do zera (Shock, ShockArcs.hpp). Poraża
//    broń z cechą "porazenie" w bronie.ini
//  - luźne elementy (bandana, włosy) poruszają się sprężynami, patrz SpringBones.hpp
//  - po odrodzeniu postać wyłania się spod ziemi (appearTime), w tym czasie nie działa i jest nietykalna
class Player {
public:
    // --- strojenie ---
    // Tempo: podstawa jest wspólna dla wszystkich postaci (ustawienia.ini), buffy są osobne dla każdej
    // i można je zmieniać w trakcie gry (np. ulepszenia). F5 przywraca buffy gracza z pliku.
    float baseMoveSpeed   = 2.0f;   // mnoży prędkość chodu, boków i biegu
    float baseAttackSpeed = 1.0f;   // tempo ciosów, wypadu i kopnięcia, mnoży się z tempem broni
    float moveSpeedBuff   = 1.0f;   // 1 = bez zmian, 1.25 = o 25% szybciej
    float attackSpeedBuff = 1.0f;
    float staminaPace = 1.0f;       // tyle razy szybciej odpoczywa; agresywniejszy przeciwnik musi mieć siłę na więcej ciosów
    float oneHandAttackSpeedBuff = 1.0f;  // dodatkowo, tylko ciosy i wypad białą bronią trzymaną w jednej ręce
    float modelScale  = 0.25f;  // model z Blendera ma ~7.8 j. wysokości -> ~2 m w grze
    float walkSpeed   = 0.75f;  // m/s (przód), przed pomnożeniem przez MoveSpeedScale()
    float strafeSpeed = 0.6f;   // m/s (boki / tył)
    float runSpeed    = 2.4f;   // m/s
    float attackMoveFactor = 0.5f;  // spowolnienie w trakcie ataku
    float blockMoveFactor  = 0.5f;  // spowolnienie w trakcie bloku
    float healMoveFactor   = 0.5f;  // spowolnienie w trakcie zastrzyku z apteczki
    float acceleration = 10.0f;
    float turnSpeed   = 10.0f;  // rad/s
    float gravity     = 24.0f;  // m/s^2
    float jumpVelocity = 6.5f;  // m/s  (czas lotu ~0.54 s, dopasowany do animacji)
    float dodgeDistance = 2.2f; // m
    float dodgeHop     = 0.25f; // m, wysokość odskoku (niski doskok gracza: ustawienia.ini)
    float rollDistance = 3.2f;  // m, przewrót
    float rollWindow   = 0.4f;  // s od pierwszego uniku, w których drugi robi przewrót (0 = bez przewrotów)
    float lungeDistance = 2.6f; // m, wypad (razem z odcinkiem przebytym w uniku)
    float lungeWindow  = 0.2f;  // s między unikiem w przód a atakiem (w dowolnej kolejności), które dają wypad
    float lungeDamage  = 1.5f;  // mnożnik obrażeń broni przy wypadzie
    float kickDamage   = 0.1f;  // mnożnik obrażeń broni przy kopnięciu
    float kickPush     = 1.6f;  // m, na tyle kopnięcie odpycha
    float kickPushWeak = 1.1f;  // m, kopnięcie bez staminy (bez obrażeń)
    float maxHp       = 10.0f;
    static constexpr float HP_SHOWN = 10.0f;  // na ekranie życie jest 10 razy większe: maxHp 10 = 100 punktów
    float healTime    = 1.3f;   // s, zastrzyk z apteczki
    float healSpeedBuff = 1.0f; // mnożnik tempa zastrzyku (2 = dwa razy szybciej), miejsce na przyszłe bonusy
    float damageBuff  = 1.0f;   // mnożnik obrażeń ciosów i strzałów (umiejętności gracza)
    float hitRadius   = 0.6f;   // "beczka" trafienia (m)
    float hitHeightMin = 0.3f, hitHeightMax = 1.9f;
    Color tint = WHITE;         // np. inny kolor dla przeciwnika

    // --- stamina ---
    float maxStamina   = 100.0f;
    float staminaRegen = 28.0f;  // /s w górnej 1/3 paska
    float staminaRegenLow = 3.0f;    // mnożnik staminaRegen w dolnej 1/3 paska
    float staminaRegenMid = 2.0f;    // mnożnik w środkowej 1/3
    float staminaRegenDelay = 1.0f;  // s po ostatnim zużyciu
    // Wycieńczenie: stamina spadła do zera. Trwa do startu odnawiania. Zwykłe ciosy są wtedy darmowe, ale słabe
    float exhaustedDelay  = 2.0f;    // s do startu odnawiania (zamiast staminaRegenDelay)
    float exhaustedDamage = 0.2f;    // mnożnik obrażeń
    float exhaustedSpeed  = 0.5f;    // mnożnik tempa ciosu
    float exhaustedFocus  = 0.5f;    // mnożnik skupienia odbieranego przeciwnikowi
    float exhaustedDodge  = 0.5f;    // mnożnik długości uniku
    float exhaustedDodgeSafe = 0.5f; // przez jaką część uniku postać jest nietykalna (1 = cały, jak zwykle)
    float attackCost   = 18.0f;  // pierwszy cios
    float comboCost    = 12.0f;  // drugi cios combo
    float blockHitCost = 15.0f;  // za każdy zablokowany cios
    float blockHoldDrain = 3.0f; // /s za trzymanie bloku
    float dodgeCost    = 9.0f;   // unik (połowa kosztu ataku)
    float rollCost     = 9.0f;   // przewrót (dolicza się do kosztu uniku)
    float lungeCost    = 18.0f;  // wypad (dolicza się do kosztu uniku)
    float guardBreakStun = 0.9f; // s ogłuszenia po przełamaniu bloku
    float kickStun     = 0.3f;   // s ogłuszenia po kopnięciu (tyle trwa odsuwanie)
    float bulletHealth = 0.0f;   // > 0: strzał zabiera taką część pełnego życia bez względu na broń i nie ogłusza (boss)
    float hitStun      = 0.25f;  // s ogłuszenia po zwykłym trafieniu (0 = brak)
    float attackBufferTime = 0.35f;  // atak wciśnięty w trakcie ogłuszenia wykona się zaraz po nim
    float blockRaiseTime = 0.06f;    // s na podniesienie bloku
    // 1 = blok i unik mają pierwszeństwo przed własnymi animacjami (gracz): przerywają cios w każdej chwili, wypad,
    // kopnięcie, odbicie od bloku i skok. Ogłuszenia od przeciwnika (trafienie, parada, przełamanie) zostają. 0 = po staremu
    float defenseFirst = 0.0f;
    // Pionowy cios z góry zamiast ukośnego: 0 = nigdy, 1 = w ruchu do przodu, 2 = także stojąc
    float overheadAttack = 0.0f;
    // 1 = kierunek ciosu bierze się z wychylenia gałki / klawiszy w chwili wciśnięcia, także dla drugiego ciosu combo,
    // a wciśnięcie w trakcie drugiego ciosu czeka na jego koniec (gracz). 0 = z ruchu postaci, combo zawsze w tę samą stronę
    float stickAttacks = 0.0f;
    float axeScale     = 1.5f;   // powiększenie broni w grze (wokół chwytu)
    float appearTime   = 0.8f;   // s wyłaniania się spod ziemi po odrodzeniu (0 = od razu)

    // --- perfekcyjna parada (blok wciśnięty tuż przed uderzeniem) ---
    float parryWindow  = 0.15f;  // s od wciśnięcia bloku, w których trafienie = parada
    float parryStun    = 1.0f;   // s ogłuszenia atakującego po sparowaniu
    float dazeFrom     = 0.5f;   // s: ogłuszenie co najmniej tak długie widać (gwiazdki i kiwanie się)
    float dazeSway     = 9.0f;   // stopnie, o tyle kiwa się tułów
    float parryLockout = 0.4f;   // s po puszczeniu bloku, zanim kolejne wciśnięcie znowu da paradę

    // Premie z modyfikatorów drzewka (SkillTree::Apply), bez nich nic nie zmieniają
    struct Perks {
        float stunChance = 0.0f;    // % na ogłuszenie trafionego, tylko biała broń
        float stunTime = 1.0f;      // s
        float oneHandCost = 1.0f;   // mnożnik staminy na ciosy białą bronią w jednej ręce
        float twoHandCost = 1.0f;   // i w obu rękach
        float medkitHeal = 0.0f;    // dodatkowe życie z apteczki
        float medkitChance = 0.0f;  // dodatkowe % szans na apteczkę z przeciwnika
    };
    Perks perks;
    float stunChanceTaken = 1.0f;   // mnożnik szansy, że trafienie, kopnięcie, strzał albo modyfikator atakującego ogłuszy tę postać (boss: 0.5)

    GunRules gun;                    // strzelanie: celność i prędkości
    GripRules grip;                  // broń jednoręczna trzymana oburącz

    bool Load(const std::string& characterGlb, const Weapon* weapon, Shader shader);
    void Unload();

    // Broń należy do WeaponList (postać jej nie zwalnia). false = nie teraz (w trakcie ciosu, martwy)
    bool SetWeapon(const Weapon* weapon);
    const Weapon* CurrentWeapon() const { return weapon_; }
    // Dodatkowy ubiór na gotowym modelu (czapka, plecak): rusza się razem z tułowiem. nullptr = bez niego.
    // Model należy do tego, kto go wczytał, wymiary w jednostkach modeli postaci
    void SetGear(const Model* gear) { gear_ = gear; }

    void Update(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void Draw() const;

    // Wypycha postać z okręgu (prosta kolizja z innymi postaciami)
    void ResolveCollision(Vector3 center, float radius);
    void Respawn(Vector3 position, float yaw);
    void Place(Vector3 position, float yaw);  // przeniesienie bez zmiany życia i staminy (portal)
    // Poprawka położenia po kolizji z mapą (tylko x i z)
    void SetGroundPosition(Vector3 p) { position_.x = p.x; position_.z = p.z; }
    // Po zmianie ustawień (plik ustawienia.ini). reset = pełne życie i stamina
    void OnSettingsChanged(bool reset);
    void Heal(float amount);
    // Podnosi życie najwyżej do tej części maks. życia. false = ma tyle albo więcej, nic się nie zmienia
    bool HealUpTo(float part) { const float missing = maxHp * std::fmin(part, 1.0f) - hp_; if (!alive_ || missing <= 0.0f) return false; Heal(missing); return true; }

    // --- apteczki ---
    int MedkitCount() const { return medkits_; }
    void SetMedkits(int count) { medkits_ = count; }
    // Zaczyna zastrzyk. false = nie ma apteczki, pełne życie albo nie teraz (np. w trakcie ciosu)
    bool StartHeal();
    bool IsHealing() const { return healTime_ >= 0.0f; }
    float HealProgress() const { return IsHealing() ? std::fmin(healTime_ / std::fmax(healTime, 0.05f), 1.0f) : 0.0f; }
    bool HealedThisFrame() const { return healed_; }  // zastrzyk skończony, apteczka zużyta; życie dodaje gra (Heal)
    Matrix SyringeWorld() const;  // strzykawka w lewej dłoni: chwyt w (0,0,0), igła w stronę +Y

    // Lock na przeciwniku: postać patrzy na cel, unik w bok idzie po okręgu wokół celu
    void SetLock(bool on, Vector3 target) { lockOn_ = on; lockTarget_ = target; }
    bool IsLocked() const { return lockOn_; }

    // --- chwyt ---
    bool HasGun() const { return weapon_ && weapon_->firearm; }
    bool IsTwoHanded() const { return weapon_ && (weapon_->twoHandsOnly > 0.0f || (weapon_->firearm ? twoHanded_ : meleeTwoHanded_)); }
    // Jednorącz / oburącz. false = tej broni nie da się przełożyć albo nie teraz (w trakcie ciosu)
    bool ToggleGrip();
    void SetMeleeTwoHanded(bool on) { if (!attacking_) meleeTwoHanded_ = on; }
    bool IsHeavy() const { return weapon_ && weapon_->IsHeavy(); }

    // --- broń palna ---
    // Co klatkę przed Update: czy gracz celuje i w jaki punkt patrzy lufa
    void SetAim(bool aiming, Vector3 point) { aimWanted_ = aiming; aimPoint_ = point; }
    bool IsAiming() const { return aiming_; }
    float Accuracy() const { return gun.Accuracy(IsTwoHanded(), aiming_, IsMoving(), sprinting_); }  // %
    bool ShotThisFrame() const { return shotFired_; }
    // Amunicja: każda broń palna ma własną, zostaje przy zmianie broni. RefillAmmo = nowa runda
    struct Ammo { int loaded = 0, reserve = 0; };
    Ammo AmmoOf(const Weapon* gun) const;
    void RefillAmmo() { ammo_.clear(); reloadTime_ = -1.0f; }
    bool AmmoUsed() const { return !ammo_.empty(); }  // od ostatniego uzupełnienia
    bool IsReloading() const { return reloadTime_ >= 0.0f; }
    float ReloadProgress() const;  // 0..1 bieżącej wymiany magazynka albo naboju
    bool EmptyThisFrame() const { return emptyClick_; }  // spust przy pustym magazynku; przeładowuje gracz, nie gra
    Vector3 MuzzleWorld() const;
    Vector3 BarrelDirection() const;  // dokąd patrzy lufa
    bool IsTargetable() const { return alive_ && appear_ <= 0.0f && !downed_; }

    // --- ataki dystansowe (przeciwnicy, wybiera je EnemyPool) ---
    // Doskok: przysiad z bronią nad głową, skok i cios przy lądowaniu. false = nie teraz albo za mało staminy
    bool StartLeap(const RangedRules& rules);
    // Dokąd skoczy. Woła się co klatkę, po wybiciu już nic nie zmienia, więc da się zejść z drogi
    void AimLeap(Vector3 target);
    bool IsLeaping() const { return attacking_ && atk_.anim == Leap; }
    // Rzut butelką lewą ręką. Trafienie przerywa zamach
    // again: następny rzut z serii, zaczyna się, zanim ręka opadnie po poprzednim
    bool StartThrow(const RangedRules& rules, bool again = false);
    bool IsThrowing() const { return throwTime_ >= 0.0f; }
    bool HoldsBottle() const { return IsThrowing() && !casting_ && throwTime_ < throwWindup_ && alive_; }
    bool ThrewThisFrame() const { return threw_ && !casting_; }
    // Piorun: broń w prawej ręce idzie w górę i wskazuje cel. Poza tym jak rzut, tylko nic nie wylatuje z dłoni
    // quiet: bez okrzyku ostrzegawczego (leczenie Sanitariusza)
    bool StartCast(float windup, bool again, bool quiet = false);
    bool IsCasting() const { return IsThrowing() && casting_; }
    bool CastThisFrame() const { return threw_ && casting_; }
    float CastProgress() const { return IsCasting() ? std::fmin(throwTime_ / std::fmax(throwWindup_, 0.05f), 1.0f) : 0.0f; }
    Matrix ThrowHandWorld() const;  // butelka w dłoni: chwyt za szyjkę w (0,0,0), dno w stronę +Y
    // Odepchnięcie napierającego gracza lewą ręką. Trafienia i krótkie ogłuszenie go nie przerywają, kopnięcie tak.
    // false = nie teraz (własny cios, unik, długie ogłuszenie po paradzie albo przełamaniu bloku)
    bool StartShove(const PressRules& rules);
    bool IsShoving() const { return shoveTime_ >= 0.0f; }
    bool ShoveThisFrame() const { return shoved_; }  // ręka właśnie doszła do końca
    bool ShoveReaches(const Player& target) const;
    // --- ataki bossów (Boss.cpp) ---
    // Cios z góry w podanym tempie; może przerwać końcówkę poprzedniego
    bool StartChop(float speed, float damage);
    // Płaski cios z boku, z lewej albo z prawej strony bossa; tak samo może przerwać końcówkę poprzedniego
    // dash: m, najdłuższy doskok w trakcie zamachu, w stronę celu z AimDash (0 = cios w miejscu)
    bool StartSlash(bool fromLeft, float speed, float damage, float dash = 0.0f);
    void AimDash(Vector3 target);  // działa do początku doskoku, potem kierunek i długość są stałe, więc da się z niego zejść
    bool StrikeLanded() const { return attacking_ && atkTime_ > atk_.hitEnd + 0.05f; }  // ostrze już opadło, następny cios może się zacząć
    // Bączek: obroty z bronią na długość rąk. Każdy obrót to osobny zamach. Kierunek marszu daje SteerSpin
    bool StartSpin(const BossRules& rules, float seconds);
    void SteerSpin(Vector3 target) { spinTarget_ = target; }
    void StopSpin();                // wyhamowuje wcześniej
    bool IsSpinning() const { return attacking_ && atk_.anim == Spin; }
    // Nieugięty: trafienia nadal zabierają życie, ale nie przerywają ruchu (atak specjalny bossa). Parada przerywa
    void SetPoise(bool on) { poise_ = on; }
    // Boss z kilkoma fazami: zamiast zginąć zatrzymuje się na zerze i jest nietykalny, aż StandUp da mu życie następnej
    bool lastBreath = false;
    bool IsDowned() const { return downed_; }
    void Recharge(float hp) { if (downed_) hp_ = hp; }
    void StandUp() { downed_ = false; hp_ = maxHp; stamina_ = maxStamina; exhausted_ = false; }
    // Punkt modelu z pozy spoczynkowej (układ gry: przód +Z, lewa ręka +X), który rusza się razem z tułowiem
    Vector3 BodyPointWorld(Vector3 point) const;

    // --- porażenie prądem ---
    bool shockReady = true;    // false: porażanie wyłączone (uszkodzona torba bossa)
    float ShockChance() const { return weapon_ && shockReady ? weapon_->shock : 0.0f; }  // %, cecha broni
    // Losuje porażenie po trafieniu, które zadało obrażenia. true = porażony
    bool TryShock(Player& target, const ShockRules& rules) const;
    bool Shock(const ShockRules& rules);  // na pewno; false = dopiero co był porażony
    bool IsShocked() const { return shock_ > 0.0f && alive_; }
    float ShockLeft() const { return shock_; }
    float ShockProgress() const { return shockTime_ > 0.0f ? shock_ / shockTime_ : 0.0f; }  // 1 -> 0

    // Cios, którego nie zatrzyma blok ani parada jedną ręką: broń dwuręczna i doskok
    bool StrikePierces() const { return IsHeavy() || (IsLeaping() && leapPierces_); }

    // --- walka ---
    // Pierced: blok jednoręczny nie zatrzymał broni dwuręcznej, cios wszedł jak bez bloku
    enum class HitResult { None, Parried, Blocked, GuardBroken, Pierced, Damaged, Killed };
    // Blok: strona dobiera się automatycznie z podpowiedzi (kierunek nadchodzącego ciosu)
    void SetBlockHint(int side) { if (side >= 0) blockHint_ = side; }
    bool TestHit(Vector3 p, float r, bool ignoreDodge = false) const;  // czy punkt trafia w postać
    // breakChance: dodatkowa szansa (0..1) na przełamanie bloku (np. z niskiego skupienia)
    // heavy: cios bronią dwuręczną, zatrzyma go tylko blok bronią trzymaną oburącz
    HitResult ReceiveHit(Vector3 attackerPos, int side, float breakChance = 0.0f, float damage = 1.0f, bool heavy = false);
    // Kopnięcie: blok ani parada go nie zatrzymują. push = o ile metrów odsuwa, damage 0 = samo odepchnięcie
    HitResult ReceiveKick(Vector3 attackerPos, float push, float damage);
    // Kula: blok jej nie zatrzymuje, stun = s ogłuszenia
    HitResult ReceiveShot(Vector3 attackerPos, float damage, float stun);
    // Losuje ogłuszenie z modyfikatora po trafieniu, które zadało obrażenia. true = ogłuszony
    bool TryStun(Player& target) const;
    void OnAttackBlocked();                           // nasz cios zablokowany -> odbicie
    void OnAttackParried();                           // nasz cios sparowany -> długie ogłuszenie
    // Ile s do wejścia ostrza w fazę obrażeń (-1 = nie atakuje / już po) - dla AI
    float TimeToHit() const;
    // Z której strony obrońcy nadchodzi nasz cios (0 lewa, 1 lewa góra, 2 prawa, 3 prawa góra), -1 = brak
    int ThreatSide() const;
    bool IsAttacking() const { return attacking_; }
    bool IsOverhead() const { return attacking_ && (atk_.anim == AtkFwd1 || atk_.anim == AtkFwd2); }  // cios z góry
    bool IsLunging() const { return attacking_ && atk_.anim == Lunge; }
    bool IsKicking() const { return attacking_ && atk_.anim == Kick; }
    // Rodzaj bieżącego ataku: 0 prosty (ukośne combo), 1 z lewej (płaskie w lewo), 2 z prawej, 3 wypad; -1 brak (też kopnięcie)
    int AttackFamily() const;
    float Stamina() const { return stamina_; }
    // Czy starczy staminy na cały cios o tym koszcie (z mnożnikiem broni); AI nie bije na resztce
    bool CanAfford(float attackCost) const { return stamina_ >= attackCost * WeaponStamina(); }
    bool IsExhausted() const { return exhausted_; }
    bool IsSlowed() const { return attacking_ && attackWeak_ && exhausted_; }  // cios w zwolnionym tempie wycieńczenia
    // 0..1: ile czekania na odnawianie staminy minęło w wycieńczeniu (HUD)
    float ExhaustedProgress() const { return exhaustedDelay > 0.0f ? std::fmin(sinceSpend_ / exhaustedDelay, 1.0f) : 1.0f; }
    // Mnożnik skupienia, które bieżący cios odbiera przeciwnikowi
    float StrikeFocus() const
    {
        return (weapon_ ? weapon_->focus : 1.0f) * (GripBonus() ? grip.focus : 1.0f) * (attackWeak_ ? exhaustedFocus : 1.0f);
    }
    bool IsStunned() const { return stun_ > 0.0f || recoil_ > 0.0f; }
    bool IsBounced() const { return recoil_ > 0.0f; }  // własny cios odbity od bloku
    bool IsDazed() const { return dazed_ && alive_; }  // długie ogłuszenie, z gwiazdkami
    bool IsAlive() const { return alive_; }
    float Hp() const { return hp_; }
    float DeathTime() const { return deathTime_; }

    Vector3 Position() const { return position_; }
    float Yaw() const { return yaw_; }
    Vector3 Velocity() const { return {velocity_.x, 0.0f, velocity_.z}; }
    float Speed() const { return std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z); }
    bool IsBlocking() const { return blocking_; }
    Vector3 Forward() const { return {std::sin(yaw_), 0.0f, std::cos(yaw_)}; }
    bool IsDodging() const { return dodging_ || rolling_; }
    // Unik i przewrót = nietykalność, ale w wycieńczeniu tylko przez początek uniku
    bool IsEvading() const
    {
        return rolling_ || (dodging_ && (!dodgeWeak_ || dodgeTime_ < Seconds(dodgeAnim_) * exhaustedDodgeSafe));
    }
    bool IsRolling() const { return rolling_; }
    std::string DebugState() const;

    // --- rejestrator walki (CombatLog.cpp): co stało się z każdym wciśnięciem ataku ---
    struct AttackNote {
        enum Kind {
            Started,   // zaczął się cios
            Turned,    // cios na samym początku zmienił kierunek, bo gałka doszła chwilę po przycisku
            Queued,    // czeka jako drugi cios combo
            Waits,     // czeka na koniec drugiego ciosu
            Buffered,  // czeka na koniec ogłuszenia
            Lost,      // nic nie dał
        } kind;
        const char* what;  // nazwa animacji, przy Lost powód
    };
    bool recordAttacks = false;
    std::vector<AttackNote> TakeAttackNotes() { std::vector<AttackNote> n; n.swap(attackNotes_); return n; }
    const char* AttackName() const;  // animacja bieżącego ciosu, "" = nie atakuje
    float AttackTempo() const { return AttackSpeed(); }  // 1 = tempo z animacji

    // --- dźwięki: co wydarzyło się od ostatniego odczytu (GameSounds.cpp) ---
    enum SoundEvent : unsigned {
        SndStep = 1 << 0, SndRunStep = 1 << 1, SndDodge = 1 << 2, SndRoll = 1 << 3, SndJump = 1 << 4, SndLand = 1 << 5,
        SndAppear = 1 << 6, SndSwing = 1 << 7, SndLunge = 1 << 8, SndKick = 1 << 9, SndFall = 1 << 10,
        SndLeap = 1 << 16, SndSlam = 1 << 17, SndThrowReady = 1 << 18, SndThrow = 1 << 19, SndShove = 1 << 20,
        SndHealStart = 1 << 21, SndInject = 1 << 22,
        SndShot = 1 << 11, SndMagOut = 1 << 12, SndMagIn = 1 << 13, SndBolt = 1 << 14, SndEmpty = 1 << 15,
    };
    unsigned TakeSoundEvents() { const unsigned e = soundEvents_; soundEvents_ = 0; return e; }

    // --- trafienia ---
    bool AttackHitThisFrame() const { return hitThisFrame_; }  // moment uderzenia (dźwięk itp.)
    bool SwingStartedThisFrame() const { return swingStarted_; }  // ostrze weszło w fazę zadawania obrażeń
    bool AxeSwingActive() const;    // ostrze jest w fazie zadawania obrażeń
    int SwingId() const { return swingId_; }  // rośnie z każdym zamachem (1 trafienie na zamach)
    Vector3 AxeHeadWorld() const;   // środek ostrza w świecie
    // Czy bieżący cios dosięga obrońcy: ostrze, przy wypadzie cała długość broni, przy kopnięciu stopa
    bool StrikeTouches(const Player& defender, float r) const;
    float StrikeDamage() const;     // obrażenia bieżącego ciosu (broń i rodzaj ciosu)
    float KickPush() const { return kickWeak_ ? kickPushWeak : kickPush; }

private:
    enum A {
        Idle, Walk, WalkBack, WalkLeft, WalkRight, Run, Jump,
        AtkStand1, AtkStand2, AtkLeft1, AtkLeft2, AtkRight1, AtkRight2,
        DodgeF, DodgeB, DodgeL, DodgeR,
        BlockL, BlockLHigh, BlockR, BlockRHigh,
        RollF, RollB, RollL, RollR,
        Lunge, Kick,
        AtkFwd1, AtkFwd2,  // cios z góry i powtórzenie; oba z jednej animacji Atak_Przod
        Leap,  // bez animacji: nogi ze Skoku, ręce i tułów liczy LeapHold
        Spin,  // bez animacji: bączek, ręce i broń liczy SpinHold, obrót SpinRate
        Count
    };
    struct AttackInfo { A anim; A next; float cancelTime; float impactTime; float hitStart; float hitEnd; };

    Model model_{};
    const Weapon* weapon_ = nullptr;
    const Model* gear_ = nullptr;
    Matrix weaponXf_ = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};  // układ broni -> przestrzeń modelu (bieżąca poza)
    ModelAnimation* rawAnims_ = nullptr;
    int rawAnimCount_ = 0;
    AnimLibrary lib_;
    int anim_[Count];
    int axeBone_ = -1, bodyBone_ = -1, kickBone_ = -1;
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
    float dodgeBuffer_ = 0.0f;    // s, przez które wciśnięty unik czeka na koniec ogłuszenia, uniku albo lotu
    Vector2 dodgeMove_{0, 0};     // kierunek z chwili wciśnięcia
    Vector3 dodgeDir_{0, 0, 0};
    A dodgeAnim_ = DodgeB;
    bool arcDodge_ = false;       // unik po okręgu (przy locku)
    Vector3 arcCenter_{0, 0, 0};
    float arcRadius_ = 2.0f, arcSign_ = 1.0f;

    // przewrót (drugi unik)
    bool rolling_ = false;
    float rollTime_ = 0.0f;
    float sinceDodge_ = 99.0f;    // s od wciśnięcia uniku
    A rollAnim_ = RollF;
    float rollYaw_ = 0.0f;        // obrót postaci, przy którym animacja jedzie dokładnie w stronę ruchu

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
    A comboNext_ = Count;           // cios, który czeka w kolejce
    bool nextWaits_ = false;        // atak wciśnięty w trakcie drugiego ciosu, wykona się zaraz po nim
    Vector2 strikeMove_{0, 0};      // wychylenie z chwili wciśnięcia ataku
    enum class Press { None, Strike, Combo, Next } press_ = Press::None;  // do czego poszło ostatnie wciśnięcie
    static const AttackInfo& FirstStrike(A anim);
    static A Family(A anim);        // pierwszy cios tego samego rodzaju
    A StrikeFor(Vector2 move) const;
    A ComboFor(Vector2 move) const;
    void BeginStrike(A anim);
    void TurnStrike(const InputState& in);
    std::vector<AttackNote> attackNotes_;
    void Note(AttackNote::Kind kind, const char* what) { if (recordAttacks) attackNotes_.push_back({kind, what}); }
    const char* LostBecause(const InputState& in) const;
    float comboFrom_ = 0.0f;  // s, w tej chwili pierwszego ciosu z góry zaczął się drugi
    bool hitThisFrame_ = false;
    bool swingStarted_ = false;
    bool swingHeard_ = false;       // świst tego zamachu już był
    float atkFadeIn_ = 1.0f;
    float attackPaid_ = 0.0f;       // stamina wydana na bieżący pierwszy cios
    float sinceAttackPress_ = 99.0f;
    bool attackWeak_ = false;       // bieżący cios zaczęty w wycieńczeniu
    bool comboWeak_ = false;        // to samo dla drugiego ciosu, który czeka w kolejce
    int swingId_ = 0;
    Vector3 tip_{0, 0, 0}, tipPrev_{0, 0, 0};  // ostrze teraz i klatkę wcześniej

    // broń palna
    bool twoHanded_ = false;
    bool aimWanted_ = false, aiming_ = false;
    Vector3 aimPoint_{0, 0, 1};
    bool shotFired_ = false;
    float shotBuffer_ = 0.0f;       // s, przez które wciśnięty strzał jeszcze czeka
    float sinceShot_ = 99.0f;
    float raiseTime_ = 0.0f;        // s, przez które broń jest jeszcze podniesiona po strzale
    std::map<const Weapon*, Ammo> ammo_;  // brak wpisu = pełna
    float reloadBuffer_ = 0.0f;     // s, przez które wciśnięte przeładowanie czeka na koniec ogłuszenia
    float reloadTime_ = -1.0f;      // s od początku przeładowania, -1 = nie przeładowuje
    bool reloadDone_ = false;       // naboje są już w broni, trwa końcówka ruchu
    bool reloadBolt_ = false;       // zaczęte na pusto: na końcu zamek
    bool emptyClick_ = false;
    float reloadW_ = 0.0f;          // waga pozy przeładowania
    float reloadPhase_ = 0.0f;      // ostatni postęp ruchu dłoni (poza gaśnie z tego miejsca)
    float gunW_ = 0.0f;             // waga pozy z bronią palną
    float gunRaise_ = 0.0f;         // 0 = opuszczona, 1 = wycelowana
    float gunTwoW_ = 0.0f;          // 0 = jednorącz, 1 = oburącz
    float twistW_ = 1.0f;           // waga skrętu tułowia do celownika (0 przy precyzyjnym celowaniu)
    bool backpedal_ = false;        // bieg tyłem
    int thighBones_[2] = {-1, -1};

    // biała broń oburącz: położenie broni względem tułowia (przód +Z, prawa -X)
    struct Hold {
        Vector3 pos{0, 0, 0};             // prawa dłoń
        Quaternion rot{0, 0, 0, 1};       // układ broni -> układ tułowia
        float twist = 0.0f, lean = 0.0f;  // skręt w lewo i pochylenie w przód
    };
    bool meleeTwoHanded_ = false;
    float holdW_ = 0.0f;            // waga pozy oburącz
    Hold hold_, holdFrom_;          // teraz i w chwili zmiany ruchu
    int holdKey_ = -1;              // co robi broń (postawa, strona bloku, numer zamachu)
    float holdTime_ = 0.0f, holdBlend_ = 0.2f;
    float thrustW_ = 0.0f;          // wypad: 1 = broń i tułów ustawione względem kierunku wypadu, 0 = broń względem tułowia
    float bodyRadius_ = 1.0f;       // jak daleko od osi tułowia trzeba trzymać dłonie, żeby nie weszły w ciało
    void MeasureBody();
    static Hold MakeHold(Vector3 pos, Vector3 along, Vector3 edge, float twist, float lean);
    static Hold BlendHold(const Hold& a, const Hold& b, float t);
    Hold RestHold() const;
    Hold BlockHold(int dir) const;
    Hold SwingHold(float k) const;
    Hold LungeHold(float t) const;
    void ApplyTwoHandPose(float dt);
    Quaternion AboveGround(Vector3 pos, Quaternion rot, bool ahead = false) const;
    void RotateTorso(Quaternion turn);  // tułów z głową i rękami, nogi zostają
    // Ramię i przedramię sięgają do punktu (wynik w tmp_). Zwraca obrót dłoni
    Quaternion ReachArm(const int* arm, Vector3 target, Vector3 pole, float stretch = 1.0f);
    Quaternion gripRot_{0, 0, 0, 1};  // obrót broni -> obrót kości dłoni
    int armBones_[2][3] = {{-1, -1, -1}, {-1, -1, -1}};  // prawa, lewa: ramię, przedramię, dłoń

    // wypad i kopnięcie: całe ciało i własny ruch postaci
    bool kickWeak_ = false;         // kopnięcie bez staminy
    bool kickedFromBlock_ = false;  // blok trzymany od czasu kopnięcia
    float specialYaw_ = 0.0f;       // kierunek ciosu
    float specialDistance_ = 0.0f;  // m do przejścia w trakcie ciosu
    Vector3 dodgeStart_{0, 0, 0};
    A specialAnim_ = Lunge;
    float specialW_ = 0.0f;         // waga pozy (gaśnie płynnie także po przerwaniu ciosu)
    float specialTime_ = 0.0f;
    void SampleSpecial();           // poza ciosu specialAnim_ w chwili specialTime_ do tmp_
    LocalPose cutPose_;             // poza z chwili przerwania ruchu blokiem albo unikiem, szybko gaśnie
    float cutFade_ = 0.0f, cutTime_ = 0.08f;
    void CutPose(float seconds);
    LocalPose basePose_, fromPose_; // ostatnia poza bez fizyki i poza z chwili startu ciosu

    // doskok (czasy w s ciosu, liczone od początku przysiadu)
    float leapTakeoff_ = 0.0f, leapLand_ = 0.0f;
    float leapDamage_ = 1.0f;
    bool leapPierces_ = false;
    Vector3 leapTarget_{0, 0, 0};
    float leapReach_ = 0.0f;        // m, najdłuższy skok
    Hold LeapHold(float t) const;
    Hold ChopHold(float fall, float lean) const;

    // bossowie
    float strikeSpeed_ = 1.0f, strikeDamage_ = 1.0f;  // mnożniki bieżącego ciosu
    float dashMax_ = 0.0f, dashLength_ = 0.0f, dashYaw_ = 0.0f;  // doskok w ciosie z boku
    bool dashing_ = false;          // prędkość ustala doskok, a nie chód
    bool poise_ = false;
    bool ResistsStun() const { return poise_ || (stunChanceTaken < 1.0f && (float)GetRandomValue(0, 9999) >= stunChanceTaken * 10000.0f); }
    float spinWindup_ = 0.7f, spinEnd_ = 6.0f;        // s: koniec zamachu i całego bączka
    float spinTurn_ = 0.75f, spinSpeed_ = 0.0f, spinDamage_ = 1.0f, spinAngle_ = 0.0f;
    Vector3 spinTarget_{0, 0, 0};
    float SpinRate() const;                           // 0..1 pełnych obrotów
    void UpdateSpin(float dt);
    Hold SpinHold() const;

    // rzut butelką
    bool casting_ = false;          // to piorun (StartCast), a nie rzut
    bool throwAgain_ = false;       // kolejny rzut z serii: ręka wraca z wyprostu, a nie z boku
    float throwTime_ = -1.0f;       // s od początku zamachu, -1 = nie rzuca
    float throwWindup_ = 0.6f;
    float throwW_ = 0.0f;           // waga pozy
    bool threw_ = false;
    void UpdateThrow(float dt);
    void ApplyThrowPose(float dt);
    void ApplyCastPose(float k, float w);

    // odepchnięcie
    float shoveTime_ = -1.0f;       // s od początku zamachu, -1 = nie odpycha
    float shoveWindup_ = 0.22f;
    float shoveW_ = 0.0f;           // waga pozy
    bool shoved_ = false;
    void UpdateShove(float dt);
    void ApplyShovePose(float dt);

    // apteczka
    int medkits_ = 0;
    float healTime_ = -1.0f;        // s zastrzyku razy tempo, -1 = nie leczy się
    bool healed_ = false;
    float healW_ = 0.0f;            // waga pozy
    float healPhase_ = 0.0f;        // ostatni postęp ruchu (poza gaśnie z tego miejsca)
    Vector3 needle_{0, -1, 0};      // dokąd patrzy igła (przestrzeń modelu)
    int shinBone_ = -1;             // lewa łydka, razem z udem wyznacza miejsce zastrzyku
    void UpdateHeal(const InputState& in, float dt);
    void ApplyHealPose(float dt);

    // blok
    bool blocking_ = false;
    int blockHint_ = 3;             // podpowiedź z zewnątrz (kierunek ciosu przeciwnika)
    int blockDir_ = 3;              // 0 lewa, 1 lewa góra, 2 prawa, 3 prawa góra
    bool blockInputPrev_ = false;
    bool blockButtonPrev_ = false;
    float blockHeld_ = 99.0f;       // s od wciśnięcia bloku
    float sinceBlockRelease_ = 99.0f;
    bool parryEligible_ = false;    // to wciśnięcie może dać paradę

    // zdrowie / trafienia
    float hp_ = 10.0f;
    bool alive_ = true;
    float deathTime_ = 0.0f;
    float appear_ = 0.0f;  // s do końca wyłaniania się spod ziemi
    float stun_ = 0.0f;   // s, ogłuszenie po trafieniu / odbiciu
    float recoil_ = 0.0f; // s, odbicie własnego ciosu od bloku (defenseFirst): można blokować i unikać, ale nie atakować
    float flash_ = 0.0f;  // s, czerwony błysk
    bool downed_ = false; // boss między fazami
    HitResult Fall();     // życie spadło do zera: śmierć albo koniec fazy

    // porażenie
    float shock_ = 0.0f, shockTime_ = 0.0f;  // s do końca i całe
    float shockRest_ = 0.0f;                 // s odporności po nim
    float shockW_ = 0.0f, shockClock_ = 0.0f;
    void ApplyShockPose(float dt);

    // długie ogłuszenie: gwiazdki i kiwanie się
    bool dazed_ = false;
    float dazeW_ = 0.0f, dazeTime_ = 0.0f;
    Vector3 crown_{0, 7, 0};        // środek okręgu gwiazdek w pozie spoczynkowej (przestrzeń modelu)
    float crownRadius_ = 1.5f;
    void MeasureHead();
    void UpdateDaze(float dt);
    void ApplyDazePose();
    void DrawDazeStars() const;

    // stamina
    float stamina_ = 100.0f;
    float sinceSpend_ = 10.0f;
    bool exhausted_ = false;
    bool Spend(float cost);
    bool dodgeWeak_ = false;        // bieżący unik zaczęty w wycieńczeniu
    float SpendOnAttack(float cost, bool& weak);
    void Exhaust();
    void StopDodge();
    void UpdateStamina(float dt);
    float blockW_[4] = {0, 0, 0, 0};

    // bufory
    LocalPose pose_, tmp_, tmp2_;
    std::vector<Transform> global_;
    SpringBones springs_;

    float strideSpeed_[Count] = {};  // prędkość stopy po ziemi w animacji (jednostki Blendera / s), z modelu

    unsigned soundEvents_ = 0;
    std::vector<float> stepPhases_[Count];  // chód i bieg: w których momentach cyklu (0..1) stopa staje na ziemi
    void FindSteps(A a);
    void StepSounds(A a, float before, float after, SoundEvent event);

    float Seconds(A a) const;       // długość animacji, doskoku: całego ruchu
    float MeasureStride(A a, float fallback) const;
    float MoveSpeedScale() const { return baseMoveSpeed * moveSpeedBuff; }
    float AttackSpeed() const  // kopnięcie i doskok nie zależą od broni; dolna granica, żeby cios zawsze się skończył
    {
        if (IsSpinning()) return 1.0f;  // czasy bączka są w sekundach
        return std::fmax(baseAttackSpeed * attackSpeedBuff, 0.1f) * strikeSpeed_ * (weapon_ && !IsKicking() && !IsLeaping() ? weapon_->speed * (GripBonus() ? grip.speed : OneHandMelee() ? std::fmax(oneHandAttackSpeedBuff, 0.1f) : 1.0f) : 1.0f) *
               (attackWeak_ && exhausted_ ? std::fmax(exhaustedSpeed, 0.1f) : 1.0f);
    }
    bool OneHandMelee() const { return weapon_ && !HasGun() && !IsTwoHanded(); }
    bool GripBonus() const { return IsTwoHanded() && !HasGun() && !IsHeavy(); }  // broń jednoręczna w obu rękach
    float WeaponStamina() const
    {
        if (!weapon_) return 1.0f;
        const float perk = HasGun() ? 1.0f : IsTwoHanded() ? perks.twoHandCost : perks.oneHandCost;
        return weapon_->stamina * (GripBonus() ? grip.stamina : 1.0f) * perk;
    }
    bool IsSpecial() const { return IsLunging() || IsKicking() || IsLeaping() || IsSpinning(); }
    void UpdateWeaponGrip();
    float MaxSpeedScale() const;
    void StartAttack(const AttackInfo& info);
    void StartSpecial(const AttackInfo& info, float yaw, float distance);
    bool TryLunge();
    enum class AfterLunge { Nothing, Dodge, Lunge };
    AfterLunge afterLunge_ = AfterLunge::Nothing;  // co wciśnięto w trakcie wypadu
    Vector2 afterLungeMove_{0, 0};
    void WaitForLunge(InputState& in, const ThirdPersonCamera& cam);
    void StartKick(const ThirdPersonCamera& cam);
    void UpdateLocomotion(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void UpdateJump(const InputState& in, float dt);
    // Kierunek z gałki / klawiszy w świecie i najbliższa z 4 stron postaci: 0 przód, 1 tył, 2 lewo, 3 prawo
    int EvadeDirection(Vector2 move, const ThirdPersonCamera& cam, Vector3& dir) const;
    void SetupArc(bool sideways);
    void EvadeVelocity(float v);
    void UpdateDodge(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void UpdateRoll(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void UpdateAttack(const InputState& in, const ThirdPersonCamera& cam, float dt);
    void UpdateBlock(const InputState& in, float dt);
    bool IsMoving() const { return Speed() > 0.15f || !grounded_; }
    void UpdateGun(const InputState& in, float dt);
    void ApplyGunPose(float dt);
    void UpdateReload(const InputState& in, bool hands, float dt);
    void TwistToAim(float dt);
    void Die();
    void ApplyUpperBody(const LocalPose& src, float w);
    void BuildPose(float dt);
    Matrix WorldMatrix() const;
    Matrix DeathTilt() const;       // przewracanie się po śmierci (przestrzeń modelu)
    Vector3 DrawPosition() const;   // pozycja z zapadaniem się / wyłanianiem spod ziemi
};
