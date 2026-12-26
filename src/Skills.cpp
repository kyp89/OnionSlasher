#include "Skills.hpp"

#include "Player.hpp"

#include <algorithm>
#include <cmath>

SkillTree::Base SkillTree::Base::Of(const Player& p)
{
    return {p.maxHp, p.maxStamina, p.staminaRegen, p.exhaustedDelay, p.moveSpeedBuff, p.attackSpeedBuff, p.damageBuff};
}

void SkillTree::Base::Restore(Player& p) const
{
    p.maxHp = maxHp;
    p.maxStamina = maxStamina;
    p.staminaRegen = staminaRegen;
    p.exhaustedDelay = exhaustedDelay;
    p.moveSpeedBuff = moveSpeedBuff;
    p.attackSpeedBuff = attackSpeedBuff;
    p.damageBuff = damageBuff;
    p.perks = {};
}

void SkillTree::SetRules(const SkillRules& rules)
{
    rules_ = rules;
    segments_ = std::clamp((int)std::lround(rules.segments), 1, MAX_SEGMENTS);
    levels_ = std::clamp((int)std::lround(rules.levels), 1, 10);
    hubCost_ = std::max(0, (int)std::lround(rules.hubCost));
}

SkillTree::State SkillTree::StateOf(const SkillNode& n) const
{
    if (n.IsHub()) {
        if (hubs_[n.segment]) return State::Taken;
        const auto& paths = taken_[n.segment];
        if (*std::max_element(paths.begin(), paths.end()) < levels_) return State::NeedsPath;
    } else {
        const int have = taken_[n.segment][n.path];
        if (n.level < have) return State::Taken;
        if (n.segment > 0 && !hubs_[n.segment - 1]) return State::NeedsHub;
        if (n.level > have) return State::NeedsPrevious;
    }
    return points_ >= Cost(n) ? State::Available : State::NoPoints;
}

bool SkillTree::Take(const SkillNode& n)
{
    if (StateOf(n) != State::Available) return false;
    points_ -= Cost(n);
    if (n.IsHub()) hubs_[n.segment] = true;
    else ++taken_[n.segment][n.path];
    return true;
}

float SkillTree::NodeBonus(const SkillNode& n, Skill skill) const
{
    if (!n.IsHub() && n.path != (int)skill) return 0.0f;
    switch (skill) {
        case Skill::Damage:      return n.IsHub() ? rules_.hubDamage : rules_.damage;
        case Skill::AttackSpeed: return n.IsHub() ? rules_.hubAttackSpeed : rules_.attackSpeed;
        case Skill::Stamina:     return n.IsHub() ? rules_.hubStamina : rules_.stamina;
        default:                 return n.IsHub() ? rules_.hubHealth : rules_.health;
    }
}

float SkillTree::Bonus(Skill skill) const
{
    int levels = 0, hubs = 0;
    for (int s = 0; s < MAX_SEGMENTS; ++s) {
        levels += taken_[s][(int)skill];
        hubs += hubs_[s] ? 1 : 0;
    }
    return (float)levels * NodeBonus({0, (int)skill, 0}, skill) + (float)hubs * NodeBonus({0, SkillNode::HUB, 0}, skill);
}

int SkillTree::PendingPath(int segment) const
{
    if (!hubs_[segment]) return -1;
    for (int p = 0; p < SKILL_COUNT; ++p) if (taken_[segment][p] >= levels_ && mods_[segment][p] == 0) return p;
    return -1;
}

bool SkillTree::ChooseMod(int segment, int path, int mod)
{
    if (!hubs_[segment] || taken_[segment][path] < levels_ || mods_[segment][path] != 0) return false;
    mods_[segment][path] = mod + 1;
    return true;
}

int SkillTree::ModTier(Skill skill, int mod) const
{
    int tier = 0;
    for (const auto& segment : mods_) tier += segment[(int)skill] == mod + 1 ? 1 : 0;
    return std::min(tier, MOD_TIERS);
}

float SkillTree::ModValue(Skill skill, int mod, int tier) const { return rules_.mods[(int)skill][mod] * (float)tier; }

void SkillTree::Apply(Player& p, const Base& base) const
{
    base.Restore(p);
    p.maxHp += Bonus(Skill::Health) / Player::HP_SHOWN;
    p.maxStamina += Bonus(Skill::Stamina);
    // Odnawianie rośnie razem z paskiem, inaczej pełny pasek wracałby coraz dłużej
    if (base.maxStamina > 0.0f) p.staminaRegen *= p.maxStamina / base.maxStamina;
    p.attackSpeedBuff *= 1.0f + Bonus(Skill::AttackSpeed) / 100.0f;
    p.damageBuff *= 1.0f + Bonus(Skill::Damage) / 100.0f;

    p.perks.stunChance = ModValue(Skill::Damage, 0);
    p.perks.stunTime = rules_.modStun;
    p.perks.twoHandCost = std::max(0.0f, 1.0f - ModValue(Skill::Damage, 1) / 100.0f);
    p.moveSpeedBuff *= 1.0f + ModValue(Skill::AttackSpeed, 0) / 100.0f;
    p.perks.oneHandCost = std::max(0.0f, 1.0f - ModValue(Skill::AttackSpeed, 1) / 100.0f);
    p.staminaRegen *= 1.0f + ModValue(Skill::Stamina, 0) / 100.0f;
    p.exhaustedDelay /= 1.0f + ModValue(Skill::Stamina, 1) / 100.0f;
    p.perks.medkitHeal = ModValue(Skill::Health, 0) / Player::HP_SHOWN;
    p.perks.medkitChance = ModValue(Skill::Health, 1);
}
