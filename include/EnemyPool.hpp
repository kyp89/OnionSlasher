#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Dummy.hpp"
#include "GameMap.hpp"

// Pula przeciwników: kto jest teraz na arenie.
//  - jedna pula = jedna walka; następna zaczyna się dopiero, gdy cała obecna jest pokonana (po respawnDelay z [ai])
//  - co fightsPerExtra walk dochodzi dodatkowy przeciwnik: walki 1-3 jeden, 4-6 dwóch, 7-9 trzech...
//    aż do maxAtOnce
//  - każdy wygląd (wariant) istnieje tylko raz, więc dwóch takich samych nigdy nie ma naraz. Przeciwników
//    jest więc najwyżej tylu, ile wczytanych wyglądów
//  - co fightsPerPortal walk, jeśli mapa ma arenę i bossa, zamiast następnej puli otwiera się portal (OpenGate).
//    Pula czeka, aż gracz wejdzie: EnterArena zaczyna walkę z bossem, a po niej portal powrotny i LeaveArena
class EnemyPool {
public:
    bool Load(const std::vector<std::pair<std::string, const Weapon*>>& variants, Shader shader);
    void Unload();
    // Bossowie z bossowie.ini, wszystkich map. Bez modelu albo broni boss jest pomijany
    void LoadBosses(const std::vector<BossDef>& defs, const WeaponList& weapons, Shader shader);

    // --- przeszkadzajki: Sanitariusz i Rzucacz butelek (Support.hpp) ---
    // looks: gotowe modele, najwyżej tylu naraz ich będzie. Rolę, czapkę i broń dostają przy każdym pojawieniu się
    bool LoadSupport(const std::vector<std::string>& looks, const std::string& medicGear, const std::string& throwerGear,
                     const Weapon* medicWeapon, const Weapon* throwerWeapon, Shader shader);
    void SetSupport(const SupportRules& rules);
    const SupportRules& Support() const { return support_; }
    void SetPlayerCanShoot(bool can) { playerCanShoot_ = can; }  // bez amunicji Rzucacz podchodzi walczyć
    void SummonSupport(Vector3 playerPos);               // testowanie: ta walka od nowa, jak po drugim mini bossie
    std::vector<SupportBrain::Healed> TakeHeals() { std::vector<SupportBrain::Healed> h; h.swap(heals_); return h; }
    // Liczby butelki, którą rzuca przeciwnik i
    RangedRules BottleRules(int i) const { return active_[i]->SupportRole() == Role::Thrower ? SupportBrain::BottleRules(support_) : ranged_; }

    // --- presja: rośnie z każdym pokonanym mini bossem (PressureRules.hpp) ---
    void SetPressureRules(const PressureRules& rules) { pressure_ = rules; }
    int Pressure() const;                                // 0 = jak na początku gry
    void CyclePressure();                                // testowanie: o poziom wyżej, po najwyższym od zera
    bool PressureForced() const { return forcedPressure_ >= 0; }

    // --- portal i arena bossa ---
    enum class Gate { None, ToArena, Back };
    Gate OpenGate() const { return gate_; }              // portal, w który gracz może teraz wejść
    void SetBossMap(const std::string& mapWithArena);    // "" = ta mapa nie ma areny, więc portali nie będzie
    void EnterArena(const GameMap* arena, Vector3 playerPos);
    void LeaveArena(const GameMap* map, Vector3 playerPos);
    bool InArena() const { return inArena_; }
    // Główny boss (glowny = 1): zaraz po mini bossie, jeśli gracz ma za sobą dość walk ([boss] glowny_po_walkach)
    bool HasMainBoss() const { return MainBoss() != nullptr; }
    bool TakeMainStart() { const bool s = mainStarted_; mainStarted_ = false; return s; }  // właśnie przyszedł: gracz odzyskuje siły
    void SummonMainBoss() { SummonPortal(); mainNext_ = gate_ == Gate::ToArena && HasMainBoss(); }  // portal prosto do niego, bez mini bossa
    int MainBeaten() const { return mainBeaten_; }
    void SummonPortal();                                 // testowanie: portal od razu, bez kończenia walki
    void OnPlayerRespawned();
    // Druga broń dla wyglądu z tego pliku .glb: przeciwnik losuje przy każdym pojawieniu się
    void AddWeapon(const std::string& characterGlb, const Weapon* weapon)
    {
        for (auto& d : all_) if (d->ModelPath() == characterGlb) d->AddWeapon(weapon);
    }

    // Mapa z Blendera: miejsca pojawiania się (znaczniki WROG), ściany i omijanie przeszkód.
    // Bez mapy (nullptr albo niewczytana) przeciwnicy stają na łuku wokół środka areny
    void SetMap(const GameMap* map) { map_ = map; }
    // Obecna walka od nowa, np. po zmianie mapy
    void Restart(Vector3 playerPos) { lastTarget_ = playerPos; --fight_; --round_; NextPool(); }

    // Nowa gra: od pierwszej walki, licznik pokonanych od zera
    void StartOver(Vector3 playerPos) { defeated_ = bossesBeaten_ = mainBeaten_ = 0; mainNext_ = mainStarted_ = false; forcedPressure_ = -1; fight_ = round_ = 1; Restart(playerPos); }

    // Ustawienia z pliku. fightsPerExtra: co ile walk dodatkowy przeciwnik (0 = zawsze jeden)
    void SetRules(float fightsPerExtra, float maxAtOnce) { fightsPerExtra_ = (int)fightsPerExtra; maxAtOnce_ = (int)maxAtOnce; }
    void SetRanged(const RangedRules& rules) { ranged_ = rules; }
    const RangedRules& Ranged() const { return ranged_; }
    void SetPress(const PressRules& rules) { press_ = rules; }
    const PressRules& Press() const { return press_; }
    // Przeciwnik i właśnie odepchnął gracza: może od razu skoczyć za nim
    void OnShoveLanded(int i);
    void SetBossRules(const BossRules& rules);
    void OnSettingsChanged(bool reset);

