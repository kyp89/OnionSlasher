#include "GameSounds.hpp"

#include "Audio.hpp"

#include <string>

namespace {
// Dźwięk zależny od broni, np. zamach_miecz. Broń bez własnej sekcji dostaje wspólną (zamach).
std::string ForWeapon(const char* event, const Weapon* weapon)
{
    if (weapon) {
        const std::string own = std::string(event) + "_" + weapon->id;
        if (audio::Has(own)) return own;
    }
    return event;
}

std::string Voice(const char* voice, const char* what) { return std::string("glos_") + voice + "_" + what; }
} // namespace

namespace sounds {

void Character(Player& who, const char* voice)
{
    const unsigned ev = who.TakeSoundEvents();
    if (ev == 0) return;
    const Vector3 p = who.Position();
    auto on = [&](Player::SoundEvent e, const std::string& id) { if (ev & e) audio::PlayAt(id, p); };

    on(Player::SndStep, "krok");
    on(Player::SndRunStep, "krok_bieg");
    on(Player::SndDodge, "unik");
    on(Player::SndRoll, "przewrot");
    on(Player::SndJump, "skok");
    on(Player::SndLand, "ladowanie");
    on(Player::SndFall, "smierc");
    on(Player::SndAppear, "spod_ziemi");
    on(Player::SndSwing, ForWeapon("zamach", who.CurrentWeapon()));
    on(Player::SndLunge, "wypad");
    on(Player::SndShot, ForWeapon("strzal", who.CurrentWeapon()));
    on(Player::SndMagOut, ForWeapon("magazynek_wyjety", who.CurrentWeapon()));
    on(Player::SndMagIn, ForWeapon("magazynek", who.CurrentWeapon()));
    on(Player::SndBolt, ForWeapon("zamek", who.CurrentWeapon()));
    on(Player::SndEmpty, "pusty");
    on(Player::SndKick, "kopniecie_zamach");
    on(Player::SndShove, "kopniecie_zamach");
    on(Player::SndLeap, "doskok");
    on(Player::SndSlam, "doskok_uderzenie");
    on(Player::SndThrow, "butelka_rzut");
    on(Player::SndHealStart, "apteczka_otwarta");
    on(Player::SndInject, "strzykawka");
    if (ev & (Player::SndLeap | Player::SndThrowReady)) audio::PlayAt("ostrzezenie", p);  // zapowiedź: atak może przyjść spoza ekranu
    if (ev & (Player::SndSwing | Player::SndLunge | Player::SndKick | Player::SndShove)) audio::PlayAt(Voice(voice, "atak"), p);
}

void Strike(const Player& attacker, const Player& defender, const char* defenderVoice, bool kick, Player::HitResult result)
{
    using R = Player::HitResult;
    if (result == R::None) return;
    const Vector3 p = defender.Position();
    if (result == R::Parried) { audio::PlayAt("parada", p); return; }
    if (result == R::Blocked) { audio::PlayAt(ForWeapon("blok", attacker.CurrentWeapon()), p); return; }

    if (kick) {
        audio::PlayAt("kopniecie", p);
    } else {
        audio::PlayAt(ForWeapon("trafienie", attacker.CurrentWeapon()), p);
        audio::PlayAt("warzywo", p);  // mokre chrupnięcie na wierzchu uderzenia
    }
    if (result == R::GuardBroken || result == R::Pierced) audio::PlayAt("przelamanie", p);
    if (result == R::Killed) {
        audio::PlayAt(Voice(defenderVoice, "smierc"), p);  // upadek na ziemię gra później (SndFall)
    } else {
        audio::PlayAt(Voice(defenderVoice, "bol"), p);
    }
}

void BottleHit(const Player& target, const char* targetVoice, Player::HitResult result)
{
    using R = Player::HitResult;
    const Vector3 p = target.Position();  // brzęk szkła gra Bottles
    if (result == R::None) return;
    if (result == R::Parried) audio::PlayAt("parada", p);
    if (result == R::Parried || result == R::Blocked) return;
    audio::PlayAt("trafienie", p);
    if (result == R::GuardBroken) audio::PlayAt("przelamanie", p);
    audio::PlayAt(Voice(targetVoice, result == R::Killed ? "smierc" : "bol"), p);
}

} // namespace sounds
