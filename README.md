# Onion Slasher

An onion with a sword versus a gangster pumpkin with a baseball bat (C++ / raylib 6.2). The player controls the onion, the AI controls the enemy – once defeated, a new one rises from the ground, picked at random: the pumpkin or one of five beets. Every three fights add one more enemy: fights 1–3 have one, 4–6 two and so on, up to six at once. The same enemy never appears twice at a time, and the next fight starts once all of them are defeated (`walki_na_dodatkowego` and `max_przeciwnikow` in the settings).

## Models

| File in `assets/` | What |
|---|---|
| `cebula_gracz.glb` | player (onion, starts with the sword) |
| `cebula_bohaterka.glb` | heroine, the second playable character (without this file the game shows `cebula.glb`) |
| `cebula.glb` | previous onion, temporary model for the heroine |
| `dynia.glb` | enemy variant: pumpkin + baseball bat |
| `burak_reworked.glb` | enemy variant: beet + axe |
| `burak_cygaro.glb` | enemy variant: beet with glasses and cigar + axe |
| `burak_zly.glb` | enemy variant: angry shirtless beet + crowbar |
| `burak_okularnik.glb` | enemy variant: big-bellied beet with square glasses + entrenching shovel |
| `burak_zaspany.glb` | enemy variant: sleepy big-bellied beet + sword |
| `bronie/*.glb` + `bronie/bronie.ini` | weapons: sword, bat, axe, crowbar, entrenching shovel, and their settings |
| `dzwieki/*.wav` + `dzwieki/dzwieki.ini` | sounds (all CC0), their volumes and the list of events |
| `muzyka/*.ogg` + `muzyka/muzyka.ini` | music, its volume and the track lists; credits in `muzyka/AUTORZY.txt` |
| `mapy/mapy.ini` + `mapy/<name>/` | maps from Blender: the choice, layout and blocks |
| `fizyka.ini` | physics of the headband, hair and other loose parts |
| `burak.glb` | old beet model (unused for now) |

All characters share the beet's skeleton and animations. The weapon is attached to the `bron` bone (`siekiera` in `burak.glb`); each weapon is a single file with its grip at (0,0,0) that fits every character. The models are exported by the Blender add-on `blender_plugins/claude_workdir/addons/claude_onionslasher_export.py` (N panel > OnionSlasher).

*[Wersja polska](README.pl.md)*

## Controls

| Action | Keyboard & mouse | Gamepad (PS5 / Xbox) |
|---|---|---|
| Move | WASD | left stick |
| Camera | mouse | right stick |
| Run | Shift | R2 / L3 |
| Jump | Space | Cross / A |
| Dodge (2× quickly with a direction = roll that way) | Ctrl / C | Circle / B |
| Attack (2× = combo) | LMB | Square / R1 |
| Block (pressed just in time = parry) | RMB (hold) | L1 (hold) |
| Lunge: a leaping weapon thrust | forward dodge + attack (within 0.2 s, either order) | same |
| Kick: pushes the enemy back | hold block + attack | same |
| Switch weapon (not mid-swing) | E = next, 1–5 = pick one | D-pad up |
| Lock on enemy (with several: the one closest to the screen centre) | Q / middle button (hold) | L2 (hold) |
| Zoom | mouse wheel | D-pad right / left |
| Language | L | Share / Select |
| Mouse cursor | TAB (Windows) | – |
| Music: next track, on / off | N, M | – |
| Reload the .ini files | F5 (Windows) | – |
| Menu: settings, controls, quit | Esc | Options / Start |
| Test info (show / hide) | F1 | – |

The game asks for the language (Polish / English) at start and then for the character: hero or heroine (arrows, 1–2, mouse or gamepad). Both choices are remembered. Settings open there with the corner button, Esc or Triangle / Y.

## Display and resolution

The game starts fullscreen at the resolution of the monitor it runs on. The menu (Esc) changes the resolution, switches to a window and changes the language. Changes apply at once and are saved in `display.txt` next to the .exe (delete it to restore the defaults).

- Fullscreen never switches the monitor mode. A lower resolution applies to the 3D world, which is stretched to the screen without edge smoothing (MSAA). Text and menus stay sharp.
- In a window the resolution is the window size.
- The interface scales with the screen: in code it is always at least 1280 × 720 units (`src/Ui.cpp`). Draw 2D text between `ui::Begin()` and `ui::End()` and take the screen size from `ui::Width()` and `ui::Height()`.
- Code: `src/Display.cpp` (mode and resolution), `src/SettingsMenu.cpp` (menu).

F1 shows test info: controls, gamepad, character state and speed, enemy focus, FPS and labels above enemies. It is hidden at start.

## Settings

All numbers (speeds, health, stamina, focus, AI, parry…) live in [assets/ustawienia.ini](assets/ustawienia.ini). Change a value and press **F5** in game – no rebuild needed.

### Game speed

Section `[tempo]`: `baseMoveSpeed` and `baseAttackSpeed` apply to every character, `playerMoveSpeedBuff` and `playerAttackSpeedBuff` only to the player (1.25 = 25% faster). In code the buffs are `Player::moveSpeedBuff` and `Player::attackSpeedBuff` and can be changed at runtime. F5 restores the values from the file.