    void Update(const Player& target, float dt);
    void ResolveCollisions(Player& player, float personalSpace);
    void Draw() const;
    void DrawLabels(const Camera3D& cam, bool testInfo = true) const;

    int Count() const { return (int)active_.size(); }    // ilu przeciwników ma obecna pula
    Dummy& operator[](int i) { return *active_[i]; }
    const Dummy& operator[](int i) const { return *active_[i]; }
    std::vector<std::unique_ptr<Dummy>>& All() { return all_; }  // także ci spoza obecnej puli
    std::vector<Dummy*> Everyone() const;                // i jeszcze bossowie (np. wczytanie ustawień)
    int Defeated() const { return defeated_; }           // pokonani od początku gry
    int Fight() const { return fight_; }                 // numer obecnej walki, od 1. Walki z bossami się nie liczą
    int Round() const { return round_; }                 // to samo razem z bossami: życie i amunicja po rundzie
    int BossesBeaten() const { return bossesBeaten_; }   // w tej grze

    // Cel locka: żywy przeciwnik w zasięgu, najbliżej kierunku patrzenia kamery. Raz wybrany cel
    // zostaje, dopóki żyje i jest w zasięgu. -1 = brak
    int PickTarget(int current, Vector3 from, float cameraYaw, float range) const;
    // Najbliższy żywy przeciwnik (-1 = brak)
    int Nearest(Vector3 from) const;
    // Strona ciosu, który dojdzie najszybciej (dla auto-bloku gracza), -1 = nikt nie atakuje
    int ThreatSide() const;

private:
    std::vector<std::unique_ptr<Dummy>> all_;   // po jednym na wygląd
    std::vector<Dummy*> active_;                // obecna pula, wskaźniki do all_
    std::vector<bool> counted_;                 // śmierć już policzona
    int defeated_ = 0;
    int fight_ = 0;
    int round_ = 0;
    std::vector<std::unique_ptr<Dummy>> helpers_;  // przeszkadzajki
    Model medicGear_{}, throwerGear_{};
    const Weapon *medicWeapon_ = nullptr, *throwerWeapon_ = nullptr;
    SupportRules support_;
    bool playerCanShoot_ = true, supportTest_ = false;
    std::vector<SupportBrain::Healed> heals_;
    struct Pulse { Vector3 at; float t; bool ring; };  // krąg leczenia i krzyżyki nad wyleczonymi
    std::vector<Pulse> pulses_;
    int SupportCount() const;                   // ilu w tej walce
    int Stage() const;                          // ile mini bossów gracz ma za sobą; na mapie bez areny liczą się walki
    PressureRules pressure_;
    int forcedPressure_ = -1;                   // CyclePressure
    void UpdateSupport(const Player& target, float dt);
    void DrawSupport() const;
    std::vector<std::unique_ptr<Dummy>> bosses_;
    std::string bossMap_;
    BossRules bossRules_;
    Gate gate_ = Gate::None;
    bool inArena_ = false;
    int bossesBeaten_ = 0;
    int mainBeaten_ = 0;                        // pokonani główni bossowie w tej grze
    bool mainNext_ = false, mainStarted_ = false;
    Dummy* PickBoss() const;                    // losowy mini boss tej mapy, nullptr = nie ma
    Dummy* MainBoss() const;
    bool MainDue() const { return bossRules_.mainAfter > 0.0f && (float)fight_ >= bossRules_.mainAfter * (float)(mainBeaten_ + 1); }
    void StartMainBoss();
    void StartActive(const std::vector<Dummy*>& enemies);
    int fightsPerExtra_ = 3;
    int maxAtOnce_ = 6;
    const GameMap* map_ = nullptr;
    Vector3 lastTarget_{0, 0, 0};               // gdzie był gracz: nowa pula pojawia się blisko niego

    // Ataki dystansowe: jeden zegar dla całej puli, więc są rzadkie bez względu na liczbę przeciwników
    RangedRules ranged_;
    float rangedTimer_ = 0.0f;                  // s do następnego
    float backOffTimer_ = 0.0f;                 // to samo bez wpływu agresji: wcześniej nikt nie odchodzi na odległość ataku
    float rangedWait_ = 0.0f;                   // s czekania na kogoś w dobrej odległości
    bool rangedSecond_ = false;                 // następny może zacząć, zanim poprzedni skończy
    void UpdateRanged(const Player& target, float dt);
    // Odepchnięcie napierającego gracza i doskok zaraz po nim, poza zegarem ataków dystansowych
    PressRules press_;
    Dummy* leaper_ = nullptr;                   // odepchnął i czeka na doskok
    float leaperTime_ = 0.0f;                   // s, przez które jeszcze może go zacząć
    void UpdateShove(const Player& target, float dt);
    bool LaneClear(int from, Vector3 to) const; // nic nie stoi na drodze: ani ściana, ani inny przeciwnik

    // Pokonany leży jeszcze chwilę na arenie, potem znika i czeka na koniec puli
    bool OnArena(int i) const { return active_[i]->Body().IsAlive() || active_[i]->Body().DeathTime() < active_[i]->respawnDelay; }
    void NextPool();
    bool HasMap() const { return map_ && map_->IsLoaded(); }
    std::vector<GameMap::Spot> SpawnSpots(int count) const;
};
