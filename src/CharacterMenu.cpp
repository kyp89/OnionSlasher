#include "CharacterMenu.hpp"

#include "Audio.hpp"
#include "GameInput.hpp"
#include "GameSounds.hpp"
#include "Lang.hpp"
#include "MenuUi.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "SettingsMenu.hpp"
#include "ThirdPersonCamera.hpp"
#include "Ui.hpp"

#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// Przeglądarka: wybór w localStorage (tak jak język, patrz Lang.cpp). -1 = brak zapisu.
EM_JS(int, LoadStoredHero, (), {
    try {
        const value = parseInt(localStorage.getItem('OnionSlasher.hero'), 10);
        return isNaN(value) ? -1 : value;
    } catch (e) {
        return -1;
    }
});

EM_JS(void, StoreHero, (int hero), {
    try {
        localStorage.setItem('OnionSlasher.hero', String(hero));
    } catch (e) {
    }
});
#endif

namespace {

constexpr int COUNT = HeroRoster::COUNT;

// Scena w metrach: postacie stoją obok siebie, każda na tle swojego pola
constexpr float HERO_SPACING = 2.5f;
constexpr float FIELD_WIDTH = 2.2f, FIELD_BOTTOM = -0.45f, FIELD_TOP = 2.6f;
constexpr float VIEW_HEIGHT = 4.6f;  // ile metrów w pionie widać na wysokości postaci
constexpr float VIEW_WIDTH = COUNT * HERO_SPACING + 0.4f;
constexpr float VIEW_CENTER = 1.15f;
constexpr float CAMERA_FOV = 25.0f;

#if !defined(__EMSCRIPTEN__)
constexpr const char* HERO_FILE = "hero.txt";
constexpr const char* HERO_KEY = "hero=";

std::string HeroPath() { return std::string(GetApplicationDirectory()) + HERO_FILE; }
#endif

int LoadHeroChoice()
{
    int hero = -1;
#if defined(__EMSCRIPTEN__)
    hero = LoadStoredHero();
#else
    const std::string path = HeroPath();
    if (!FileExists(path.c_str())) return 0;
    char* text = LoadFileText(path.c_str());
    if (text == nullptr) return 0;
    if (const char* entry = std::strstr(text, HERO_KEY)) hero = std::atoi(entry + std::strlen(HERO_KEY));
    UnloadFileText(text);
#endif
    return (hero >= 0 && hero < COUNT) ? hero : 0;
}

void SaveHeroChoice(int hero)
{
#if defined(__EMSCRIPTEN__)
    StoreHero(hero);
#else
    std::string content = HERO_KEY + std::to_string(hero) + "\n";
    SaveFileText(HeroPath().c_str(), content.data());
#endif
}

// Kamera patrzy na postacie z przodu (w -Z), więc +X jest po prawej stronie ekranu
float HeroX(int i) { return ((float)i - (COUNT - 1) * 0.5f) * HERO_SPACING; }

// Odległość dobrana do okna: przy wąskim oknie kamera się odsuwa, żeby zmieściły się wszystkie pola
Camera3D MenuCamera()
{
    const float aspect = (float)GetScreenWidth() / (float)std::max(GetScreenHeight(), 1);
    const float height = std::fmax(VIEW_HEIGHT, VIEW_WIDTH / aspect);
    const float distance = height * 0.5f / std::tan(CAMERA_FOV * 0.5f * DEG2RAD);
    return {{0.0f, VIEW_CENTER, distance}, {0.0f, VIEW_CENTER, 0.0f}, {0.0f, 1.0f, 0.0f}, CAMERA_FOV, CAMERA_PERSPECTIVE};
}

Rectangle FieldRect(int i, const Camera3D& cam)
{
    const Vector2 a = ui::WorldToScreen({HeroX(i) - FIELD_WIDTH * 0.5f, FIELD_TOP, 0.0f}, cam);
    const Vector2 b = ui::WorldToScreen({HeroX(i) + FIELD_WIDTH * 0.5f, FIELD_BOTTOM, 0.0f}, cam);
    return {a.x, a.y, b.x - a.x, b.y - a.y};
}

void DrawInField(const char* text, const Rectangle& r, float y, int size, Color color)
{
    DrawText(text, (int)(r.x + (r.width - (float)MeasureText(text, size)) * 0.5f), (int)y, size, color);
}

} // namespace

