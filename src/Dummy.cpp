#include "Dummy.hpp"

#include "GameInput.hpp"
#include "Lang.hpp"
#include "Settings.hpp"
#include "ShockArcs.hpp"
#include "Ui.hpp"

#include <raymath.h>
#include <cmath>

bool Dummy::Load(const std::vector<std::pair<std::string, const Weapon*>>& variants, Shader shader, Vector3 spawn, float yaw)
{
    bodies_.clear();
    models_.clear();
    ownWeapons_.clear();
    for (const auto& v : variants) {
        auto body = std::make_unique<Player>();
        body->tint = WHITE;                  // postacie z Blendera mają własny wygląd - bez zabarwienia
        body->maxStamina = 50.0f;            // przeciwnik ma połowę staminy gracza
        if (!body->Load(v.first, v.second, shader)) {
            TraceLog(LOG_WARNING, "Przeciwnik: pomijam wariant %s", v.first.c_str());
            continue;
        }
        bodies_.push_back(std::move(body));
        models_.push_back(v.first);
        ownWeapons_.push_back(v.second);
    }
    if (bodies_.empty()) {
        bodies_.push_back(std::make_unique<Player>());  // pusty, żeby Body() zawsze było poprawne
        models_.push_back("");
        ownWeapons_.push_back(nullptr);
        return false;
    }
    Spawn(spawn, yaw);
    return true;
}

void Dummy::Spawn(Vector3 position, float yaw)
{
    spawn_ = position;
    spawnYaw_ = yaw;
    cur_ = GetRandomValue(0, (int)bodies_.size() - 1);  // losowo: dynia, burak, burak z cygarem...
    if (bossStats_) SetPhase(0);
    recharge_ = -1.0f;
    phaseEnded_ = false;
    Body().shockReady = true;
    Body().Respawn(spawn_, spawnYaw_);
    if (!weapons_.empty()) {
        const int pick = GetRandomValue(0, (int)weapons_.size());
        Body().SetWeapon(pick == 0 ? ownWeapons_[cur_] : weapons_[pick - 1]);
    }
    Body().SetMeleeTwoHanded(false);
    gripsBack_ = !(isBoss_ && boss_.isMain) && (float)GetRandomValue(0, 9999) / 100.0f < twoHandChance;
    gripTimer_ = 0.0f;
    view_.yaw = spawnYaw_;
    attackCooldown_ = 1.5f;
    comboTimer_ = -1.0f;
    backOff_ = 0.0f;
    press_ = 0.0f;
    sincePressed_ = 99.0f;
    holdBlock_ = parryPlan_ = pendingDodge_ = false;
    focus_ = maxFocus;
    lastFamily_ = -1;
    varietyStreak_ = 0;
    Body().SetPoise(false);
    brain_.Reset(bossRules_);
    if (role_ != Role::Fighter) support_.Reset(supportRules_);
    order_ = {};
    punish_ = 0.0f;
    targetWasBusy_ = false;
}

float Dummy::OwnAggression() const
{
    const float own = isBoss_ ? bossRules_.aggression
                    : role_ == Role::Medic ? supportRules_.medicAggression
                    : role_ == Role::Thrower ? supportRules_.throwerAggression : 1.0f;
    return std::fmax(aggression * own, 0.0f);
}

float Dummy::Aggression() const
{
    return OwnAggression() * (1.0f + (isBoss_ ? bossRules_.nextAggression / 100.0f : pressureRules_.aggression) * (float)pressure_);
}

void Dummy::Think(const SupportView& view, float dt)
{
    // szybsze leczenie działałoby jak dłuższe paski życia, więc presja go nie dotyczy
    order_ = support_.Update(*this, role_, view, supportRules_, role_ == Role::Medic ? OwnAggression() : Aggression(), dt);
}

void Dummy::SetRole(Role role, const Model* gear, const Weapon* weapon)
{
    SetSupportStats(false, supportRules_);
    role_ = role;
    SetSupportStats(true, supportRules_);
    weapons_.clear();
    for (size_t i = 0; i < bodies_.size(); ++i) {
        bodies_[i]->SetGear(gear);
        if (!weapon) continue;
        ownWeapons_[i] = weapon;
        bodies_[i]->SetWeapon(weapon);
    }
}

