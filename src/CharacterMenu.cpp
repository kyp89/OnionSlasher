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

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// Przeglądarka: wybór w localStorage (tak jak język, patrz Lang.cpp). -1 = brak zapisu.
// key: jak w hero.txt ("hero", "look0", "look1")
EM_JS(int, LoadStoredChoice, (const char* key), {
    try {
        const value = parseInt(localStorage.getItem('OnionSlasher.' + UTF8ToString(key)), 10);
        return isNaN(value) ? -1 : value;
    } catch (e) {
        return -1;
    }
});

EM_JS(void, StoreChoice, (const char* key, int value), {
    try {
        localStorage.setItem('OnionSlasher.' + UTF8ToString(key), String(value));
    } catch (e) {
    }
});
#endif

namespace {

constexpr int COUNT = HeroRoster::COUNT;
constexpr int LOOKS = HeroRoster::LOOKS;

// Scena w metrach: postacie stoją obok siebie, każda na tle swojego pola
constexpr float HERO_SPACING = 2.5f;
constexpr float FIELD_WIDTH = 2.2f, FIELD_BOTTOM = -0.72f, FIELD_TOP = 2.6f;
constexpr float VIEW_HEIGHT = 4.6f;  // ile metrów w pionie widać na wysokości postaci
constexpr float VIEW_WIDTH = COUNT * HERO_SPACING + 0.4f;
constexpr float VIEW_CENTER = 1.15f;
constexpr float CAMERA_FOV = 25.0f;

#if !defined(__EMSCRIPTEN__)
constexpr const char* HERO_FILE = "hero.txt";

std::string HeroPath() { return std::string(GetApplicationDirectory()) + HERO_FILE; }
#endif

// Zapamiętany wybór: postać i ostatni wygląd każdej z nich
struct Memory {
    int hero = 0;
    int look[COUNT] = {};
};

std::string LookKey(int hero) { return "look" + std::to_string(hero); }

Memory LoadMemory()
{
    Memory m;
#if defined(__EMSCRIPTEN__)
    auto read = [](const std::string& key) { return LoadStoredChoice(key.c_str()); };
#else
    const std::string path = HeroPath();
    if (!FileExists(path.c_str())) return m;
    char* raw = LoadFileText(path.c_str());
    if (raw == nullptr) return m;
    const std::string text = raw;
    UnloadFileText(raw);
    auto read = [&text](const std::string& key) {
        const size_t at = text.find(key + "=");
        return at == std::string::npos ? -1 : std::atoi(text.c_str() + at + key.size() + 1);
    };
#endif
    const int hero = read("hero");
    if (hero >= 0 && hero < COUNT) m.hero = hero;
    for (int i = 0; i < COUNT; ++i) {
        const int look = read(LookKey(i));
        if (look >= 0 && look < LOOKS) m.look[i] = look;
    }
    return m;
}

void SaveMemory(const Memory& m)
{
#if defined(__EMSCRIPTEN__)
    StoreChoice("hero", m.hero);
    for (int i = 0; i < COUNT; ++i) StoreChoice(LookKey(i).c_str(), m.look[i]);
#else
    std::string content = "hero=" + std::to_string(m.hero) + "\n";
    for (int i = 0; i < COUNT; ++i) content += LookKey(i) + "=" + std::to_string(m.look[i]) + "\n";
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

// Strzałki zmiany wyglądu na dole pola postaci: side -1 = poprzedni, 1 = następny
Rectangle LookArrow(const Rectangle& field, int side)
{
    const float size = 36.0f, inset = 14.0f;
    const float x = side < 0 ? field.x + inset : field.x + field.width - inset - size;
    return {x, field.y + field.height - 46.0f, size, size};
}

void DrawLookArrow(const Rectangle& field, int side)
{
    const Rectangle r = LookArrow(field, side);
    const bool hover = CheckCollisionPointRec(ui::Mouse(), r);
    DrawRectangleRec(r, menu::BUTTON);
    DrawRectangleLinesEx(r, 2.0f, hover ? menu::ACCENT : Fade(WHITE, 0.25f));
    const float cx = r.x + r.width * 0.5f, cy = r.y + r.height * 0.5f, a = 9.0f * (float)side;
    // wierzchołki przeciwnie do ruchu wskazówek zegara, inaczej raylib ich nie rysuje
    const Vector2 tip = {cx + a, cy}, up = {cx - a * 0.7f, cy - 10.0f}, down = {cx - a * 0.7f, cy + 10.0f};
    const Color color = hover ? WHITE : LIGHTGRAY;
    if (side > 0) DrawTriangle(tip, up, down, color);
    else DrawTriangle(tip, down, up, color);
}

void DrawInField(const char* text, const Rectangle& r, float y, int size, Color color)
{
    DrawText(text, (int)(r.x + (r.width - (float)MeasureText(text, size)) * 0.5f), (int)y, size, color);
}

} // namespace

bool HeroRoster::Load(const Files& files, const std::string& fallback, const Weapon* weapon, Shader shader)
{
    bool all = true;
    for (int i = 0; i < COUNT; ++i) {
        placeholder_[i] = !FileExists(files[i][0].c_str());
        for (int look = 0; look < LOOKS; ++look) {
            const bool replace = look == 0 && placeholder_[i];
            const std::string& file = replace ? fallback : files[i][look];
            loaded_[i][look] = FileExists(file.c_str()) && heroes_[i][look].Load(file, weapon, shader);
            if (replace || (!loaded_[i][look] && !file.empty()))
                TraceLog(LOG_WARNING, "Brak modelu: %s%s", files[i][look].c_str(), replace ? " (uzyty zastepczy)" : "");
        }
        all = all && loaded_[i][0];
    }
    return all;
}

void HeroRoster::Unload() { UnloadExcept({-1, -1}); }

void HeroRoster::UnloadExcept(HeroChoice kept)
{
    for (int i = 0; i < COUNT; ++i) {
        for (int look = 0; look < LOOKS; ++look) {
            if ((i == kept.hero && look == kept.look) || !loaded_[i][look]) continue;
            heroes_[i][look].Unload();
            loaded_[i][look] = false;
        }
    }
}

int HeroRoster::LookCount(int hero) const
{
    return (int)std::count(loaded_[hero].begin(), loaded_[hero].end(), true);
}

int HeroRoster::NextLook(HeroChoice c, int step) const
{
    for (int i = 0; i < LOOKS; ++i) {
        c.look = (c.look + step + LOOKS) % LOOKS;
        if (HasLook(c)) break;
    }
    return c.look;
}

HeroChoice RunCharacterMenu(HeroRoster& roster, ToonShader& toon)
{
    Memory memory = LoadMemory();
    int selected = memory.hero;
    bool confirmed = false;
    platform::UnlockCursor();

    const float appearTime = roster.Get({0, 0}).appearTime;
    auto forEachLoaded = [&](auto&& fn) {
        for (int i = 0; i < COUNT; ++i)
            for (int look = 0; look < LOOKS; ++look)
                if (roster.HasLook({i, look})) fn(roster.Get({i, look}), i);
    };
    forEachLoaded([](Player& p, int i) {
        p.appearTime = 0.0f;  // tu bez wyłaniania się spod ziemi
        p.Respawn({HeroX(i), 0.0f, 0.0f}, 0.0f);
    });
    for (int i = 0; i < COUNT; ++i) if (!roster.HasLook({i, memory.look[i]})) memory.look[i] = 0;
    auto shownHero = [&](int i) -> Player& { return roster.Get({i, memory.look[i]}); };
    ThirdPersonCamera facing;  // Player::Update potrzebuje kamery tylko do kierunku ruchu
    facing.Init({0.0f, 0.0f, 0.0f}, 0.0f);

    audio::SetListener({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f});
    int swinging = -1;  // zmiana zaznaczenia albo wyglądu = próbny zamach bronią
    while (!confirmed && platform::NextFrame()) {
        const float dt = std::fmin(GetFrameTime(), 0.1f);
        music::Update(dt);
        if (menu::SettingsRequested()) {
            if (RunSettingsMenu(false) == MenuResult::Quit) break;
            continue;
        }
        const Camera3D cam = MenuCamera();
        Rectangle fields[COUNT];
        for (int i = 0; i < COUNT; ++i) fields[i] = FieldRect(i, cam);

        // Góra / dół albo strzałki w polu aktywnej postaci: wygląd. Kliknięcie strzałki nie zaczyna gry
        const int before = selected;
        int lookStep = 0;
        bool onArrow = false;
        if (roster.LookCount(selected) > 1) {
            const menu::Keys keys = menu::ReadKeys();
            lookStep = (int)keys.down - (int)keys.up;
            for (int side : {-1, 1}) {
                if (!CheckCollisionPointRec(ui::Mouse(), LookArrow(fields[selected], side))) continue;
                onArrow = true;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) lookStep = side;
            }
        }
        if (lookStep != 0) {
            memory.look[selected] = roster.NextLook({selected, memory.look[selected]}, lookStep);
            audio::Play("menu_wybor");
        } else {
            confirmed = menu::UpdateSelection(selected, fields, COUNT, false, !onArrow);
        }
        swinging = (selected != before || lookStep != 0) ? selected : -1;

        for (int i = 0; i < COUNT; ++i) {
            InputState in;
            in.attack = i == swinging;
            shownHero(i).Update(in, facing, dt);
            sounds::Character(shownHero(i), HeroRoster::Voice(i));
        }

        const Strings& t = Tr();
        toon.SetView(cam.position);
        BeginDrawing();
        ClearBackground(menu::BACKGROUND);
        ui::Begin();
        for (int i = 0; i < COUNT; ++i) DrawRectangleRec(fields[i], i == selected ? menu::SELECTED : menu::BUTTON);
        ui::End();

        BeginMode3D(cam);
        for (int i = 0; i < COUNT; ++i) shownHero(i).Draw();
        EndMode3D();

        ui::Begin();
        for (int i = 0; i < COUNT; ++i) {
            const Rectangle& r = fields[i];
            const bool sel = i == selected;
            if (!sel) DrawRectangleRec(r, Fade(menu::BACKGROUND, 0.45f));  // niewybrana postać przygaszona
            DrawRectangleLinesEx(r, sel ? 4.0f : 2.0f, sel ? menu::ACCENT : Fade(WHITE, 0.25f));
            DrawText(TextFormat("[%d]", i + 1), (int)r.x + 10, (int)r.y + 8, 18, Fade(WHITE, 0.5f));
            DrawInField(t.heroNames[i], r, r.y + r.height - 86.0f, 32, sel ? WHITE : LIGHTGRAY);
            if (roster.LookCount(i) > 1) {
                DrawInField(t.lookNames[i][memory.look[i]], r, r.y + r.height - 38.0f, 20, sel ? menu::ACCENT : LIGHTGRAY);
                if (sel) for (int side : {-1, 1}) DrawLookArrow(r, side);
            }
            if (roster.IsPlaceholder(i) && memory.look[i] == 0) DrawInField(t.heroPlaceholder, r, r.y + 34.0f, 18, menu::ACCENT);
        }
        const int top = (int)fields[0].y, bottom = (int)(fields[0].y + fields[0].height);
        menu::DrawCentered(t.chooseHero, top - 56, 36, menu::ACCENT);
        menu::DrawCentered(t.heroHint, bottom + 24, 20, GRAY);
        menu::DrawSettingsButton();
        ui::End();
        EndDrawing();
    }

    // Wybrana postać zaczyna grę na środku areny
    forEachLoaded([appearTime](Player& p, int) {
        p.Respawn({0.0f, 0.0f, 0.0f}, 0.0f);
        p.appearTime = appearTime;
        p.TakeSoundEvents();  // dźwięki z menu nie przechodzą do gry
    });
    if (!confirmed) return {-1, 0};
    memory.hero = selected;
    SaveMemory(memory);
    return {selected, memory.look[selected]};
}
