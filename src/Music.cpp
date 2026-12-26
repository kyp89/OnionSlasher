#include "Music.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace {
constexpr int BUFFER_FRAMES = 16384;  // ok. 0.4 s na połowę bufora: krótkie przycięcie gry nie rwie muzyki

struct List {
    std::vector<std::string> files;
    bool shuffle = true;    // kolejnosc = losowo / po_kolei
    float volume = 1.0f;    // glosnosc
};

std::map<std::string, List> g_lists;
std::string g_dir;
float g_volume = 0.5f;   // [glosnosc] muzyka
float g_fadeTime = 0.8f; // [glosnosc] przejscie, s
bool g_muted = false;

std::string g_list;          // lista, która ma grać
std::vector<std::string> g_queue;  // kolejne utwory z listy
Music g_music{};
bool g_open = false;
std::string g_file, g_title;
float g_fade = 1.0f;         // 1 = pełna głośność, 0 = cisza
bool g_leaving = false;      // ściszanie przed następnym utworem

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool ParseNumber(std::string val, float& out)
{
    std::replace(val.begin(), val.end(), ',', '.');  // pozwól na przecinek dziesiętny
    char* end = nullptr;
    const float v = std::strtof(val.c_str(), &end);
    if (end == val.c_str() || v < 0.0f) return false;
    out = v;
    return true;
}

void Close()
{
    if (g_open) UnloadMusicStream(g_music);
    g_open = false;
    g_leaving = false;
    g_file.clear();
    g_title.clear();
}

void ApplyVolume()
{
    if (!g_open) return;
    const auto it = g_lists.find(g_list);
    const float list = it == g_lists.end() ? 1.0f : it->second.volume;
    SetMusicVolume(g_music, g_muted ? 0.0f : std::fmin(g_volume * list * g_fade, 1.0f));
}

bool Open(const std::string& file)
{
    const std::string path = g_dir + "/" + file;
    if (FileExists(path.c_str())) {
        SetAudioStreamBufferSizeDefault(BUFFER_FRAMES);
        g_music = LoadMusicStream(path.c_str());
        SetAudioStreamBufferSizeDefault(0);
        g_open = IsMusicValid(g_music);
    }
    if (!g_open) {
        TraceLog(LOG_WARNING, "MUZYKA: nie wczytano %s", path.c_str());
        return false;
    }
    g_music.looping = false;  // po utworze gra następny z listy
    g_file = file;
    g_title = GetFileNameWithoutExt(file.c_str());
    std::replace(g_title.begin(), g_title.end(), '_', ' ');
    g_fade = 1.0f;
    ApplyVolume();
    PlayMusicStream(g_music);
    TraceLog(LOG_INFO, "MUZYKA: %s", g_title.c_str());
    return true;
}

// Następny utwór z listy. Po przejściu całej listy: nowa kolejność, ale nie ten sam utwór dwa razy z rzędu
void Advance()
{
    const std::string last = g_file;
    Close();
    const auto it = g_lists.find(g_list);
    if (it == g_lists.end()) return;
    List& list = it->second;
    // najwyżej jedno przejście przez listę, żeby same błędne pliki nie zapętliły gry
    for (size_t tries = list.files.size(); tries > 0; --tries) {
        if (g_queue.empty()) {
            g_queue = list.files;
            if (list.shuffle)
                for (int i = (int)g_queue.size() - 1; i > 0; --i) std::swap(g_queue[i], g_queue[GetRandomValue(0, i)]);
            if (g_queue.size() > 1 && g_queue.front() == last) std::swap(g_queue.front(), g_queue.back());
        }
        const std::string file = g_queue.front();
        g_queue.erase(g_queue.begin());
        if (Open(file)) return;
    }
    list.files.clear();  // nic się nie wczytało: cisza do następnego F5
}
} // namespace

namespace music {

bool Load(const std::string& iniPath)
{
    std::ifstream f(iniPath);
    if (!f) {
        TraceLog(LOG_WARNING, "MUZYKA: brak pliku %s", iniPath.c_str());
        return false;
    }
    g_dir = GetDirectoryPath(iniPath.c_str());
    g_lists.clear();
    std::string line, section;
    for (int lineNo = 1; std::getline(f, line); ++lineNo) {
        const size_t comment = line.find_first_of("#;");
        if (comment != std::string::npos) line = line.substr(0, comment);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = Trim(line.substr(1, line.size() - 2));
            continue;
        }
        const size_t eq = line.find('=');
        const std::string key = Trim(line.substr(0, eq)), val = eq == std::string::npos ? "" : Trim(line.substr(eq + 1));
        bool ok = !section.empty() && !val.empty();
        if (ok && section == "glosnosc") {
            ok = key == "muzyka" ? ParseNumber(val, g_volume) : key == "przejscie" ? ParseNumber(val, g_fadeTime) : false;
        } else if (ok) {
            List& list = g_lists[section];
            if (key == "pliki") {
                std::stringstream names(val);
                for (std::string file; std::getline(names, file, ',');)
                    if (!(file = Trim(file)).empty()) list.files.push_back(file);
            }
            else if (key == "kolejnosc" && (val == "losowo" || val == "po_kolei")) list.shuffle = val == "losowo";
            else ok = key == "glosnosc" && ParseNumber(val, list.volume);
        }
        if (!ok) TraceLog(LOG_WARNING, "MUZYKA: linia %d: zly wpis '%s'", lineNo, line.c_str());
    }

    g_queue.clear();  // kolejność według nowej listy
    if (g_open) {
        const auto it = g_lists.find(g_list);
        const bool stays = it != g_lists.end() &&
                           std::find(it->second.files.begin(), it->second.files.end(), g_file) != it->second.files.end();
        if (!stays) g_leaving = true;
    }
    ApplyVolume();
    return true;
}

void Shutdown()
{
    Close();
    g_lists.clear();
    g_queue.clear();
    g_list.clear();
}

bool Has(const std::string& list)
{
    const auto it = g_lists.find(list);
    return it != g_lists.end() && !it->second.files.empty();
}

void Play(const std::string& list)
{
    if (list == g_list) return;
    g_list = list;
    g_queue.clear();
    if (g_open) g_leaving = true;
}

void Update(float dt)
{
    if (!IsAudioDeviceReady()) return;
    if (g_open) {
        if (g_leaving) g_fade -= dt / std::fmax(g_fadeTime, 0.01f);
        ApplyVolume();
        UpdateMusicStream(g_music);
        if (g_fade > 0.0f && IsMusicStreamPlaying(g_music)) return;
    }
    Advance();
}

void Next()
{
    if (g_open) g_leaving = true;
}

bool ToggleMuted()
{
    g_muted = !g_muted;
    ApplyVolume();
    return g_muted;
}

const std::string& Title() { return g_title; }

} // namespace music