void Dummy::SetSupportStats(bool on, const SupportRules& rules)
{
    const bool medic = role_ == Role::Medic;
    if (on != supportStats_ && role_ != Role::Fighter) {
        if (on) supportRules_ = rules;  // zdejmuje się tymi samymi liczbami, którymi się założyło
        const float health = std::fmax(medic ? supportRules_.medicHealth : supportRules_.throwerHealth, 0.05f);
        for (auto& b : bodies_) {
            b->maxHp = on ? b->maxHp * health : b->maxHp / health;
            b->moveSpeedBuff = on ? (medic ? supportRules_.medicSpeed : supportRules_.throwerSpeed) : 1.0f;
        }
        supportStats_ = on;
    }
    if (on) supportRules_ = rules;
}

void Dummy::SetBossStats(bool on, const BossRules& rules)
{
    if (on) bossRules_ = rules;  // zdejmuje się tymi samymi liczbami, którymi się założyło
    if (!isBoss_ || on == bossStats_) return;
    bossStats_ = on;
    const auto scale = [on](float& v, float by) { v = on ? v * by : v / by; };
    for (auto& b : bodies_) {
        if (PhaseCount() > 1 || !boss_.phases.empty()) {  // stałe życie faz zamiast mnożnika
            if (on) plainHp_ = b->maxHp;
            else b->maxHp = plainHp_;
        } else scale(b->maxHp, boss_.hp * (1.0f + (float)bossLevel_ * bossRules_.nextHealth / 100.0f));
        b->damageBuff = on ? 1.0f + (float)bossLevel_ * bossRules_.nextDamage / 100.0f : 1.0f;
        b->bulletHealth = on ? bossRules_.bulletHealth / 100.0f : 0.0f;
        scale(b->maxStamina, boss_.stamina);
        scale(b->modelScale, boss_.size);
        scale(b->hitRadius, boss_.size);
        scale(b->hitHeightMax, boss_.size);
        b->stunChanceTaken = on ? rules.stunChance / 100.0f : 1.0f;
    }
    scale(maxFocus, boss_.focus);
    scale(engageDistance, boss_.size);
    scale(tooCloseDistance, boss_.size);
    if (on) SetPhase(phase_);
}

void Dummy::SetPhase(int phase)
{
    phase_ = phase;
    brain_.SetPhase(phase);
    if (boss_.phases.empty()) return;
    for (auto& b : bodies_) {
        b->maxHp = boss_.phases[phase];
        b->lastBreath = phase + 1 < (int)boss_.phases.size();
    }
}

void Dummy::BreakBag()
{
    brain_.BreakBag(bossRules_);
    Body().shockReady = false;
}

void Dummy::Draw() const
{
    Body().Draw();
    if (!isBoss_ || !Body().IsAlive()) return;
    const float t = (float)GetTime();
    if (recharge_ >= 0.0f) shockarcs::Around(Body().Position(), Body().hitRadius * 1.2f, Body().hitHeightMax * 1.2f, t, 14, 0.016f);
    if (boss_.bagRadius <= 0.0f || !Body().IsTargetable()) return;
    const Vector3 bag = BagWorld();
    if (!brain_.BagBroken()) { shockarcs::Sparks(bag, BagRadius() * 1.5f, t, 2, 0.007f); return; }
    for (int i = 0; i < 6; ++i) {  // uszkodzona dymi
        const float k = std::fmod(t * 0.7f + (float)i / 6.0f, 1.0f);
        DrawSphereEx({bag.x + 0.12f * std::sin(t * 2.0f + (float)i * 2.1f) * k, bag.y + 1.1f * k, bag.z + 0.12f * std::cos(t * 1.7f + (float)i) * k},
                     0.05f + 0.13f * k, 6, 8, Fade(Color{60, 60, 65, 255}, 0.55f * (1.0f - k)));
    }
}

void Dummy::SetBossLevel(int beaten)
{
    const BossRules rules = bossRules_;
    SetBossStats(false, rules);
    bossLevel_ = beaten;
    SetBossStats(true, rules);
}

void Dummy::Unload()
{
    for (auto& b : bodies_) b->Unload();
}

