#include "CombatLog.hpp"

#include "Platform.hpp"
#include "Player.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <vector>

namespace {
constexpr int KEEP_FILES = 10;
constexpr const char* PREFIX = "walka_";

const char* Direction(Vector2 v)
{
    static const char* names[8] = {"przód", "przód-prawo", "prawo", "tył-prawo", "tył", "tył-lewo", "lewo", "przód-lewo"};
    if (std::hypot(v.x, v.y) <= 0.2f) return "środek";
    const int i = (int)std::lround(std::atan2(v.x, v.y) / (PI / 4.0f));
    return names[(i + 8) % 8];
}

// Strona ciosu, której gracz oczekuje po wychyleniu, i ta, która wyszła
const char* Side(Vector2 v) { return std::fabs(v.x) > std::fabs(v.y) ? (v.x > 0.0f ? "Prawo" : "Lewo") : v.y > 0.0f ? "Przod" : "Stoj"; }
bool IsSide(const std::string& strike, Vector2 v) { return strike.find(Side(v)) != std::string::npos; }

std::string Buttons(const InputState& in)
{
    std::string s;
    const auto add = [&](bool on, const char* name) { if (on) { if (!s.empty()) s += " + "; s += name; } };
    add(in.attackHeld || in.attack, "atak");
    add(in.block, "blok");
    add(in.dodge, "unik");
    add(in.jump, "skok");
    add(in.run, "bieg");
    add(in.lock, "lock");
    add(in.heal, "apteczka");
    return s.empty() ? "nic" : s;
}

// Zostawia najnowsze pliki walka_*.txt. Nazwa ma datę, więc kolejność alfabetyczna = kolejność w czasie
void DeleteOld(const std::string& dir)
{
    FilePathList list = LoadDirectoryFilesEx(dir.c_str(), ".txt", false);
    std::vector<std::string> logs;
    for (unsigned i = 0; i < list.count; ++i)
        if (std::strncmp(GetFileName(list.paths[i]), PREFIX, std::strlen(PREFIX)) == 0) logs.push_back(list.paths[i]);
    UnloadDirectoryFiles(list);
    std::sort(logs.begin(), logs.end());
    for (size_t i = 0; i + KEEP_FILES <= logs.size(); ++i) std::remove(logs[i].c_str());
}
} // namespace

