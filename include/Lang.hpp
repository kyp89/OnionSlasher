#pragma once

// Języki interfejsu. Domyślny font raylib nie ma polskich znaków,
// więc polskie napisy są pisane bez diakrytyków.
enum class Language { English, Polish };

// Wszystkie napisy widoczne w grze. Pola z "Fmt" to formaty dla TextFormat (printf).
struct Strings {
    const char* languageName;

    // HUD - sterowanie
    const char* help[7];
    const char* padFmt;            // %s
    const char* padNone;
    const char* hpFmt;             // %.0f %.0f %d
    const char* defeatedRespawn;
    const char* stamina;
    const char* focusFmt;          // %d %d
    const char* weaponFmt;         // %s
    const char* languageToastFmt;  // %s
    const char* clickToPlay;       // przeglądarka: mysz nieprzechwycona

    // Napisy nad głowami
    const char* parry;
    const char* blocked;
    const char* guardBreak;
    const char* hit;
    const char* defeated;
    const char* dodged;
    const char* kicked;
    const char* focusLossFmt;      // %d
    const char* victoryFmt;        // %d
    const char* growthFmt;         // %d
    const char* dummyLabelFmt;     // %d

    // Ustawienia
    const char* settingsLoadedFmt; // %d %s
    const char* settingsUnknown;
    const char* settingsMissingFmt;// %s

    // Podpowiedź sterowania w menu (język, postać)
    const char* menuHint;

    // Menu wyboru postaci
    const char* chooseHero;
    const char* heroNames[2];      // kolejność jak w HeroRoster
    const char* heroPlaceholder;   // brak pliku modelu
};

const Strings& Tr();

Language CurrentLanguage();
void SetLanguage(Language language);
void ToggleLanguage();  // przełącza i zapisuje wybór

// Windows: language.txt obok pliku wykonywalnego, przeglądarka: localStorage
void LoadLanguageSetting();
void SaveLanguageSetting();
