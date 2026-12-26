#pragma once

#include <array>

class Player;

// Liczby drzewka umiejętności, sekcja [umiejetnosci] w ustawienia.ini (float, bo tak czyta je Settings)
struct SkillRules {
    float pointsPerRound = 1.0f;
    float segments = 5.0f;       // ile razy powtarza się układ: cztery ścieżki i węzeł
    float levels = 3.0f;         // punktów w ścieżce, które otwierają węzeł
    float damage = 2.0f;         // %
    float attackSpeed = 2.0f;    // %
    float stamina = 10.0f;
    float health = 10.0f;        // punkty z ekranu: Player::HP_SHOWN punktów = 1 w "zycie"
    float hubCost = 1.0f;        // punkty umiejętności
    float hubDamage = 5.0f;
    float hubAttackSpeed = 5.0f;
    float hubStamina = 20.0f;
    float hubHealth = 20.0f;
    // Modyfikatory z węzłów: [Skill][który], za każdy poziom. Leczenie w punktach z ekranu, reszta w %
    float mods[4][2] = {{10.0f, 10.0f}, {20.0f, 10.0f}, {20.0f, 20.0f}, {10.0f, 10.0f}};
    float modStun = 1.0f;        // s
};

enum class Skill { Damage, AttackSpeed, Stamina, Health };  // kolejność ścieżek od lewej, jak na szkicu
constexpr int SKILL_COUNT = 4;

// Modyfikatory ścieżek, po dwa na każdą:
//  - siła ataku: szansa na ogłuszenie białą bronią | tańsze ciosy bronią dwuręczną
//  - szybkość ataku: szybsze poruszanie się | tańsze ciosy bronią jednoręczną
//  - stamina: szybsze odnawianie | krótsze wycieńczenie
//  - zdrowie: apteczki leczą mocniej | apteczki wypadają częściej
constexpr int MOD_COUNT = 2;
constexpr int MOD_TIERS = 5;

// Punkt drzewka: poziom ścieżki albo węzeł na końcu segmentu
struct SkillNode {
    int segment = 0;
    int path = 0;   // Skill, HUB = węzeł z bonusem do wszystkiego
    int level = 0;
    static constexpr int HUB = -1;
    bool IsHub() const { return path == HUB; }
    bool operator==(const SkillNode& o) const { return segment == o.segment && path == o.path && level == o.level; }
};

// Umiejętności pasywne jednej rozgrywki. Segment to cztery ścieżki, które schodzą się w węźle. Węzeł otwiera
// pełna dowolna ścieżka segmentu, a sam otwiera następny segment. Do pominiętych punktów można wrócić.
// Kupiony węzeł daje po jednym modyfikatorze z każdej pełnej ścieżki swojego segmentu, także zapełnionej później.
// Ten sam modyfikator wzięty kolejny raz ma wyższy poziom.
class SkillTree {
public:
    static constexpr int MAX_SEGMENTS = 20;

    // Statystyki postaci z pliku ustawień, bez umiejętności
    struct Base {
        float maxHp, maxStamina, staminaRegen, exhaustedDelay, moveSpeedBuff, attackSpeedBuff, damageBuff;
        static Base Of(const Player& player);
        void Restore(Player& player) const;
    };

    void SetRules(const SkillRules& rules);
    const SkillRules& Rules() const { return rules_; }
    int Segments() const { return segments_; }
    int Levels() const { return levels_; }

    int Points() const { return points_; }
    void AddPoints(int count) { points_ += count; }
    int PointsToEnd() const { return segments_ * (levels_ + hubCost_); }  // tyle kosztuje najkrótsza droga do ostatniego węzła, razem z nim

    enum class State { Taken, Available, NoPoints, NeedsPrevious, NeedsPath, NeedsHub };
    State StateOf(const SkillNode& node) const;
    int Cost(const SkillNode& node) const { return node.IsHub() ? hubCost_ : 1; }
    bool Take(const SkillNode& node);  // false = niedostępny

    float NodeBonus(const SkillNode& node, Skill skill) const;  // % albo punkty
    float Bonus(Skill skill) const;                             // suma ze wszystkich wykupionych

    int PendingPath(int segment) const;  // ścieżka, z której można teraz wybrać modyfikator, -1 = żadna
    int Choice(int segment, int path) const { return mods_[segment][path] - 1; }  // wybrany modyfikator, -1 = brak
    bool ChooseMod(int segment, int path, int mod);
    int ModTier(Skill skill, int mod) const;                 // 0 = nie ma, najwyżej MOD_TIERS
    float ModValue(Skill skill, int mod, int tier) const;    // % albo punkty z ekranu
    float ModValue(Skill skill, int mod) const { return ModValue(skill, mod, ModTier(skill, mod)); }

    // Statystyki gracza = base + umiejętności
    void Apply(Player& player, const Base& base) const;

private:
    SkillRules rules_;
    int segments_ = 5, levels_ = 3, hubCost_ = 1;
    int points_ = 0;
    std::array<std::array<int, SKILL_COUNT>, MAX_SEGMENTS> taken_{};  // poziomy w ścieżkach
    std::array<bool, MAX_SEGMENTS> hubs_{};
    std::array<std::array<int, SKILL_COUNT>, MAX_SEGMENTS> mods_{};   // 0 = nie wybrano, inaczej numer modyfikatora + 1
};
