#include <raylib.h>
#include <raymath.h>

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "Audio.hpp"
#include "CharacterMenu.hpp"
#include "Display.hpp"
#include "Dummy.hpp"
#include "EnemyPool.hpp"
#include "FloatingText.hpp"
#include "GameInput.hpp"
#include "GameMap.hpp"
#include "GameSounds.hpp"
#include "Lang.hpp"
#include "LanguageMenu.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "Player.hpp"
#include "Settings.hpp"
#include "SettingsMenu.hpp"
#include "ThirdPersonCamera.hpp"
#include "ToonShader.hpp"
#include "Ui.hpp"
#include "Weapons.hpp"
#include "World.hpp"

namespace {
constexpr Color ACCENT_COLOR = {255, 200, 40, 255};

// Pliki do edycji (ustawienia, lista broni): najpierw w katalogu projektu (edytujesz je tam), potem obok .exe
std::string FindEditable(const char* rel)
{
    if (FileExists(rel)) return rel;
    return std::string(GetApplicationDirectory()) + rel;
}

std::string FindAsset(const char* relative)
{
    const std::string nextToExe = std::string(GetApplicationDirectory()) + relative;
    if (FileExists(nextToExe.c_str())) return nextToExe;
    return relative;  // np. uruchomienie z katalogu projektu (VS Code: cwd = workspace)
}

// Wynik zamachu: kontakt z obrońcą (raz na zamach)
struct Strike { bool contact = false; bool dodged = false; Player::HitResult result = Player::HitResult::None; };

Strike ResolveStrike(Player& attacker, Player& defender, int& lastSwing, float breakChance, FloatingTexts& fx,
                     const char* defenderVoice)
{
    Strike st;
    if (!attacker.AxeSwingActive() || attacker.SwingId() == lastSwing) return st;
    if (!attacker.StrikeTouches(defender, 0.45f)) return st;
    lastSwing = attacker.SwingId();
    st.contact = true;

    const Vector3 head = Vector3Add(defender.Position(), {0.0f, 2.1f, 0.0f});
    if (defender.IsDodging()) {  // ostrze przeszło przez miejsce, z którego odskoczył
        st.dodged = true;
        fx.Add(head, Tr().dodged, SKYBLUE);
        return st;
    }
    const bool kick = attacker.IsKicking();
    if (kick) {  // odpycha, blok go nie zatrzymuje; bez staminy zero obrażeń
        st.result = defender.ReceiveKick(attacker.Position(), attacker.KickPush(), attacker.StrikeDamage());
        sounds::Strike(attacker, defender, defenderVoice, kick, st.result);
        if (st.result == Player::HitResult::Killed) fx.Add(head, Tr().defeated, MAROON, 40);
        else fx.Add(head, Tr().kicked, ORANGE);
        return st;
    }
    st.result = defender.ReceiveHit(attacker.Position(), attacker.ThreatSide(), breakChance, attacker.StrikeDamage());
    sounds::Strike(attacker, defender, defenderVoice, kick, st.result);
    switch (st.result) {
        case Player::HitResult::Parried:
            attacker.OnAttackParried();
            fx.Add(head, Tr().parry, GOLD, 40);
            break;
        case Player::HitResult::Blocked:
            attacker.OnAttackBlocked();
            fx.Add(head, Tr().blocked, YELLOW);
            break;
        case Player::HitResult::GuardBroken: fx.Add(head, Tr().guardBreak, ORANGE, 34); break;
        case Player::HitResult::Damaged:     fx.Add(head, Tr().hit, RED); break;
        case Player::HitResult::Killed:      fx.Add(head, Tr().defeated, MAROON, 40); break;
        default: break;
    }
    return st;
}

void FocusText(FloatingTexts& fx, const Dummy& dummy, float loss)
{
    if (loss <= 0.0f) return;
    const Vector3 p = Vector3Add(dummy.Body().Position(), {0.6f, 1.7f, 0.0f});
    fx.Add(p, TextFormat(Tr().focusLossFmt, (int)(loss + 0.5f)), Color{60, 190, 255, 255}, 20);
}

// Znacznik locka nad głową celu
void DrawLockMarker(const Camera3D& cam, Vector3 target)
{
    const Vector3 p = {target.x, target.y + 2.75f, target.z};
    if (Vector3DotProduct(Vector3Subtract(p, cam.position), Vector3Subtract(cam.target, cam.position)) <= 0.0f) return;
    const Vector2 s = ui::WorldToScreen(p, cam);
    const float bob = 4.0f * std::sin((float)GetTime() * 6.0f);
    DrawTriangle({s.x - 10, s.y - 14 + bob}, {s.x, s.y + bob}, {s.x + 10, s.y - 14 + bob}, RED);
    DrawTriangleLines({s.x - 10, s.y - 14 + bob}, {s.x, s.y + bob}, {s.x + 10, s.y - 14 + bob}, BLACK);
}

void DrawHpBar(int x, int y, int w, int h, float frac, const char* label)
{
    DrawRectangle(x - 2, y - 2, w + 4, h + 4, Fade(BLACK, 0.6f));
    DrawRectangle(x, y, (int)(w * frac), h, frac > 0.3f ? Color{60, 200, 80, 255} : ORANGE);
    DrawText(label, x, y - 20, 16, RAYWHITE);
}

// Ładowanie modeli trwa chwilę
void DrawLoadingScreen()
{
    BeginDrawing();
    ClearBackground(Color{22, 30, 22, 255});
    ui::Begin();
    DrawText("...", ui::Width() / 2 - 20, ui::Height() / 2, 40, RAYWHITE);
    ui::End();
    EndDrawing();
}
} // namespace

