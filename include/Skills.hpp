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
};

enum class Skill { Damage, AttackSpeed, Stamina, Health };  // kolejność ścieżek od lewej, jak na szkicu
constexpr int SKILL_COUNT = 4;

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
class SkillTree {
public:
    static constexpr int MAX_SEGMENTS = 20;

    // Statystyki postaci z pliku ustawień, bez umiejętności
    struct Base {
        float maxHp, maxStamina, staminaRegen, attackSpeedBuff, damageBuff;
        static Base Of(const Player& player);
        void Restore(Player& player) const;
    };

    void SetRules(const SkillRules& rules);
    const SkillRules& Rules() const { return rules_; }
    int Segments() const { return segments_; }
    int Levels() const { return levels_; }

    int Points() const { return points_; }
    void AddPoints(int count) { points_ += count; }

    enum class State { Taken, Available, NoPoints, NeedsPrevious, NeedsPath, NeedsHub };
    State StateOf(const SkillNode& node) const;
    int Cost(const SkillNode& node) const { return node.IsHub() ? hubCost_ : 1; }
    bool Take(const SkillNode& node);  // false = niedostępny

    float NodeBonus(const SkillNode& node, Skill skill) const;  // % albo punkty
    float Bonus(Skill skill) const;                             // suma ze wszystkich wykupionych
    // Statystyki gracza = base + umiejętności
    void Apply(Player& player, const Base& base) const;

private:
    SkillRules rules_;
    int segments_ = 5, levels_ = 3, hubCost_ = 1;
    int points_ = 0;
    std::array<std::array<int, SKILL_COUNT>, MAX_SEGMENTS> taken_{};  // poziomy w ścieżkach
    std::array<bool, MAX_SEGMENTS> hubs_{};
};
