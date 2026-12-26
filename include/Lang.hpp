#pragma once

// Języki interfejsu. Domyślny font raylib nie ma polskich znaków,
// więc polskie napisy są pisane bez diakrytyków.
enum class Language { English, Polish };

constexpr int HELP_LINES = 8;
constexpr int SKILL_HINT_LINES = 3;

// {square} i inne nazwy w klamrach to obrazki przycisków pada, rysuje je ButtonIcons (help, podpowiedzi).
// Wszystkie napisy widoczne w grze. Pola z "Fmt" to formaty dla TextFormat (printf).
struct Strings {
    const char* languageName;

    // HUD - sterowanie
    const char* help[HELP_LINES];
    const char* padFmt;            // %s
    const char* padNone;
    const char* hpFmt;             // %.0f %.0f %d
    const char* defeatedRespawn;
    const char* stamina;
    const char* exhausted;         // zamiast "stamina", gdy spadła do zera
    const char* pressureFmt;       // %d %s, pod F1
    const char* focusFmt;          // %d %d
    const char* weaponFmt;         // %s
    const char* gunFmt;            // %s %s %.0f
    const char* oneHand;
    const char* twoHands;
    const char* ammoFmt;           // %d %d (załadowane, zapas)
    const char* reloading;
    const char* noAmmo;
    const char* reloadHint;        // pusty magazynek, jest zapas
    const char* ammoRefilled;
    const char* wheelGuns;
    const char* wheelMelee;
    const char* wheelHint;         // pod kołem: jak zmienić broń na pozycji
    const char* languageToastFmt;  // %s
    const char* musicFmt;          // %s
    const char* musicOff;
    const char* clickToPlay;       // przeglądarka: mysz nieprzechwycona

    // Napisy nad głowami
    const char* parry;
    const char* blocked;
    const char* guardBreak;
    const char* blockPierced;      // blok jednoręczny przeciw broni dwuręcznej
    const char* hit;
    const char* defeated;
    const char* dodged;
    const char* kicked;
    const char* shoved;            // przeciwnik odepchnął gracza
    const char* missed;
    const char* focusLossFmt;      // %d
    const char* medkitFmt;         // %d
    const char* roundHealedFmt;    // %d, życie po rundzie
    const char* fullHealth;        // apteczka przy pełnym życiu
    const char* medkitPickedFmt;   // %d %d (ile ma, ile może mieć)
    const char* medkitsFullFmt;    // %d
    const char* noMedkits;
    const char* healing;           // nad paskiem zastrzyku
    const char* medkitKey;         // przy liczniku apteczek
    const char* dummyLabelFmt;     // %d
    const char* medicName;         // nad głową przeszkadzajki, zawsze
    const char* throwerName;
    const char* medicHealFmt;      // %d, nad wyleczonym przeciwnikiem
    const char* portalBoss;        // nad portalem, za nim odległość
    const char* portalBack;
    const char* shocked;           // porażenie prądem
    const char* shockLeftFmt;      // %.1f, pasek pod postacią
    const char* bagBroken;         // strzał w torbę bossa
    const char* shockTraitFmt;     // %s %.0f, cecha broni na pasku bossa
    const char* shockOffFmt;       // %.0f s
    const char* phaseFmt;          // %d %d
    const char* phaseMedkit;       // po fazie
    const char* allRestored;

    // Ustawienia
    const char* logMarked;         // F2: znacznik w rejestrze walki
    const char* logOff;
    const char* settingsLoadedFmt; // %d %s
    const char* settingsUnknown;
    const char* settingsMissingFmt;// %s

    // Podpowiedź sterowania w menu (język, postać)
    const char* menuHint;

    // Menu wyboru postaci
    const char* chooseHero;
    const char* heroNames[2];      // kolejność jak w HeroRoster
    const char* heroPlaceholder;   // brak pliku modelu
    const char* lookNames[2][14];   // [postać][wygląd], kolejność jak w HeroRoster
    const char* heroHint;          // sterowanie na tym ekranie

    // Menu wyboru mapy
    const char* chooseMap;
    const char* greenArena;        // jedyna mapa bez nazwy w mapy.ini
    const char* mapHint;

    // Menu ustawień
    const char* settings;
    const char* settingsButton;    // przycisk na ekranach przed startem
    const char* resolution;
    const char* screenMode;
    const char* language;
    const char* fullscreen;
    const char* windowed;
    const char* nativeMark;        // dopisek przy rozdzielczości monitora
    const char* back;
    const char* backToGame;
    const char* restart;
    const char* mainMenu;
    const char* quitGame;
    const char* settingsHint;
    const char* menuToast;         // na początku gry

    // Drzewko umiejętności
    const char* skills;
    const char* skillNames[4];     // kolejność jak w enum Skill
    const char* skillPointsFmt;    // %d
    const char* skillTotal;
    const char* skillSelected;
    const char* skillHub;
    const char* skillTaken;
    const char* skillAvailable;
    const char* skillNoPoints;
    const char* skillNeedsPrevious;
    const char* skillNeedsHub;
    const char* skillNeedsPathFmt; // %d
    const char* skillsHint[SKILL_HINT_LINES];
    const char* skillsAsk;         // pytanie przy powrocie do gry
    const char* skillsAskInfo;
    const char* skillsAccept;
    const char* skillsUndo;
    const char* skillsAskHint;
    const char* skillGainedFmt;    // %d
    const char* skillsToastFmt;    // %d

    // Modyfikatory z węzłów, [Skill][który]
    const char* modTitleFmt;       // %s: ścieżka
    const char* modNames[4][2];
    const char* modFmt[4][2];      // %g
    const char* modShortFmt[4][2]; // %g, panel z boku
    const char* modTierFmt;        // %d
    const char* modNowFmt;         // %s: obecna wartość
    const char* modHint;
    const char* modAvailable;
    const char* modNoPoints;       // pełna ścieżka, a brakuje punktu na węzeł
    const char* stunned;
};

const Strings& Tr();

Language CurrentLanguage();
void SetLanguage(Language language);
void ToggleLanguage();  // przełącza i zapisuje wybór

// Windows: language.txt obok pliku wykonywalnego, przeglądarka: localStorage
void LoadLanguageSetting();
void SaveLanguageSetting();