int main()
{
    // W przeglądarce rozmiar ustala strona (web/shell.html), więc okno nie jest skalowalne
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | (platform::WEB ? 0 : FLAG_WINDOW_RESIZABLE));
    InitWindow(1280, 720, "Onion Slasher");
    display::Init();  // pełny ekran w rozdzielczości monitora albo to, co gracz wybrał w ustawieniach
    // W przeglądarce tempo klatek wyznacza requestAnimationFrame (platform::NextFrame)
    SetTargetFPS(platform::WEB ? 0 : 144);
    SetExitKey(KEY_NULL);  // Esc otwiera menu (SettingsMenu), w którym jest wyjście z gry

    // Dźwięki: lista zdarzeń, pliki i głośności w assets/dzwieki/dzwieki.ini
    audio::Init();
    const std::string soundsPath = FindEditable("assets/dzwieki/dzwieki.ini");
    audio::Load(soundsPath);
    // Muzyka: listy utworów i głośność w assets/muzyka/muzyka.ini
    const std::string musicPath = FindEditable("assets/muzyka/muzyka.ini");
    music::Load(musicPath);
    music::Play("menu");

    // Wybór języka przed startem gry
    LoadLanguageSetting();
    if (!RunLanguageMenu()) {
        music::Shutdown();
        audio::Shutdown();
        CloseWindow();
        return 0;
    }

    DrawLoadingScreen();

    ToonShader toon;
    if (!toon.Load()) TraceLog(LOG_ERROR, "Nie udalo sie skompilowac shadera");

    // Broń jest wspólna dla wszystkich postaci (assets/bronie), więc każdej można dać dowolną.
    const std::string weaponsPath = FindEditable("assets/bronie/bronie.ini");
    WeaponList weapons;
    if (!weapons.Load(weaponsPath, toon.Get())) TraceLog(LOG_ERROR, "Brak broni: %s", weaponsPath.c_str());

    // Fizyka bandany, włosów itp. (kości fiz_*, SpringBones.hpp), działa też na ekranie wyboru postaci
    const std::string physicsPath = FindEditable("assets/fizyka.ini");
    SpringBones::LoadSettings(physicsPath);

    // Gracz: bohater (cebula w opasce i okularach) albo bohaterka, oboje startują z mieczem.
    // Bez pliku bohaterki jej miejsce zajmuje poprzednia cebula (cebula.glb).
    HeroRoster heroes;
    if (!heroes.Load({FindAsset("assets/cebula_gracz.glb"), FindAsset("assets/cebula_bohaterka.glb")},
                     FindAsset("assets/cebula.glb"), weapons.Find("miecz"), toon.Get()))
        TraceLog(LOG_ERROR, "Brak modeli postaci gracza");
    const int hero = RunCharacterMenu(heroes, toon);
    if (hero < 0) {
        heroes.Unload();
        weapons.Unload();
        toon.Unload();
        music::Shutdown();
        audio::Shutdown();
        CloseWindow();
        return 0;
    }
    heroes.UnloadExcept(hero);
    Player& player = heroes[hero];
    const char* const heroVoice = HeroRoster::Voice(hero);

    DrawLoadingScreen();
    World world;
    world.Load(toon.Get());

    // Mapa z Blendera: wybór w assets/mapy/mapy.ini, pusty = zielona arena (World)
    const std::string mapsIni = FindEditable("assets/mapy/mapy.ini");
    const std::string mapsDir = mapsIni.substr(0, mapsIni.find_last_of("/\\") + 1);
    GameMap map;
    std::string mapName = GameMap::Selected(mapsIni);
    if (!mapName.empty()) map.Load(mapsDir + mapName, toon.Get());
    if (map.IsLoaded()) player.Respawn(map.Start().pos, map.Start().yaw);

    // Przeciwnicy przychodzą pulami (EnemyPool): co trzy walki dochodzi jeden więcej, najwyżej sześciu naraz.
    // Każdy wygląd z tej listy może być na arenie tylko raz, więc do sześciu przeciwników potrzeba sześciu wpisów.
    // Modele z Blendera mają szkielet i animacje buraka (assets/burak.glb zostaje na później).
    const std::vector<std::pair<std::string, const Weapon*>> enemies = {
        {FindAsset("assets/dynia.glb"), weapons.Find("kij")},
        {FindAsset("assets/burak_reworked.glb"), weapons.Find("siekiera")},
        {FindAsset("assets/burak_cygaro.glb"), weapons.Find("siekiera")},
        {FindAsset("assets/burak_zly.glb"), weapons.Find("lom")},
        {FindAsset("assets/burak_okularnik.glb"), weapons.Find("saperka")},
        {FindAsset("assets/burak_zaspany.glb"), weapons.Find("miecz")},
    };

    EnemyPool pool;  // przeciwnicy z AI
    pool.SetMap(&map);
    if (!pool.Load(enemies, toon.Get())) TraceLog(LOG_ERROR, "Brak modeli przeciwnika");
    if (map.IsLoaded()) pool.Restart(player.Position());

    // Ustawienia z pliku (F5 w grze = wczytaj ponownie)
    GameSettings game;
    Settings settings;
    const std::string settingsPath = FindEditable("assets/ustawienia.ini");
    auto loadSettings = [&] {  // te same wartości dla każdego przeciwnika
        for (auto& d : pool.All()) settings.LoadAndApply(settingsPath, player, *d, game);
        pool.SetRules(game.fightsPerExtra, game.maxEnemies);
    };
    loadSettings();
    player.OnSettingsChanged(true);
    pool.OnSettingsChanged(true);
    float settingsMsgTime = 0.0f;  // komunikat po F5
    bool testInfo = false;         // F1: sterowanie, stan postaci, skupienie, FPS, podpisy przeciwników
    int wins = 0;             // wygrane pojedynki (każda zwiększa maks. życie)
    float hitStop = 0.0f;     // zatrzymanie akcji po paradzie
    float parryFlash = 0.0f;  // biały błysk ekranu

    FloatingTexts fx;
    // Ostatni rozliczony zamach, osobno dla każdego przeciwnika (jeden cios gracza może trafić kilku)
    struct Swings { int player = -1; int enemy = -1; const Player* body = nullptr; };
    std::vector<Swings> swings(pool.All().size());
    int target = -1;  // cel locka (numer w puli)

    ThirdPersonCamera camera;
    camera.Init(player.Position(), player.Yaw());

    GameInput input;
    platform::LockCursor();
    float languageToast = 0.0f;
    float musicToast = 0.0f;  // tytuł utworu po N i M
    bool musicMuted = false;
    float menuToast = 6.0f;   // podpowiedź na początku gry
    music::Play("walka");

    // Świat 3D, w rozdzielczości wybranej w ustawieniach. Rysuje go też menu ustawień jako tło.
    auto drawWorld = [&] {
        display::BeginWorld();
        ClearBackground(SKYBLUE);
        BeginMode3D(camera.Get());
        if (map.IsLoaded()) {
            if (map.HasGrass()) world.DrawGround(-0.05f);
            map.Draw(camera.Get(), (float)GetRenderWidth() / (float)GetRenderHeight());
        } else {
            world.Draw();
        }
        pool.Draw();
        player.Draw();
        EndMode3D();
        display::EndWorld();
    };

    while (platform::NextFrame()) {
        const float realDt = std::fmin(GetFrameTime(), 0.1f);  // po przerwie (np. karta w tle) bez skoku czasu
        // Przeglądarka: mysz nieprzechwycona (start / Esc) -> mysz nie steruje grą do kliknięcia,
        // ale gra NIE stoi: pad i klawiatura działają od razu
        const bool mouseFree = platform::CursorLockLost();
        // Zatrzymanie po paradzie: gra stoi przez chwilę (kamera i wejście dalej działają)
        float dt = realDt;
        if (hitStop > 0.0f) { hitStop -= realDt; dt = 0.0f; }
        parryFlash = std::fmax(0.0f, parryFlash - realDt);
        languageToast = std::fmax(0.0f, languageToast - realDt);
        musicToast = std::fmax(0.0f, musicToast - realDt);
        music::Update(realDt);

        // Esc / Options: menu ustawień, gra pod nim stoi
        const int menuPad = input.ActiveGamepad();
        if (IsKeyPressed(KEY_ESCAPE) || (menuPad >= 0 && IsGamepadButtonPressed(menuPad, GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
            const bool hadCursor = platform::WantsCursorLock();
            if (!RunSettingsMenu(true, drawWorld)) break;
            if (hadCursor) platform::LockCursor();
            menuToast = 0.0f;
            continue;
        }
        menuToast = std::fmax(0.0f, menuToast - realDt);

        // F1: informacje do testowania
        if (IsKeyPressed(KEY_F1)) testInfo = !testInfo;

        // TAB: zwolnij / złap kursor (tylko Windows; w przeglądarce robi to Esc i kliknięcie)
        if (!platform::WEB && IsKeyPressed(KEY_TAB)) {
            if (platform::WantsCursorLock()) platform::UnlockCursor(); else platform::LockCursor();
        }
        const bool cursorLocked = platform::WantsCursorLock() && !mouseFree;

        // L / Share (Select): zmiana języka
        const int langPad = input.ActiveGamepad();
        if (IsKeyPressed(KEY_L) || (langPad >= 0 && IsGamepadButtonPressed(langPad, GAMEPAD_BUTTON_MIDDLE_LEFT))) {
            ToggleLanguage();
            languageToast = 2.0f;
        }

        // N: następny utwór, M: muzyka wyłączona / włączona
        if (IsKeyPressed(KEY_N)) { music::Next(); musicToast = 4.0f; }
        if (IsKeyPressed(KEY_M)) { musicMuted = music::ToggleMuted(); musicToast = 2.0f; }

        // F5: wczytaj ponownie plik ustawień (w przeglądarce F5 przeładowuje stronę)
        if (!platform::WEB && IsKeyPressed(KEY_F5)) {
            weapons.Load(weaponsPath, toon.Get());
            SpringBones::LoadSettings(physicsPath);
            audio::Load(soundsPath);
            music::Load(musicPath);
            const std::string wanted = GameMap::Selected(mapsIni);
            const bool sameMap = wanted == mapName;
            if (wanted.empty()) map.Unload(); else map.Load(mapsDir + wanted, toon.Get());
            mapName = wanted;
            if (!sameMap) {  // inna mapa: gracz na jej start, przeciwnicy obok
                player.Respawn(map.Start().pos, map.Start().yaw);
                camera.Init(player.Position(), player.Yaw());
                pool.Restart(player.Position());
            }
            loadSettings();
            player.Grow(std::pow(1.0f + game.winGrowth, (float)wins), std::pow(1.0f + game.winStaminaGrowth, (float)wins));  // zachowaj postęp z wygranych
            player.OnSettingsChanged(false);
            pool.OnSettingsChanged(false);
            settingsMsgTime = 3.0f;
        }
        settingsMsgTime -= realDt;

        InputState in = input.Poll(realDt, cursorLocked);

        // Zmiana broni: E / krzyżak w górę = następna, 1-9 = z listy (nie w trakcie ciosu)
        const Weapon* pick = in.nextWeapon ? weapons.Next(player.CurrentWeapon()) : weapons.Get(in.weaponSlot);
        if (pick && pick != player.CurrentWeapon() && player.SetWeapon(pick)) {
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f}), pick->Name(), RAYWHITE, 24);
            audio::Play("zmiana_broni");
        }

        // Lock (trzymany L2 / Q / środkowy przycisk): tylko na żywego przeciwnika w zasięgu.
        // Przy kilku: ten najbliżej środka ekranu; po jego pokonaniu lock przechodzi na następnego
        target = (in.lock && player.IsAlive()) ? pool.PickTarget(target, player.Position(), camera.yaw, game.lockRange) : -1;
        const bool locked = target >= 0;
        const Vector3 enemyPos = locked ? pool[target].Body().Position() : Vector3{0.0f, 0.0f, 0.0f};
        player.SetLock(locked, enemyPos);
        if (locked) {
            // kamera sama obraca się za plecy gracza, w stronę przeciwnika (mysz/gałka: tylko góra-dół)
            const Vector3 to = Vector3Subtract(enemyPos, player.Position());
            const float want = std::atan2(to.x, to.z);
            float diff = want - camera.yaw;
            while (diff > PI) diff -= 2.0f * PI;
            while (diff < -PI) diff += 2.0f * PI;
            camera.yaw += diff * (1.0f - std::exp(-8.0f * realDt));
            in.look.x = 0.0f;
        }

        // Auto-blok: strona bloku = strona, z której nadchodzi najbliższy cios
        player.SetBlockHint(pool.ThreatSide());

        const Vector3 before = player.Position();
        player.Update(in, camera, dt);
        player.SetGroundPosition(map.Move(before, player.Position()));
        pool.Update(player, dt);
        pool.ResolveCollisions(player, game.personalSpace);
        player.SetGroundPosition(map.PushOut(player.Position()));

        audio::SetListener(player.Position(), camera.Right());
        sounds::Character(player, heroVoice);
        for (int i = 0; i < pool.Count(); ++i) sounds::Character(pool[i].Body(), "przeciwnik");

        // Walka z każdym przeciwnikiem w puli
        for (int i = 0; i < pool.Count(); ++i) {
            Dummy& dummy = pool[i];
            Swings& sw = swings[i];
            if (&dummy.Body() != sw.body) {  // inny wygląd = inna postać, z własnym licznikiem zamachów
                sw.body = &dummy.Body();
                sw.enemy = -1;
            }

            // Skupienie manekina: każdy cios gracza w pobliżu (trafiony czy nie) je obniża
            if (player.SwingStartedThisFrame() &&
                Vector3Distance(player.Position(), dummy.Body().Position()) < 3.5f) {
                FocusText(fx, dummy, dummy.OnPlayerAttack(player.AttackFamily(), player.StrikeFocus()));
            }

            // Gracz -> manekin: niskie skupienie manekina = szansa na przełamanie jego bloku
            // Manekin -> gracz: udany blok / unik gracza obniża skupienie manekina
            const Strike ps = ResolveStrike(player, dummy.Body(), sw.player, dummy.BlockBreakChance(), fx, "przeciwnik");
            const Strike ds = ResolveStrike(dummy.Body(), player, sw.enemy, 0.0f, fx, heroVoice);
            if (ds.result == Player::HitResult::Parried) FocusText(fx, dummy, dummy.OnPlayerParried());
            else if (ds.dodged || ds.result == Player::HitResult::Blocked) FocusText(fx, dummy, dummy.OnPlayerDefended());
            // Wygrany pojedynek: większe maks. życie, potem leczenie
            if (ps.result == Player::HitResult::Killed) {
                ++wins;
                const float hpBefore = player.Hp();
                player.Grow(1.0f + game.winGrowth, 1.0f + game.winStaminaGrowth);
                player.Heal(player.maxHp * game.winHeal);
                const Vector3 head = Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f});
                fx.Add(head, TextFormat(Tr().victoryFmt, (int)std::lround(player.Hp() - hpBefore)), GREEN, 32);
                fx.Add(Vector3Add(head, {0.0f, -0.35f, 0.0f}), TextFormat(Tr().growthFmt, (int)std::lround(game.winGrowth * 100.0f)), LIME, 22);
            }

            if (ps.result == Player::HitResult::Parried || ds.result == Player::HitResult::Parried) {
                hitStop = game.parryHitStop;
                parryFlash = 0.15f;
            }
        }

        // Gracz pokonany -> odrodzenie
        if (!player.IsAlive() && player.DeathTime() > game.playerRespawnDelay) player.Respawn(map.Start().pos, camera.yaw);

        fx.Update(realDt);
        camera.Update(player.Position(), in.look, in.zoom, realDt);
        camera.PullIn(map.CameraClear(camera.Get().target, camera.Get().position), realDt);
        toon.SetView(camera.Get().position);

        BeginDrawing();
        drawWorld();

        ui::Begin();
        pool.DrawLabels(camera.Get(), testInfo);
        if (target >= 0) DrawLockMarker(camera.Get(), pool[target].Body().Position());
        fx.Draw(camera.Get());

        // HUD
        const Strings& t = Tr();
        if (testInfo) {
            DrawRectangle(10, 10, 830, 216, Fade(BLACK, 0.45f));
            for (int i = 0; i < 7; ++i) DrawText(t.help[i], 20, 18 + i * 20, 16, RAYWHITE);
            const int pad = input.ActiveGamepad();
            DrawText(pad >= 0 ? TextFormat(t.padFmt, GetGamepadName(pad)) : t.padNone, 20, 164, 16, pad >= 0 ? GREEN : LIGHTGRAY);
            DrawText(TextFormat("%s   %.2f m/s", player.DebugState().c_str(), player.Speed()), 20, 188, 16, YELLOW);
            DrawFPS(ui::Width() - 90, 10);
        }

        DrawHpBar(20, ui::Height() - 62, 260, 16, player.Hp() / player.maxHp,
                  player.IsAlive() ? TextFormat(t.hpFmt, std::ceil(player.Hp()), player.maxHp, wins) : t.defeatedRespawn);
        // stamina gracza
        const int sy = ui::Height() - 34;
        DrawRectangle(18, sy - 2, 264, 14, Fade(BLACK, 0.6f));
        if (player.IsExhausted()) {  // czerwony pasek odlicza do startu odnawiania
            DrawRectangle(20, sy, (int)(260 * player.ExhaustedProgress()), 10, Color{170, 50, 40, 255});
            DrawText(t.exhausted, 290, sy - 3, 16, Color{255, 110, 90, 255});
        } else {
            DrawRectangle(20, sy, (int)(260 * player.Stamina() / player.maxStamina), 10, Color{240, 200, 40, 255});
            DrawText(t.stamina, 290, sy - 3, 16, RAYWHITE);
        }
        // broń gracza
        if (player.CurrentWeapon())
            DrawText(TextFormat(t.weaponFmt, player.CurrentWeapon()->Name()), 290, sy - 28, 16, RAYWHITE);
        // skupienie manekina: cel locka, a bez locka najbliższy
        const int shown = target >= 0 ? target : pool.Nearest(player.Position());
        if (testInfo && shown >= 0)
            DrawText(TextFormat(t.focusFmt, (int)pool[shown].Focus(), (int)(pool[shown].BlockBreakChance() * 100.0f + 0.5f)),
                     20, sy + 14, 16, Color{60, 190, 255, 255});
        if (languageToast > 0.0f) {
            const char* msg = TextFormat(t.languageToastFmt, t.languageName);
            DrawText(msg, ui::Width() / 2 - MeasureText(msg, 30) / 2, ui::Height() / 3, 30, Fade(ACCENT_COLOR, std::fmin(1.0f, languageToast)));
        }
        if (musicToast > 0.0f) {
            const char* msg = musicMuted ? t.musicOff : TextFormat(t.musicFmt, music::Title().c_str());
            DrawText(msg, ui::Width() - MeasureText(msg, 20) - 20, ui::Height() - 40, 20, Fade(ACCENT_COLOR, std::fmin(1.0f, musicToast)));
        }
        if (menuToast > 0.0f && !testInfo)
            DrawText(t.menuToast, 20, 20, 20, Fade(RAYWHITE, std::fmin(1.0f, menuToast)));
        if (mouseFree) {  // nieblokująca podpowiedź (przeglądarka)
            const int w = MeasureText(t.clickToPlay, 22);
            DrawRectangle(ui::Width() / 2 - w / 2 - 12, ui::Height() - 110, w + 24, 36, Fade(BLACK, 0.55f));
            DrawText(t.clickToPlay, ui::Width() / 2 - w / 2, ui::Height() - 102, 22, ACCENT_COLOR);
        }
        if (!platform::WEB && settingsMsgTime > 0.0f) {
            const std::string msgStr = settings.LastMessage();
            const char* msg = msgStr.c_str();
            DrawText(msg, ui::Width() / 2 - MeasureText(msg, 20) / 2, 20, 20, Fade(WHITE, std::fmin(1.0f, settingsMsgTime)));
        }
        if (parryFlash > 0.0f) DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(WHITE, parryFlash / 0.15f * 0.35f));
        ui::End();
        EndDrawing();
    }

    pool.Unload();
    heroes.Unload();
    weapons.Unload();
    map.Unload();
    world.Unload();
    toon.Unload();
    display::Shutdown();
    music::Shutdown();
    audio::Shutdown();
    CloseWindow();
    return 0;
}
