#pragma once

#include <raylib.h>

#include <string>
#include <vector>

// Mapy do wyboru: każdy folder z plikiem uklad.mapa w assets/mapy i na końcu zielona arena (id = "").
// Kolejność i nazwy są w dziale [nazwy] pliku mapy.ini, obrazek w <mapa>/podglad.png (może go nie być).
class MapList {
public:
    struct Entry {
        std::string id;                 // nazwa folderu
        std::string polish, english;    // pusta = napis z Lang (zielona arena)
        Texture2D picture{};
    };

    void Load(const std::string& iniPath);
    void Unload();
    const std::vector<Entry>& All() const { return entries_; }
    int Find(const std::string& id) const;  // -1 = nie ma takiej

private:
    std::vector<Entry> entries_;
};

// Zapamiętany wybór. iniChoice to "mapa =" z mapy.ini: gdy zmieniło się od ostatniego zapisu
// (nowy eksport z Blendera), wygrywa z tym, co gracz wybrał wcześniej.
std::string LoadMapChoice(const std::string& iniChoice);
void SaveMapChoice(const std::string& id, const std::string& iniChoice);

// Ekran wyboru mapy, po wyborze postaci. choice: na wejściu zaznaczona mapa, na wyjściu wybrana
enum class MapMenuResult { Chosen, Back, Quit };
MapMenuResult RunMapMenu(const MapList& maps, std::string& choice);
