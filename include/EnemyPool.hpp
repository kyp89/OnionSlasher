#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

#include "Dummy.hpp"

// Pula przeciwników: kto jest teraz na arenie.
//  - pierwsi przeciwnicy (soloCount) przychodzą pojedynczo
//  - potem każda pula jest losowana: jeden przeciwnik albo dwóch naraz (duoChance)
//  - następna pula pojawia się dopiero, gdy cała obecna jest pokonana (po respawnDelay z [ai])
// Każde miejsce w puli to osobny Dummy, więc obaj mogą mieć ten sam wygląd.
class EnemyPool {
public:
    static constexpr int MAX = 2;

    bool Load(const std::vector<std::pair<std::string, const Weapon*>>& variants, Shader shader);
    void Unload();

    // Ustawienia z pliku. soloCount: ilu pokonanych, zanim zacznie się losowanie; duoChance: % szans na dwóch
    void SetRules(float soloCount, float duoChance) { soloCount_ = (int)soloCount; duoChance_ = duoChance; }
    void OnSettingsChanged(bool reset);

    void Update(const Player& target, float dt);
    void ResolveCollisions(Player& player, float personalSpace);
    void Draw() const;
    void DrawLabels(const Camera3D& cam) const;

    int Count() const { return count_; }                 // ilu przeciwników ma obecna pula (1 albo 2)
    Dummy& operator[](int i) { return slots_[i]; }
    const Dummy& operator[](int i) const { return slots_[i]; }
    std::array<Dummy, MAX>& Slots() { return slots_; }   // także nieużywane miejsce (np. wczytanie ustawień)
    int Defeated() const { return defeated_; }           // pokonani od początku gry

    // Cel locka: żywy przeciwnik w zasięgu, najbliżej kierunku patrzenia kamery. Raz wybrany cel
    // zostaje, dopóki żyje i jest w zasięgu. -1 = brak
    int PickTarget(int current, Vector3 from, float cameraYaw, float range) const;
    // Najbliższy żywy przeciwnik (-1 = brak)
    int Nearest(Vector3 from) const;
    // Strona ciosu, który dojdzie najszybciej (dla auto-bloku gracza), -1 = nikt nie atakuje
    int ThreatSide() const;

private:
    std::array<Dummy, MAX> slots_;
    std::array<bool, MAX> counted_{};   // śmierć już policzona
    int count_ = 1;
    int defeated_ = 0;
    int soloCount_ = 3;
    float duoChance_ = 50.0f;

    // Pokonany leży jeszcze chwilę na arenie, potem znika i czeka na koniec puli
    bool OnArena(int i) const { return slots_[i].Body().IsAlive() || slots_[i].Body().DeathTime() < slots_[i].respawnDelay; }
    void NextPool();
};
