#pragma once

#include <raylib.h>
#include <memory>
#include <string>
#include <vector>

// Jedna broń: model + liczby. Plik .glb jest wspólny dla wszystkich postaci i ma układ kanoniczny:
// chwyt (miejsce dłoni) w (0,0,0), długość w +Y, ostrze / przód w +Z. Postać sama przykłada
// chwyt do swojej kości dłoni (Player::SetWeapon), więc każda broń pasuje do każdej postaci.
struct Weapon {
    std::string id;             // nazwa sekcji w bronie.ini, np. "lom"
    std::string file;           // plik w assets/bronie/, np. "lom.glb"
    std::string namePl, nameEn; // napis na ekranie (bez polskich znaków - font raylib ich nie ma)
    float damage  = 1.0f;       // ile życia zabiera trafienie
    float speed   = 1.0f;       // tempo ciosu: 1 = normalne, 1.3 = o 30% szybciej
    float reach   = 1.0f;       // zasięg: 1 = tyle, na ile wygląda model, 1.2 = o 20% dalej
    float stamina = 1.0f;       // mnożnik kosztu ciosu w staminie
    float scale   = 1.0f;       // mnożnik wielkości modelu
    Model model{};
    Vector3 hitPoint{0, 0, 0};  // środek ostrza w układzie broni (liczony z modelu)

    const char* Name() const;   // w bieżącym języku
};

// Lista broni z pliku assets/bronie/bronie.ini. Nowa broń = plik .glb + nowa sekcja, bez zmian w kodzie.
class WeaponList {
public:
    // Ponowne wywołanie (F5) odświeża liczby i dodaje nowe bronie. Broń usunięta z pliku znika
    // z listy dopiero po restarcie. Bronie bez modelu są pomijane. false, gdy lista jest pusta.
    bool Load(const std::string& iniPath, Shader shader);
    void Unload();

    int Count() const { return (int)list_.size(); }
    const Weapon* Get(int i) const { return (i >= 0 && i < Count()) ? list_[i].get() : nullptr; }
    const Weapon* Find(const std::string& id) const;  // brak takiej -> pierwsza z listy (z ostrzeżeniem)
    const Weapon* Next(const Weapon* current) const;  // następna na liście, po ostatniej pierwsza

private:
    std::vector<std::unique_ptr<Weapon>> list_;       // wskaźniki są stałe - postacie je trzymają
    int IndexOf(const std::string& id) const;
};
