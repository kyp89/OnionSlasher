#include "Lang.hpp"

#include <raylib.h>

#include <cstring>
#include <string>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// Przeglądarka: pliki zapisane przez grę giną po odświeżeniu strony, więc język trzymamy w localStorage.
// Zwraca 1 - polski, 0 - angielski, -1 - brak zapisu (albo localStorage zablokowany).
EM_JS(int, LoadStoredLanguage, (), {
    try {
        const value = localStorage.getItem('OnionSlasher.language');
        return value === 'pl' ? 1 : value === 'en' ? 0 : -1;
    } catch (e) {
        return -1;
    }
});

EM_JS(void, StoreLanguage, (int polish), {
    try {
        localStorage.setItem('OnionSlasher.language', polish ? 'pl' : 'en');
    } catch (e) {
    }
});

// W przeglądarce: Esc zwalnia mysz, a F5 przeładowuje stronę (ustawienia są wbudowane w paczkę)
#define LINE3_EN "Mouse - camera, wheel - zoom, L - language, Esc - release mouse"
#define LINE3_PL "Mysz - kamera, kolko - zoom, L - jezyk, Esc - zwolnij mysz"
#define MENU_QUIT_EN ""
#define MENU_QUIT_PL ""
#else
#define LINE3_EN "Mouse - camera, wheel - zoom, TAB - cursor, F5 - settings, L - language, Esc - quit"
#define LINE3_PL "Mysz - kamera, kolko - zoom, TAB - kursor, F5 - ustawienia, L - jezyk, Esc - wyjscie"
#define MENU_QUIT_EN ", Esc - quit"
#define MENU_QUIT_PL ", Esc - wyjscie"
#endif

namespace {

const Strings ENGLISH = {
    "English",
    {
        "WASD - move, Shift - run, Space - jump, Ctrl/C - dodge (2x = roll), E / 1-9 - weapon",
        "LMB - attack (2x = combo), RMB - block (tap = parry), Q/middle - lock",
        "Forward dodge + attack = lunge, hold block + attack = kick",
        LINE3_EN,
        "Pad: LS - move, RS - camera, R2/L3 - run, Cross - jump, Circle - dodge (2x = roll), Triangle - weapon",
        "     Square/R1 - attack, L1 - block, L2 - lock, D-pad - zoom",
        "     Share/Select - language",
    },
    "Pad: %s",
    "Pad: none",
    "Beet  %.0f / %.0f   wins: %d",
    "DEFEATED - respawning...",
    "stamina",
    "Dummy focus: %d   (guard break chance: %d%%)",
    "weapon: %s",
    "Language: %s",
    "Click the game to control the camera with the mouse",

    "PARRY!",
    "BLOCKED!",
    "GUARD BREAK!",
    "HIT!",
    "DEFEATED!",
    "DODGED!",
    "KICK!",
    "-%d focus",
    "VICTORY! +%d HP",
    "max HP and stamina +%d%%",
    "DUMMY   defeated: %d",

    "Settings loaded: %d values%s",
    " (unknown keys - see console)",
    "Settings file not found: %s",

    "Arrows / D-pad / 1-2 - select, Enter / Cross / click - start" MENU_QUIT_EN,

    "Choose your character",
    {"Hero", "Heroine"},
    "temporary model",
};

const Strings POLISH = {
    "Polski",
    {
        "WSAD - ruch, Shift - bieg, Spacja - skok, Ctrl/C - unik (2x = przewrot), E / 1-9 - bron",
        "LPM - atak (2x = combo), PPM - blok (w pore = parada), Q/srodkowy - lock",
        "Unik w przod + atak = wypad, trzymany blok + atak = kopniecie",
        LINE3_PL,
        "Pad: L - ruch, P - kamera, R2/L3 - bieg, Krzyzyk - skok, Kolko - unik (2x = przewrot), Trojkat - bron",
        "     Kwadrat/R1 - atak, L1 - blok, L2 - lock, krzyzak - zoom",
        "     Share/Select - jezyk",
    },
    "Pad: %s",
    "Pad: brak",
    "Burak  %.0f / %.0f   wygrane: %d",
    "POKONANY - odrodzenie...",
    "stamina",
    "Skupienie manekina: %d   (szansa przelamania bloku: %d%%)",
    "bron: %s",
    "Jezyk: %s",
    "Kliknij w gre, aby sterowac kamera mysza",

    "PARADA!",
    "BLOK!",
    "PRZELAMANIE!",
    "TRAFIONY!",
    "POKONANY!",
    "UNIK!",
    "KOPNIECIE!",
    "-%d skupienia",
    "WYGRANA! +%d zycia",
    "max zycie i stamina +%d%%",
    "MANEKIN   zabity: %d",

    "Ustawienia wczytane: %d wartosci%s",
    " (sa nieznane klucze - patrz konsola)",
    "Brak pliku ustawien: %s",

    "Strzalki / krzyzak / 1-2 - wybor, Enter / Krzyzyk / klik - start" MENU_QUIT_PL,

    "Wybierz postac",
    {"Bohater", "Bohaterka"},
    "model tymczasowy",
};

Language g_language = Language::Polish;

#if !defined(__EMSCRIPTEN__)
constexpr const char* LANGUAGE_FILE = "language.txt";
constexpr const char* LANGUAGE_KEY = "language=";

std::string LanguagePath() { return std::string(GetApplicationDirectory()) + LANGUAGE_FILE; }
#endif

} // namespace

const Strings& Tr() { return g_language == Language::Polish ? POLISH : ENGLISH; }

Language CurrentLanguage() { return g_language; }

void SetLanguage(Language language) { g_language = language; }

void ToggleLanguage()
{
    SetLanguage(g_language == Language::English ? Language::Polish : Language::English);
    SaveLanguageSetting();
}

void LoadLanguageSetting()
{
#if defined(__EMSCRIPTEN__)
    const int stored = LoadStoredLanguage();
    if (stored >= 0) SetLanguage(stored == 1 ? Language::Polish : Language::English);
#else
    const std::string path = LanguagePath();
    if (!FileExists(path.c_str())) return;
    char* text = LoadFileText(path.c_str());
    if (text == nullptr) return;
    if (const char* entry = std::strstr(text, LANGUAGE_KEY)) {
        SetLanguage(std::strncmp(entry + std::strlen(LANGUAGE_KEY), "pl", 2) == 0 ? Language::Polish : Language::English);
    }
    UnloadFileText(text);
#endif
}

void SaveLanguageSetting()
{
#if defined(__EMSCRIPTEN__)
    StoreLanguage(g_language == Language::Polish ? 1 : 0);
#else
    std::string content = std::string(LANGUAGE_KEY) + (g_language == Language::Polish ? "pl" : "en") + "\n";
    SaveFileText(LanguagePath().c_str(), content.data());
#endif
}