void Dummy::OnSettingsChanged(bool reset)
{
    // plik ustawień trafia do aktywnego wariantu - przepisz te same wartości pozostałym
    for (auto& b : bodies_) {
        if (b.get() != &Body()) Settings::CopyCharacter(Body(), *b);
        b->OnSettingsChanged(reset);
    }
    focus_ = reset ? maxFocus : std::fmin(focus_, maxFocus);
}

float Dummy::LoseFocus(float amount)
{
    const float before = focus_;
    focus_ = std::fmax(0.0f, focus_ - amount);
    sinceFocusLoss_ = 0.0f;
    return before - focus_;
}

float Dummy::OnPlayerAttack(int family, float strength)
{
    if (family < 0 || !Body().IsAlive()) return 0.0f;
    float loss;
    if (family == lastFamily_) {
        loss = focusLossRepeat;  // przewidywalne -> mały spadek
        varietyStreak_ = 0;
    } else {
        ++varietyStreak_;        // kolejna zmiana rodzaju ataku -> coraz większy spadek
        loss = std::fmin(focusLossVariety * (float)varietyStreak_, focusLossVarietyMax);
    }
    lastFamily_ = family;
    return LoseFocus(loss * strength);
}

float Dummy::OnPlayerParried()
{
    if (!Body().IsAlive()) return 0.0f;
    return LoseFocus(focusLossParried);
}

float Dummy::OnPlayerDefended()
{
    if (!Body().IsAlive()) return 0.0f;
    return LoseFocus(focusLossDefended);
}

float Dummy::OnShot(float seconds)
{
    if (!isBoss_ || !Body().IsAlive()) return 0.0f;
    return LoseFocus(maxFocus * bossRules_.bulletFocus / 100.0f * seconds);
}