bool HeroRoster::Load(const std::array<std::string, COUNT>& files, const std::string& fallback,
                      const Weapon* weapon, Shader shader)
{
    bool all = true;
    for (int i = 0; i < COUNT; ++i) {
        placeholder_[i] = !FileExists(files[i].c_str());
        if (placeholder_[i]) TraceLog(LOG_WARNING, "Brak modelu: %s (uzyty zastepczy)", files[i].c_str());
        const std::string& file = placeholder_[i] ? fallback : files[i];
        loaded_[i] = FileExists(file.c_str()) && heroes_[i].Load(file, weapon, shader);
        all = all && loaded_[i];
    }
    return all;
}

void HeroRoster::Unload() { UnloadExcept(-1); }

void HeroRoster::UnloadExcept(int kept)
{
    for (int i = 0; i < COUNT; ++i) {
        if (i == kept || !loaded_[i]) continue;
        heroes_[i].Unload();
        loaded_[i] = false;
    }
}

int RunCharacterMenu(HeroRoster& roster, ToonShader& toon)
{
    int selected = LoadHeroChoice();
    int chosen = -1;
    platform::UnlockCursor();

    const float appearTime = roster[0].appearTime;
    for (int i = 0; i < COUNT; ++i) {
        roster[i].appearTime = 0.0f;  // tu bez wyłaniania się spod ziemi
        roster[i].Respawn({HeroX(i), 0.0f, 0.0f}, 0.0f);
    }
    ThirdPersonCamera facing;  // Player::Update potrzebuje kamery tylko do kierunku ruchu
    facing.Init({0.0f, 0.0f, 0.0f}, 0.0f);

    audio::SetListener({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f});
    int shown = selected;  // zmiana zaznaczenia = próbny zamach bronią
    while (chosen < 0 && platform::NextFrame()) {
        const float dt = std::fmin(GetFrameTime(), 0.1f);
        music::Update(dt);
        if (menu::SettingsRequested()) {
            if (!RunSettingsMenu(false)) break;
            continue;
        }
        const Camera3D cam = MenuCamera();
        Rectangle fields[COUNT];
        for (int i = 0; i < COUNT; ++i) fields[i] = FieldRect(i, cam);

        if (menu::UpdateSelection(selected, fields, COUNT)) chosen = selected;

        for (int i = 0; i < COUNT; ++i) {
            InputState in;
            in.attack = i == selected && selected != shown;
            roster[i].Update(in, facing, dt);
            sounds::Character(roster[i], HeroRoster::Voice(i));
        }
        shown = selected;

        const Strings& t = Tr();
        toon.SetView(cam.position);
        BeginDrawing();
        ClearBackground(menu::BACKGROUND);
        ui::Begin();
        for (int i = 0; i < COUNT; ++i) DrawRectangleRec(fields[i], i == selected ? menu::SELECTED : menu::BUTTON);
        ui::End();

        BeginMode3D(cam);
        for (int i = 0; i < COUNT; ++i) roster[i].Draw();
        EndMode3D();

        ui::Begin();
        for (int i = 0; i < COUNT; ++i) {
            const Rectangle& r = fields[i];
            const bool sel = i == selected;
            if (!sel) DrawRectangleRec(r, Fade(menu::BACKGROUND, 0.45f));  // niewybrana postać przygaszona
            DrawRectangleLinesEx(r, sel ? 4.0f : 2.0f, sel ? menu::ACCENT : Fade(WHITE, 0.25f));
            DrawText(TextFormat("[%d]", i + 1), (int)r.x + 10, (int)r.y + 8, 18, Fade(WHITE, 0.5f));
            DrawInField(t.heroNames[i], r, r.y + r.height - 44.0f, 32, sel ? WHITE : LIGHTGRAY);
            if (roster.IsPlaceholder(i)) DrawInField(t.heroPlaceholder, r, r.y + 34.0f, 18, menu::ACCENT);
        }
        const int top = (int)fields[0].y, bottom = (int)(fields[0].y + fields[0].height);
        menu::DrawCentered(t.chooseHero, top - 56, 36, menu::ACCENT);
        menu::DrawCentered(t.menuHint, bottom + 24, 20, GRAY);
        menu::DrawSettingsButton();
        ui::End();
        EndDrawing();
    }

    // Wybrana postać zaczyna grę na środku areny
    for (int i = 0; i < COUNT; ++i) {
        roster[i].Respawn({0.0f, 0.0f, 0.0f}, 0.0f);
        roster[i].appearTime = appearTime;
        roster[i].TakeSoundEvents();  // dźwięki z menu nie przechodzą do gry
    }
    if (chosen >= 0) SaveHeroChoice(chosen);
    return chosen;
}
