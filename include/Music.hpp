#pragma once

#include <string>

// Muzyka z pliku assets/muzyka/muzyka.ini: sekcja = lista utworów, np. [menu] i [walka].
// Zmiana utworów i głośności nie wymaga kompilacji. Wymaga audio::Init().
namespace music {

// Ponowne wywołanie (F5) odświeża głośność i listy; utwór, który nadal jest na liście, gra dalej
bool Load(const std::string& iniPath);
void Shutdown();  // przed audio::Shutdown

bool Has(const std::string& list);  // lista jest w muzyka.ini i ma choć jeden utwór
void Play(const std::string& list);  // przejście do utworów z tej listy (ta sama lista: gra dalej)
void Update(float dt);               // co klatkę: dosyła dane do karty i zmienia utwory

void Next();                 // N: następny utwór
bool ToggleMuted();          // M: true = wyciszona
const std::string& Title();  // z nazwy pliku, "" = nic nie gra

} // namespace music