void Dummy::Update(const Player& target, float dt, const Vector3* waypoint)
{
    InputState in;

    backOff_ = std::fmax(0.0f, backOff_ - dt);
    Body().staminaPace = std::fmax(Aggression(), 0.1f);  // bez tego przy większej agresji brakowałoby mu staminy na ciosy

    // --- skupienie wraca w spokoju ---
    sinceFocusLoss_ += dt;
    if (sinceFocusLoss_ >= focusRegenDelay) focus_ = std::fmin(maxFocus, focus_ + focusRegen * dt);

    // --- śmierć / odrodzenie ---
    if (!Body().IsAlive()) {
        if (autoRespawn && Body().DeathTime() >= respawnDelay) {
            ++deaths_;
            Spawn(spawn_, spawnYaw_);
        }
        Body().Update(in, view_, dt);
        return;
    }

    const Vector3 me = Body().Position();
    const Vector3 tp = target.Position();
    Vector3 to = {tp.x - me.x, 0.0f, tp.z - me.z};
    const float dist = Vector3Length(to);
    // Unik gracza: manekin na chwilę go "gubi" i dopiero po opóźnieniu odwraca się za nim
    if (target.IsDodging() && !targetWasDodging_) lookFreeze_ = dodgeReactionDelay;
    targetWasDodging_ = target.IsDodging();
    lookFreeze_ = std::fmax(0.0f, lookFreeze_ - dt);
    if (dist > 0.001f && lookFreeze_ <= 0.0f) view_.yaw = std::atan2(to.x, to.z);  // "patrzy" na gracza
    if (waypoint) view_.yaw = std::atan2(waypoint->x - me.x, waypoint->z - me.z);           // albo tam, którędy obchodzi ścianę
    const bool going = order_.kind == SupportBrain::Order::Go, holding = order_.kind == SupportBrain::Order::Hold;
    if (going && !waypoint) view_.yaw = std::atan2(order_.to.x - me.x, order_.to.z - me.z);
    Body().SetLock(holding, order_.to);  // stoi, ale obraca się za celem

    if (!target.IsAlive()) {  // gracz leży - stój i czekaj
        if (isBoss_) brain_.Cancel(Body(), bossRules_);
        holdBlock_ = false;
        Body().Update(in, view_, dt);
        return;
    }

    // --- torba i koniec fazy bossa ---
    if (isBoss_) {
        brain_.UpdateBag(dt);
        Body().shockReady = !brain_.BagBroken();
        if (Body().IsDowned()) {
            if (recharge_ < 0.0f) {
                recharge_ = 0.0f;
                phaseEnded_ = true;
                brain_.Cancel(Body(), bossRules_);
                SetPhase(phase_ + 1);
            }
            recharge_ += dt;
            Body().Recharge(Body().maxHp * std::fmin(recharge_ / std::fmax(bossRules_.phaseTime, 0.1f), 1.0f));
            if (recharge_ >= bossRules_.phaseTime) {
                Body().StandUp();
                focus_ = maxFocus;
                recharge_ = -1.0f;
            }
            holdBlock_ = pendingDodge_ = false;
            comboTimer_ = -1.0f;
            press_ = 0.0f;
            Body().Update(in, view_, dt);
            return;
        }
    }

    // --- atak specjalny bossa ---
    brain_.aggression = Aggression();
    if (isBoss_ && brain_.Update(Body(), target, boss_, bossRules_, waypoint, in, view_.yaw, dt)) {
        holdBlock_ = pendingDodge_ = false;
        comboTimer_ = -1.0f;
        attackCooldown_ = std::fmax(attackCooldown_, 0.8f);
        Body().Update(in, view_, dt);
        return;
    }

    // --- Sanitariusz leczy, Rzucacz rzuca: stoi i nie przerywa sobie obroną ---
    if (holding && Body().IsThrowing()) {
        holdBlock_ = pendingDodge_ = false;
        Body().Update(in, view_, dt);
        return;
    }

    // --- odepchnięcie, atak dystansowy: do wybicia / wypuszczenia butelki obraca się za graczem, poza tym nic nie robi ---
    if (Body().IsLeaping() || Body().IsThrowing() || Body().IsShoving()) {
        if (lookFreeze_ <= 0.0f) Body().AimLeap(tp);
        holdBlock_ = pendingDodge_ = false;
        comboTimer_ = -1.0f;
        Body().Update(in, view_, dt);
        return;
    }

    // --- chwyt: na broń dwuręczną gracza część przeciwników odpowiada własną bronią w obu rękach ---
    if (!Body().IsHeavy()) {
        const bool want = gripsBack_ && target.IsHeavy();
        gripTimer_ = want == Body().IsTwoHanded() ? 0.0f : gripTimer_ + dt;
        if (gripTimer_ >= gripReactionDelay && Body().ToggleGrip()) gripTimer_ = 0.0f;
    }
    const bool canBlock = !target.IsHeavy() || Body().IsTwoHanded();  // jednorącz nie zatrzyma broni dwuręcznej

    // --- boss: zwykły cios ma pierwszeństwo przed obroną, inaczej napierający gracz nie dałby mu ani razu uderzyć ---
    if (isBoss_) {
        attackCooldown_ -= dt * Aggression();
        const bool ready = !Body().IsAttacking() && !Body().IsStunned() && !Body().IsDodging() && !Body().IsExhausted();
        if (attackCooldown_ <= 0.0f && dist <= engageDistance + 0.2f && !waypoint && ready) {
            in.attack = true;
            attackCooldown_ = Rand(attackCooldownMin, attackCooldownMax);
            comboTimer_ = ((float)GetRandomValue(1, 100) <= comboChance) ? 0.25f : -1.0f;
            holdBlock_ = pendingDodge_ = false;
            decidedSwing_ = target.SwingId();
            Body().Update(in, view_, dt);
            return;
        }
        if (Body().IsAttacking()) holdBlock_ = pendingDodge_ = false;
    }

    // --- obrona: decyzja raz na każdy cios gracza ---
    const int threat = target.ThreatSide();
    if (threat >= 0 && dist < 3.2f && target.SwingId() != decidedSwing_) {
        decidedSwing_ = target.SwingId();
        // szanse obrony zależą od skupienia; bez staminy na blok zostaje tylko unik
        const float f = focus_ / maxFocus;
        const bool flees = going && role_ == Role::Thrower;  // uciekający Rzucacz się nie zatrzymuje
        const float pBlock = (canBlock && !flees && Body().Stamina() >= Body().blockHitCost) ? blockChanceMax * f : 0.0f;
        float pDodge = dodgeChanceMax * f + ((pBlock == 0.0f) ? blockChanceMax * f * 0.5f : 0.0f);
        if (Body().Stamina() < Body().dodgeCost) pDodge = 0.0f;  // bez staminy nie odskoczy
        const float roll = (float)GetRandomValue(0, 9999) / 100.0f;
        holdBlock_ = roll < pBlock;
        pendingDodge_ = !holdBlock_ && roll < pBlock + pDodge;
        // część bloków to próba parady (zależna od skupienia)
        parryPlan_ = holdBlock_ && (float)GetRandomValue(0, 9999) / 100.0f < parryChanceMax * f;
    }
    if (threat < 0 || !canBlock) holdBlock_ = false;

    if (holdBlock_) {
        // parada: wciśnij blok dopiero tuż przed wejściem ostrza w fazę obrażeń
        const float tth = target.TimeToHit();
        in.block = !parryPlan_ || (tth >= 0.0f && tth <= 0.08f) || tth < 0.0f;
        Body().SetBlockHint(threat);  // auto-dobór strony bloku
    } else if (pendingDodge_) {
        in.dodge = true;
        in.move = going ? Vector2{strafeDir_ * 0.4f, 0.9f} : Vector2{strafeDir_ * 0.7f, -0.7f};  // odskok w tył i trochę w bok, a uciekający dalej w swoją stronę
        pendingDodge_ = false;
    } else {
        // --- ruch / atak ---
        if (!isBoss_) attackCooldown_ -= dt * Aggression();
        // gracz się leczy, przeładowuje albo opadł z sił: część przeciwników od razu to wykorzystuje
        const bool busy = target.IsHealing() || target.IsReloading() || target.IsExhausted();
        if (busy && !targetWasBusy_ && pressure_ > 0 && role_ == Role::Fighter && !isBoss_ &&
            Rand(0.0f, 99.99f) < pressureRules_.punish * (float)pressure_) {
            punish_ = pressureRules_.punishTime;
            attackCooldown_ = 0.0f;
            backOff_ = 0.0f;
        }
        targetWasBusy_ = busy;
        punish_ = std::fmax(0.0f, punish_ - dt);
        strafeTimer_ -= dt;
        if (strafeTimer_ <= 0.0f) {
            strafeDir_ = (GetRandomValue(0, 1) == 0) ? -1.0f : 1.0f;
            strafeTimer_ = Rand(1.0f, 2.2f);
        }

        if (going) {
            in.move = {0.0f, 1.0f};
            in.run = true;
        } else if (holding) {
            // czeka na swoją kolej
        } else if (backOff_ > 0.0f && !waypoint) {
            if (dist < backOffDistance_) in.move = {strafeDir_ * 0.2f, -1.0f};  // potem stoi i czeka na swoją kolej
        } else if (waypoint || dist > engageDistance) {
            in.move = {0.0f, 1.0f};
            in.run = dist > (punish_ > 0.0f ? engageDistance : std::fmax(runDistance - (isBoss_ ? 0.0f : pressureRules_.runCloser * (float)pressure_), engageDistance));
        } else if (dist < tooCloseDistance) {
            in.move = {0.0f, -1.0f};
        } else {
            in.move = {strafeDir_ * 0.8f, 0.0f};  // krąży wokół gracza
            const bool enoughStamina = Body().Stamina() >= Body().attackCost + staminaReserve && Body().CanAfford(Body().attackCost);
            if (attackCooldown_ <= 0.0f && !Body().IsAttacking() && enoughStamina) {
                in.attack = true;
                attackCooldown_ = Rand(attackCooldownMin, attackCooldownMax);
                comboTimer_ = ((float)GetRandomValue(1, 100) <= comboChance) ? 0.25f : -1.0f;
            }
        }
        if (comboTimer_ > 0.0f) {
            comboTimer_ -= dt;
            if (comboTimer_ <= 0.0f && Body().CanAfford(Body().comboCost)) in.attack = true;  // drugie kliknięcie -> combo
        }
    }

    Body().Update(in, view_, dt);
}