void CombatLog::SetEnabled(bool on, Player& player)
{
    if (platform::WEB || on == IsOn()) return;
    player.recordAttacks = on;
    player.TakeAttackNotes();
    if (!on) { Close(); return; }

    const std::string dir = std::string(GetApplicationDirectory()) + "logi";
    if (!DirectoryExists(dir.c_str())) MakeDirectory(dir.c_str());
    DeleteOld(dir);
    char stamp[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", std::localtime(&now));
    path_ = dir + "/" + PREFIX + stamp + ".txt";
    file_.open(path_);
    if (!file_) { TraceLog(LOG_WARNING, "LOG: nie mozna zapisac %s", path_.c_str()); player.recordAttacks = false; return; }
    TraceLog(LOG_INFO, "LOG: zapis walki do %s", path_.c_str());
    file_ << "Rejestrator walki, " << stamp << "\n"
          << "czas [s] | stamina | co się stało.   !! = miejsce do sprawdzenia, ##### = znacznik (F2)\n\n";
}

void CombatLog::Close()
{
    if (!IsOn()) return;
    file_ << "\nPodsumowanie: " << TextFormat("%.0f s, wciśnięć ataku %d, ciosów %d, przepadło %d, ", time_, presses_, strikes_, lost_)
          << TextFormat("wolnych ciosów mimo staminy %d, ciosów w inną stronę niż gałka %d, znaczników %d\n", slow_, mismatched_, marks_);
    file_.close();
}

void CombatLog::Line(const Player& player, const std::string& text, bool warn)
{
    file_ << TextFormat("%8.2f | %3.0f/%-3.0f | %s ", time_, player.Stamina(), player.maxStamina, warn ? "!!" : "  ") << text << std::endl;  // od razu na dysk
}

void CombatLog::Mark()
{
    if (IsOn()) file_ << TextFormat("%8.2f | ##### ZNACZNIK %d #####", time_, ++marks_) << std::endl;
}

void CombatLog::EndStrike(const Player& player)
{
    if (strike_.empty()) return;
    std::string how = "do końca";
    if (!player.IsAlive()) how = "przerwany: śmierć";
    else if (player.IsBounced()) how = "przerwany: odbity od bloku przeciwnika";
    else if (player.IsStunned()) how = "przerwany: ogłuszenie";
    else if (player.IsDodging()) how = "przerwany unikiem";
    else if (player.IsBlocking()) how = "przerwany blokiem";
    else if (player.IsAttacking()) how = "przeszedł w następny";
    std::string text = "koniec " + strike_ + TextFormat(" po %.2f s, ", strikeTime_) + how;
    if (slowTime_ > 0.0f) text += TextFormat(", w tym %.2f s w tempie wycieńczenia", slowTime_);
    if (worstFrame_ > 0.05f) text += TextFormat(", najdłuższa klatka %.0f ms", worstFrame_ * 1000.0f);
    Line(player, text);
    strike_.clear();
}

void CombatLog::Frame(Player& player, const InputState& in, int gamepad, bool wheel, int round, float realDt)
{
    const std::vector<Player::AttackNote> notes = player.TakeAttackNotes();
    if (!IsOn()) return;
    time_ += realDt;

    // --- otoczenie ---
    if (round != round_) { round_ = round; Line(player, TextFormat("--- walka %d", round)); }
    if (wheel != wheel_) { wheel_ = wheel; Line(player, wheel ? "koło broni otwarte, gra zwalnia" : "koło broni zamknięte"); }
    const std::string weapon = player.CurrentWeapon() ? player.CurrentWeapon()->id : "bez broni";
    if (weapon != weapon_ || player.IsTwoHanded() != twoHands_) {
        weapon_ = weapon;
        twoHands_ = player.IsTwoHanded();
        bestTempo_ = 0.0f;
        Line(player, "broń: " + weapon_ + (twoHands_ ? ", oburącz" : ", jednorącz"));
    }

    // --- sterowanie ---
    const std::string stick = Direction(in.move), buttons = Buttons(in);
    if (stick != stick_ || buttons != buttons_) {
        stick_ = stick;
        buttons_ = buttons;
        std::string text = "gałka: " + stick + TextFormat(" (%.2f, %.2f)", in.move.x, in.move.y) + ", trzyma: " + buttons;
        if (gamepad >= 0)
            text += TextFormat(", surowa gałka (%.2f, %.2f)", GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_LEFT_X),
                               -GetGamepadAxisMovement(gamepad, GAMEPAD_AXIS_LEFT_Y));
        Line(player, text);
    }

    // --- stan ---
    if (player.IsAlive() != alive_) { alive_ = player.IsAlive(); Line(player, alive_ ? "postać wróciła do gry" : "postać pokonana"); }
    if (player.IsExhausted() != exhausted_) { exhausted_ = player.IsExhausted(); Line(player, exhausted_ ? "WYCIEŃCZENIE: początek" : "WYCIEŃCZENIE: koniec"); }
    const bool bounced = player.IsBounced(), stunned = player.IsStunned() && !bounced;
    if (bounced != bounced_) { bounced_ = bounced; Line(player, bounced ? "cios odbity od bloku, przez chwilę nie można atakować" : "koniec odbicia"); }
    if (stunned != stunned_) { stunned_ = stunned; Line(player, stunned ? "ogłuszenie: początek" : "ogłuszenie: koniec"); }

    // --- ciosy ---
    const bool striking = player.IsAttacking();
    if (!strike_.empty() && (!striking || player.SwingId() != swing_)) EndStrike(player);
    if (in.attack) ++presses_;
    using Kind = Player::AttackNote;
    for (const Kind& n : notes) {
        const std::string what = n.what;
        switch (n.kind) {
            case Kind::Queued:   Line(player, "atak: czeka jako drugi cios, " + what); break;
            case Kind::Waits:    Line(player, "atak: czeka na koniec trwającego ciosu, potem " + what); break;
            case Kind::Buffered: Line(player, "atak: czeka na koniec ogłuszenia albo odbicia"); break;
            case Kind::Lost:     ++lost_; Line(player, "atak PRZEPADŁ: " + what, true); break;
            case Kind::Turned:   Line(player, "gałka doszła zaraz po przycisku, cios zmieniony na " + what); break;
            case Kind::Started: {
                ++strikes_;
                const bool side = what.rfind("Atak_", 0) == 0;
                const bool off = side && std::hypot(in.move.x, in.move.y) > 0.5f && !IsSide(what, in.move);
                mismatched_ += off;
                Line(player, "CIOS " + what + TextFormat(", tempo %.2f", player.AttackTempo()) + (player.IsSlowed() ? " (wycieńczenie)" : "") +
                                 (off ? std::string(", a gałka jest teraz: ") + Direction(in.move) : ""), off);
                break;
            }
        }
    }
    if (!striking) return;
    if (strike_.empty()) {
        swing_ = player.SwingId();
        strikeTime_ = slowTime_ = worstFrame_ = 0.0f;
        tempo_ = player.AttackTempo();
    }
    strike_ = player.AttackName();
    strikeTime_ += realDt;
    worstFrame_ = std::fmax(worstFrame_, realDt);
    if (player.IsSlowed()) slowTime_ += realDt;

    // Kopnięcie nie zależy od broni, a wypad ma to samo tempo co cios
    const float tempo = player.AttackTempo();
    if (std::fabs(tempo - tempo_) > 0.01f) { Line(player, TextFormat("tempo ciosu %.2f -> %.2f", tempo_, tempo)); tempo_ = tempo; }
    if (player.IsKicking()) return;
    if (!player.IsExhausted() && tempo < bestTempo_ * 0.9f) {
        ++slow_;
        Line(player, TextFormat("cios wolniejszy niż wcześniej tą bronią (%.2f, było %.2f), a wycieńczenia nie ma", tempo, bestTempo_), true);
        bestTempo_ = tempo;
    }
    bestTempo_ = std::fmax(bestTempo_, tempo);
}
