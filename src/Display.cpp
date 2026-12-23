#include "Display.hpp"

#include "Platform.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

using display::Resolution;

constexpr Resolution DEFAULT_WINDOW = {1280, 720};
constexpr Resolution COMMON[] = {
    {960, 540}, {1024, 576}, {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3200, 1800}, {3840, 2160}, // 16:9
    {960, 600}, {1152, 720}, {1280, 800}, {1440, 900}, {1680, 1050}, {1920, 1200}, {2560, 1600},                           // 16:10
    {1720, 720}, {2560, 1080}, {3440, 1440},                                                                              // 21:9
};
constexpr float ASPECT_TOLERANCE = 0.015f;

bool g_fullscreen = true;
Resolution g_world;                    // pełny ekran; {0, 0} = rozdzielczość monitora
Resolution g_window = DEFAULT_WINDOW;  // okno
RenderTexture2D g_target{};
bool g_drawingToTarget = false;

std::string FilePath() { return std::string(GetApplicationDirectory()) + "display.txt"; }

bool Smaller(const Resolution& a, const Resolution& b)
{
    return a.width != b.width ? a.width < b.width : a.height < b.height;
}

void UnloadTarget()
{
    if (g_target.id != 0) UnloadRenderTexture(g_target);
    g_target = RenderTexture2D{};
}

void ReadFile()
{
    const std::string path = FilePath();
    if (!FileExists(path.c_str())) return;
    char* text = LoadFileText(path.c_str());
    if (text == nullptr) return;
    auto size = [text](const char* key, Resolution& out) {  // "auto" i błędne wpisy zostawiają wartość domyślną
        const char* entry = std::strstr(text, key);
        Resolution r;
        if (entry && std::sscanf(entry + std::strlen(key), "%dx%d", &r.width, &r.height) == 2 &&
            r.width >= 640 && r.height >= 360 && r.width <= 16384 && r.height <= 16384) out = r;
    };
    if (const char* entry = std::strstr(text, "fullscreen=")) g_fullscreen = entry[std::strlen("fullscreen=")] != '0';
    size("resolution=", g_world);
    size("window=", g_window);
    UnloadFileText(text);
}

void WriteFile()
{
    std::string text = std::string("fullscreen=") + (g_fullscreen ? "1" : "0") + "\nresolution=";
    text += g_world.width > 0 ? TextFormat("%dx%d", g_world.width, g_world.height) : "auto";
    text += TextFormat("\nwindow=%dx%d\n", g_window.width, g_window.height);
    SaveFileText(FilePath().c_str(), text.data());
}

// Rozmiar i środek monitora, na którym jest okno
void ApplyWindowSize()
{
    const int monitor = GetCurrentMonitor();
    const Resolution screen = display::Monitor();
    const Vector2 origin = GetMonitorPosition(monitor);
    if (IsWindowMaximized()) RestoreWindow();
    const int w = std::min(g_window.width, screen.width), h = std::min(g_window.height, screen.height);
    SetWindowSize(w, h);
    // co najmniej 32 px od góry, żeby pasek tytułu został na ekranie
    SetWindowPosition((int)origin.x + (screen.width - w) / 2, (int)origin.y + std::max((screen.height - h) / 2, 32));
}

void ApplyMode()
{
    if (g_fullscreen != IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) ToggleBorderlessWindowed();
    if (!g_fullscreen) ApplyWindowSize();
}

} // namespace

namespace display {

void Init()
{
    if (platform::WEB) return;
    ReadFile();
    ApplyMode();
}

void Shutdown() { UnloadTarget(); }

bool IsFullscreen() { return g_fullscreen; }

void SetFullscreen(bool fullscreen)
{
    if (platform::WEB || fullscreen == g_fullscreen) return;
    g_fullscreen = fullscreen;
    ApplyMode();
    WriteFile();
}

Resolution Monitor()
{
    const int monitor = GetCurrentMonitor();
    return {GetMonitorWidth(monitor), GetMonitorHeight(monitor)};
}

Resolution Current()
{
    if (!g_fullscreen) return {GetScreenWidth(), GetScreenHeight()};  // okno można też rozciągnąć myszą
    const Resolution screen = Monitor();
    // Zapis z innego monitora (za duży albo inne proporcje): rozdzielczość tego monitora
    if (g_world.width <= 0 || g_world.width >= screen.width || g_world.height >= screen.height) return screen;
    const float aspect = (float)screen.width / (float)screen.height;
    const float own = (float)g_world.width / (float)g_world.height;
    return std::fabs(own / aspect - 1.0f) <= ASPECT_TOLERANCE ? g_world : screen;
}

std::vector<Resolution> Options()
{
    const Resolution screen = Monitor();
    std::vector<Resolution> list;
    const float aspect = (float)screen.width / (float)std::max(screen.height, 1);
    for (const Resolution& r : COMMON) {
        if (r.width >= screen.width || r.height >= screen.height) continue;
        const bool sameShape = std::fabs((float)r.width / (float)r.height / aspect - 1.0f) <= ASPECT_TOLERANCE;
        if (sameShape || !g_fullscreen) list.push_back(r);
    }
    if (g_fullscreen) {
        if (list.size() < 2) {  // nietypowe proporcje monitora: połowa i trzy czwarte
            list.push_back({screen.width / 2, screen.height / 2});
            list.push_back({screen.width * 3 / 4, screen.height * 3 / 4});
        }
        list.push_back(screen);
    }
    list.push_back(Current());
    std::sort(list.begin(), list.end(), Smaller);
    list.erase(std::unique(list.begin(), list.end()), list.end());
    return list;
}

void SetResolution(Resolution value)
{
    if (platform::WEB) return;
    if (g_fullscreen) {
        g_world = value == Monitor() ? Resolution{} : value;  // rozdzielczość ekranu = idzie za monitorem
    } else {
        g_window = value;
        ApplyWindowSize();
    }
    WriteFile();
}

void BeginWorld()
{
    g_drawingToTarget = false;
    if (platform::WEB || !g_fullscreen) { UnloadTarget(); return; }
    const Resolution r = Current();
    if (r == Monitor()) { UnloadTarget(); return; }
    if (g_target.texture.width != r.width || g_target.texture.height != r.height) {
        UnloadTarget();
        g_target = LoadRenderTexture(r.width, r.height);
        if (!IsRenderTextureValid(g_target)) { UnloadTarget(); return; }
        SetTextureFilter(g_target.texture, TEXTURE_FILTER_BILINEAR);
    }
    BeginTextureMode(g_target);
    g_drawingToTarget = true;
}

void EndWorld()
{
    if (!g_drawingToTarget) return;
    g_drawingToTarget = false;
    EndTextureMode();
    const Texture2D& t = g_target.texture;
    DrawTexturePro(t, {0.0f, 0.0f, (float)t.width, -(float)t.height},  // tekstury OpenGL są do góry nogami
                   {0.0f, 0.0f, (float)GetScreenWidth(), (float)GetScreenHeight()}, {0.0f, 0.0f}, 0.0f, WHITE);
}

} // namespace display