bool Dummy::Leap(const RangedRules& rules)
{
    if (holdBlock_ || !Body().StartLeap(rules)) return false;
    attackCooldown_ = Rand(attackCooldownMin, attackCooldownMax);
    return true;
}

bool Dummy::Throw(const RangedRules& rules)
{
    if (holdBlock_ || !Body().StartThrow(rules)) return false;
    attackCooldown_ = std::fmax(attackCooldown_, 0.5f);
    return true;
}

// Napieranie to czas między kolejnymi ciosami z bliska, jeśli dzieli je najwyżej rules.gap s. Po przerwie opada
void Dummy::TrackPress(const Player& target, const PressRules& rules, float dt)
{
    const Vector3 to = Vector3Subtract(Body().Position(), target.Position());
    const float dist = std::hypot(to.x, to.z);
    const bool near = dist < rules.range && target.IsAlive() && Body().IsTargetable();
    const bool strike = (target.IsAttacking() && target.SwingId() != pressSwing_) || target.ShotThisFrame();
    pressSwing_ = target.SwingId();
    sincePressed_ += dt;
    if (strike && near && Vector3DotProduct(target.Forward(), to) > 0.5f * dist) {
        if (sincePressed_ <= rules.gap) press_ += sincePressed_;
        // próg losowany równo między from a full: szansa, że już odepchnął, rośnie w tym czasie od 0 do 100%
        if (press_ <= 0.0f) shoveAt_ = Rand(std::fmin(rules.from, rules.full), rules.full);
        sincePressed_ = 0.0f;
    }
    if (sincePressed_ > rules.gap) press_ = std::fmax(0.0f, press_ - dt);
}

