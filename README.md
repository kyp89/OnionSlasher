# Onion Slasher

A duel of two axe-wielding beets (C++ / raylib 6.2). The player fights an AI-controlled training dummy.

*[Wersja polska](README.pl.md)*

## Controls

| Action | Keyboard & mouse | Gamepad (PS5 / Xbox) |
|---|---|---|
| Move | WASD | left stick |
| Camera | mouse | right stick |
| Run | Shift | R2 / L3 |
| Jump | Space | Cross / A |
| Dodge | Ctrl / C | Circle / B |
| Attack (2× = combo) | LMB | Square / R1 |
| Block (pressed just in time = parry) | RMB (hold) | L1 (hold) |
| Lock on enemy | Q / middle button (hold) | L2 (hold) |
| Zoom | mouse wheel | D-pad up / down |
| Language | L | Share / Select |
| Mouse cursor | TAB (Windows) | – |
| Reload settings | F5 (Windows) | – |

The game asks for the language (Polish / English) at start and remembers the choice.

## Settings

All numbers (speeds, health, stamina, focus, AI, parry…) live in [assets/ustawienia.ini](assets/ustawienia.ini). Change a value and press **F5** in game – no rebuild needed.

## Building

Requirements: CMake 3.26+, MinGW-w64 (g++, C++17), internet access on first configure (CMake downloads raylib 6.2).

```sh
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j 8
./build/OnionSlasher.exe
```

### VS Code

- **Ctrl+Shift+B** – configure and build (`build/`)
- **Run and Debug**: **Debug app**, **Release (Windows) - build, package ZIP and run** (`dist/OnionSlasher-windows.zip`), **Release (Web) - build, package ZIP and run in browser** (`dist/OnionSlasher-web.zip`, opens in Edge).

## Windows release

```sh
cmake -S . -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target dist
```

Result: `dist/OnionSlasher-windows.zip` (exe + assets + README). Release has no console window and is statically linked (no MinGW DLLs needed).

## Browser release (itch.io)

Install once: Python 3.8+, Git, Emscripten SDK (default path `D:\tools\emsdk`, or set the `EMSDK` environment variable), Ninja:

```bat
git clone https://github.com/emscripten-core/emsdk.git D:\tools\emsdk
cd D:\tools\emsdk
emsdk install latest
emsdk activate latest
```

Build and test locally:

```bat
scripts\emsdk.bat emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
scripts\emsdk.bat cmake --build build-web --target dist
scripts\emsdk.bat emrun --no_browser --port 6931 dist\OnionSlasher-web
```

On itch.io: *Kind of project* **HTML**, upload `dist/OnionSlasher-web.zip`, tick **This file will be played in the browser**, embed size **1280 × 720** with a fullscreen button.

In the browser the mouse is captured after a click ("Click to play"), **Esc** releases it, F5 reloads the page and the language is stored in `localStorage`.
