#pragma once

#include <array>
#include <string>

#include "Player.hpp"
#include "ToonShader.hpp"
#include "Weapons.hpp"

// Wybrana postać i jej wygląd
struct HeroChoice {
    int hero = 0;
    int look = 0;
};

// Postacie do wyboru na początku gry, każda w kilku wyglądach. Wygląd to osobny model .glb z tym samym
// szkieletem i animacjami, bez wpływu na walkę. Wszystkie są wczytane od razu, bo ekran wyboru
// pokazuje je na żywo, i zostają na powrót do niego z gry.
class HeroRoster {
public:
    static constexpr int COUNT = 2;  // 0 bohater, 1 bohaterka (napisy: Strings::heroNames)
    static constexpr int LOOKS = 14;  // najwyżej tyle wyglądów na postać, 0 = zwykły (napisy: Strings::lookNames)
    using Files = std::array<std::array<std::string, LOOKS>, COUNT>;

    // files[postać][wygląd]: pełne ścieżki .glb. Gdy nie ma pliku zwykłego wyglądu, postać dostaje model
    // zastępczy (fallback) i dopisek na ekranie wyboru. Innego wyglądu bez pliku nie ma na liście
    // (pusta ścieżka = postać nie ma takiego wyglądu).
    // false = nie ma czym grać.
    bool Load(const Files& files, const std::string& fallback, const Weapon* weapon, Shader shader);
    void Unload();
    void UnloadExcept(HeroChoice kept);  // zwalnia resztę

    Player& Get(HeroChoice c) { return heroes_[c.hero][c.look]; }
    bool HasLook(HeroChoice c) const { return loaded_[c.hero][c.look]; }
    int LookCount(int hero) const;
    int NextLook(HeroChoice c, int step) const;  // następny (1) albo poprzedni (-1) dostępny wygląd
    static const char* Voice(int hero) { return hero == 1 ? "bohaterka" : "bohater"; }  // głos w dzwieki.ini
    bool IsPlaceholder(int hero) const { return placeholder_[hero]; }

private:
    std::array<std::array<Player, LOOKS>, COUNT> heroes_;
    std::array<std::array<bool, LOOKS>, COUNT> loaded_{};
    std::array<bool, COUNT> placeholder_{};
};

// Ekran wyboru postaci i jej wyglądu. Zaczyna od wyboru z poprzedniego uruchomienia, po zatwierdzeniu
// zapisuje nowy (wygląd osobno dla każdej postaci). Zwraca hero = -1, jeśli gracz zamknął okno.
HeroChoice RunCharacterMenu(HeroRoster& roster, ToonShader& toon);
