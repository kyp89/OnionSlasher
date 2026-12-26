#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "Audio.hpp"
#include "Boss.hpp"
#include "Bottles.hpp"
#include "ButtonIcons.hpp"
#include "CharacterMenu.hpp"
#include "CombatLog.hpp"
#include "Display.hpp"
#include "Dummy.hpp"
#include "EnemyPool.hpp"
#include "FloatingText.hpp"
#include "GameInput.hpp"
#include "GameMap.hpp"
#include "GameSounds.hpp"
#include "Lang.hpp"
#include "LanguageMenu.hpp"
#include "Lightning.hpp"
#include "MapMenu.hpp"
#include "Medkits.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "Player.hpp"
#include "Portal.hpp"
#include "SeeThrough.hpp"
#include "Settings.hpp"
#include "SettingsMenu.hpp"
#include "Shooting.hpp"
#include "SkillMenu.hpp"
#include "Skills.hpp"
#include "ThirdPersonCamera.hpp"
#include "ToonShader.hpp"
#include "Ui.hpp"
#include "WeaponWheel.hpp"
#include "Weapons.hpp"
#include "World.hpp"

namespace {
constexpr Color ACCENT_COLOR = {255, 200, 40, 255};
constexpr Color SHOCK_COLOR = {110, 205, 255, 255};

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

void ShockText(FloatingTexts& fx, const Player& victim)
{
    fx.Add(Vector3Add(victim.Position(), {0.0f, 2.5f, 0.0f}), Tr().shocked, SHOCK_COLOR, 38);
    audio::PlayAt("porazenie", victim.Position());
}

Strike ResolveStrike(Player& attacker, Player& defender, int& lastSwing, float breakChance, FloatingTexts& fx,
                     const char* defenderVoice, const ShockRules& shock)
{
    Strike st;
    if (!attacker.AxeSwingActive() || attacker.SwingId() == lastSwing) return st;
    if (!attacker.StrikeTouches(defender, 0.45f)) return st;
    lastSwing = attacker.SwingId();
    st.contact = true;

    const Vector3 head = Vector3Add(defender.Position(), {0.0f, 2.1f, 0.0f});
    if (defender.IsEvading()) {  // ostrze przeszło przez miejsce, z którego odskoczył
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
    st.result = defender.ReceiveHit(attacker.Position(), attacker.ThreatSide(), breakChance, attacker.StrikeDamage(), attacker.StrikePierces());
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
        case Player::HitResult::Pierced:     fx.Add(head, Tr().blockPierced, ORANGE, 34); break;
        case Player::HitResult::Damaged:     fx.Add(head, Tr().hit, RED); break;
        case Player::HitResult::Killed:      fx.Add(head, Tr().defeated, MAROON, 40); break;
        default: break;
    }
    const bool hurt = st.result == Player::HitResult::Damaged || st.result == Player::HitResult::Pierced || st.result == Player::HitResult::GuardBroken;
    if (hurt && attacker.TryStun(defender)) fx.Add(Vector3Add(head, {0.0f, 0.35f, 0.0f}), Tr().stunned, GOLD, 32);
    if (hurt && attacker.TryShock(defender, shock)) ShockText(fx, defender);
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

// Celownik: na środku ekranu przy celowaniu, bez niego na przeciwniku, do którego poleci strzał.
// Rozstaw kresek pokazuje celność, żółty = przeciwnik na linii strzału
void DrawCrosshair(Vector2 p, float accuracy, bool onEnemy)
{
    const float gap = 4.0f + (100.0f - accuracy) * 0.16f, len = 9.0f;
    const Vector2 dirs[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const Vector2& d : dirs) {
        const Vector2 a = {p.x + d.x * gap, p.y + d.y * gap}, b = {a.x + d.x * len, a.y + d.y * len};
        DrawLineEx(a, b, 5.0f, Fade(BLACK, 0.6f));
        DrawLineEx(a, b, 2.5f, onEnemy ? ACCENT_COLOR : WHITE);
    }
}

// Prawy dolny róg: naboje w broni / zapas, a w trakcie przeładowania pasek postępu
void DrawAmmo(const Player& player)
{
    const Weapon* gun = player.CurrentWeapon();
    if (!player.HasGun() || gun->magazine <= 0.0f) return;
    const Player::Ammo ammo = player.AmmoOf(gun);
    const int right = ui::Width() - 24, y = ui::Height() - 104, size = 40;
    const char* reserve = TextFormat(" / %d", ammo.reserve);
    const int rw = MeasureText(reserve, 24);
    const Color low = ammo.loaded == 0 ? RED : (float)ammo.loaded <= gun->magazine * 0.25f ? ORANGE : RAYWHITE;
    const auto text = [](const char* t, int x, int ty, int px, Color c) {  // cień: czytelne też na jasnej ulicy
        icons::Draw(t, x + 2, ty + 2, px, Fade(BLACK, 0.7f));
        icons::Draw(t, x, ty, px, c);
    };
    text(reserve, right - rw, y + 14, 24, ammo.reserve > 0 ? RAYWHITE : RED);
    const char* loaded = TextFormat("%d", ammo.loaded);
    text(loaded, right - rw - MeasureText(loaded, size), y, size, low);
    const bool hint = !player.IsReloading() && ammo.loaded == 0 && ammo.reserve > 0;
    const char* label = player.IsReloading() ? Tr().reloading : hint ? Tr().reloadHint : gun->Name();
    text(label, right - icons::Measure(label, 16), y - 20, 16, player.IsReloading() ? ACCENT_COLOR : hint ? ORANGE : RAYWHITE);
    if (player.IsReloading()) {
        DrawRectangle(right - 142, y + 42, 144, 8, Fade(BLACK, 0.6f));
        DrawRectangle(right - 141, y + 43, (int)(142.0f * player.ReloadProgress()), 6, ACCENT_COLOR);
    }
}

// Zapas apteczek nad paskiem życia: zielone = są, ciemne = wolne miejsca
void DrawMedkits(const Player& player, int carry, int x, int y)
{
    constexpr int w = 28, h = 20;
    for (int i = 0; i < carry; ++i) {
        const int at = x + i * (w + 6);
        const bool have = i < player.MedkitCount();
        DrawRectangle(at - 2, y - 2, w + 4, h + 4, Fade(BLACK, 0.6f));
        DrawRectangle(at, y, w, h, have ? Color{40, 150, 65, 255} : Color{45, 55, 48, 200});
        const Color cross = have ? RAYWHITE : Color{85, 95, 88, 255};
        DrawRectangle(at + w / 2 - 2, y + 3, 4, h - 6, cross);
        DrawRectangle(at + w / 2 - 7, y + h / 2 - 2, 14, 4, cross);
    }
    if (player.MedkitCount() > 0 && player.Hp() < player.maxHp) icons::Draw(Tr().medkitKey, x + carry * (w + 6) + 6, y + 2, 16, RAYWHITE);
}

// Postęp zastrzyku na środku ekranu, pod postacią
void DrawHealing(const Player& player)
{
    if (!player.IsHealing()) return;
    constexpr int w = 240, h = 12;
    const int x = (ui::Width() - w) / 2, y = ui::Height() * 4 / 5;
    const char* label = Tr().healing;
    const int tx = (ui::Width() - MeasureText(label, 20)) / 2;
    DrawText(label, tx + 2, y - 24, 20, Fade(BLACK, 0.7f));
    DrawText(label, tx, y - 26, 20, RAYWHITE);
    DrawRectangle(x - 2, y - 2, w + 4, h + 4, Fade(BLACK, 0.6f));
    DrawRectangle(x, y, (int)((float)w * player.HealProgress()), h, Color{60, 200, 80, 255});
}

// Ile zostało porażenia, w tym samym miejscu co zastrzyk (porażony się nie leczy)
void DrawShock(const Player& player)
{
    if (!player.IsShocked()) return;
    constexpr int w = 240, h = 12;
    const int x = (ui::Width() - w) / 2, y = ui::Height() * 4 / 5;
    const char* label = TextFormat(Tr().shockLeftFmt, player.ShockLeft());
    const int tx = (ui::Width() - MeasureText(label, 20)) / 2;
    DrawText(label, tx + 2, y - 24, 20, Fade(BLACK, 0.7f));
    DrawText(label, tx, y - 26, 20, SHOCK_COLOR);
    DrawRectangle(x - 2, y - 2, w + 4, h + 4, Fade(BLACK, 0.6f));
    DrawRectangle(x, y, (int)((float)w * player.ShockProgress()), h, SHOCK_COLOR);
}

void DrawHpBar(int x, int y, int w, int h, float frac, const char* label)
{
    DrawRectangle(x - 2, y - 2, w + 4, h + 4, Fade(BLACK, 0.6f));
    DrawRectangle(x, y, (int)(w * frac), h, frac > 0.3f ? Color{60, 200, 80, 255} : ORANGE);
    DrawText(label, x, y - 20, 16, RAYWHITE);
}

// Pasek bossa u góry ekranu: nazwa, życie, a pod nim cieńsze stamina i skupienie
void DrawBossBar(const Dummy& boss)
{
    const Player& body = boss.Body();
    const int w = std::min(620, ui::Width() - 80), x = (ui::Width() - w) / 2, y = 54;
    const std::string title = boss.PhaseCount() > 1 ? std::string(boss.Boss()->Name()) + ", " + TextFormat(Tr().phaseFmt, boss.Phase() + 1, boss.PhaseCount())
                                                    : boss.Boss()->Name();
    const char* name = title.c_str();
    const int tx = (ui::Width() - MeasureText(name, 28)) / 2;
    DrawText(name, tx + 2, y - 32, 28, Fade(BLACK, 0.8f));
    DrawText(name, tx, y - 34, 28, RAYWHITE);
    DrawRectangle(x - 3, y - 3, w + 6, 34, Fade(BLACK, 0.65f));
    DrawRectangle(x, y, (int)((float)w * std::fmax(0.0f, body.Hp() / body.maxHp)), 16, Color{200, 35, 45, 255});
    DrawRectangle(x, y + 19, (int)((float)w * std::fmax(0.0f, body.Stamina() / body.maxStamina)), 4, body.IsExhausted() ? MAROON : Color{240, 200, 40, 255});
    DrawRectangle(x, y + 25, (int)((float)w * boss.Focus() / boss.maxFocus), 4, Color{60, 190, 255, 255});
    // cecha broni: poraża prądem, albo ile s jeszcze nie może
    const Weapon* weapon = body.CurrentWeapon();
    if (!weapon || weapon->shock <= 0.0f) return;
    const bool off = boss.Brain().BagBroken();
    const char* trait = off ? TextFormat(Tr().shockOffFmt, std::ceil(boss.Brain().BagLeft())) : TextFormat(Tr().shockTraitFmt, weapon->Name(), weapon->shock);
    const int wx = (ui::Width() - MeasureText(trait, 18)) / 2;
    DrawText(trait, wx + 2, y + 39, 18, Fade(BLACK, 0.8f));
    DrawText(trait, wx, y + 37, 18, off ? LIGHTGRAY : SHOCK_COLOR);
}

// Napis nad portalem, a gdy portal jest poza ekranem, strzałka przy brzegu w jego stronę
void DrawPortalMarker(const Camera3D& cam, Vector3 center, float distance, bool back)
{
    const char* label = TextFormat("%s  %.0f m", back ? Tr().portalBack : Tr().portalBoss, distance);
    const Vector3 look = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const Vector3 top = {center.x, center.y + 1.9f, center.z};
    const bool ahead = Vector3DotProduct(Vector3Subtract(top, cam.position), look) > 0.3f;
    const Vector2 s = ui::WorldToScreen(top, cam);
    const float margin = 60.0f;
    Vector2 at = s;
    const bool visible = ahead && s.x > margin && s.x < (float)ui::Width() - margin && s.y < (float)ui::Height() - margin;
    if (visible) at.y = std::fmax(at.y, 120.0f);
    else {  // w bok, w który trzeba się obrócić
        const Vector3 to = Vector3Subtract(center, cam.position);
        const bool right = to.x * -look.z + to.z * look.x > 0.0f;
        at = {right ? (float)ui::Width() - margin : margin, (float)ui::Height() * 0.45f};
        const float d = right ? 1.0f : -1.0f, x = at.x + d * 24.0f;
        const Vector2 a = {x, at.y + 24}, b = {x + d * 18.0f, at.y + 38}, c = {x, at.y + 52};
        if (right) DrawTriangle(a, c, b, ACCENT_COLOR); else DrawTriangle(a, b, c, ACCENT_COLOR);
    }
    const int w = MeasureText(label, 22);
    const int x = std::clamp((int)at.x - w / 2, 12, std::max(12, ui::Width() - w - 12));
    DrawText(label, x + 2, (int)at.y + 2, 22, Fade(BLACK, 0.8f));
    DrawText(label, x, (int)at.y, 22, Color{225, 180, 255, 255});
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

// Wszystko, co wczytuje się raz i zostaje między rozgrywkami (reset, powrót do menu)
struct Game {
    ToonShader toon;
    WeaponList weapons;
    WeaponWheel wheel;
    World world;
    GameMap map;
    GameMap arena;            // arena bossów tej mapy (jej podfolder "arena"), pusta = mapa jej nie ma
    EnemyPool pool;           // przeciwnicy z AI
    Bottles bottles;          // rzucane przez przeciwników
    Bottles bricks;           // rzucane przez bossa
    Lightning lightning;      // pioruny i pola porażenia głównego bossa
    Medkits medkits;          // z pokonanych przeciwników
    bool arenaLoaded = false; // world i pool: dopiero po pierwszym wyborze mapy
    bool testInfo = false;    // F1: sterowanie, stan postaci, skupienie, FPS, podpisy przeciwników
    std::string mapName;      // mapa w grze, "" = zielona arena
    std::string iniMap;       // "mapa =" z mapy.ini przy ostatnim wczytaniu
    std::string weaponsPath, physicsPath, soundsPath, musicPath, iconsPath, mapsIni, mapsDir;
};

// Niebo i mgła mapy, na której jest teraz gracz
void UseAir(Game& g, const GameMap& map)
{
    const GameMap::Air& air = map.Weather();
    g.toon.SetFog(air.sky, air.fogStart, air.fogEnd);
}

// Wczytuje mapę od nowa z pliku. "" = zielona arena (World). Przy błędzie zostaje poprzednia mapa
void LoadMap(Game& g, const std::string& name)
{
    if (name.empty()) g.map.Unload();
    else if (!g.map.Load(g.mapsDir + name, g.toon.Get())) return;
    g.mapName = name;
    // Arena wczytuje się razem z mapą, żeby przejście przez portal nie zatrzymywało gry
    const std::string arena = g.mapsDir + name + "/arena";
    if (name.empty() || !FileExists((arena + "/uklad.mapa").c_str()) || !g.arena.Load(arena, g.toon.Get())) g.arena.Unload();
    g.pool.SetBossMap(g.arena.IsLoaded() ? name : "");
    UseAir(g, g.map);
}

void LoadArena(Game& g)
{
    g.world.Load(g.toon.Get());

    // Przeciwnicy przychodzą pulami (EnemyPool): co trzy walki dochodzi jeden więcej, najwyżej sześciu naraz.
    // Każdy wygląd z tej listy może być na arenie tylko raz, więc do sześciu przeciwników potrzeba sześciu wpisów.
    // Modele z Blendera mają szkielet i animacje buraka (assets/burak.glb zostaje na później).
    const std::vector<std::pair<std::string, const Weapon*>> enemies = {
        {FindAsset("assets/dynia.glb"), g.weapons.Find("kij")},
        {FindAsset("assets/burak_reworked.glb"), g.weapons.Find("siekiera")},
        {FindAsset("assets/burak_cygaro.glb"), g.weapons.Find("siekiera")},
        {FindAsset("assets/burak_zly.glb"), g.weapons.Find("lom")},
        {FindAsset("assets/burak_okularnik.glb"), g.weapons.Find("saperka")},
        {FindAsset("assets/burak_zaspany.glb"), g.weapons.Find("miecz")},
    };

    g.pool.SetMap(&g.map);
    if (!g.bottles.Load(FindAsset("assets/butelka.glb"), g.toon.Get())) TraceLog(LOG_WARNING, "Brak modelu butelki");
    if (!g.medkits.Load(FindAsset("assets/apteczka.glb"), FindAsset("assets/strzykawka.glb"), g.toon.Get())) TraceLog(LOG_WARNING, "Brak modelu apteczki albo strzykawki");
    if (!g.pool.Load(enemies, g.toon.Get())) TraceLog(LOG_ERROR, "Brak modeli przeciwnika");
    // Ci przeciwnicy przychodzą czasem z bronią dwuręczną (losowanie przy każdym pojawieniu się)
    const std::pair<const char*, const char*> heavy[] = {
        {"assets/burak_cygaro.glb", "mlot"}, {"assets/burak_zly.glb", "kilof"}, {"assets/burak_okularnik.glb", "lopata"}};
    for (const auto& [glb, id] : heavy) {
        const Weapon* w = g.weapons.Find(id);
        if (w && w->id == id) g.pool.AddWeapon(FindAsset(glb), w);
    }

    // Sanitariusz i Rzucacz: gotowe buraki, inne tylko czapka, plecak i broń. Trzy modele = najwyżej trzech naraz
    if (!g.pool.LoadSupport({FindAsset("assets/burak_reworked.glb"), FindAsset("assets/burak_zaspany.glb"), FindAsset("assets/burak_okularnik.glb")},
                            FindAsset("assets/przeszkadzajka_sanitariusz.glb"), FindAsset("assets/przeszkadzajka_rzucacz.glb"),
                            g.weapons.Find("strzykawka"), g.weapons.Find("butelka"), g.toon.Get())) TraceLog(LOG_WARNING, "Brak modeli Sanitariusza i Rzucacza");

    // Bossowie map: lista w assets/bossowie.ini, arena w folderze mapy
    std::vector<BossDef> bosses = LoadBosses(FindEditable("assets/bossowie.ini"));
    for (BossDef& b : bosses) b.model = FindAsset(("assets/" + b.model).c_str());
    g.pool.LoadBosses(bosses, g.weapons, g.toon.Get());
    Bottles::Kind brick;
    brick.scale = 1.25f;
    brick.shards = {165, 72, 48, 255};
    brick.smashSound = "cegla_rozbicie";
    brick.boss = true;
    if (!g.bricks.Load(FindAsset("assets/cegla.glb"), g.toon.Get(), brick)) TraceLog(LOG_WARNING, "Brak modelu cegly");
    g.arenaLoaded = true;
}

// Jedna rozgrywka wybraną postacią, od pierwszej walki. Jej stan to zmienne lokalne, więc kolejne wywołanie
// zaczyna od zera. bossArena: wybrana w menu arena, czyli od razu główny boss i punkty na drzewko. Zwraca, co gracz wybrał w menu: Restart, MainMenu albo Quit (także zamknięte okno).
MenuResult Play(Game& g, Player& player, const char* heroVoice, bool bossArena)
{
    ToonShader& toon = g.toon;
    WeaponList& weapons = g.weapons;
    WeaponWheel& wheel = g.wheel;
    World& world = g.world;
    EnemyPool& pool = g.pool;
    Bottles& bottles = g.bottles;
    bottles.Clear();
    Medkits& medkits = g.medkits;
    medkits.Clear();
    Bottles& bricks = g.bricks;
    bricks.Clear();
    Lightning& lightning = g.lightning;
    lightning.Clear();
    Portal portal;
    GameMap* here = &g.map;  // gdzie jest gracz: na mapie albo na arenie bossa
    pool.SetMap(here);
    UseAir(g, *here);
    float portalFlash = 0.0f;      // s, fioletowy błysk po przejściu
    bool& testInfo = g.testInfo;

    // Ustawienia z pliku (F5 w grze = wczytaj ponownie)
    GameSettings game;
    Settings settings;
    const std::string settingsPath = FindEditable("assets/ustawienia.ini");
    SkillTree skills;
    CombatLog combatLog;  // rejestrator walki, plik w folderze logi
    SkillTree::Base base = SkillTree::Base::Of(player);  // statystyki bez umiejętności
    auto loadSettings = [&] {  // te same wartości dla każdego przeciwnika
        base.Restore(player);
        for (Dummy* d : pool.Everyone()) {
            d->SetSupportStats(false, game.support);
            d->SetBossStats(false, game.boss);  // mnożniki bossa liczą się od świeżo wczytanych wartości
            settings.LoadAndApply(settingsPath, player, *d, game);
        }
        pool.SetBossRules(game.boss);
        pool.SetRules(game.fightsPerExtra, game.maxEnemies);
        pool.SetRanged(game.ranged);
        pool.SetPress(game.press);
        pool.SetPressureRules(game.pressure);
        pool.SetSupport(game.support);
        base = SkillTree::Base::Of(player);
        skills.SetRules(game.skills);
        skills.Apply(player, base);
        combatLog.SetEnabled(game.combatLog > 0.0f, player);
    };
    loadSettings();
    const Weapon* const startWeapon = weapons.Find("miecz");
    player.Respawn(here->Start().pos, here->Start().yaw);  // pełna amunicja
    player.SetWeapon(startWeapon);
    player.SetMeleeTwoHanded(false);
    player.SetMedkits(0);
    player.OnSettingsChanged(true);
    pool.OnSettingsChanged(true);
    pool.StartOver(player.Position());
    float settingsMsgTime = 0.0f;  // komunikat po F5
    int wins = 0;             // pokonani przeciwnicy
    float hitStop = 0.0f;     // zatrzymanie akcji po paradzie
    float parryFlash = 0.0f;  // biały błysk ekranu

    Shooting shooting;
    float gripWait = 0.0f;                 // s, przez które zmiana chwytu czeka na koniec ciosu
    const Weapon* wantedWeapon = nullptr;  // wybrana w kole, czeka na koniec ciosu
    float wantedTime = 0.0f;
    float aimAssist = 0.0f;                // s: początek celowania, kamera obraca się do przeciwnika
    int assistTarget = -1;
    float healWait = 0.0f;                 // s, przez które użycie apteczki czeka na koniec ciosu albo uniku
    int ammoFight = pool.Round();          // runda, na którą gracz ma amunicję
    bool ammoRefilled = false;             // uzupełniona już po ostatnim pokonanym
    int skillRounds = 0;                   // rundy, za które gracz dostał już punkty umiejętności
    float skillsWait = -1.0f;              // s do okna umiejętności po rundzie, < 0 = nie czeka
    Vector2 hipCross{0.0f, 0.0f};          // celownik bez celowania, przesuwa się płynnie między celami
    bool hipCrossShown = false;

    FloatingTexts fx;
    // Ostatni rozliczony zamach, osobno dla każdego przeciwnika (jeden cios gracza może trafić kilku)
    struct Swings { int player = -1; int enemy = -1; const Player* body = nullptr; };
    std::vector<Swings> swings(pool.Everyone().size());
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

    const auto voiceOf = [](const Dummy& d) { return d.Boss() ? "boss" : "przeciwnik"; };

    // Na bossa gracz idzie zawsze z pełnym zapasem apteczek
    const auto fullMedkits = [&] { player.SetMedkits(std::max(player.MedkitCount(), (int)std::lround(game.medkitMax))); };

    // Przejście przez portal: na arenę bossa albo z powrotem na mapę
    const auto travel = [&](bool toArena) {
        portal.Close();
        here = toArena ? &g.arena : &g.map;
        UseAir(g, *here);
        player.Place(here->Start().pos, here->Start().yaw);
        camera.Init(player.Position(), player.Yaw());
        bottles.Clear();
        bricks.Clear();
        lightning.Clear();
        medkits.Clear();
        target = -1;
        if (toArena) {
            pool.EnterArena(here, player.Position());
            fullMedkits();
        } else pool.LeaveArena(here, player.Position());
        for (Swings& sw : swings) sw = Swings{};
        portalFlash = 0.8f;
        audio::Play("portal_przejscie");
        music::Play(toArena && music::Has("boss") ? "boss" : "walka");
    };
    // Portal staje w najbliższym wolnym miejscu, które gracz ma mniej więcej przed sobą
    const auto openPortal = [&] {
        std::vector<GameMap::Spot> spots = here->EnemySpots();
        spots.push_back(here->Start());
        const Vector3 me = player.Position(), look = camera.Forward();
        Vector3 best = here->PushOut({me.x + 7.0f * std::sin(camera.yaw), 0.0f, me.z + 7.0f * std::cos(camera.yaw)});
        float bestCost = 1e9f;
        for (const GameMap::Spot& s : spots) {
            const Vector3 to = Vector3Subtract(s.pos, me);
            const float dist = std::hypot(to.x, to.z);
            if (dist < 4.0f) continue;
            const float ahead = (to.x * look.x + to.z * look.z) / dist;
            const float cost = dist + (1.0f - ahead) * 5.0f;
            if (cost < bestCost) { bestCost = cost; best = s.pos; }
        }
        portal.Open(best, std::atan2(me.x - best.x, me.z - best.z));
        audio::PlayAt("portal_otwarcie", best);
    };

    // Świat 3D, w rozdzielczości wybranej w ustawieniach. Rysuje go też menu ustawień jako tło.
    auto drawWorld = [&] {
        display::BeginWorld();
        ClearBackground(here->Weather().sky);
        BeginMode3D(camera.Get());
        if (here->IsLoaded()) {
            if (here->HasGrass()) world.DrawGround(-0.05f);
            here->Draw(camera.Get(), (float)GetRenderWidth() / (float)GetRenderHeight());
        } else {
            world.Draw();
        }
        pool.Draw();
        player.Draw();
        shooting.Draw();
        bottles.Draw(pool);
        bricks.Draw(pool);
        lightning.Draw(game.boss);
        medkits.Draw(player);
        // na końcu, żeby postacie były widoczne przez obiekty, które zasłaniają gracza
        if (here->IsLoaded()) here->DrawSeeThrough(camera.Get());
        else world.DrawSeeThrough(camera.Get());
        portal.Draw();
        EndMode3D();
        display::EndWorld();
    };

    // Arena z menu: od razu główny boss, a punktów tyle, żeby dało się dojść do ostatniego węzła drzewka
    if (bossArena) {
        pool.SummonMainBoss();
        if (pool.OpenGate() == EnemyPool::Gate::ToArena) {
            travel(true);
            skills.AddPoints(skills.PointsToEnd());
            skillsWait = 1.2f;
        }
    }

    MenuResult result = MenuResult::Quit;  // zamknięte okno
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
            const MenuResult choice = RunSettingsMenu(true, drawWorld);
            if (choice != MenuResult::Back) { result = choice; break; }
            if (hadCursor) platform::LockCursor();
            menuToast = 0.0f;
            continue;
        }
        menuToast = std::fmax(0.0f, menuToast - realDt);

        // Drzewko umiejętności: samo chwilę po rundzie, a w każdej chwili K / R3
        if (skillsWait > 0.0f) skillsWait = std::fmax(0.0f, skillsWait - realDt);
        const bool skillsDue = skillsWait == 0.0f && player.IsAlive() && !wheel.IsOpen();
        if (skillsDue || IsKeyPressed(KEY_K) || (menuPad >= 0 && IsGamepadButtonPressed(menuPad, GAMEPAD_BUTTON_RIGHT_THUMB))) {
            const bool hadCursor = platform::WantsCursorLock();
            const auto onTake = [&] {
                const float maxHp = player.maxHp;
                skills.Apply(player, base);
                player.Heal(player.maxHp - maxHp);  // nowe punkty zdrowia są od razu pełne
            };
            if (!RunSkillMenu(skills, onTake, drawWorld, skillsDue ? 0.5f : 0.0f)) break;
            if (hadCursor) platform::LockCursor();
            skillsWait = -1.0f;
            continue;
        }

        // F1: informacje do testowania
        if (IsKeyPressed(KEY_F1)) testInfo = !testInfo;
        // F2: znacznik w rejestrze walki ("tu coś poszło nie tak")
        if (!platform::WEB && IsKeyPressed(KEY_F2)) {
            combatLog.Mark();
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f}), combatLog.IsOn() ? Tr().logMarked : Tr().logOff, ACCENT_COLOR, 24);
        }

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
            weapons.Load(g.weaponsPath, toon.Get());
            wheel.Build(weapons, toon);
            SpringBones::LoadSettings(g.physicsPath);
            audio::Load(g.soundsPath);
            icons::Load(g.iconsPath);
            music::Load(g.musicPath);
            // Zostaje mapa z menu, chyba że w mapy.ini wpisano właśnie inną (np. eksport nowej z Blendera)
            const std::string ini = GameMap::Selected(g.mapsIni), before = g.mapName;
            const bool iniChanged = ini != g.iniMap;
            LoadMap(g, iniChanged ? ini : g.mapName);
            g.iniMap = ini;
            if (iniChanged) SaveMapChoice(g.mapName, ini);
            if (g.mapName != before || (pool.InArena() && !g.arena.IsLoaded())) {  // inna mapa: gracz na jej start, przeciwnicy obok
                here = &g.map;
                pool.SetMap(here);
                portal.Close();
                bricks.Clear();
                lightning.Clear();
                player.Respawn(here->Start().pos, here->Start().yaw);
                camera.Init(player.Position(), player.Yaw());
                pool.Restart(player.Position());
                bottles.Clear();
                medkits.Clear();
            }
            UseAir(g, *here);
            loadSettings();
            player.OnSettingsChanged(false);
            pool.OnSettingsChanged(false);
            settingsMsgTime = 3.0f;
        }
        settingsMsgTime -= realDt;

        InputState in = input.Poll(realDt, cursorLocked, player.HasGun());

        // Koło broni (Trójkąt / F trzymany): gra zwalnia, mysz i lewa gałka wskazują pozycję,
        // a R1 / L1 / kółko myszy zmienia na niej broń
        if (const Weapon* chosen = wheel.Update(in, player.CurrentWeapon())) {
            wantedWeapon = chosen;
            wantedTime = 1.0f;
        }
        if (wheel.IsOpen()) {
            dt *= game.wheelSpeed;
            in.look = {0.0f, 0.0f};
            in.zoom = 0.0f;
            in.attack = in.attackHeld = in.dodge = in.jump = in.lock = in.nextWeapon = in.reload = in.heal = false;
            in.weaponSlot = -1;
        }
        // Krótki Trójkąt / F: broń w jednej albo w obu rękach (kilof, łopata i młot zawsze w obu)
        gripWait = in.grip ? 1.0f : std::fmax(0.0f, gripWait - dt);
        if (gripWait > 0.0f && player.ToggleGrip()) {
            gripWait = 0.0f;
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f}), player.IsTwoHanded() ? Tr().twoHands : Tr().oneHand, RAYWHITE, 24);
            audio::Play("zmiana_broni");
        }

        // Zmiana broni: E / krzyżak w górę = następna, 1-9 = z listy (nie w trakcie ciosu)
        const Weapon* pick = in.nextWeapon ? weapons.Next(player.CurrentWeapon()) : weapons.Get(in.weaponSlot);
        wantedTime = std::fmax(0.0f, wantedTime - dt);
        if (pick || wantedTime <= 0.0f) wantedWeapon = nullptr;
        if (!pick) pick = wantedWeapon;
        if (pick && pick->enemyOnly > 0.0f) pick = nullptr;
        if (pick && pick != player.CurrentWeapon() && player.SetWeapon(pick)) {
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f}), pick->Name(), RAYWHITE, 24);
            audio::Play("zmiana_broni");
            wantedWeapon = nullptr;
        }

        // Apteczka z zapasu: H / krzyżak w dół
        if (in.heal && !player.IsHealing() && player.IsAlive()) {
            const bool full = player.Hp() >= player.maxHp;
            if (full || player.MedkitCount() == 0)
                fx.Add(Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f}), full ? Tr().fullHealth : Tr().noMedkits, RAYWHITE, 22);
            else healWait = 0.5f;
        }
        if (healWait > 0.0f) healWait = player.StartHeal() ? 0.0f : healWait - dt;

        // Pod F1 klawisz B od razu otwiera portal, żeby nie trzeba było wygrywać czterech walk
        if (testInfo && IsKeyPressed(KEY_B)) pool.SummonPortal();
        if (testInfo && IsKeyPressed(KEY_P)) pool.CyclePressure();   // P: poziom presji wyżej, do nowej gry
        if (testInfo && IsKeyPressed(KEY_V)) pool.SummonSupport(player.Position());  // V: ta walka od nowa, z przeszkadzajkami
        if (testInfo && IsKeyPressed(KEY_G)) pool.SummonMainBoss();  // a G portal prosto do głównego bossa

        // Lock (trzymany L2 / Q / środkowy przycisk): tylko na żywego przeciwnika w zasięgu.
        // Przy kilku: ten najbliżej środka ekranu; po jego pokonaniu lock przechodzi na następnego
        // Z bronią palną ten sam przycisk celuje: kamera nad ramieniem, celownik na środku ekranu
        const bool aiming = in.lock && player.IsAlive() && player.HasGun() && !player.IsHealing();
        if (aiming && !camera.IsAiming()) {  // na początku kamera sama obraca się do przeciwnika przed graczem
            assistTarget = pool.PickTarget(-1, player.Position(), camera.yaw, player.CurrentWeapon()->shotRange);
            if (assistTarget >= 0) {
                const Vector3 to = Vector3Subtract(pool[assistTarget].Body().Position(), player.Position());
                if (std::fabs(std::remainder(std::atan2(to.x, to.z) - camera.yaw, 2.0f * PI)) > game.aimSnap * DEG2RAD ||
                    here->ShotClear(Shooting::Chest(player), Shooting::Chest(pool[assistTarget].Body())) < 1.0f) assistTarget = -1;
            }
            aimAssist = 0.3f;
        }
        camera.SetAim(aiming);
        if (aiming) {
            const Vector3 head = Vector3Add(player.Position(), {0.0f, camera.targetHeight, 0.0f});
            camera.shoulderRoom = here->CameraClear(head, Vector3Add(head, Vector3Scale(camera.Right(), camera.aimShoulder)), false);
            if (aimAssist > 0.0f) {
                aimAssist -= realDt;
                const Vector3 ahead = Vector3Add(head, Vector3Add(Vector3Scale(camera.Forward(), 10.0f), Vector3Scale(camera.Right(), camera.aimShoulder)));
                const bool enemy = assistTarget >= 0 && assistTarget < pool.Count() && pool[assistTarget].Body().IsTargetable();
                camera.TurnTo(enemy ? Shooting::Chest(pool[assistTarget].Body()) : ahead, 1.0f - std::exp(-16.0f * realDt));
            }
            in.look = Vector2Scale(in.look, game.aimSensitivity);
        }
        target = (in.lock && !player.HasGun() && player.IsAlive()) ? pool.PickTarget(target, player.Position(), camera.yaw, game.lockRange) : -1;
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

        Shooting::Aim aim;
        if (player.HasGun()) aim = Shooting::FindAim(player, pool, *here, camera, aiming, game.hipCone);
        player.SetAim(aiming, aim.point);

        const Vector3 before = player.Position();
        player.Update(in, camera, dt);
        player.SetGroundPosition(here->Move(before, player.Position()));
        // Uciekającego Rzucacza bez broni palnej by się nie dogoniło, więc bez amunicji to on podchodzi
        bool anyAmmo = false;
        for (int i = 0; i < weapons.Count(); ++i) {
            const Weapon* w = weapons.Get(i);
            if (!w->firearm || w->enemyOnly > 0.0f) continue;
            const Player::Ammo a = player.AmmoOf(w);
            anyAmmo = anyAmmo || w->magazine <= 0.0f || a.loaded + a.reserve > 0;
        }
        pool.SetPlayerCanShoot(anyAmmo);
        pool.Update(player, dt);
        pool.ResolveCollisions(player, game.personalSpace);
        player.SetGroundPosition(here->PushOut(player.Position()));

        // Portal co kilka walk: czeka, aż gracz sam w niego wejdzie
        if (pool.OpenGate() != EnemyPool::Gate::None && !portal.IsOpen()) openPortal();
        if (portal.Update(player.Position(), dt) && player.IsAlive()) {
            travel(pool.OpenGate() == EnemyPool::Gate::ToArena);
            continue;
        }
        portalFlash = std::fmax(0.0f, portalFlash - realDt);

        // Główny boss przychodzi zaraz po mini bossie: gracz odzyskuje życie, amunicję i apteczki
        if (pool.TakeMainStart()) {
            player.Heal(player.maxHp);
            player.RefillAmmo();
            fullMedkits();
            medkits.Clear();
            bricks.Clear();
            target = -1;
            if (!bossArena || pool.BossesBeaten() > 0) fx.Add(Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f}), Tr().allRestored, GREEN, 28);
        }
        // Po każdej jego fazie wraca jedna apteczka
        const auto giveMedkits = [&](int count) {
            const int most = std::max(player.MedkitCount(), (int)std::lround(game.medkitMax));
            const int now = std::min(player.MedkitCount() + count, most);
            if (now <= player.MedkitCount()) return;
            player.SetMedkits(now);
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.7f, 0.0f}), Tr().phaseMedkit, GREEN, 28);
        };
        for (int i = 0; i < pool.Count(); ++i) {
            if (!pool[i].TakePhaseEnd()) continue;
            giveMedkits(1);
            audio::PlayAt("boss_faza", pool[i].Body().Position());
        }

        audio::SetListener(player.Position(), camera.Right());
        sounds::Character(player, heroVoice);
        for (int i = 0; i < pool.Count(); ++i) sounds::Character(pool[i].Body(), voiceOf(pool[i]));

        // Pokonany przeciwnik nic nie daje od razu, ale może upuścić apteczkę
        auto reward = [&](const Player& body) {
            ++wins;
            for (int i = 0; i < pool.Count(); ++i) if (&pool[i].Body() == &body && pool[i].Boss() && pool[i].Boss()->isMain) giveMedkits(1);
            medkits.TryDrop(body.Position(), *here, game.medkitChance + player.perks.medkitChance);
        };

        // Koniec rundy (cała pula pokonana): amunicja do pełna, a nowa pula zaczyna z pełną
        bool roundOver = pool.Count() > 0;
        for (int i = 0; i < pool.Count(); ++i) if (pool[i].Body().IsAlive()) roundOver = false;
        if (pool.Round() != ammoFight || (roundOver && !ammoRefilled)) {
            const bool used = player.AmmoUsed();
            player.RefillAmmo();
            if (used) fx.Add(Vector3Add(player.Position(), {0.0f, 1.7f, 0.0f}), Tr().ammoRefilled, ACCENT_COLOR, 24);
        }
        ammoFight = pool.Round();
        ammoRefilled = roundOver;
        // Każda runda podnosi życie najwyżej do połowy (runda_zycie), daje apteczkę, gdy gracz nie ma żadnej, i punkty umiejętności, raz (także gdy następna pula zdążyła się już pojawić)
        const int roundsWon = pool.Round() - (roundOver ? 0 : 1);
        if (roundsWon > skillRounds) {
            // boss nie daje punktów umiejętności (nagroda za niego będzie osobna)
            const int points = pool.InArena() ? 0 : (roundsWon - skillRounds) * (int)std::lround(game.skills.pointsPerRound);
            skillRounds = roundsWon;
            const BossDef* boss = pool.InArena() ? pool[0].Boss() : nullptr;
            if (player.IsAlive() && boss && !boss->isMain) {  // po mini bossie wszystko do pełna
                player.Heal(player.maxHp);
                fullMedkits();
                fx.Add(Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f}), Tr().allRestored, GREEN, 28);
            } else if (player.IsAlive()) {
                if (player.HealUpTo(game.roundHealTo)) fx.Add(Vector3Add(player.Position(), {0.0f, 2.05f, 0.0f}), TextFormat(Tr().roundHealedFmt, (int)std::lround(game.roundHealTo * 100.0f)), GREEN, 28);
                if (player.MedkitCount() == 0) giveMedkits((int)std::lround(game.roundMedkits));
            }
            if (points > 0) {
                skills.AddPoints(points);
                skillsWait = 1.5f;  // najpierw widać upadek ostatniego przeciwnika
                fx.Add(Vector3Add(player.Position(), {0.0f, 1.35f, 0.0f}), TextFormat(Tr().skillGainedFmt, points), ACCENT_COLOR, 24);
            }
        }
        if (player.EmptyThisFrame()) fx.Add(Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f}), 
                                           player.AmmoOf(player.CurrentWeapon()).reserve > 0 ? Tr().reloadHint : Tr().noAmmo, ORANGE, 24);

        // Strzał gracza
        shooting.Update(dt);
        if (player.ShotThisFrame()) {
            const Shooting::Shot shot = shooting.Fire(player, pool, *here, aim);
            if (shot.enemy >= 0) {
                const Player& body = pool[shot.enemy].Body();
                const Vector3 head = Vector3Add(body.Position(), {0.0f, 2.1f, 0.0f});
                sounds::Strike(player, body, voiceOf(pool[shot.enemy]), false, shot.result);
                if (shot.dodged) fx.Add(head, Tr().dodged, SKYBLUE);
                else if (shot.result == Player::HitResult::Killed) fx.Add(head, Tr().defeated, MAROON, 40);
                else if (shot.result == Player::HitResult::Damaged) fx.Add(head, Tr().hit, RED);
                else fx.Add(head, Tr().missed, LIGHTGRAY, 24);
                FocusText(fx, pool[shot.enemy], shot.focusLoss);
                if (shot.bag) {
                    fx.Add(pool[shot.enemy].BagWorld(), Tr().bagBroken, SHOCK_COLOR, 32);
                    audio::PlayAt("torba", body.Position());
                }
                if (shot.result == Player::HitResult::Killed) reward(body);
            }
        }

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
            const Strike ps = ResolveStrike(player, dummy.Body(), sw.player, dummy.BlockBreakChance(), fx, voiceOf(dummy), game.shock);
            const Strike ds = ResolveStrike(dummy.Body(), player, sw.enemy, 0.0f, fx, heroVoice, game.shock);
            if (ds.result == Player::HitResult::Parried) FocusText(fx, dummy, dummy.OnPlayerParried());
            else if (ds.dodged || ds.result == Player::HitResult::Blocked) FocusText(fx, dummy, dummy.OnPlayerDefended());
            if (ps.result == Player::HitResult::Killed) reward(dummy.Body());

            if (ps.result == Player::HitResult::Parried || ds.result == Player::HitResult::Parried) {
                hitStop = game.parryHitStop;
                parryFlash = 0.15f;
            }
        }

        // Odepchnięcie napierającego gracza: blok go nie zatrzymuje, unik tak
        for (int i = 0; i < pool.Count(); ++i) {
            const Player& body = pool[i].Body();
            if (!body.ShoveThisFrame() || !body.ShoveReaches(player)) continue;
            const Vector3 head = Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f});
            if (player.IsEvading()) { fx.Add(head, Tr().dodged, SKYBLUE); continue; }
            const Player::HitResult result = player.ReceiveKick(body.Position(), game.press.push, 0.0f);
            sounds::Strike(body, player, heroVoice, true, result);
            fx.Add(head, Tr().shoved, ORANGE, 34);
            pool.OnShoveLanded(i);
        }

        // Butelki przeciwników i cegły bossa
        for (int i = 0; i < pool.Count(); ++i)
            if (pool[i].Body().ThrewThisFrame()) {
                if (pool[i].Boss()) bricks.Throw(pool[i], player, pool[i].Brain().Throwing());
                else bottles.Throw(pool[i], player, pool.BottleRules(i));
            }
        std::vector<Bottles::Event> thrown = bottles.Update(player, *here, dt);
        for (const Bottles::Event& e : bricks.Update(player, *here, dt)) thrown.push_back(e);
        for (const Bottles::Event& e : thrown) {
            const Vector3 head = Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f});
            sounds::BottleHit(player, heroVoice, e.result);
            using R = Player::HitResult;
            if (e.dodged) fx.Add(head, Tr().dodged, SKYBLUE);
            else if (e.result == R::Parried) fx.Add(head, Tr().parry, GOLD, 40);
            else if (e.result == R::Blocked) fx.Add(head, Tr().blocked, YELLOW);
            else if (e.result == R::GuardBroken) fx.Add(head, Tr().guardBreak, ORANGE, 34);
            else if (e.result == R::Killed) fx.Add(head, Tr().defeated, MAROON, 40);
            else if (e.result == R::Damaged) fx.Add(head, Tr().hit, RED);
            if (e.dodged || e.result == R::Blocked || e.result == R::Parried) FocusText(fx, *e.thrower, e.thrower->OnPlayerDefended());
        }

        // Sanitariusz wyleczył kolegów
        const std::vector<SupportBrain::Healed> heals = pool.TakeHeals();
        for (const SupportBrain::Healed& h : heals)
            fx.Add(Vector3Add(h.who->Body().Position(), {0.0f, 2.4f, 0.0f}), TextFormat(Tr().medicHealFmt, std::max(1, (int)std::lround(h.amount * Player::HP_SHOWN))), GREEN, 30);
        if (!heals.empty()) audio::PlayAt("leczenie", heals[0].who->Body().Position());

        // Pioruny i pola porażenia
        for (int i = 0; i < pool.Count(); ++i) if (pool[i].Boss()) lightning.Obey(pool[i], game.boss);
        for (const Lightning::Event& e : lightning.Update(player, game.boss, dt)) {
            const Vector3 head = Vector3Add(player.Position(), {0.0f, 2.1f, 0.0f});
            if (e.dodged) { fx.Add(head, Tr().dodged, SKYBLUE); FocusText(fx, *e.boss, e.boss->OnPlayerDefended()); continue; }
            sounds::BottleHit(player, heroVoice, e.result);
            if (e.result == Player::HitResult::Killed) fx.Add(head, Tr().defeated, MAROON, 40);
            else if (e.result == Player::HitResult::Damaged) {
                fx.Add(head, Tr().hit, RED, e.field ? 22 : 30);
                if (e.boss->Body().TryShock(player, game.shock)) ShockText(fx, player);
            }
        }

        // Apteczki: gracz zbiera je do zapasu, wchodząc na nie
        const int carry = std::max(0, (int)std::lround(game.medkitMax));
        const Medkits::Event medkit = medkits.Update(player, carry, game.medkitLife, dt);
        if (medkit != Medkits::Event::None) {
            const bool picked = medkit == Medkits::Event::Picked;
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f}),
                   picked ? TextFormat(Tr().medkitPickedFmt, player.MedkitCount(), carry) : TextFormat(Tr().medkitsFullFmt, player.MedkitCount()),
                   picked ? GREEN : RAYWHITE, picked ? 28 : 22);
        }
        if (player.HealedThisFrame()) {
            const float heal = player.maxHp * game.medkitHeal + player.perks.medkitHeal;
            player.Heal(heal);
            fx.Add(Vector3Add(player.Position(), {0.0f, 2.4f, 0.0f}), TextFormat(Tr().medkitFmt, (int)std::lround(heal * Player::HP_SHOWN)), GREEN, 32);
            audio::PlayAt("apteczka_wyleczony", player.Position());
        }

        combatLog.Frame(player, in, input.ActiveGamepad(), wheel.IsOpen(), pool.Fight(), realDt);

        // Gracz pokonany -> odrodzenie
        if (!player.IsAlive() && player.DeathTime() > game.playerRespawnDelay) {
            player.Respawn(here->Start().pos, camera.yaw);
            pool.OnPlayerRespawned();
            if (pool.InArena()) fullMedkits();
            bricks.Clear();
            lightning.Clear();
        }

        fx.Update(realDt);
        camera.Update(player.Position(), in.look, in.zoom, realDt);
        camera.PullIn(here->CameraClear(camera.Get().target, camera.Get().position, game.hiddenOpacity < 1.0f), realDt);
        const seethrough::Sight sight = seethrough::LinesTo(camera.Get(), player.Position());
        if (here->IsLoaded()) here->UpdateSeeThrough(sight, game.hiddenOpacity, realDt);
        else world.UpdateSeeThrough(sight, game.hiddenOpacity, realDt);
        toon.SetView(camera.Get().position);

        BeginDrawing();
        drawWorld();

        ui::Begin();
        pool.DrawLabels(camera.Get(), testInfo);
        if (target >= 0) DrawLockMarker(camera.Get(), pool[target].Body().Position());
        if (portal.IsOpen()) DrawPortalMarker(camera.Get(), portal.Center(), Vector3Distance(player.Position(), portal.Position()), pool.InArena());
        for (int i = 0; i < pool.Count(); ++i) if (pool[i].Boss() && pool[i].Body().IsAlive()) DrawBossBar(pool[i]);
        fx.Draw(camera.Get());
        if (player.HasGun() && player.IsAlive() && !wheel.IsOpen()) {
            // Bez celowania celownik pokazuje, gdzie patrzy lufa: przed siebie albo na przeciwniku, którego wybrała gra
            const bool visible = Vector3DotProduct(Vector3Subtract(aim.point, camera.Get().position), camera.Forward()) > 0.0f;
            if (player.IsAiming()) {
                DrawCrosshair({(float)ui::Width() * 0.5f, (float)ui::Height() * 0.5f}, player.Accuracy(), aim.enemy >= 0);
                if (aim.bag) DrawCircleLinesV({(float)ui::Width() * 0.5f, (float)ui::Height() * 0.5f}, 22.0f, SHOCK_COLOR);
                hipCrossShown = false;
            } else if (!aiming && visible) {
                const Vector2 at = ui::WorldToScreen(aim.point, camera.Get());
                hipCross = hipCrossShown ? Vector2Lerp(hipCross, at, 1.0f - std::exp(-25.0f * realDt)) : at;
                hipCrossShown = true;
                DrawCrosshair(hipCross, player.Accuracy(), aim.enemy >= 0);
            }
        } else hipCrossShown = false;

        // HUD
        const Strings& t = Tr();
        if (testInfo) {
            DrawRectangle(10, 10, 900, 236, Fade(BLACK, 0.45f));
            for (int i = 0; i < HELP_LINES; ++i) icons::Draw(t.help[i], 20, 18 + i * 20, 16, RAYWHITE);
            const int pad = input.ActiveGamepad();
            DrawText(pad >= 0 ? TextFormat(t.padFmt, GetGamepadName(pad)) : t.padNone, 20, 184, 16, pad >= 0 ? GREEN : LIGHTGRAY);
            DrawText(TextFormat("%s   %.2f m/s", player.DebugState().c_str(), player.Speed()), 20, 208, 16, YELLOW);
            DrawText(TextFormat(t.pressureFmt, pool.Pressure(), pool.PressureForced() ? "*" : ""), 480, 208, 16, ORANGE);
            DrawFPS(ui::Width() - 90, 10);
        }

        DrawHpBar(20, ui::Height() - 62, 260, 16, player.Hp() / player.maxHp,
                  player.IsAlive() ? TextFormat(t.hpFmt, std::ceil(player.Hp() * Player::HP_SHOWN - 0.01f), player.maxHp * Player::HP_SHOWN, wins) : t.defeatedRespawn);
        DrawMedkits(player, std::max(0, (int)std::lround(game.medkitMax)), 20, ui::Height() - 112);
        DrawHealing(player);
        DrawShock(player);
        if (skills.Points() > 0) icons::Draw(TextFormat(t.skillsToastFmt, skills.Points()), 20, ui::Height() - 144, 18, ACCENT_COLOR);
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
        if (!wheel.IsOpen()) DrawAmmo(player);
        if (player.HasGun())
            DrawText(TextFormat(t.gunFmt, player.CurrentWeapon()->Name(), player.IsTwoHanded() ? t.twoHands : t.oneHand, player.Accuracy()),
                     290, sy - 28, 16, RAYWHITE);
        else if (player.CurrentWeapon())
            DrawText(TextFormat("%s, %s", TextFormat(t.weaponFmt, player.CurrentWeapon()->Name()), player.IsTwoHanded() ? t.twoHands : t.oneHand), 290, sy - 28, 16, RAYWHITE);
        // skupienie manekina: cel locka, a bez locka najbliższy
        const int shown = target >= 0 ? target : pool.Nearest(player.Position());
        if (testInfo && shown >= 0)
            DrawText(TextFormat(t.focusFmt, (int)pool[shown].Focus(), (int)(pool[shown].BlockBreakChance() * 100.0f + 0.5f)),
                     20, sy + 14, 16, Color{60, 190, 255, 255});
        wheel.Draw(&player);
        if (languageToast > 0.0f) {
            const char* msg = TextFormat(t.languageToastFmt, t.languageName);
            DrawText(msg, ui::Width() / 2 - MeasureText(msg, 30) / 2, ui::Height() / 3, 30, Fade(ACCENT_COLOR, std::fmin(1.0f, languageToast)));
        }
        if (musicToast > 0.0f) {
            const char* msg = musicMuted ? t.musicOff : TextFormat(t.musicFmt, music::Title().c_str());
            DrawText(msg, ui::Width() - MeasureText(msg, 20) - 20, ui::Height() - 40, 20, Fade(ACCENT_COLOR, std::fmin(1.0f, musicToast)));
        }
        if (menuToast > 0.0f && !testInfo)
            icons::Draw(t.menuToast, 20, 20, 20, Fade(RAYWHITE, std::fmin(1.0f, menuToast)));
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
        if (portalFlash > 0.0f) DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(Color{190, 120, 255, 255}, std::fmin(1.0f, portalFlash / 0.6f)));
        if (parryFlash > 0.0f) DrawRectangle(0, 0, ui::Width(), ui::Height(), Fade(WHITE, parryFlash / 0.15f * 0.35f));
        ui::End();
        EndDrawing();
    }

    // Postać wraca do stanu sprzed rozgrywki (ekran wyboru albo reset): bez umiejętności i z mieczem
    combatLog.SetEnabled(false, player);
    base.Restore(player);
    player.SetLock(false, {0.0f, 0.0f, 0.0f});
    player.Respawn({0.0f, 0.0f, 0.0f}, 0.0f);
    player.SetWeapon(startWeapon);
    player.TakeSoundEvents();
    return result;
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
    Game g;
    g.soundsPath = FindEditable("assets/dzwieki/dzwieki.ini");
    audio::Load(g.soundsPath);
    // Muzyka: listy utworów i głośność w assets/muzyka/muzyka.ini
    g.musicPath = FindEditable("assets/muzyka/muzyka.ini");
    music::Load(g.musicPath);
    music::Play("menu");

    // Obrazki przycisków pada, potrzebne już na pierwszym ekranie
    g.iconsPath = FindEditable("assets/przyciski/przyciski.ini");
    icons::Load(g.iconsPath);

    // Wybór języka przed startem gry
    LoadLanguageSetting();
    if (!RunLanguageMenu()) {
        icons::Unload();
        music::Shutdown();
        audio::Shutdown();
        CloseWindow();
        return 0;
    }

    DrawLoadingScreen();

    if (!g.toon.Load()) TraceLog(LOG_ERROR, "Nie udalo sie skompilowac shadera");

    // Broń jest wspólna dla wszystkich postaci (assets/bronie), więc każdej można dać dowolną.
    g.weaponsPath = FindEditable("assets/bronie/bronie.ini");
    if (!g.weapons.Load(g.weaponsPath, g.toon.Get())) TraceLog(LOG_ERROR, "Brak broni: %s", g.weaponsPath.c_str());
    g.wheel.Build(g.weapons, g.toon);

    // Fizyka bandany, włosów itp. (kości fiz_*, SpringBones.hpp), działa też na ekranie wyboru postaci
    g.physicsPath = FindEditable("assets/fizyka.ini");
    SpringBones::LoadSettings(g.physicsPath);

    // Gracz: bohater (cebula w opasce i okularach) albo bohaterka, oboje startują z mieczem.
    // Bez pliku bohaterki jej miejsce zajmuje poprzednia cebula (cebula.glb).
    // Kolejne pliki to wyglądy do wyboru na tym samym ekranie: świąteczny (u bohaterki dwa: długa i krótka sukienka), strój budowlańca, dwa górnicze (galowy i roboczy), strój Czarnych Górali, mundur harcerski ZHR, strażak OSP współczesny i z czasów Stara 25, dwa stroje galowe (garnitur i bez marynarki, suknia czarna i czerwona, u bohaterki także krótsze).
    HeroRoster heroes;
    const HeroRoster::Files heroFiles = {{
        {FindAsset("assets/cebula_gracz.glb"), FindAsset("assets/cebula_gracz_swieta.glb"),
         FindAsset("assets/cebula_gracz_budowlaniec.glb"), FindAsset("assets/cebula_gracz_gornik_galowy.glb"),
         FindAsset("assets/cebula_gracz_gornik.glb"), FindAsset("assets/cebula_gracz_goral.glb"),
         FindAsset("assets/cebula_gracz_harcerz.glb"), FindAsset("assets/cebula_gracz_strazak.glb"), FindAsset("assets/cebula_gracz_strazak_prl.glb"), FindAsset("assets/cebula_gracz_garnitur.glb"), FindAsset("assets/cebula_gracz_bez_marynarki.glb"), "", "", ""},
        {FindAsset("assets/cebula_bohaterka.glb"), FindAsset("assets/cebula_bohaterka_swieta.glb"),
         FindAsset("assets/cebula_bohaterka_swieta_krotka.glb"), FindAsset("assets/cebula_bohaterka_budowlaniec.glb"),
         FindAsset("assets/cebula_bohaterka_gornik_galowy.glb"), FindAsset("assets/cebula_bohaterka_gornik.glb"),
         FindAsset("assets/cebula_bohaterka_goralka.glb"), FindAsset("assets/cebula_bohaterka_harcerka.glb"),
         FindAsset("assets/cebula_bohaterka_strazaczka.glb"), FindAsset("assets/cebula_bohaterka_strazaczka_prl.glb"), FindAsset("assets/cebula_bohaterka_suknia_czarna.glb"), FindAsset("assets/cebula_bohaterka_suknia_czerwona.glb"),
         FindAsset("assets/cebula_bohaterka_suknia_czarna_krotka.glb"), FindAsset("assets/cebula_bohaterka_suknia_czerwona_krotka.glb")},
    }};
    if (!heroes.Load(heroFiles,
                     FindAsset("assets/cebula.glb"), g.weapons.Find("miecz"), g.toon.Get()))
        TraceLog(LOG_ERROR, "Brak modeli postaci gracza");

    // Mapy z Blendera (assets/mapy) i zielona arena
    g.mapsIni = FindEditable("assets/mapy/mapy.ini");
    g.mapsDir = g.mapsIni.substr(0, g.mapsIni.find_last_of("/\\") + 1);
    MapList maps;
    maps.Load(g.mapsIni);
    g.iniMap = GameMap::Selected(g.mapsIni);
    std::string mapChoice = LoadMapChoice(g.iniMap);

    // Arena w menu to osobna pozycja z mapy.ini: "<mapa>/arena". Wczytuje się mapa, a gra zaczyna od głównego bossa
    const std::string arenaSuffix = "/arena";

    // Ekran wyboru postaci -> mapa -> rozgrywka -> i tak w kółko, aż gracz wyjdzie z gry
    for (;;) {
        const HeroChoice hero = RunCharacterMenu(heroes, g.toon);
        if (hero.hero < 0) break;
        const MapMenuResult picked = RunMapMenu(maps, mapChoice);
        if (picked == MapMenuResult::Quit) break;
        if (picked == MapMenuResult::Back) continue;
        SaveMapChoice(mapChoice, g.iniMap);
        const bool firstTime = !g.arenaLoaded;
        const bool bossArena = mapChoice.size() > arenaSuffix.size() && mapChoice.compare(mapChoice.size() - arenaSuffix.size(), arenaSuffix.size(), arenaSuffix) == 0;
        const std::string map = bossArena ? mapChoice.substr(0, mapChoice.size() - arenaSuffix.size()) : mapChoice;
        if (firstTime || map != g.mapName) DrawLoadingScreen();
        if (firstTime) LoadArena(g);
        if (map != g.mapName) LoadMap(g, map);
        MenuResult result;
        do result = Play(g, heroes.Get(hero), HeroRoster::Voice(hero.hero), bossArena);
        while (result == MenuResult::Restart);
        if (result == MenuResult::Quit) break;
        if (g.mapName != map) mapChoice = g.mapName;  // F5 mogło ją zmienić
        music::Play("menu");
    }

    if (g.arenaLoaded) {
        g.pool.Unload();
        g.bottles.Unload();
        g.bricks.Unload();
        g.medkits.Unload();
        g.map.Unload();
        g.arena.Unload();
        g.world.Unload();
    }
    maps.Unload();
    heroes.Unload();
    g.wheel.Unload();
    g.weapons.Unload();
    g.toon.Unload();
    icons::Unload();
    display::Shutdown();
    music::Shutdown();
    audio::Shutdown();
    CloseWindow();
    return 0;
}
