#include "Boss.hpp"

#include "Lang.hpp"
#include "Player.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>

namespace {
constexpr float kFirstBrickWindup = 0.55f;  // s: pierwszy zamach jest dłuższy, zapowiada całą serię
constexpr float kChopReach = 2.0f;          // m: z tej odległości cios z góry sięga stojącego gracza
constexpr float kGiveUp = 3.0f;             // s: tyle próbuje, gdy nie może rzucić albo dojść do gracza
constexpr float kAimLock = 0.12f;           // s przed trafieniem przestaje się obracać za graczem

float Rand(float a, float b) { return a + (b - a) * (float)GetRandomValue(0, 10000) / 10000.0f; }
int RandCount(float a, float b)
{
    const int lo = std::max(1, (int)std::lround(a));
    return GetRandomValue(lo, std::max(lo, (int)std::lround(b)));
}

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

void SetValue(BossDef& b, const std::string& key, std::string val, int line)
{
    struct Text { const char* key; std::string* value; };
    const Text texts[] = {{"mapa", &b.map}, {"nazwa", &b.namePl}, {"nazwa_en", &b.nameEn}, {"model", &b.model}, {"bron", &b.weapon}};
    for (const Text& t : texts) if (key == t.key) { *t.value = val; return; }

    if (key == "ataki") {
        for (size_t at = 0; at <= val.size();) {
            const size_t comma = std::min(val.find(',', at), val.size());
            const std::string name = Trim(val.substr(at, comma - at));
            if (name == "cegly") b.bricks = true;
            else if (name == "seria") b.chops = true;
            else if (name == "baczek") b.spin = true;
            else if (!name.empty()) TraceLog(LOG_WARNING, "BOSSOWIE: linia %d: nieznany atak '%s'", line, name.c_str());
            at = comma + 1;
        }
        return;
    }
    struct Number { const char* key; float* value; };
    const Number numbers[] = {{"zycie", &b.hp}, {"stamina", &b.stamina}, {"skupienie", &b.focus}, {"rozmiar", &b.size}};
    for (const Number& n : numbers) {
        if (key != n.key) continue;
        for (char& c : val) if (c == ',') c = '.';
        const float v = std::strtof(val.c_str(), nullptr);
        if (v > 0.0f) *n.value = v;
        else TraceLog(LOG_WARNING, "BOSSOWIE: linia %d: zla wartosc '%s'", line, val.c_str());
        return;
    }
    TraceLog(LOG_WARNING, "BOSSOWIE: linia %d: nieznany klucz '%s'", line, key.c_str());
}
} // namespace

const char* BossDef::Name() const
{
    const std::string& name = CurrentLanguage() == Language::Polish || nameEn.empty() ? namePl : nameEn;
    return name.empty() ? id.c_str() : name.c_str();
}

std::vector<BossDef> LoadBosses(const std::string& iniPath)
{
    std::vector<BossDef> out;
    std::ifstream f(iniPath);
    if (!f) { TraceLog(LOG_WARNING, "BOSSOWIE: brak pliku %s", iniPath.c_str()); return out; }
    std::string line;
    for (int no = 1; std::getline(f, line); ++no) {
        const size_t hash = line.find_first_of("#;");
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            out.push_back({});
            out.back().id = Trim(line.substr(1, line.size() - 2));
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos || out.empty()) continue;
        SetValue(out.back(), Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)), no);
    }
    return out;
}

void BossBrain::Reset(const BossRules& rules)
{
    move_ = last_ = forced_ = Move::None;
    wait_ = Rand(rules.pauseMin, std::fmax(rules.pauseMin, rules.pauseMax));
    sideDodges_.clear();
    wasDodging_ = false;
    dodgeAge_ = -1.0f;
}

