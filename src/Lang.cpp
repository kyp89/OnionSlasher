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

// W przeglądarce: Esc zwalnia mysz (drugi raz: menu), a F5 przeładowuje stronę (ustawienia są wbudowane w paczkę)
#define LINE3_EN "Mouse - camera, wheel - zoom, L - language, Esc - release mouse / menu, F1 - test info"
#define LINE3_PL "Mysz - kamera, kolko - zoom, L - jezyk, Esc - zwolnij mysz / menu, F1 - testowanie"
#else
#define LINE3_EN "Mouse - camera, wheel - zoom, TAB - cursor, L - language, Esc - menu, F1 - test info, F5 - reload .ini"
#define LINE3_PL "Mysz - kamera, kolko - zoom, TAB - kursor, L - jezyk, Esc - menu, F1 - testowanie, F5 - wczytaj .ini"
#endif

namespace {

const Strings ENGLISH = {
    "English",
    {
        "WASD - move, Shift - run, Space - jump, Ctrl/C - dodge (2x = roll), E / 1-9 - weapon",
        "LMB - attack (2x = combo), RMB - block (tap = parry), Q/middle - lock",
        "Forward dodge + attack = lunge, hold block + attack = kick",
        LINE3_EN,
        "Pad: LS - move, RS - camera, R2/L3 - run, Cross - jump, Circle - dodge (2x = roll), D-pad up - weapon",
        "     Square/R1 - attack, L1 - block, L2 - lock, D-pad left/right - zoom, Options - menu",
        "     Share/Select - language          Music: N - next track, M - on/off",
    },
    "Pad: %s",
    "Pad: none",
    "Beet  %.0f / %.0f   wins: %d",
    "DEFEATED - respawning...",
    "stamina",
    "exhausted",
    "Dummy focus: %d   (guard break chance: %d%%)",
    "weapon: %s",
    "Language: %s",
    "Music: %s",
    "Music off",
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
    "max HP +%d%%",
    "DUMMY   defeated: %d",

    "Settings loaded: %d values%s",
    " (unknown keys - see console)",
    "Settings file not found: %s",

    "Arrows / D-pad / 1-2 - select, Enter / Cross / click - start",

    "Choose your character",
    {"Hero", "Heroine"},
    "temporary model",

    "Settings",
    "Settings  [Esc]",
    "Resolution",
    "Display",
    "Language",
    "Fullscreen",
    "Window",
    "  (screen)",
    "Back",
    "Back to game",
    "Quit game",
    "Up / down - select, left / right - change, Enter / Cross - confirm, Esc / Circle - back",
    "Esc / Options - menu and controls",
};

const Strings POLISH = {
    "Polski",
    {
        "WSAD - ruch, Shift - bieg, Spacja - skok, Ctrl/C - unik (2x = przewrot), E / 1-9 - bron",
        "LPM - atak (2x = combo), PPM - blok (w pore = parada), Q/srodkowy - lock",
        "Unik w przod + atak = wypad, trzymany blok + atak = kopniecie",
        LINE3_PL,
        "Pad: L - ruch, P - kamera, R2/L3 - bieg, Krzyzyk - skok, Kolko - unik (2x = przewrot), krzyzak gora - bron",
        "     Kwadrat/R1 - atak, L1 - blok, L2 - lock, krzyzak lewo/prawo - zoom, Options - menu",
        "     Share/Select - jezyk          Muzyka: N - nastepny utwor, M - wl./wyl.",
    },
    "Pad: %s",
    "Pad: brak",
    "Burak  %.0f / %.0f   wygrane: %d",
    "POKONANY - odrodzenie...",
    "stamina",
    "wycienczenie",
    "Skupienie manekina: %d   (szansa przelamania bloku: %d%%)",
    "bron: %s",
    "Jezyk: %s",
    "Muzyka: %s",
    "Muzyka wylaczona",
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
    "max zycie +%d%%",
    "MANEKIN   zabity: %d",

    "Ustawienia wczytane: %d wartosci%s",
    " (sa nieznane klucze - patrz konsola)",
    "Brak pliku ustawien: %s",

    "Strzalki / krzyzak / 1-2 - wybor, Enter / Krzyzyk / klik - start",

    "Wybierz postac",
    {"Bohater", "Bohaterka"},
    "model tymczasowy",

    "Ustawienia",
    "Ustawienia  [Esc]",
    "Rozdzielczosc",
    "Ekran",
    "Jezyk",
    "Pelny ekran",
    "Okno",
    "  (ekran)",
    "Wroc",
    "Wroc do gry",
    "Wyjdz z gry",
    "Gora / dol - wybor, lewo / prawo - zmiana, Enter / Krzyzyk - zatwierdz, Esc / Kolko - powrot",
    "Esc / Options - menu i sterowanie",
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
