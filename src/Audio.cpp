#include "Audio.hpp"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <vector>

namespace {
constexpr int VOICES = 3;  // tyle razy naraz może grać jeden plik (np. zamachy gracza i dwóch przeciwników)

struct Clip {
    Sound voices[VOICES]{};  // [0] ma dane, pozostałe to aliasy
    int next = 0;
};

struct Event {
    std::vector<std::string> files;
    float volume = 1.0f;    // glosnosc
    float pitch = 1.0f;     // wysokosc: 0.8 = niżej i wolniej, 1.2 = wyżej i szybciej
    float pitchVar = 0.0f;  // zmiennosc: losowa zmiana wysokości, 0.05 = +-5%
    float chance = 100.0f;  // szansa, %
    float gap = 0.0f;       // odstep: s, w których to samo zdarzenie nie zagra drugi raz
    std::string group = "efekty";
    int lastFile = -1;
    double lastTime = -1000.0;
};

bool g_ready = false;
std::map<std::string, std::unique_ptr<Clip>> g_clips;  // nazwa pliku -> dźwięk (nullptr = nie wczytał się)
std::map<std::string, Event> g_events;
std::map<std::string, float> g_volumes;  // sekcja [glosnosc]: calosc, efekty, glosy, menu, zasieg
Vector3 g_listener{0, 0, 0};
Vector3 g_right{1, 0, 0};

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool ParseNumber(std::string val, float& out)
{
    for (char& c : val) if (c == ',') c = '.';  // pozwól na przecinek dziesiętny
    char* end = nullptr;
    const float v = std::strtof(val.c_str(), &end);
    if (end == val.c_str() || v < 0.0f) return false;
    out = v;
    return true;
}

float GroupVolume(const std::string& name, float fallback = 1.0f)
{
    const auto it = g_volumes.find(name);
    return it == g_volumes.end() ? fallback : it->second;
}

void LoadClip(const std::string& dir, const std::string& file)
{
    if (g_clips.count(file) && g_clips[file]) return;
    const std::string path = dir + "/" + file;
    auto clip = std::make_unique<Clip>();
    if (FileExists(path.c_str())) clip->voices[0] = LoadSound(path.c_str());
    if (!IsSoundValid(clip->voices[0])) {
        TraceLog(LOG_WARNING, "DZWIEKI: nie wczytano %s", path.c_str());
        g_clips[file] = nullptr;
        return;
    }
    for (int i = 1; i < VOICES; ++i) clip->voices[i] = LoadSoundAlias(clip->voices[0]);
    g_clips[file] = std::move(clip);
}

void Start(const std::string& id, float volume, float pan)
{
    if (!g_ready) return;
    const auto it = g_events.find(id);
    if (it == g_events.end() || it->second.files.empty()) return;
    Event& e = it->second;

    const double now = GetTime();
    if (now - e.lastTime < e.gap) return;
    if ((float)GetRandomValue(0, 9999) / 100.0f >= e.chance) return;
    volume *= e.volume * GroupVolume(e.group);
    if (volume <= 0.001f) return;

    // losowy plik, ale nie ten sam dwa razy z rzędu
    const int n = (int)e.files.size();
    int pick = GetRandomValue(0, n - 1);
    if (n > 1 && pick == e.lastFile) pick = (pick + GetRandomValue(1, n - 1)) % n;
    e.lastFile = pick;
    Clip* clip = g_clips[e.files[pick]].get();
    if (!clip) return;
    e.lastTime = now;

    Sound& s = clip->voices[clip->next];
    clip->next = (clip->next + 1) % VOICES;
    SetSoundVolume(s, std::fmin(volume, 1.0f));
    SetSoundPitch(s, std::fmax(0.1f, e.pitch * (1.0f + e.pitchVar * (float)GetRandomValue(-1000, 1000) / 1000.0f)));
    SetSoundPan(s, pan);
    PlaySound(s);
}
} // namespace

