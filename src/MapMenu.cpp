#include "MapMenu.hpp"

#include "Audio.hpp"
#include "Lang.hpp"
#include "MenuUi.hpp"
#include "Music.hpp"
#include "Platform.hpp"
#include "SettingsMenu.hpp"
#include "Ui.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// Przeglądarka: wybór w localStorage (tak jak postać, patrz CharacterMenu.cpp)
EM_JS(void, StoreMapText, (const char* text), {
    try {
        localStorage.setItem('OnionSlasher.map', UTF8ToString(text));
    } catch (e) {
    }
});

EM_JS(void, ReadMapText, (char* out, int size), {
    let text = "";
    try {
        text = localStorage.getItem('OnionSlasher.map') || "";
    } catch (e) {
    }
    stringToUTF8(text, out, size);
});
#endif

namespace {

constexpr int VISIBLE = 3;  // tyle kart mieści się obok siebie, przy większej liczbie lista się przesuwa
constexpr float CARD_W = 372.0f, PICTURE_H = 209.0f, CARD_H = PICTURE_H + 64.0f, GAP = 24.0f;

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

#if !defined(__EMSCRIPTEN__)
std::string ChoicePath() { return std::string(GetApplicationDirectory()) + "map.txt"; }
#endif

// Dwie linie: wybrana mapa i "mapa =" z mapy.ini z chwili zapisu. false = brak zapisu
bool ReadChoice(std::string& id, std::string& ini)
{
    std::string text;
#if defined(__EMSCRIPTEN__)
    char buffer[256] = {};
    ReadMapText(buffer, (int)sizeof(buffer));
    text = buffer;
#else
    if (!FileExists(ChoicePath().c_str())) return false;
    char* raw = LoadFileText(ChoicePath().c_str());
    if (raw == nullptr) return false;
    text = raw;
    UnloadFileText(raw);
#endif
    const auto value = [&text](const std::string& key, std::string& out) {
        const size_t at = text.find(key + "=");
        if (at == std::string::npos) return false;
        const size_t from = at + key.size() + 1;
        out = Trim(text.substr(from, text.find('\n', from) - from));
        return true;
    };
    return value("map", id) && value("ini", ini);
}

Rectangle BackButton() { return {16.0f, 16.0f, 150.0f, 40.0f}; }

// Karty w rzędzie na środku ekranu. Te spoza widocznego okna listy leżą daleko poza ekranem
std::vector<Rectangle> Cards(int count, int first)
{
    const int shown = std::min(count, VISIBLE);
    const float width = (float)shown * CARD_W + (float)(shown - 1) * GAP;
    const float x = ((float)ui::Width() - width) * 0.5f, y = ((float)ui::Height() - CARD_H) * 0.5f;
    std::vector<Rectangle> cards;
    for (int i = 0; i < count; ++i) {
        const bool visible = i >= first && i < first + shown;
        cards.push_back({visible ? x + (float)(i - first) * (CARD_W + GAP) : -100000.0f, y, CARD_W, CARD_H});
    }
    return cards;
}

const char* NameOf(const MapList::Entry& e)
{
    const std::string& name = CurrentLanguage() == Language::Polish ? e.polish : e.english;
    return name.empty() ? Tr().greenArena : name.c_str();
}

void DrawCard(const MapList::Entry& e, const Rectangle& r, int number, bool selected)
{
    DrawRectangleRec(r, selected ? menu::SELECTED : menu::BUTTON);
    const Rectangle picture = {r.x, r.y, r.width, PICTURE_H};
    if (e.picture.id > 0)
        DrawTexturePro(e.picture, {0.0f, 0.0f, (float)e.picture.width, (float)e.picture.height}, picture, {0.0f, 0.0f}, 0.0f, WHITE);
    else DrawRectangleRec(picture, Color{70, 84, 92, 255});
    if (!selected) DrawRectangleRec(r, Fade(menu::BACKGROUND, 0.45f));
    DrawRectangleLinesEx(r, selected ? 4.0f : 2.0f, selected ? menu::ACCENT : Fade(WHITE, 0.25f));
    DrawText(TextFormat("[%d]", number), (int)r.x + 10, (int)r.y + 8, 18, Fade(WHITE, 0.7f));
    const char* name = NameOf(e);
    int size = 30;
    while (size > 14 && (float)MeasureText(name, size) > r.width - 24.0f) --size;
    DrawText(name, (int)(r.x + (r.width - (float)MeasureText(name, size)) * 0.5f),
             (int)(r.y + PICTURE_H + (r.height - PICTURE_H - (float)size) * 0.5f), size, selected ? WHITE : LIGHTGRAY);
}

} // namespace