void BossBrain::Begin(Move move, const BossRules& rules)
{
    move_ = last_ = move;
    forced_ = Move::None;
    stuck_ = 0.0f;
    threw_ = hopped_ = striking_ = dodged_ = false;
    sinceThrow_ = 0.0f;
    if (move == Move::Bricks) {
        left_ = RandCount(rules.bricksMin, rules.bricksMax);
        throw_.bottleSpeed = rules.brickSpeed;
        throw_.bottleDamage = rules.brickDamage;
        throw_.lead = rules.brickLead;
        throw_.throwCost = 0.0f;
    } else if (move == Move::Chops) {
        left_ = RandCount(rules.chopsMin, rules.chopsMax);
        retries_ = (int)std::lround(rules.chopRetries);
        chopSpeed_ = rules.chopSpeed;
        leap_.leapWindup = rules.chopLeapWindup;
        leap_.leapFlight = rules.chopLeapFlight;
        leap_.leapMax = rules.chopLeapMax;
        leap_.leapDamage = rules.chopDamage;
        leap_.leapCost = 0.0f;
    }
}

void BossBrain::Finish(Player& me, const BossRules& rules)
{
    me.SetPoise(false);
    move_ = Move::None;
    wait_ = Rand(rules.pauseMin, std::fmax(rules.pauseMin, rules.pauseMax));
}

void BossBrain::Cancel(Player& me, const BossRules& rules)
{
    if (move_ == Move::None) return;
    me.StopSpin();
    Finish(me, rules);
}

// Unik w bok = głównie w poprzek linii boss - gracz. Kierunek widać dopiero, gdy gracz ruszy
void BossBrain::WatchDodges(const Player& me, const Player& target, const BossRules& rules, float dt)
{
    now_ += dt;
    const bool dodging = target.IsDodging();
    if (dodging && !wasDodging_) dodgeAge_ = 0.0f;
    wasDodging_ = dodging;
    if (dodgeAge_ >= 0.0f) {
        dodgeAge_ += dt;
        if (dodgeAge_ > 0.08f) {
            dodgeAge_ = -1.0f;
            const Vector3 v = target.Velocity(), to = Vector3Subtract(target.Position(), me.Position());
            const float dist = std::hypot(to.x, to.z), speed = std::hypot(v.x, v.z);
            const float across = dist > 0.01f ? std::fabs(v.x * to.z - v.z * to.x) / dist : 0.0f;
            if (dist < 7.0f && speed > 0.5f && across > 0.65f * speed) sideDodges_.push_back(now_);
        }
    }
    while (!sideDodges_.empty() && now_ - sideDodges_.front() > rules.spinMemory) sideDodges_.pop_front();
}

