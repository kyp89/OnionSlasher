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
#define LINE3_EN "Mouse - camera, wheel - zoom, TAB - cursor, L - language, Esc - menu, F1 - test info (B - boss portal, G - main boss, V - medics and throwers, P - pressure), F5 - reload .ini"
#define LINE3_PL "Mysz - kamera, kolko - zoom, TAB - kursor, L - jezyk, Esc - menu, F1 - testowanie (B - portal, G - glowny boss, V - przeszkadzajki, P - presja), F5 - wczytaj .ini"
#endif

namespace {

const Strings ENGLISH = {
    "English",
    {
        "WASD - move, Shift - run, Space - jump, Ctrl/C - dodge (2x = roll), E / 1-9 - weapon",
        "Guns: RMB - aim, LMB - shoot, R - reload, Q - block     F - weapon in one / two hands (hold = weapon wheel)",
        "LMB - attack (2x = combo), RMB - block (tap = parry), Q/middle - lock",
        "Forward dodge + attack = lunge, hold block + attack = kick     H - medkit     K / {r3} - skills     Music: N - next, M - on/off",
        LINE3_EN,
        "Pad: {ls} move, {rs} camera, {r2} / {l3} run, {cross} jump, {circle} dodge (2x = roll), {dpad_up} weapon",
        "     {square} / {r1} attack, {l1} block, {l2} lock / aim, {triangle} grip (hold = wheel), {options} - menu",
        "     With a gun: {r1} shoot, {square} reload     {dpad_down} medkit, {dpad_h} zoom, {share} - language",
    },
    "Pad: %s",
    "Pad: none",
    "Beet  %.0f / %.0f   wins: %d",
    "DEFEATED - respawning...",
    "stamina",
    "exhausted",
    "Enemy pressure: %d%s",
    "Dummy focus: %d   (guard break chance: %d%%)",
    "weapon: %s",
    "%s, %s, accuracy %.0f%%",
    "one hand",
    "two hands",
    "%d / %d",
    "reloading",
    "NO AMMO",
    "RELOAD: R / {square}",
    "Ammo refilled",
    "Guns",
    "Melee",
    "{l1} / {r1} or mouse wheel: change weapon",
    "Language: %s",
    "Music: %s",
    "Music off",
    "Click the game to control the camera with the mouse",

    "PARRY!",
    "BLOCKED!",
    "GUARD BREAK!",
    "BLOCK TOO WEAK!",
    "HIT!",
    "DEFEATED!",
    "DODGED!",
    "KICK!",
    "PUSHED BACK!",
    "MISS!",
    "-%d focus",
    "+%d HP",
    "Health up to %d%%",
    "Full health",
    "Medkit %d/%d",
    "You can carry only %d medkits",
    "No medkits",
    "Injecting...",
    "H / {dpad_down}",
    "DUMMY   defeated: %d",
    "MEDIC",
    "BOTTLE THROWER",
    "+%d",
    "Portal: boss fight",
    "Portal: way back",
    "ELECTROCUTED!",
    "Electrocuted  %.1f s",
    "BAG HIT! No electrocution",
    "%s: %.0f%% chance to electrocute on hit",
    "Bag damaged: no electrocution for %.0f s",
    "phase %d / %d",
    "+1 medkit",
    "Health, ammo and medkits restored",

    "Marked in the combat log",
    "Combat log is off (rejestr_walki)",
    "Settings loaded: %d values%s",
    " (unknown keys - see console)",
    "Settings file not found: %s",

    "Arrows / {dpad} / 1-2 - select, Enter / {cross} / click - start",

    "Choose your character",
    {"Hero", "Heroine"},
    "temporary model",
    {{"Classic outfit", "Christmas outfit", "Builder outfit", "Miner, gala", "Miner, work", "Poprad highlander", "Scout, ZHR", "Firefighter", "Retro firefighter", "Suit", "Suit, no jacket", "", "", ""},
     {"Classic outfit", "Christmas, long dress", "Christmas, short dress", "Builder outfit", "Miner, gala",
      "Miner, work", "Poprad highlander", "Scout, ZHR", "Firefighter", "Retro firefighter", "Black gown", "Red gown", "Black gown, short", "Red gown, short"}},
    "Left / right - character, up / down - outfit, Enter / {cross} / click - next",

    "Choose a map",
    "Green arena",
    "Left / right - map, Enter / {cross} / click - start, Backspace / {circle} - back to characters",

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
    "Start over",
    "Return to menu",
    "Quit game",
    "Up / down - select, left / right - change, Enter / {cross} - confirm, Esc / {circle} - back",
    "Esc / {options} - menu and controls",

    "Skills",
    {"Attack power", "Attack speed", "Stamina", "Health"},
    "Skill points: %d",
    "Your bonuses",
    "Selected",
    "Node: a bonus to everything",
    "Unlocked",
    "Enter / {cross} / click - unlock",
    "No skill points left",
    "Unlock the previous one first",
    "Unlock the node above first",
    "Fill any path: %d points",
    {"Arrows / {dpad} - select, wheel - scroll", "Enter / {cross} - unlock", "Esc / {circle} - back, points are kept"},
    "Confirm your skills?",
    "Undo gives back the points spent just now",
    "Confirm",
    "Undo",
    "Enter / {cross} - choose, Esc / {circle} - back to the tree",
    "+%d skill point",
    "Skill points: %d   (K / {r3})",

    "Modifier: %s",
    {{"Stun chance (melee)", "Cheaper two-handed attacks"},
     {"Faster movement", "Cheaper one-handed attacks"},
     {"Faster stamina recovery", "Shorter exhaustion"},
     {"Stronger medkits", "More medkits"}},
    {{"+%g%%", "-%g%% stamina"}, {"x%g", "-%g%% stamina"}, {"x%g", "x%g"}, {"+%g health", "+%g%% chance"}},
    {{"stun +%g%%", "2-hand cost -%g%%"}, {"move x%g", "1-hand cost -%g%%"}, {"regen x%g", "shorter exhaust. x%g"}, {"medkit +%g", "chance +%g%%"}},
    "Level %d",
    "now %s",
    "Arrows / {dpad} and Enter / {cross} - choose, Esc / {circle} - later",
    "Enter / {cross} / click - choose a modifier",
    "No point for the modifier node",
    "STUNNED!",
};

const Strings POLISH = {
    "Polski",
    {
        "WSAD - ruch, Shift - bieg, Spacja - skok, Ctrl/C - unik (2x = przewrot), E / 1-9 - bron",
        "Bron palna: PPM - celowanie, LPM - strzal, R - przeladuj, Q - blok     F - bron w jednej / obu rekach (trzymany = kolo broni)",
        "LPM - atak (2x = combo), PPM - blok (w pore = parada), Q/srodkowy - lock",
        "Unik w przod + atak = wypad, trzymany blok + atak = kopniecie     H - apteczka     K / {r3} - umiejetnosci     Muzyka: N - nastepna, M - wl./wyl.",
        LINE3_PL,
        "Pad: {ls} ruch, {rs} kamera, {r2} / {l3} bieg, {cross} skok, {circle} unik (2x = przewrot), {dpad_up} bron",
        "     {square} / {r1} atak, {l1} blok, {l2} lock / celowanie, {triangle} chwyt (trzymany = kolo broni), {options} - menu",
        "     Z bronia palna: {r1} strzal, {square} przeladuj     {dpad_down} apteczka, {dpad_h} zoom, {share} - jezyk",
    },
    "Pad: %s",
    "Pad: brak",
    "Burak  %.0f / %.0f   wygrane: %d",
    "POKONANY - odrodzenie...",
    "stamina",
    "wycienczenie",
    "Presja przeciwnikow: %d%s",
    "Skupienie manekina: %d   (szansa przelamania bloku: %d%%)",
    "bron: %s",
    "%s, %s, celnosc %.0f%%",
    "jednoracz",
    "oburacz",
    "%d / %d",
    "przeladowanie",
    "BRAK NABOI",
    "PRZELADUJ: R / {square}",
    "Amunicja uzupelniona",
    "Bron palna",
    "Bron biala",
    "{l1} / {r1} lub kolko myszy: zmiana broni",
    "Jezyk: %s",
    "Muzyka: %s",
    "Muzyka wylaczona",
    "Kliknij w gre, aby sterowac kamera mysza",

    "PARADA!",
    "BLOK!",
    "PRZELAMANIE!",
    "ZA SLABY BLOK!",
    "TRAFIONY!",
    "POKONANY!",
    "UNIK!",
    "KOPNIECIE!",
    "ODEPCHNIETY!",
    "PUDLO!",
    "-%d skupienia",
    "+%d zycia",
    "Zycie do %d%%",
    "Pelne zycie",
    "Apteczka %d/%d",
    "Masz juz komplet apteczek (%d)",
    "Brak apteczek",
    "Zastrzyk...",
    "H / {dpad_down}",
    "MANEKIN   zabity: %d",
    "SANITARIUSZ",
    "RZUCACZ",
    "+%d",
    "Portal: walka z bossem",
    "Portal: powrot",
    "PORAZONY!",
    "Porazenie  %.1f s",
    "TORBA TRAFIONA! Nie poraza",
    "%s: %.0f%% szans na porazenie przy trafieniu",
    "Torba uszkodzona: nie poraza jeszcze %.0f s",
    "faza %d / %d",
    "+1 apteczka",
    "Zycie, amunicja i apteczki odnowione",

    "Zaznaczono w rejestrze walki",
    "Rejestr walki jest wylaczony (rejestr_walki)",
    "Ustawienia wczytane: %d wartosci%s",
    " (sa nieznane klucze - patrz konsola)",
    "Brak pliku ustawien: %s",

    "Strzalki / {dpad} / 1-2 - wybor, Enter / {cross} / klik - start",

    "Wybierz postac",
    {"Bohater", "Bohaterka"},
    "model tymczasowy",
    {{"Stroj zwykly", "Stroj swiateczny", "Stroj budowlanca", "Gornik, galowy", "Gornik, roboczy", "Czarny Goral", "Harcerz ZHR", "Strazak OSP", "Strazak PRL", "Garnitur", "Bez marynarki", "", "", ""},
     {"Stroj zwykly", "Swiateczny, dluga", "Swiateczny, krotka", "Stroj budowlanca", "Gornik, galowy",
      "Gornik, roboczy", "Czarna Goralka", "Harcerka ZHR", "Strazaczka OSP", "Strazaczka PRL", "Suknia czarna", "Suknia czerwona", "Czarna, krotka", "Czerwona, krotka"}},
    "Lewo / prawo - postac, gora / dol - stroj, Enter / {cross} / klik - dalej",

    "Wybierz mape",
    "Zielona arena",
    "Lewo / prawo - mapa, Enter / {cross} / klik - start, Backspace / {circle} - powrot do postaci",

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
    "Zacznij od nowa",
    "Powrot do menu",
    "Wyjdz z gry",
    "Gora / dol - wybor, lewo / prawo - zmiana, Enter / {cross} - zatwierdz, Esc / {circle} - powrot",
    "Esc / {options} - menu i sterowanie",

    "Umiejetnosci",
    {"Sila ataku", "Szybkosc ataku", "Stamina", "Zdrowie"},
    "Punkty umiejetnosci: %d",
    "Twoje bonusy",
    "Zaznaczone",
    "Wezel: bonus do wszystkiego",
    "Wykupione",
    "Enter / {cross} / klik - wykup",
    "Brak punktow umiejetnosci",
    "Najpierw poprzedni punkt",
    "Najpierw wezel powyzej",
    "Zapelnij dowolna sciezke: %d pkt",
    {"Strzalki / {dpad} - wybor, kolko - przewijanie", "Enter / {cross} - wykup", "Esc / {circle} - powrot, punkty nie przepadna"},
    "Zatwierdzic umiejetnosci?",
    "Cofniecie oddaje punkty wydane przed chwila",
    "Zatwierdz",
    "Cofnij",
    "Enter / {cross} - wybor, Esc / {circle} - wroc do drzewka",
    "+%d punkt umiejetnosci",
    "Punkty umiejetnosci: %d   (K / {r3})",

    "Modyfikator: %s",
    {{"Szansa na ogluszenie", "Tansze ciosy dwureczna"},
     {"Szybsze poruszanie sie", "Tansze ciosy jednoreczna"},
     {"Szybsze odnawianie staminy", "Krotsze wyczerpanie"},
     {"Mocniejsze apteczki", "Czestsze apteczki"}},
    {{"+%g%%", "-%g%% staminy"}, {"x%g", "-%g%% staminy"}, {"x%g", "x%g"}, {"+%g pkt", "+%g%% szans"}},
    {{"ogluszenie +%g%%", "dwur. -%g%%"}, {"ruch x%g", "jednor. -%g%%"}, {"odnaw. x%g", "krotsze wyczerp. x%g"}, {"apteczka +%g", "szansa +%g%%"}},
    "Poziom %d",
    "teraz %s",
    "Strzalki / {dpad} i Enter / {cross} - wybor, Esc / {circle} - pozniej",
    "Enter / {cross} / klik - wybierz modyfikator",
    "Brak punktu na wezel z modyfikatorem",
    "OGLUSZONY!",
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
