#pragma once

#include <string>
#include <vector>

#include "BossRules.hpp"
#include "PressRules.hpp"
#include "PressureRules.hpp"
#include "RangedRules.hpp"
#include "ShockRules.hpp"
#include "Skills.hpp"
#include "SupportRules.hpp"

class Player;
class Dummy;

// Ustawienia gry, które nie są w Player/Dummy
struct GameSettings {
    float baseMoveSpeed = 2.0f;      // wspólne dla gracza i przeciwników (mnożnik prędkości ruchu)
    float baseAttackSpeed = 1.0f;    // wspólne dla gracza i przeciwników (tempo ciosów)
    float personalSpace = 1.6f;      // minimalna odległość między postaciami (m)
    float lockRange = 15.0f;         // maksymalna odległość locka (m)
    float playerRespawnDelay = 3.0f; // s po śmierci gracza
    float parryHitStop = 0.1f;       // s zatrzymania akcji po paradzie
    float roundHealTo = 0.5f;        // część maks. życia, do której wraca po rundzie, jeśli jest niżej
    float roundMedkits = 1.0f;       // apteczki po rundzie dla gracza, który nie ma żadnej, w granicach medkitMax
    float medkitChance = 30.0f;      // % szans, że pokonany przeciwnik upuści apteczkę
    float medkitHeal = 0.4f;         // część maks. życia, którą oddaje apteczka
    float medkitLife = 15.0f;        // s, po których leżąca apteczka znika (0 = nigdy)
    float medkitMax = 3.0f;          // tyle apteczek naraz może nosić gracz
    float fightsPerExtra = 3.0f;     // co ile walk dochodzi dodatkowy przeciwnik (0 = zawsze jeden)
    float maxEnemies = 6.0f;         // najwyżej tylu naraz (i nie więcej niż różnych wyglądów)
    float combatLog = 1.0f;          // 1 = rejestrator walki (CombatLog)
    float hiddenOpacity = 0.3f;      // krycie obiektu, który zasłania gracza (1 = zawsze zwykły)
    float hipCone = 20.0f;           // strzał bez celowania: szukanie przeciwnika, stopnie
    float aimSnap = 35.0f;           // początek celowania: obrót kamery do przeciwnika, stopnie
    float aimSensitivity = 0.5f;     // czułość kamery przy celowaniu
    RangedRules ranged;              // ataki dystansowe przeciwników
    PressRules press;                // odpychanie napierającego gracza
    PressureRules pressure;          // coraz śmielsi przeciwnicy po kolejnych bossach
    BossRules boss;                  // portale i ataki bossów
    SupportRules support;            // Sanitariusz i Rzucacz butelek
    ShockRules shock;                // porażenie prądem
    SkillRules skills;               // drzewko umiejętności gracza
    float wheelSpeed = 0.2f;         // tempo gry przy otwartym kole broni
};

// Plik ustawień (assets/ustawienia.ini): "klucz = wartość", sekcje [tempo] [strzelanie] [dwurecz] [gracz] [przeciwnik] [ai] [dystans] [przeszkadzajki] [sanitariusz] [rzucacz] [boss] [porazenie] [umiejetnosci] [modyfikatory] [gra],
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
