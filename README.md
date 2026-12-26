# Onion Slasher

An onion with a sword versus a gangster pumpkin with a baseball bat (C++ / raylib 6.2). The player controls the onion, the AI controls the enemy – once defeated, a new one rises from the ground, picked at random: the pumpkin or one of five beets. Every three fights add one more enemy: fights 1–3 have one, 4–6 two and so on, up to six at once. The same enemy never appears twice at a time, and the next fight starts once all of them are defeated (`walki_na_dodatkowego` and `max_przeciwnikow` in the settings).

## Models

| File in `assets/` | What |
|---|---|
| `cebula_gracz.glb` | player (onion, starts with the sword) |
| `cebula_bohaterka.glb` | heroine, the second playable character (without this file the game shows `cebula.glb`) |
| `cebula_gracz_swieta.glb`, `cebula_bohaterka_swieta.glb`, `cebula_bohaterka_swieta_krotka.glb` | Christmas outfits: hero, heroine in a long and in a short dress (an outfit without its file is not offered) |
| `cebula_gracz_budowlaniec.glb`, `cebula_bohaterka_budowlaniec.glb` | builder outfits for both characters |
| `cebula_*_gornik_galowy.glb`, `cebula_*_gornik.glb` | miner outfits for both characters: gala (miners' orchestra) and work |
| `cebula_gracz_goral.glb`, `cebula_bohaterka_goralka.glb` | folk costumes of the Black Highlanders (Czarni Górale) from the Poprad valley |
| `cebula_gracz_harcerz.glb`, `cebula_bohaterka_harcerka.glb` | Polish scout uniforms (ZHR), adult instructors |
| `cebula_gracz_strazak.glb`, `cebula_bohaterka_strazaczka.glb` | Silesian volunteer firefighters (OSP) |
| `cebula_gracz_strazak_prl.glb`, `cebula_bohaterka_strazaczka_prl.glb` | volunteer firefighters from the Star 25 era |
| `cebula_gracz_garnitur.glb`, `cebula_gracz_bez_marynarki.glb`, `cebula_bohaterka_suknia_czarna.glb`, `cebula_bohaterka_suknia_czerwona.glb`, `cebula_bohaterka_suknia_*_krotka.glb` | formal wear: a suit, the same without the jacket, a black and a red gown, long or short |
| `cebula.glb` | previous onion, temporary model for the heroine |
| `dynia.glb` | enemy variant: pumpkin + baseball bat |
| `burak_reworked.glb` | enemy variant: beet + axe |
| `burak_cygaro.glb` | enemy variant: beet with glasses and cigar + axe |
| `burak_zly.glb` | enemy variant: angry shirtless beet + crowbar |
| `burak_okularnik.glb` | enemy variant: big-bellied beet with square glasses + entrenching shovel |
| `burak_zaspany.glb` | enemy variant: sleepy big-bellied beet + sword |
| `przeszkadzajka_sanitariusz.glb`, `przeszkadzajka_rzucacz.glb` | the Medic's cap and backpack, the Bottle thrower's flat cap and crate; the game puts them on a regular beet |
| `butelka.glb` | the bottle thrown by enemies |
| `apteczka.glb` | the medkit dropped by defeated enemies |
| `strzykawka.glb` | the syringe in the hand while using a medkit |
| `bronie/*.glb` + `bronie/bronie.ini` | weapons: sword, bat, axe, crowbar, entrenching shovel, pistol, rifle, shotgun, pickaxe, shovel, sledgehammer, highlander axe (ciupaga), knight sword, greatsword, and their settings |
| `dzwieki/*.wav` + `dzwieki/dzwieki.ini` | sounds (all CC0), their volumes and the list of events |
| `przyciski/ps/*.png`, `przyciski/xbox/*.png` + `przyciski/przyciski.ini` | gamepad button icons (Kenney, CC0) and the choice of the set |
| `muzyka/*.ogg` + `muzyka/muzyka.ini` | music, its volume and the track lists; credits in `muzyka/AUTORZY.txt` |
| `mapy/mapy.ini` + `mapy/<name>/` | maps from Blender: default map and menu names, layout, blocks, picture |
| `fizyka.ini` | physics of the headband, hair and other loose parts |
| `burak.glb` | old beet model (unused for now) |

All characters share the beet's skeleton and animations. The weapon is attached to the `bron` bone (`siekiera` in `burak.glb`); each weapon is a single file with its grip at (0,0,0) that fits every character. The models are exported by the Blender add-on `blender_plugins/claude_workdir/addons/claude_onionslasher_export.py` (N panel > OnionSlasher).

*[Wersja polska](README.pl.md)*

## Gamepad button icons

Menus and hints show gamepad buttons as pictures. The set (PlayStation or Xbox) follows the name of the connected gamepad; without one it is PlayStation. Steam and DS4Windows present a PlayStation pad as an Xbox one, so set `zestaw = ps` in [assets/przyciski/przyciski.ini](assets/przyciski/przyciski.ini) then (F5 reloads it). In `src/Lang.cpp` a button is a name in braces, e.g. `R / {square}`; draw such text with `icons::Draw` (`src/ButtonIcons.cpp`).

## Controls

| Action | Keyboard & mouse | Gamepad (PS5 / Xbox) |
|---|---|---|
| Move | WASD | left stick |
| Camera | mouse | right stick |
| Run | Shift | R2 / L3 |
| Jump | Space | Cross / A |
| Dodge (2× quickly with a direction = roll that way) | Ctrl / C | Circle / B |
| Attack (2× = combo) | LMB | Square / R1 |
| Overhead attack (2× = two overhead strikes) | attack while moving forward | same |
| Block (pressed just in time = parry) | RMB (hold) | L1 (hold) |
| Lunge: a leaping weapon thrust | forward dodge + attack (within 0.2 s, either order) | same |
| Kick: pushes the enemy back | hold block + attack | same |
| Switch weapon (not mid-swing) | E = next, 1–9 = pick one | D-pad up |
| Weapon wheel (slows the game, release to pick): guns left, melee right | hold F + mouse | hold Triangle / Y + left stick |
| Weapon wheel: next / previous weapon in the category | mouse wheel down / up | R1 / L1 |
| Guns: shoot | LMB | R1 |
| Guns: aim over the shoulder | RMB (hold) | L2 (hold) |
| Guns: block | Q / middle button (hold) | L1 (hold) |
| Weapon in one / two hands (pistol and melee, not mid-swing) | F (tap) | Triangle / Y (tap) |
| Guns: reload (never automatic) | R | Square |
| Lock on enemy (with several: the one closest to the screen centre) | Q / middle button (hold) | L2 (hold) |
| Zoom | mouse wheel | D-pad right / left |
| Use a medkit | H | D-pad down |
| Skill tree (opens by itself after a round) | K | R3 |
| Language | L | Share / Select |
| Mouse cursor | TAB (Windows) | – |
| Music: next track, on / off | N, M | – |
| Reload the .ini files | F5 (Windows) | – |
| Menu: settings, controls, start over, return to menu, quit | Esc | Options / Start |
| Test info (show / hide) | F1 | – |
| Boss portal at once (with F1 on) | B | – |
| Portal straight to the main boss (with F1 on) | G | – |
| Restart this fight with Medics and Bottle throwers (with F1 on) | V | – |
| Raise the enemy pressure level, then back to zero (with F1 on) | P | – |
| Mark a spot in the combat log | F2 (Windows) | – |

The game asks for the language (Polish / English) at start and then for the character: hero or heroine (left / right, 1–2, mouse or gamepad). Up / down or the arrows in the character's panel change the outfit (classic, Christmas, builder, a miner in gala or work clothes, a Poprad valley highlander, a ZHR scout instructor, a volunteer firefighter, modern or from the Star 25 era, or formal wear in two versions (four for the heroine); the heroine has two Christmas ones, with a long and a short dress). Outfits only change the look. All choices are remembered. Settings open there with the corner button, Esc or Triangle / Y.

In the in-game menu (Esc) "Start over" restarts from the first fight with the same character, and "Return to menu" ends the run and goes back to the character screen. One run is the `Play` function in `src/main.cpp`: its state is local variables, so new ones reset by themselves.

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

Section `[tempo]`: `baseMoveSpeed` and `baseAttackSpeed` apply to every character, `playerMoveSpeedBuff` and `playerAttackSpeedBuff` only to the player (1.25 = 25% faster). `playerOneHandAttackSpeedBuff` additionally speeds up the player's swings and lunge with a melee weapon held in one hand (`Player::oneHandAttackSpeedBuff`). In code the buffs are `Player::moveSpeedBuff` and `Player::attackSpeedBuff` and can be changed at runtime. F5 restores the values from the file.

### Stamina and exhaustion

- Stamina starts to recover 1 s after the last effort. The bottom third of the bar recovers 3 times faster, the middle third 2 times faster, the top third at `stamina_odnawianie`.
- A normal swing or dodge is possible even with too little stamina: it takes what is left and works at full strength.
- Zero stamina means exhaustion: the bar turns red and counts down 2 s until recovery starts, which ends the exhaustion. Normal swings are free during that time, but deal 1/5 damage, take twice as long and take half the focus. A swing still under way when the exhaustion ends goes back to full speed at once. A dodge is free too, but half as long (`wycienczenie_unik`) and safe only during its first half (`wycienczenie_nietykalnosc`), and there is no roll. A block breaks on the first hit. The kick works as it always does without stamina.
- Full-strength swings, kicks and blocking hold recovery back, weak swings do not. Another guard break does not restart the countdown.

Values: `stamina_*` and `wycienczenie_*`, separate in `[gracz]` (player) and `[przeciwnik]` (enemy).

### Skill tree

A round means defeating the whole pool of enemies. Each one gives a skill point and shortly after opens the tree, with the game paused behind it. Points can be saved for later, K or R3 opens the tree at any time.

- A segment has four paths of three points: attack power, attack speed, stamina and health. They meet in a node with a bonus to everything.
- A node costs one point. Any full path of its segment unlocks it, and the node unlocks the next segment. There are five segments, and skipped points stay available.
- Going back to the game asks whether to confirm or undo what was just bought. Undo gives those points back and stays in the tree. Bonuses start working once confirmed, and confirmed skills cannot be undone.
- Percentages add up and multiply the numbers from the settings file and `bronie.ini`. Power covers strikes, lunge, kick and shots, speed also covers the rate of fire.
- Health points are the ones on screen, where `zycie = 10` is 100 points (`Player::HP_SHOWN`), so +10 is one more sword hit.
- Stamina regeneration grows with the bar, so a full bar takes the same time to come back.
- Death does not take skills away. "Start over" and "Return to menu" reset them.

**Modifiers** (sheet Modyfikatory in `notes/OnionSlasher.xlsx`). A bought node offers one of two modifiers for every full path of its segment, at no extra cost. A path can also be filled after buying the node. A postponed choice waits and the node pulses. Full paths give nothing until there is a point for the node: the window then says what is missing. The level (1-5) is how many times that modifier was chosen, only the value of the highest level counts, and different modifiers work together.

| Path | Modifier 1, per level | Modifier 2, per level |
| --- | --- | --- |
| Attack power | +10% chance to stun on hit (1 s, melee weapons only, not kicks) | attacks with a weapon held in both hands: -10% stamina |
| Attack speed | 20% faster movement | melee attacks with a weapon in one hand: -10% stamina |
| Stamina | 20% faster recovery | exhaustion 1.2 to 2 times shorter |
| Health | medkits heal 10 points more | +10% medkit chance, added to `apteczka_szansa` |

Numbers: section `[modyfikatory]`. Resistance to modifier stuns: `Player::stunChanceTaken` (0.5 = half the chance, for bosses).

Numbers, path length and the number of segments: section `[umiejetnosci]`. Code: rules and bonuses in `Skills.hpp/.cpp`, the window in `SkillMenu.hpp/.cpp`.

### Health and medkits

A defeated enemy no longer heals the player or raises max health. It has a 30% chance to drop a medkit, which disappears after 15 s. Walk over it to pick it up, up to 3 at a time. It heals only when used: H / D-pad down starts a 1.3 s injection into the thigh, and 40% of max health comes back at its end. The character walks slowly meanwhile. A hit, block, dodge, jump or attack interrupts the injection, and the medkit is kept. After a round (the whole pool or a boss defeated) health comes back only up to 50%: a player who has more keeps what they have. They also get one medkit, but only if they have none. After a mini boss health and medkits are fully restored.

- Numbers: `apteczka_*`, `runda_zycie` and `runda_apteczki` in `[gra]`. The injection lasts `apteczka_uzycie` / `apteczka_tempo` seconds. A future bonus should multiply `Player::healSpeedBuff` (in `SkillTree::Apply`, and add it to `SkillTree::Base`).
- Code: `src/Medkits.cpp` (on the ground), `Player::StartHeal` and `ApplyHealPose` (injection, pose computed by the game). Models: `assets/apteczka.glb`, `assets/strzykawka.glb`.

### Block and dodge priority

The player's block and dodge start at once instead of waiting for the current animation. They interrupt an attack at any moment, a lunge (except by another forward dodge), a kick, and the recoil after hitting an enemy's block. An interrupted attack deals no damage and its stamina is not refunded.

- Blocking also works while jumping. After a dodge or roll the guard goes up as soon as the character stops moving.
- A dodge pressed up to 0.25 s too early (after a hit, during another dodge, in the air) happens as soon as it can.
- A raised guard stops hits from every side in front, also when two enemies strike at once.
- Staggers caused by the enemy stay: after a hit, a parried attack or a guard break you have to wait.
- After recoil a new attack is still possible only after 0.4 s.
- `obrona_pierwsza` in `ustawienia.ini`: 1 in `[gracz]`, 0 in `[przeciwnik]` (enemies unchanged). Code: `Player::defenseFirst`.

### Attack direction

- The stick (or the keys) at the moment of the press picks the strike: forward = overhead, sideways = flat to that side, back or centre = diagonal.
- A second combo strike with the stick pointing elsewhere goes that way. It costs the same and still ends the combo.
- The stick may arrive up to 0.08 s after the button. An attack pressed during the second strike waits for its end; a dodge or a block cancels it.
- `atak_z_galki` in `ustawienia.ini`: 1 in `[gracz]`, 0 in `[przeciwnik]` (taken from movement, combo always the same way). Code: `Player::StrikeFor`, `ComboFor`.

### Combat log

The game writes each fight to `logi/walka_<date>.txt` next to the .exe (the last 10 are kept): buttons, stick direction, what happened to every attack press, animation and speed of the strike, stamina, exhaustion and stuns. Lines with `!!` are worth a look, and F2 adds a mark. Turn it off with `rejestr_walki = 0` in `[gra]`. Code: `src/CombatLog.cpp`.

### Overhead strike

Attacking while moving forward is a vertical strike from above the head, and a second press adds another. Damage, timing and cost match the diagonal strike, which stays for standing and stepping back.

- `atak_z_gory` in `ustawienia.ini`: 1 in `[gracz]` (overhead strike while moving forward), 2 = also when standing, 0 = the old diagonal one. Animation `Atak_Przod`, code: `Player::overheadAttack`.

### Lunge and kick

Both player characters have them (`Wypad` and `Kopniecie` animations), enemies do not. The numbers are in the `[gracz]` section: `wypad_*`, `koszt_wypadu`, `kopniecie_*`.

- The lunge deals 150% weapon damage and costs 18 stamina on top of the dodge. Without enough stamina it stays a plain dodge. You are not invulnerable during a lunge.
- With the weapon in both hands the character draws it back to the hip, then drives it level and straight ahead into the enemy's torso. The game computes this pose (`Player::LungeHold`), the legs come from the `Wypad` animation.
- Another forward dodge (alone or with an attack) waits until the thrust has landed. A side or backward dodge and the block interrupt the lunge at once.
- The kick costs as much as a normal attack, deals 10% weapon damage and pushes 1.6 m. Blocking does not stop it. It also works without stamina, but deals no damage and pushes 1.1 m.

### Weapons

The list lives in [assets/bronie/bronie.ini](assets/bronie/bronie.ini): damage, speed, reach, stamina cost and scale of each weapon (F5 works here too). Enemies use the same weapons. To add one:

1. model it in Blender in the `BRONIE` collection (grip at (0,0,0), length +Z, blade -Y),
2. export it to `assets/bronie/` (`blender_plugins/claude_workdir/tools/export_bronie.py`),
3. add a section to `bronie.ini`. The game code stays unchanged.

### Two-handed weapons and grip

The pickaxe, shovel and sledgehammer (`dwurecz = 1` in `bronie.ini`) are always held in two hands. A tap of F or Triangle / Y moves any other melee weapon into both hands. The same rules apply to the player and the enemies.

| | Damage | Swing speed | Stamina cost | Focus drained |
|---|---|---|---|---|
| one-handed weapon | 0.75–1.3 | 0.8–1.35 | 0.75–1.2 | 1 |
| the same weapon in two hands | ×1.35 | ×0.8 | ×1.3 | ×1.4 |
| shovel | 1.9 | 0.62 | 1.6 | 1.7 |
| pickaxe | 2.2 | 0.55 | 1.8 | 2 |
| sledgehammer | 2.6 | 0.48 | 2.1 | 2.5 |

- Blocking or parrying with a weapon held in one hand does not stop a two-handed weapon: the hit lands as if there were no block ("BLOCK TOO WEAK!"). A two-handed weapon, or a one-handed one held in both hands, stops it.
- Weapon numbers are in `bronie.ini` (`skupienie`, `dwurecz`, `druga_dlon`), the two-hand grip multipliers in `ustawienia.ini`, section `[dwurecz]`.
- Three of the beets randomly bring either their usual weapon or a sledgehammer, pickaxe or shovel (the `heavy` list in `src/main.cpp`). When the player holds a two-handed weapon, some enemies (`szansa_dwurecz` in `[ai]`) take theirs in both hands and the rest only dodge.
- The game computes the poses and swings (`Player::ApplyTwoHandPose`), so no animations are needed. A new two-handed weapon needs its right-hand grip at (0,0,0) and the left-hand point in `druga_dlon`.

### Stagger

A character whose attack was parried or whose guard was broken sways and has stars circling its head, both the player and enemies. The stars last exactly as long as the character cannot act. The short flinch after a normal hit, a block or a kick does not show them.

- Numbers in `ustawienia.ini`, sections `[gracz]` and `[przeciwnik]`: `gwiazdki_od` (minimum stagger length in seconds), `gwiazdki_kiwanie` (sway in degrees). Stagger length: `parada_ogluszenie`, `ogluszenie_przelamanie`.
- Code: `Player::UpdateDaze` / `ApplyDazePose`, drawing in `include/DazeStars.hpp`. No Blender animations needed.

### Enemy ranged attacks

An enemy can throw a bottle (from 4–12 m) or leap at the player (from 4–5 m). It is rare: the whole pool shares one timer (6–11 s pause) and usually only one enemy does it at a time, only when the player is facing it and nothing stands in the way. When everyone is too close, one of them occasionally walks off to attack from a distance.

- The bottle flies to where the player stood when it was thrown. Dodge or run sideways to avoid it; a block or parry stops it.
- The leap is a crouch with the weapon overhead, a jump and a blow on landing. The landing spot is fixed at take-off. A one-handed block does not stop it, a two-handed one does.
- The leap deals 2.5 times the damage of a normal blow with that weapon (`doskok_obrazenia`), e.g. 32 points of 100 with an axe, 65 with a hammer.
- Hitting the enemy during the wind-up cancels both attacks.
- Numbers: `ustawienia.ini`, section `[dystans]`. Code: `EnemyPool::UpdateRanged`, `Player::StartLeap` / `StartThrow`, `src/Bottles.cpp`. Model: `assets/butelka.glb`.

### Pushing back a pressing player

When the player keeps attacking the same enemy at close range, the enemy shoves them away by hand and leaps after them. The chance that it has already happened grows evenly from 0% after 1 s to 100% after 5 s of pressing.

- Pressing is the time between consecutive blows (or shots) from within 3 m, no more than 1.5 s apart. A longer break lowers the counter; just standing close does nothing.
- The shove deals no damage, interrupts the player's blow and ignores blocks. A dodge avoids it. The player's blows do not interrupt it, a kick does.
- Only one enemy shoves at a time. The follow-up leap costs no stamina and does not wait for the pool timer.
- Numbers: `ustawienia.ini`, section `[napieranie]` (`pewne_po = 0` turns it off). Code: `Dummy::TrackPress`, `EnemyPool::UpdateShove`, `Player::StartShove`, `PressRules.hpp`.

### Medic and Bottle thrower

After the first mini boss every regular fight has one of them on top of the usual enemies, after the second one to three in any mix. The total never exceeds `max_przeciwnikow`. Maps without an arena get them after the same number of fights (from fight 5 and 9). They have a name tag and a ring on the ground, green or orange.

- The **Medic** heals every other enemy in the green circle (6.5 m) by 12% every 4 s. A hit during the wind-up stops it. They stay near the wounded and away from the player, and fight only when cornered or when only Medics are left.
- The **Bottle thrower** stops 7–10 m away, throws 3–5 bottles and runs to another spot. They outrun a player without movement speed upgrades. When the player has no ammo left for any gun, they come and fight.
- Aggression: `agresja` in `[ai]` shortens the pauses between attacks of all enemies and speeds up their rest. `agresja` in `[boss]`, `[sanitariusz]` and `[rzucacz]` multiplies it for one type.
- Numbers: `ustawienia.ini`, sections `[przeszkadzajki]`, `[sanitariusz]`, `[rzucacz]`. Code: `src/Support.cpp`, `EnemyPool::SupportCount`.

### Pressure after each boss

Every mini boss beaten raises the pressure level by one, up to four. Before the first boss nothing changes. Health, damage and swing speed of regular enemies stay the same. On maps without an arena the level rises after the same number of fights. Each level adds 25% aggression, makes enemies run in closer instead of walking, adds a 15% chance of a second ranged attack right after the first, and gives each enemy a 20% chance to rush a player who is healing, reloading or exhausted.

At each next meeting the mini boss also gets 25% more aggression (`nastepny_agresja` in `[boss]`) on top of health and damage. Pressure does not affect the main boss or the Medic's healing. Numbers: `[presja]` in `ustawienia.ini`. With F1 on, P changes the level.

### Boss and its arena

On a map that has its own arena (only the mine for now), a portal appears after every four fights won, instead of the next enemy pool. The game waits until the player walks into it. A label shows the distance, and an arrow at the screen edge points to a portal that is out of view. After the boss is defeated, a portal leads back to the map and the next regular fight. The player enters the arena with a full set of medkits. Beating a boss works like any round (health up to 50%, a medkit, ammo), but gives no skill point and does not count towards the number of enemies. A player who dies in the arena respawns there (with medkits again) and the boss is back at full health.

The mine's boss is the **Foreman** (Przodownik), a miner beetroot with a pickaxe: 3x health, the same stamina and 1.5x focus of a regular enemy, and half the chance of being stunned. Every next boss in the same game has 30% more health and 15% more damage on top of the first one (the second +30%, the third +60%). A shot from any gun takes only 0.1% of its health and does not stun, but it drains focus: 25% per second of accurate fire (`strzal_skupienie`; about 11% per pistol hit, 4% per rifle hit, up to 27% per shotgun blast). It strikes like any regular enemy (giving up defence when it is time to hit), and every few seconds uses one of three special attacks:

- **Bricks:** 5-10 throws, one every 0.5 s, each aimed anew. Running sideways, dodging and blocking all work.
- **Overhead series:** 3-5 strikes, each faster. If the player dodges, it leaps after them and strikes again. The pickaxe goes through a one-handed block, a two-handed block stops it.
- **Spin:** after two sideways dodges within 8 s. It spins for 5-8 s with the pickaxe at arm's length and walks at the player.

Hits do not interrupt these attacks, only a parry or a stun from a skill modifier does.

The numbers are in `ustawienia.ini`, section `[boss]` (F5 reloads them). With F1 on, B opens the portal at once.

A new boss or an arena for another map needs no code as long as the existing attacks are enough (these three and the main boss's below):

1. The arena is an ordinary map from the Blender add-on, exported to `assets/mapy/<map>/arena` (START = player, WROG = boss). It is in the map menu only when `mapy.ini` has a `<map>/arena` entry; that starts the main boss fight at once.
2. The boss is a section in `assets/bossowie.ini`: map, name, model, weapon, multipliers and attacks. With several bosses per map the game picks one at random. A boss with `glowny = 1` is never picked, it comes last.

### The mine's main boss and electric shock

The **Electrician** enters the arena right after the Foreman is beaten, once the player has 20 fights behind them (`glowny_po_walkach`), which is what the shortest way to the last skill hub costs. The player first gets health, ammo and medkits back. The boss has three phases (300, 500 and 600 health on screen) and one medkit returns after each. Between phases it charges for 2.5 s and cannot be hurt. If the player dies, the fight starts again from phase one.

**Arena: Electrician** in the map menu starts this fight at once, with 20 skill points to spend.

- **Shock:** a weapon trait (`porazenie` in `bronie.ini`; the cable has a 20% chance on every hit, shown under the boss bar). The victim stands and shakes for 2-3.3 s, loses all stamina and is exhausted. Hits do not shorten it, and for 4 s afterwards it cannot happen again. Section `[porazenie]`.
- **Lightning:** 3-8 bolts, each at a spot marked on the ground, each faster. Blocking does not help, stepping away or dodging does. A growing shock field is left by the last bolt in phase 1, every second one in phase 2 and all of them in phase 3.
- **Slashes:** a leap with an overhead strike and three side strikes, re-aimed each time.
- **When the player keeps pressing:** it shoves them and fires a bolt (50% chance of a field), or hops back twice and leaves a field where it first landed.
- **The bag** on its left hip is the weak spot: an aimed shot turns the shock off for 10 s. It then throws bricks, and shoves and leaps instead.

Numbers: `[boss]` in `ustawienia.ini`; phases, bag and attacks in `bossowie.ini`. Code: `Boss.cpp`, `Lightning.cpp`, `Player::Shock`, `EnemyPool::StartMainBoss`.

### Guns

Damage, time between shots and range live in `bronie.ini`; accuracy and movement speed in `ustawienia.ini`, section `[strzelanie]`. F5 reloads both.

| Pistol | Accuracy, one hand | Accuracy, two hands | Speed, one hand | Speed, two hands |
|---|---|---|---|---|
| standing | 50% | 80% | – | – |
| walking | 40% | 70% | normal walk | 50% slower than one hand |
| running | 25% | 40% | normal run | 30% slower than one hand |
| aiming, standing | 75% | 90% | – | – |
| aiming, walking | 75% | 80% | half the normal walk | 50% slower than one hand |

- Accuracy is the chance to hit when an enemy is in the line of fire. Without aiming the game picks the enemy closest to the view direction (`kat_bez_celowania`); with aiming the crosshair decides.
- While moving, the gun always points at the crosshair and the legs go their own way. Running up to 95° away from the crosshair is a forward run with a twisted torso; beyond that the character runs backwards (the run animation played in reverse). Code: `Player::UpdateLocomotion`, `Player::TwistToAim`.
- Blocking does not stop bullets, map walls do. Shots cost no stamina. There is no lunge; the kick works.
- Ammo (`bronie.ini`: `magazynek`, `naboje`, `przeladowanie`, `po_jednym`): pistol 18 and 5 magazines, rifle 30 and 3 magazines, shotgun 8 and 20 shells, always including what is loaded. Everything is refilled after a round (the whole pool defeated) and when the player respawns. Unused rounds are not lost. The shotgun loads one shell at a time and a shot interrupts it. Dodging, blocking, kicking and switching weapons cancel a reload, getting hit only pauses it. Code: `Player::UpdateReload`.
- The rifle (automatic) and the shotgun (8 pellets) are always held in two hands and use the two-handed numbers.
- A new gun: `rodzaj = palna` in `bronie.ini`. The model has its grip at (0,0,0), in Blender the barrel along -Y and up along +Z. The game computes the arm pose (`Player::ApplyGunPose`), no animation needed.
- Code: `src/Shooting.cpp` (hits), `include/GunRules.hpp` (accuracy and speeds), `src/WeaponWheel.cpp` (weapon wheel).

### Maps from Blender

A map is laid out in Blender and the game assembles it from blocks. A block (house, street lamp, piece of track) is one `.glb` file, loaded once and drawn in many places. The layout is a list in `assets/mapy/<name>/uklad.mapa`. The map is chosen in the menu, after the character (`src/MapMenu.cpp`). Every folder with `uklad.mapa` shows up there. The `[nazwy]` section of [assets/mapy/mapy.ini](assets/mapy/mapy.ini) sets names and order, and the picture is `podglad.png` in the map folder. `mapa =` in that file is the map selected at first (empty = green arena). F5 reloads the current map, or switches when `mapa =` has changed (the Blender export does that).

The add-on is `blender_plugins/claude_workdir/addons/claude_onionslasher_mapa.py`, panel N > OnionSlasher > Mapa: collections `MAPA` (what is in the game) and `KLOCKI` (block originals), collisions (box, cylinder, invisible walls), `START` and `WROG` (enemy) markers, export. 1 Blender unit = 1 m.

- The ground is flat, at height 0. There are no stairs, ramps or climbing yet.
- A material is one colour or one texture.
- Enemies walk around single obstacles; they may get stuck in U-shaped corners.
- An object between the camera and the player turns semi-transparent (rocks and bushes in the green arena too). `krycie_przeszkod` in `[gra]` sets its opacity: 0 = invisible, 1 = off. Only buildings (wider than 3.5 m) and invisible walls still pull the camera in; with `krycie_przeszkod = 1` cars, the kiosk and the tram do too. Code: `src/SeeThrough.cpp`.
- Sky colour and fog are set per map in the add-on panel (the `niebo` line in `uklad.mapa`).
- Map `remiza`: the yard and street in front of a brick volunteer fire station in a made-up Silesian town, with a Jelcz 002 fire engine on a Star 25 chassis. Scripts: `claude_workdir/maps/remiza/build_remiza.py` and `claude_workdir/maps/woz_strazacki/build_woz.py`.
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