### Stamina and exhaustion

- Stamina starts to recover 1 s after the last effort. The bottom third of the bar recovers 3 times faster, the middle third 2 times faster, the top third at `stamina_odnawianie`.
- A normal swing is possible even with too little stamina: it takes what is left and hits at full strength.
- Zero stamina means exhaustion: the bar turns red and counts down 2 s until recovery starts, which ends the exhaustion. Normal swings are free during that time, but deal 1/5 damage, take twice as long and take half the focus. There is no dodging, and a block breaks on the first hit. The kick works as it always does without stamina.
- Full-strength swings, kicks and blocking hold recovery back, weak swings do not. Another guard break does not restart the countdown.
- Wins do not raise stamina (`wygrana_wzrost_staminy = 0` in `[gra]`).

Values: `stamina_*` and `wycienczenie_*`, separate in `[gracz]` (player) and `[przeciwnik]` (enemy).

### Lunge and kick

Both player characters have them (`Wypad` and `Kopniecie` animations), enemies do not. The numbers are in the `[gracz]` section: `wypad_*`, `koszt_wypadu`, `kopniecie_*`.

- The lunge deals 150% weapon damage and costs 18 stamina on top of the dodge. Without enough stamina it stays a plain dodge. You are not invulnerable during a lunge.
- The kick costs as much as a normal attack, deals 10% weapon damage and pushes 1.6 m. Blocking does not stop it. It also works without stamina, but deals no damage and pushes 1.1 m.

### Weapons

The list lives in [assets/bronie/bronie.ini](assets/bronie/bronie.ini): damage, speed, reach, stamina cost and scale of each weapon (F5 works here too). Enemies use the same weapons. To add one:

1. model it in Blender in the `BRONIE` collection (grip at (0,0,0), length +Z, blade -Y),
2. export it to `assets/bronie/` (`blender_plugins/claude_workdir/tools/export_bronie.py`),
3. add a section to `bronie.ini`. The game code stays unchanged.

### Maps from Blender

A map is laid out in Blender and the game assembles it from blocks. A block (house, street lamp, piece of track) is one `.glb` file, loaded once and drawn in many places. The layout is a list in `assets/mapy/<name>/uklad.mapa`. [assets/mapy/mapy.ini](assets/mapy/mapy.ini) picks the map: `mapa = probna_ulica`, and an empty `mapa =` is the green arena. F5 works here too.

The add-on is `blender_plugins/claude_workdir/addons/claude_onionslasher_mapa.py`, panel N > OnionSlasher > Mapa: collections `MAPA` (what is in the game) and `KLOCKI` (block originals), collisions (box, cylinder, invisible walls), `START` and `WROG` (enemy) markers, export. 1 Blender unit = 1 m.

- The ground is flat, at height 0. There are no stairs, ramps or climbing yet.
- A material is one colour or one texture.
- Enemies walk around single obstacles; they may get stuck in U-shaped corners.
- Code: `src/GameMap.cpp`.

### Sounds

Volumes live in [assets/dzwieki/dzwieki.ini](assets/dzwieki/dzwieki.ini) (F5 works here too): `calosc` (master), `efekty` (effects), `glosy` (voices) and `menu` at the top, then every event separately. `calosc = 0` mutes the game.

- Another version of a sound: put a WAV, OGG or MP3 file in `assets/dzwieki/` and add it to the comma-separated `pliki` list. The game picks one at random.
- A new weapon uses the shared `[zamach]` (swing), `[trafienie]` (hit) and `[blok]` (block) sounds. A section with the weapon's id, e.g. `[zamach_miecz]`, gives it its own.
- Footsteps play when the character's foot touches the ground in the animation.
- Music: track lists for the menu and the fight, volume and fade time live in [assets/muzyka/muzyka.ini](assets/muzyka/muzyka.ini) (F5 works here too). To add a track, put an OGG, MP3 or WAV file in `assets/muzyka/`, add it to `pliki` and credit it in `AUTORZY.txt`. Two tracks are CC BY 3.0, so that file must ship with the game. Code: `src/Music.cpp`.
- Code: `src/Audio.cpp` (playback), `src/GameSounds.cpp` (which event plays which sound).

### Headband and hair physics

Bones named `fiz_<kind>_<chain>_<number>` (e.g. `fiz_opaska_1_0`) are moved by springs in game, on any character (`src/SpringBones.cpp`). Stiffness, damping and the other numbers per kind live in [assets/fizyka.ini](assets/fizyka.ini) (F5 works here too). The bones and weights are added in Blender by `blender_plugins/claude_workdir/lib/claude_fizyka.py`.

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

On itch.io: *Kind of project* **HTML**, upload `dist/OnionSlasher-web.zip`, tick **This file will be played in the browser**, embed size preferably **1280 × 720** (the game scales to any size, keeping 16:9) with a fullscreen button.

In the browser the mouse is captured after a click ("Click to play"), **Esc** releases it, F5 reloads the page and the language is stored in `localStorage`.