void MapList::Load(const std::string& iniPath)
{
    Unload();
    const std::string dir = iniPath.substr(0, iniPath.find_last_of("/\\") + 1);
    const auto isMap = [&](const std::string& id) { return FileExists((dir + id + "/uklad.mapa").c_str()); };

    // najpierw te z [nazwy], w kolejności z pliku
    std::ifstream f(iniPath);
    std::string line;
    bool names = false;
    while (std::getline(f, line)) {
        line = Trim(line.substr(0, line.find_first_of("#;")));
        if (!line.empty() && line[0] == '[') { names = line == "[nazwy]"; continue; }
        const size_t eq = line.find('=');
        if (!names || eq == std::string::npos) continue;
        Entry e;
        e.id = Trim(line.substr(0, eq));
        if (e.id.empty() || Find(e.id) >= 0 || !isMap(e.id)) continue;
        const std::string value = line.substr(eq + 1);
        const size_t bar = value.find('|');
        e.polish = Trim(value.substr(0, bar));
        if (e.polish.empty()) e.polish = e.id;
        e.english = bar == std::string::npos ? "" : Trim(value.substr(bar + 1));
        if (e.english.empty()) e.english = e.polish;
        entries_.push_back(e);
    }
    // potem pozostałe foldery z mapami, pod nazwą folderu
    std::vector<std::string> rest;
    const FilePathList files = LoadDirectoryFiles(dir.c_str());
    for (unsigned int i = 0; i < files.count; ++i) {
        const std::string id = GetFileName(files.paths[i]);
        if (isMap(id) && Find(id) < 0) rest.push_back(id);
    }
    UnloadDirectoryFiles(files);
    std::sort(rest.begin(), rest.end());
    for (const std::string& id : rest) {
        Entry e;
        e.id = id;
        e.polish = id;
        std::replace(e.polish.begin(), e.polish.end(), '_', ' ');
        e.english = e.polish;
        entries_.push_back(e);
    }
    entries_.push_back({});  // zielona arena

    for (Entry& e : entries_) {
        const std::string file = dir + (e.id.empty() ? "zielona_arena.png" : e.id + "/podglad.png");
        if (!FileExists(file.c_str())) continue;
        e.picture = LoadTexture(file.c_str());
        GenTextureMipmaps(&e.picture);
        SetTextureFilter(e.picture, TEXTURE_FILTER_TRILINEAR);
    }
}

void MapList::Unload()
{
    for (Entry& e : entries_) if (e.picture.id > 0) UnloadTexture(e.picture);
    entries_.clear();
}

int MapList::Find(const std::string& id) const
{
    for (int i = 0; i < (int)entries_.size(); ++i) if (entries_[i].id == id) return i;
    return -1;
}

std::string LoadMapChoice(const std::string& iniChoice)
{
    std::string id, ini;
    return ReadChoice(id, ini) && ini == iniChoice ? id : iniChoice;
}

void SaveMapChoice(const std::string& id, const std::string& iniChoice)
{
    std::string text = "map=" + id + "\nini=" + iniChoice + "\n";
#if defined(__EMSCRIPTEN__)
    StoreMapText(text.c_str());
#else
    SaveFileText(ChoicePath().c_str(), text.data());
#endif
}

MapMenuResult RunMapMenu(const MapList& maps, std::string& choice)
{
    const std::vector<MapList::Entry>& all = maps.All();
    const int count = (int)all.size();
    int selected = std::max(maps.Find(choice), 0), first = 0;
    bool confirmed = false, back = false;
    platform::UnlockCursor();

    while (!confirmed && !back) {
        if (!platform::NextFrame()) return MapMenuResult::Quit;
        music::Update(std::fmin(GetFrameTime(), 0.1f));
        if (menu::SettingsRequested()) {
            if (RunSettingsMenu(false) == MenuResult::Quit) return MapMenuResult::Quit;
            continue;
        }
        first = std::clamp(first, std::max(selected - VISIBLE + 1, 0), selected);
        std::vector<Rectangle> cards = Cards(count, first);
        const bool onBack = CheckCollisionPointRec(ui::Mouse(), BackButton());
        // Esc otwiera ustawienia, jak na poprzednim ekranie; do postaci wraca Backspace, Kółko albo przycisk
        back = IsKeyPressed(KEY_BACKSPACE) || (menu::ReadKeys().back && !IsKeyPressed(KEY_ESCAPE)) ||
               (onBack && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
        if (back) audio::Play("menu_wybor");
        else confirmed = menu::UpdateSelection(selected, cards.data(), count, false);
        first = std::clamp(first, std::max(selected - VISIBLE + 1, 0), selected);
        cards = Cards(count, first);

        const Strings& t = Tr();
        BeginDrawing();
        ClearBackground(menu::BACKGROUND);
        ui::Begin();
        for (int i = first; i < std::min(count, first + VISIBLE); ++i) DrawCard(all[i], cards[i], i + 1, i == selected);
        const Rectangle& row = cards[first];
        const int arrowY = (int)(row.y + PICTURE_H * 0.5f) - 20;
        if (first > 0) DrawText("<", (int)row.x - 32, arrowY, 40, menu::ACCENT);
        if (first + VISIBLE < count) DrawText(">", (int)(row.x + VISIBLE * (CARD_W + GAP)) - 12, arrowY, 40, menu::ACCENT);
        menu::DrawCentered(t.chooseMap, (int)row.y - 72, 36, menu::ACCENT);
        menu::DrawCentered(t.mapHint, (int)(row.y + row.height) + 32, 20, GRAY);
        DrawRectangleRec(BackButton(), menu::BUTTON);
        DrawRectangleLinesEx(BackButton(), 2.0f, onBack ? menu::ACCENT : Fade(WHITE, 0.25f));
        DrawText(t.back, (int)(BackButton().x + (BackButton().width - (float)MeasureText(t.back, 20)) * 0.5f), 26, 20, onBack ? WHITE : LIGHTGRAY);
        menu::DrawSettingsButton();
        ui::End();
        EndDrawing();
    }
    if (back) return MapMenuResult::Back;
    choice = all[selected].id;
    return MapMenuResult::Chosen;
}
