# Onion Slasher

Pojedynek dwóch buraków z siekierami (C++ / raylib 6.2). Gracz walczy z manekinem sterowanym przez AI.

*[English version](README.md)*

## Sterowanie

| Akcja | Klawiatura i mysz | Pad (PS5 / Xbox) |
|---|---|---|
| Ruch | WSAD | lewa gałka |
| Kamera | mysz | prawa gałka |
| Bieg | Shift | R2 / L3 |
| Skok | Spacja | Krzyżyk / A |
| Unik (odskok) | Ctrl / C | Kółko / B |
| Atak (2× = combo) | LPM | Kwadrat / R1 |
| Blok (wciśnięty w porę = parada) | PPM (trzymany) | L1 (trzymany) |
| Lock na przeciwniku | Q / środkowy przycisk (trzymany) | L2 (trzymany) |
| Zoom | kółko myszy | krzyżak góra / dół |
| Język | L | Share / Select |
| Kursor myszy | TAB (Windows) | – |
| Wczytaj ustawienia | F5 (Windows) | – |

Na starcie gra pyta o język (polski / angielski). Wybór jest zapamiętywany.

## Ustawienia

Wszystkie liczby (prędkości, życie, stamina, skupienie, AI, parada…) są w [assets/ustawienia.ini](assets/ustawienia.ini). Zmień wartość i wciśnij **F5** w grze – bez kompilacji.

## Budowanie

Wymagania: CMake 3.26+, MinGW-w64 (g++, C++17), internet przy pierwszej konfiguracji (CMake pobiera raylib 6.2).

```sh
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j 8
./build/OnionSlasher.exe
```

### VS Code

- **Ctrl+Shift+B** – konfiguracja i build (`build/`)
- **Run and Debug** – trzy konfiguracje:
  - **Debug app** – build Debug pod gdb,
  - **Release (Windows) - build, package ZIP and run** – tworzy `dist/OnionSlasher-windows.zip`,
  - **Release (Web) - build, package ZIP and run in browser** – tworzy `dist/OnionSlasher-web.zip` i otwiera grę w Edge.

## Wydanie na Windows

```sh
cmake -S . -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target dist
```

Wynik: `dist/OnionSlasher-windows.zip` (exe + assets + README). Release to samo okno gry (bez konsoli) i statycznie zlinkowany exe – działa bez DLL-i MinGW.

## Wydanie w przeglądarce (itch.io)

### Co zainstalować (jednorazowo)

1. **Python 3.8+** (do instalacji emsdk) – w instalatorze zaznacz *Add python.exe to PATH* i wyłącz aliasy Microsoft Store dla `python.exe`.
2. **Git**.
3. **Emscripten SDK** w ścieżce bez spacji i polskich znaków (domyślnie `D:\tools\emsdk`):

   ```bat
   git clone https://github.com/emscripten-core/emsdk.git D:\tools\emsdk
   cd D:\tools\emsdk
   emsdk install latest
   emsdk activate latest
   ```

   Jeśli emsdk jest gdzie indziej, ustaw zmienną środowiskową `EMSDK`.
4. **Ninja** (zwykle jest w paczce MinGW-w64).

[scripts/emsdk.bat](scripts/emsdk.bat) sam ustawia środowisko emsdk dla każdego polecenia.

### Budowanie

```bat
scripts\emsdk.bat emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
scripts\emsdk.bat cmake --build build-web --target dist
scripts\emsdk.bat emrun --no_browser --port 6931 dist\OnionSlasher-web
```

Ostatnie polecenie udostępnia grę pod http://localhost:6931 (przeglądarka nie uruchomi `.wasm` z `file://`).

### Na itch.io

1. *Create new project* → *Kind of project*: **HTML**.
2. Wgraj `dist/OnionSlasher-web.zip` i zaznacz **This file will be played in the browser**.
3. *Embed options*: rozmiar **1280 × 720**, włącz przycisk pełnego ekranu.
4. Opcjonalnie wgraj `dist/OnionSlasher-windows.zip` jako wersję do pobrania.

### Różnice w przeglądarce

- Mysz jest przechwytywana dopiero po kliknięciu – gra czeka z napisem „Kliknij, aby grac”. **Esc** zwalnia mysz i wstrzymuje grę.
- Esc nie zamyka gry, F5 przeładowuje stronę (ustawienia są wbudowane w paczkę – zmienia się je przed buildem).
- Język jest zapamiętywany w `localStorage` przeglądarki.
