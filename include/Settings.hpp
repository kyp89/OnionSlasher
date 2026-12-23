#pragma once

#include <string>
#include <vector>

class Player;
class Dummy;

// Ustawienia gry, które nie są w Player/Dummy
struct GameSettings {
    float personalSpace = 1.6f;      // minimalna odległość między postaciami (m)
    float lockRange = 15.0f;         // maksymalna odległość locka (m)
    float playerRespawnDelay = 3.0f; // s po śmierci gracza
    float parryHitStop = 0.1f;       // s zatrzymania akcji po paradzie
    float winHeal = 0.5f;            // część maks. życia odzyskiwana po wygranym pojedynku
    float winGrowth = 0.1f;          // o ile rośnie maks. życie i stamina po każdej wygranej (0.1 = 10%)
    float soloEnemies = 3.0f;        // ilu pierwszych przeciwników przychodzi pojedynczo
    float duoChance = 50.0f;         // % szans, że kolejna pula to dwóch przeciwników naraz
};

// Plik ustawień (assets/ustawienia.ini): "klucz = wartość", sekcje [gracz] [przeciwnik] [ai] [gra],
// komentarze zaczynają się od # lub ;. Brakujące klucze zostają przy wartościach z kodu.
// W grze: F5 wczytuje plik ponownie.
class Settings {
public:
    // Wczytuje plik i nadpisuje wartości. Zwraca false, gdy pliku nie ma.
    bool LoadAndApply(const std::string& path, Player& player, Dummy& dummy, GameSettings& game);
    // Zapisuje bieżące wartości (z komentarzami) - przydatne do wygenerowania pliku od zera
    bool Write(const std::string& path, Player& player, Dummy& dummy, GameSettings& game);

    // Komunikat o ostatnim wczytaniu (w bieżącym języku)
    std::string LastMessage() const;

    // Przepisuje parametry postaci (sekcja [przeciwnik]/[gracz]) z jednej postaci na drugą
    static void CopyCharacter(Player& from, Player& to);

private:
    struct Param { std::string section; const char* key; float* value; const char* comment; };
    std::vector<Param> Bind(Player& player, Dummy& dummy, GameSettings& game);
    bool lastFound_ = false;
    int lastApplied_ = 0;
    bool lastUnknown_ = false;
    std::string lastPath_;
};
