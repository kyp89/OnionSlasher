#pragma once

#include "Player.hpp"

// Które zdarzenie w grze gra który dźwięk (nazwy sekcji z assets/dzwieki/dzwieki.ini).
namespace sounds {

// Odgłosy samej postaci: kroki, zamachy, unik, skok, wyłanianie się itd.
// voice: "bohater", "bohaterka" albo "przeciwnik" (sekcje glos_<voice>_atak / _bol / _smierc)
void Character(Player& who, const char* voice);

// Kontakt broni (albo stopy) z obrońcą
void Strike(const Player& attacker, const Player& defender, const char* defenderVoice, bool kick, Player::HitResult result);
// Butelka przeciwnika doleciała do gracza
void BottleHit(const Player& target, const char* targetVoice, Player::HitResult result);

} // namespace sounds
