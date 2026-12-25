#include "ButtonIcons.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace icons {

namespace {

constexpr const char* NAMES[] = {"cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "l3", "r3",
                                 "ls", "rs", "dpad", "dpad_up", "dpad_down", "dpad_h", "options", "share"};
constexpr int COUNT = sizeof(NAMES) / sizeof(NAMES[0]);
constexpr const char* FOLDERS[] = {"ps/", "xbox/"};
constexpr float ICON_SCALE = 1.7f;  // obrazek ma margines, więc jest wyższy od napisu
constexpr float ICON_WIDTH = 1.4f;  // miejsce w wierszu, razy wielkość napisu

enum Set { PlayStation, Xbox };

Texture2D g_textures[2][COUNT] = {};
int g_forced = -1;  // przyciski.ini: -1 = według pada

std::string Lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

// Pady Sony przedstawiają się różnie, w Windows często samym "Wireless Controller". Przeglądarka podaje
// numer producenta (054c = Sony). Reszta padów ma zwykle litery ABXY.
Set SetForPad(const char* padName)
{
    const std::string name = Lower(padName ? padName : "");
    if (name.empty()) return PlayStation;
    if (name.find("xbox") != std::string::npos || name.find("x-box") != std::string::npos) return Xbox;
    for (const char* sony : {"sony", "playstation", "dualsense", "dualshock", "wireless controller", "054c", "ps3", "ps4", "ps5"})
        if (name.find(sony) != std::string::npos) return PlayStation;
    return Xbox;
}

Set CurrentSet()
{
    if (g_forced >= 0) return (Set)g_forced;
    for (int i = 0; i < 4; ++i) if (IsGamepadAvailable(i)) return SetForPad(GetGamepadName(i));
    return PlayStation;
}

int Find(const char* name, size_t length)
{
    for (int i = 0; i < COUNT; ++i)
        if (std::strlen(NAMES[i]) == length && std::strncmp(NAMES[i], name, length) == 0) return i;
    return -1;
}

// Options i Share na padzie PlayStation to same podłużne przyciski, więc obok obrazka stoi nazwa
const char* Label(Set set, int icon)
{
    const std::string name = NAMES[icon];
    if (set != PlayStation) return nullptr;
    return name == "options" ? "Options" : name == "share" ? "Share" : nullptr;
}

// Dzieli tekst na kawałki: text(napis) i icon(numer). Nieznana nazwa w klamrach zostaje zwykłym napisem
template <class OnText, class OnIcon>
void Split(const char* text, OnText onText, OnIcon onIcon)
{
    std::string plain;
    for (const char* p = text; *p;) {
        const char* end = *p == '{' ? std::strchr(p, '}') : nullptr;
        const int icon = end ? Find(p + 1, (size_t)(end - p - 1)) : -1;
        if (icon < 0) { plain += *p++; continue; }
        if (!plain.empty()) onText(plain.c_str());
        plain.clear();
        onIcon(icon);
        p = end + 1;
    }
    if (!plain.empty()) onText(plain.c_str());
}

int IconAdvance(int size) { return (int)((float)size * ICON_WIDTH); }

// Odstęp między literami, tak jak w DrawText. Bez niego napis za obrazkiem byłby przyklejony
int TextAdvance(const char* s, int size) { return MeasureText(s, size) + std::max(size / 10, 1); }

} // namespace

void Load(const std::string& iniPath)
{
    Unload();
    const std::string dir = iniPath.substr(0, iniPath.find_last_of("/\\") + 1);
    for (int set = 0; set < 2; ++set) {
        for (int i = 0; i < COUNT; ++i) {
            const std::string file = dir + FOLDERS[set] + NAMES[i] + ".png";
            Texture2D& t = g_textures[set][i];
            if (FileExists(file.c_str())) t = LoadTexture(file.c_str());
            if (t.id == 0) { TraceLog(LOG_WARNING, "Brak obrazka przycisku: %s", file.c_str()); continue; }
            GenTextureMipmaps(&t);  // obrazki są rysowane kilka razy mniejsze
            SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        }
    }

    g_forced = -1;
    if (!FileExists(iniPath.c_str())) return;
    char* raw = LoadFileText(iniPath.c_str());
    if (raw == nullptr) return;
    const std::string ini = Lower(raw);
    UnloadFileText(raw);
    for (size_t at = 0; at < ini.size();) {
        const size_t end = std::min(ini.find('\n', at), ini.size());
        std::string line = ini.substr(at, end - at);
        at = end + 1;
        line = line.substr(0, line.find_first_of("#;"));
        const size_t eq = line.find('=');
        if (eq == std::string::npos || line.find("zestaw") > eq) continue;
        if (line.find("ps", eq) != std::string::npos) g_forced = PlayStation;
        if (line.find("xbox", eq) != std::string::npos) g_forced = Xbox;
    }
}

void Unload()
{
    for (auto& set : g_textures) {
        for (Texture2D& t : set) {
            if (t.id != 0) UnloadTexture(t);
            t = {};
        }
    }
}

int Measure(const char* text, int size)
{
    const Set set = CurrentSet();
    int width = 0;
    Split(text, [&](const char* s) { width += TextAdvance(s, size); },
          [&](int icon) {
              width += IconAdvance(size);
              if (const char* label = Label(set, icon)) width += TextAdvance(label, size);
          });
    return width;
}

void Draw(const char* text, int x, int y, int size, Color color)
{
    const Set set = CurrentSet();
    const bool shadow = color.r == 0 && color.g == 0 && color.b == 0;
    const Color tint = shadow ? color : Color{255, 255, 255, color.a};
    Split(text,
        [&](const char* s) {
            DrawText(s, x, y, size, color);
            x += TextAdvance(s, size);
        },
        [&](int icon) {
            const Texture2D& t = g_textures[set][icon];
            const float side = (float)size * ICON_SCALE;
            const int advance = IconAdvance(size);
            const Vector2 mid = {(float)x + (float)advance * 0.5f, (float)y + (float)size * 0.5f};
            if (t.id != 0)
                DrawTexturePro(t, {0.0f, 0.0f, (float)t.width, (float)t.height},
                               {mid.x - side * 0.5f, mid.y - side * 0.5f, side, side}, {0.0f, 0.0f}, 0.0f, tint);
            else DrawText("?", x, y, size, color);
            x += advance;
            if (const char* label = Label(set, icon)) {
                DrawText(label, x, y, size, color);
                x += TextAdvance(label, size);
            }
        });
}

} // namespace icons