bool Dummy::Shove(const PressRules& rules)
{
    if (!Body().StartShove(rules)) return false;
    holdBlock_ = pendingDodge_ = false;
    comboTimer_ = -1.0f;
    press_ = 0.0f;
    sincePressed_ = 99.0f;
    return true;
}

void Dummy::DrawLabels(const Camera3D& cam, int defeated, bool testInfo) const
{
    const Vector3 p = Body().Position();
    const Vector3 head = {p.x, p.y + 2.3f, p.z};
    if (Vector3DotProduct(Vector3Subtract(head, cam.position), Vector3Subtract(cam.target, cam.position)) <= 0.0f) return;

    const Vector2 s = ui::WorldToScreen(head, cam);
    if (testInfo) {
        const char* name = TextFormat(Tr().dummyLabelFmt, defeated);
        DrawText(name, (int)s.x - MeasureText(name, 16) / 2, (int)s.y - 22, 16, RAYWHITE);
    }

    // przeszkadzajkę widać z daleka także bez F1: znak i nazwa nad paskami
    if (role_ != Role::Fighter) {
        const bool medic = role_ == Role::Medic;
        const char* name = medic ? Tr().medicName : Tr().throwerName;
        const Color color = medic ? Color{95, 235, 125, 255} : Color{255, 165, 60, 255};
        const int size = 20, w = MeasureText(name, size), x = (int)s.x - (w + 24) / 2, y = (int)s.y - (testInfo ? 46 : 26);
        DrawRectangle(x - 5, y - 4, w + 34, size + 7, Fade(BLACK, 0.6f));
        if (medic) {
            DrawRectangle(x + 6, y + 1, 6, 18, color);
            DrawRectangle(x, y + 7, 18, 6, color);
        } else {  // butelka
            DrawRectangle(x + 7, y, 4, 8, color);
            DrawRectangle(x + 4, y + 7, 10, 12, color);
        }
        DrawText(name, x + 24, y, size, color);
    }

    // paski: życie, stamina, skupienie
    const int w = 90, h = 7;
    const float fr[3] = {Body().Hp() / Body().maxHp, Body().Stamina() / Body().maxStamina, focus_ / maxFocus};
    const Color col[3] = {RED, Color{240, 200, 40, 255}, Color{60, 190, 255, 255}};
    for (int i = 0; i < 3; ++i) {
        const int y = (int)s.y + i * (h + 3);
        DrawRectangle((int)s.x - w / 2 - 1, y - 1, w + 2, h + 2, i == 1 && Body().IsExhausted() ? MAROON : BLACK);
        DrawRectangle((int)s.x - w / 2, y, (int)(w * fr[i]), h, col[i]);
    }
}
