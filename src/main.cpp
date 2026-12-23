#include <raylib.h>
#include <raymath.h>

#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "Audio.hpp"
#include "CharacterMenu.hpp"
#include "Dummy.hpp"
#include "EnemyPool.hpp"
#include "FloatingText.hpp"
#include "GameInput.hpp"
#include "GameSounds.hpp"
#include "Lang.hpp"
#include "LanguageMenu.hpp"
#include "Platform.hpp"
#include "Player.hpp"
#include "Settings.hpp"
#include "ThirdPersonCamera.hpp"
#include "ToonShader.hpp"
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
    const Vector2 s = GetWorldToScreen(p, cam);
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
    DrawText("...", GetScreenWidth() / 2 - 20, GetScreenHeight() / 2, 40, RAYWHITE);
    EndDrawing();
}
} // namespace

int main()
{
    // W przeglądarce rozmiar ustala strona (web/shell.html), więc okno nie jest skalowalne
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | (platform::WEB ? 0 : FLAG_WINDOW_RESIZABLE));
    InitWindow(1280, 720, "Onion Slasher");
    // W przeglądarce tempo klatek wyznacza requestAnimationFrame (platform::NextFrame)
    SetTargetFPS(platform::WEB ? 0 : 144);
    // W przeglądarce Esc tylko zwalnia mysz - nie zamyka gry
    SetExitKey(platform::WEB ? KEY_NULL : KEY_ESCAPE);

    // Dźwięki: lista zdarzeń, pliki i głośności w assets/dzwieki/dzwieki.ini
    audio::Init();
    const std::string soundsPath = FindEditable("assets/dzwieki/dzwieki.ini");
    audio::Load(soundsPath);

    // Wybór języka przed startem gry
    LoadLanguageSetting();
    if (!RunLanguageMenu()) {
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

    // Przeciwnicy przychodzą pulami (EnemyPool): najpierw po jednym, potem losowo jeden albo dwóch. Każdy to losowo:
    // dynia z kijem baseballowym, burak (nowy wygląd) albo burak z cygarem - obaj z siekierą.
    // Modele z Blendera mają szkielet i animacje buraka (assets/burak.glb zostaje na później).
    const std::vector<std::pair<std::string, const Weapon*>> enemies = {
        {FindAsset("assets/dynia.glb"), weapons.Find("kij")},
        {FindAsset("assets/burak_reworked.glb"), weapons.Find("siekiera")},
        {FindAsset("assets/burak_cygaro.glb"), weapons.Find("siekiera")},
    };

    EnemyPool pool;  // przeciwnicy z AI
    if (!pool.Load(enemies, toon.Get())) TraceLog(LOG_ERROR, "Brak modeli przeciwnika");

    // Ustawienia z pliku (F5 w grze = wczytaj ponownie)
    GameSettings game;
    Settings settings;
    const std::string settingsPath = FindEditable("assets/ustawienia.ini");
    auto loadSettings = [&] {  // te same wartości dla każdego miejsca w puli
        for (Dummy& d : pool.Slots()) settings.LoadAndApply(settingsPath, player, d, game);
        pool.SetRules(game.soloEnemies, game.duoChance);
    };
    loadSettings();
    player.OnSettingsChanged(true);
    pool.OnSettingsChanged(true);
    float settingsMsgTime = 3.0f;
    int wins = 0;             // wygrane pojedynki (każda zwiększa maks. życie i staminę)
    float hitStop = 0.0f;     // zatrzymanie akcji po paradzie
    float parryFlash = 0.0f;  // biały błysk ekranu

    FloatingTexts fx;
    // Ostatni rozliczony zamach, osobno dla każdego przeciwnika (jeden cios gracza może trafić obu)
    struct Swings { int player = -1; int enemy = -1; const Player* body = nullptr; };
    std::array<Swings, EnemyPool::MAX> swings;
    int target = -1;  // cel locka (numer w puli)

    ThirdPersonCamera camera;
    camera.Init(player.Position(), player.Yaw());

    GameInput input;
    platform::LockCursor();
    float languageToast = 0.0f;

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

        // F5: wczytaj ponownie plik ustawień (w przeglądarce F5 przeładowuje stronę)
        if (!platform::WEB && IsKeyPressed(KEY_F5)) {
            weapons.Load(weaponsPath, toon.Get());
            SpringBones::LoadSettings(physicsPath);
            audio::Load(soundsPath);
            loadSettings();
            const float growth = std::pow(1.0f + game.winGrowth, (float)wins);  // zachowaj postęp z wygranych
            player.maxHp *= growth;
            player.maxStamina *= growth;
            player.OnSettingsChanged(false);
            pool.OnSettingsChanged(false);
            settingsMsgTime = 3.0f;
        }
        settingsMsgTime -= realDt;

        InputState in = input.Poll(realDt, cursorLocked);

        // Zmiana broni: E / Trójkąt = następna, 1-9 = z listy (nie w trakcie ciosu)
        const Weapon* pick = in.nextWeapon ? weapons.Next(player.CurrentWeapon()) : weapons.Get(in.weaponSlot);
        if (pick && pick != player.CurrentWeapon() && player.SetWeapon(pick)) {
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f}), pick->Name(), RAYWHITE, 24);
            audio::Play("zmiana_broni");
        }

        // Lock (trzymany L2 / Q / środkowy przycisk): tylko na żywego przeciwnika w zasięgu.
        // Przy dwóch: ten bliżej środka ekranu; po jego pokonaniu lock przechodzi na drugiego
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

        player.Update(in, camera, dt);
        pool.Update(player, dt);
        pool.ResolveCollisions(player, game.personalSpace);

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
                FocusText(fx, dummy, dummy.OnPlayerAttack(player.AttackFamily()));
            }

            // Gracz -> manekin: niskie skupienie manekina = szansa na przełamanie jego bloku
            // Manekin -> gracz: udany blok / unik gracza obniża skupienie manekina
            const Strike ps = ResolveStrike(player, dummy.Body(), sw.player, dummy.BlockBreakChance(), fx, "przeciwnik");
            const Strike ds = ResolveStrike(dummy.Body(), player, sw.enemy, 0.0f, fx, heroVoice);
            if (ds.result == Player::HitResult::Parried) FocusText(fx, dummy, dummy.OnPlayerParried());
            else if (ds.dodged || ds.result == Player::HitResult::Blocked) FocusText(fx, dummy, dummy.OnPlayerDefended());
            // Wygrany pojedynek: większe maks. życie i stamina, potem leczenie
            if (ps.result == Player::HitResult::Killed) {
                ++wins;
                const float hpBefore = player.Hp();
                player.maxHp *= 1.0f + game.winGrowth;
                player.maxStamina *= 1.0f + game.winGrowth;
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
        if (!player.IsAlive() && player.DeathTime() > game.playerRespawnDelay) player.Respawn({0.0f, 0.0f, 0.0f}, camera.yaw);

        fx.Update(realDt);
        camera.Update(player.Position(), in.look, in.zoom, realDt);
        toon.SetView(camera.Get().position);

        BeginDrawing();
        ClearBackground(SKYBLUE);

        BeginMode3D(camera.Get());
        world.Draw();
        pool.Draw();
        player.Draw();
        EndMode3D();

        pool.DrawLabels(camera.Get());
        if (target >= 0) DrawLockMarker(camera.Get(), pool[target].Body().Position());
        fx.Draw(camera.Get());

        // HUD
        const Strings& t = Tr();
        DrawRectangle(10, 10, 720, 216, Fade(BLACK, 0.45f));
        for (int i = 0; i < 7; ++i) DrawText(t.help[i], 20, 18 + i * 20, 16, RAYWHITE);
        const int pad = input.ActiveGamepad();
        DrawText(pad >= 0 ? TextFormat(t.padFmt, GetGamepadName(pad)) : t.padNone, 20, 164, 16, pad >= 0 ? GREEN : LIGHTGRAY);
        DrawText(TextFormat("%s   %.2f m/s", player.DebugState().c_str(), player.Speed()), 20, 188, 16, YELLOW);

        DrawHpBar(20, GetScreenHeight() - 62, 260, 16, player.Hp() / player.maxHp,
                  player.IsAlive() ? TextFormat(t.hpFmt, std::ceil(player.Hp()), player.maxHp, wins) : t.defeatedRespawn);
        // stamina gracza
        const int sy = GetScreenHeight() - 34;
        DrawRectangle(18, sy - 2, 264, 14, Fade(BLACK, 0.6f));
        DrawRectangle(20, sy, (int)(260 * player.Stamina() / player.maxStamina), 10, Color{240, 200, 40, 255});
        DrawText(t.stamina, 290, sy - 3, 16, RAYWHITE);
        // broń gracza
        if (player.CurrentWeapon())
            DrawText(TextFormat(t.weaponFmt, player.CurrentWeapon()->Name()), 290, sy - 28, 16, RAYWHITE);
        // skupienie manekina: cel locka, a bez locka najbliższy
        const int shown = target >= 0 ? target : pool.Nearest(player.Position());
        if (shown >= 0)
            DrawText(TextFormat(t.focusFmt, (int)pool[shown].Focus(), (int)(pool[shown].BlockBreakChance() * 100.0f + 0.5f)),
                     20, sy + 14, 16, Color{60, 190, 255, 255});
        if (languageToast > 0.0f) {
            const char* msg = TextFormat(t.languageToastFmt, t.languageName);
            DrawText(msg, GetScreenWidth() / 2 - MeasureText(msg, 30) / 2, GetScreenHeight() / 3, 30, Fade(ACCENT_COLOR, std::fmin(1.0f, languageToast)));
        }
        if (mouseFree) {  // nieblokująca podpowiedź (przeglądarka)
            const int w = MeasureText(t.clickToPlay, 22);
            DrawRectangle(GetScreenWidth() / 2 - w / 2 - 12, GetScreenHeight() - 110, w + 24, 36, Fade(BLACK, 0.55f));
            DrawText(t.clickToPlay, GetScreenWidth() / 2 - w / 2, GetScreenHeight() - 102, 22, ACCENT_COLOR);
        }
        if (!platform::WEB && settingsMsgTime > 0.0f) {
            const std::string msgStr = settings.LastMessage();
            const char* msg = msgStr.c_str();
            DrawText(msg, GetScreenWidth() / 2 - MeasureText(msg, 20) / 2, 20, 20, Fade(WHITE, std::fmin(1.0f, settingsMsgTime)));
        }
        if (parryFlash > 0.0f) DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(WHITE, parryFlash / 0.15f * 0.35f));
        DrawFPS(GetScreenWidth() - 90, 10);

        EndDrawing();
    }

    pool.Unload();
    heroes.Unload();
    weapons.Unload();
    world.Unload();
    toon.Unload();
    audio::Shutdown();
    CloseWindow();
    return 0;
}
