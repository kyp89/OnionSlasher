#pragma once

#include <string>
#include <vector>

// Ekran gry: pełny ekran albo okno i rozdzielczość.
//  - Domyślnie pełny ekran w rozdzielczości monitora, na którym działa gra.
//  - Pełny ekran nie przełącza trybu monitora. Niższa rozdzielczość dotyczy świata 3D (rysowany mniejszy
//    i rozciągany na ekran), a napisy i menu zostają ostre.
//  - W oknie rozdzielczość to rozmiar okna.
// Wybór gracza: display.txt obok .exe. W przeglądarce rozmiar ustala strona, więc to wszystko nic nie robi.
namespace display {

struct Resolution {
    int width = 0, height = 0;
    bool operator==(const Resolution& o) const { return width == o.width && height == o.height; }
};

void Init();      // po InitWindow: wczytuje i stosuje wybór gracza
void Shutdown();  // przed CloseWindow

bool IsFullscreen();
void SetFullscreen(bool fullscreen);  // zapisuje wybór

Resolution Monitor();   // rozdzielczość monitora, na którym jest gra
Resolution Current();   // wybrana rozdzielczość w bieżącym trybie
std::vector<Resolution> Options();     // do wyboru w bieżącym trybie, od najmniejszej (zawiera Current)
void SetResolution(Resolution value);  // zapisuje wybór

// Świat 3D rysuje się między tymi wywołaniami (wewnątrz BeginDrawing)
void BeginWorld();
void EndWorld();

} // namespace display