bool BossBrain::Update(Player& me, const Player& target, const BossDef& def, const BossRules& rules, bool reachable,
                       InputState& in, float& yaw, float dt)
{
    WatchDodges(me, target, rules, dt);
    if (me.IsStunned()) {  // parada albo ogłuszenie przerywa cały atak
        if (move_ != Move::None) Finish(me, rules);
        return false;
    }
    const Vector3 to = Vector3Subtract(target.Position(), me.Position());
    const float dist = std::hypot(to.x, to.z);

    if (move_ == Move::None) {
        const bool spin = def.spin && (float)sideDodges_.size() >= std::fmax(rules.spinDodges, 1.0f);
        wait_ -= dt;
        if (spin) wait_ = std::fmin(wait_, 0.3f);
        const bool busy = me.IsAttacking() || me.IsDodging() || me.IsThrowing() || !me.IsTargetable();
        if ((wait_ > 0.0f && forced_ == Move::None) || busy || !target.IsTargetable()) return false;

        Move pick = Move::None;
        if (forced_ != Move::None) pick = forced_;
        else if (spin) pick = Move::Spin;
        else if (def.bricks && def.chops) {
            // z daleka częściej cegły, z bliska częściej seria; ten sam atak drugi raz pod rząd jest mniej prawdopodobny
            float bricks = !reachable || dist > rules.chopLeapMax ? 100.0f : dist >= rules.brickFrom ? 70.0f : 35.0f;
            if (last_ == Move::Bricks) bricks *= 0.5f;
            if (last_ == Move::Chops) bricks += 25.0f;
            pick = Rand(0.0f, 100.0f) < bricks ? Move::Bricks : Move::Chops;
        } else pick = def.bricks ? Move::Bricks : def.chops ? Move::Chops : Move::None;
        if (pick == Move::None) return false;
        if (pick == Move::Spin) {
            if (!me.StartSpin(rules, Rand(rules.spinMin, std::fmax(rules.spinMin, rules.spinMax)))) return false;
            sideDodges_.clear();
        }
        Begin(pick, rules);
        throw_.bottleDamage *= me.damageBuff;
        me.SetPoise(true);
    }

    // za graczem obraca się aż do ostatniej chwili przed ciosem
    const float hit = me.TimeToHit();
    if (dist > 0.05f && (!me.IsAttacking() || hit > kAimLock || me.StrikeLanded())) yaw = std::atan2(to.x, to.z);
    stuck_ += dt;

    if (move_ == Move::Bricks) Bricks(me, dist, rules, in, dt);
    else if (move_ == Move::Chops) Chops(me, target, dist, reachable, rules, in, dt);
    else {
        me.SteerSpin(target.Position());
        if (!me.IsSpinning()) Finish(me, rules);
    }
    return true;
}

void BossBrain::Bricks(Player& me, float dist, const BossRules& rules, InputState& in, float dt)
{
    sinceThrow_ += dt;
    if (me.ThrewThisFrame()) { threw_ = true; sinceThrow_ = 0.0f; --left_; stuck_ = 0.0f; }
    if (left_ <= 0) { if (!me.IsThrowing()) Finish(me, rules); return; }
    if (stuck_ > kGiveUp) { Finish(me, rules); return; }
    if (me.IsDodging() || me.HoldsBottle()) return;

    if (!threw_) {
        if (!hopped_ && dist < 4.0f) {  // z bliska najpierw odskakuje
            hopped_ = true;
            in.dodge = true;
            in.move = {0.0f, -1.0f};
            return;
        }
        throw_.throwWindup = kFirstBrickWindup;
        me.StartThrow(throw_);
        return;
    }
    throw_.throwWindup = std::fmax(rules.brickEvery * 0.7f, 0.1f);
    if (sinceThrow_ + throw_.throwWindup >= rules.brickEvery) me.StartThrow(throw_, /*again*/ true);
}

void BossBrain::Chops(Player& me, const Player& target, float dist, bool reachable, const BossRules& rules, InputState& in, float dt)
{
    if (striking_) {
        stuck_ = 0.0f;
        dodged_ = dodged_ || target.IsDodging();
        if (me.IsLeaping()) me.AimLeap(target.Position());
        else if (dist > kChopReach * 0.85f) in.move = {0.0f, 1.0f};
        if (me.IsAttacking() && !me.StrikeLanded()) return;
        // cios opadł
        striking_ = false;
        chopSpeed_ *= std::fmax(rules.chopFaster, 1.0f);
        if (dodged_ && retries_ > 0) --retries_;  // uskoczył: ten cios się nie liczy
        else --left_;
    }
    if (left_ <= 0) { if (!me.IsAttacking()) Finish(me, rules); return; }
    if (stuck_ > kGiveUp) { Finish(me, rules); return; }

    dodged_ = false;
    if (dist <= kChopReach) striking_ = me.StartChop(chopSpeed_, rules.chopDamage);
    else if (reachable && dist <= rules.chopLeapMax) {
        striking_ = me.StartLeap(leap_);
        if (striking_) me.AimLeap(target.Position());
    }
    if (!striking_ && dist > kChopReach) { in.move = {0.0f, 1.0f}; in.run = dist > 4.0f; }
    (void)dt;
}
