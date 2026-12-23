#pragma once

#include <raylib.h>
#include <string>

// Dźwięki z pliku assets/dzwieki/dzwieki.ini: jedna sekcja = jedno zdarzenie, np. [zamach_miecz].
// Sekcja wymienia pliki (gra losuje jeden z nich) i głośność. Nowe pliki i wersje dodaje się bez zmian w kodzie.
// Brak karty dźwiękowej, pliku albo sekcji nie zatrzymuje gry, dźwięk jest wtedy pomijany.
namespace audio {

void Init();      // po InitWindow
void Shutdown();  // przed CloseWindow

// Ponowne wywołanie (F5) odświeża głośności i dogrywa nowe pliki. false = brak pliku
bool Load(const std::string& iniPath);

bool Has(const std::string& id);

// Dźwięk bez miejsca w świecie (menu, własne odgłosy gracza). volume mnoży głośność z pliku.
void Play(const std::string& id, float volume = 1.0f);
// Dźwięk w świecie: cichnie z odległością od słuchacza i dochodzi z właściwej strony
void PlayAt(const std::string& id, Vector3 position, float volume = 1.0f);

// Słuchacz: postać gracza, a prawa strona według kamery
void SetListener(Vector3 position, Vector3 right);

} // namespace audio
