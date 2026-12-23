#pragma once

#include <array>
#include <string>

#include "Player.hpp"
#include "ToonShader.hpp"
#include "Weapons.hpp"

// Postacie do wyboru na początku gry. Obie są wczytane od razu, bo ekran wyboru pokazuje je na żywo.
class HeroRoster {
public:
    static constexpr int COUNT = 2;  // 0 bohater, 1 bohaterka (napisy: Strings::heroNames)

    // files: pełne ścieżki .glb w kolejności jak wyżej. Gdy pliku nie ma, postać dostaje
    // model zastępczy (fallback) i dopisek na ekranie wyboru. false = nie ma czym grać.
    bool Load(const std::array<std::string, COUNT>& files, const std::string& fallback,
              const Weapon* weapon, Shader shader);
    void Unload();
    void UnloadExcept(int kept);  // po wyborze: zwalnia niewybrane postacie

    Player& operator[](int i) { return heroes_[i]; }
    static const char* Voice(int i) { return i == 1 ? "bohaterka" : "bohater"; }  // głos w dzwieki.ini
    bool IsPlaceholder(int i) const { return placeholder_[i]; }

private:
    std::array<Player, COUNT> heroes_;
    std::array<bool, COUNT> loaded_{};
    std::array<bool, COUNT> placeholder_{};
};

// Ekran wyboru postaci. Podświetla wybór z poprzedniego uruchomienia, po zatwierdzeniu zapisuje go.
// Zwraca numer postaci albo -1, jeśli gracz zamknął okno (Esc / krzyżyk okna).
int RunCharacterMenu(HeroRoster& roster, ToonShader& toon);