namespace audio {

void Init()
{
    InitAudioDevice();
    g_ready = IsAudioDeviceReady();
    if (!g_ready) TraceLog(LOG_WARNING, "DZWIEKI: brak urzadzenia audio, gra bez dzwieku");
}

void Shutdown()
{
    for (auto& c : g_clips) {
        if (!c.second) continue;
        for (int i = 1; i < VOICES; ++i) UnloadSoundAlias(c.second->voices[i]);
        UnloadSound(c.second->voices[0]);
    }
    g_clips.clear();
    g_events.clear();
    if (g_ready) CloseAudioDevice();
    g_ready = false;
}

bool Load(const std::string& iniPath)
{
    std::ifstream f(iniPath);
    if (!f) {
        TraceLog(LOG_WARNING, "DZWIEKI: brak pliku %s", iniPath.c_str());
        return false;
    }
    g_events.clear();
    g_volumes.clear();
    std::string line, section;
    for (int lineNo = 1; std::getline(f, line); ++lineNo) {
        const size_t hash = line.find_first_of("#;");
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = Trim(line.substr(1, line.size() - 2));
            if (section != "glosnosc") g_events[section];
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos || section.empty()) continue;
        const std::string key = Trim(line.substr(0, eq)), val = Trim(line.substr(eq + 1));

        float number = 0.0f;
        const bool isNumber = ParseNumber(val, number);
        if (section == "glosnosc") {
            if (isNumber) g_volumes[key] = number;
            else TraceLog(LOG_WARNING, "DZWIEKI: linia %d: zla wartosc '%s'", lineNo, val.c_str());
            continue;
        }
        Event& e = g_events[section];
        if (key == "pliki") {
            std::stringstream list(val);
            for (std::string file; std::getline(list, file, ',');)
                if (!(file = Trim(file)).empty()) e.files.push_back(file);
            continue;
        }
        if (key == "grupa") { e.group = val; continue; }
        float* target = key == "glosnosc" ? &e.volume : key == "wysokosc" ? &e.pitch : key == "zmiennosc" ? &e.pitchVar
                      : key == "szansa" ? &e.chance : key == "odstep" ? &e.gap : nullptr;
        if (target && isNumber) *target = number;
        else TraceLog(LOG_WARNING, "DZWIEKI: linia %d: zly wpis '%s = %s'", lineNo, key.c_str(), val.c_str());
    }

    if (g_ready) {
        const std::string dir = GetDirectoryPath(iniPath.c_str());
        for (const auto& e : g_events)
            for (const std::string& file : e.second.files) LoadClip(dir, file);
        SetMasterVolume(std::fmin(GroupVolume("calosc"), 1.0f));
    }
    TraceLog(LOG_INFO, "DZWIEKI: %d zdarzen, %d plikow", (int)g_events.size(), (int)g_clips.size());
    return true;
}

bool Has(const std::string& id) { return g_events.count(id) > 0; }

void Play(const std::string& id, float volume) { Start(id, volume, 0.0f); }

void PlayAt(const std::string& id, Vector3 position, float volume)
{
    const Vector3 to = {position.x - g_listener.x, 0.0f, position.z - g_listener.z};
    const float d = Vector3Length(to);
    const float range = std::fmax(GroupVolume("zasieg", 18.0f), 0.1f);
    const float fade = Clamp(1.0f - d / range, 0.0f, 1.0f);
    // przy samym graczu dźwięk jest pośrodku, dalej przesuwa się na bok (najwyżej w 70%)
    const float pan = d > 0.01f ? Vector3DotProduct(to, g_right) / d * std::fmin(d / 4.0f, 1.0f) * 0.7f : 0.0f;
    Start(id, volume * fade * fade, pan);
}

void SetListener(Vector3 position, Vector3 right)
{
    g_listener = position;
    g_right = right;
}

} // namespace audio
