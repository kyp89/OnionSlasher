#include "Weapons.hpp"

#include "Lang.hpp"

#include <cstdlib>
#include <fstream>

namespace {
std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

void SetValue(Weapon& w, const std::string& key, std::string val, int lineNo)
{
    if (key == "model")    { w.file = val; return; }
    if (key == "nazwa")    { w.namePl = val; return; }
    if (key == "nazwa_en") { w.nameEn = val; return; }

    struct Number { const char* key; float* value; };
    const Number numbers[] = {{"obrazenia", &w.damage}, {"szybkosc", &w.speed}, {"zasieg", &w.reach},
                              {"stamina", &w.stamina}, {"skala", &w.scale}};
    for (const Number& n : numbers) {
        if (key != n.key) continue;
        for (char& c : val) if (c == ',') c = '.';  // pozwól na przecinek dziesiętny
        char* end = nullptr;
        const float v = std::strtof(val.c_str(), &end);
        // zero w szybkości zatrzymałoby cios na zawsze, więc przyjmujemy tylko sensowne liczby
        const bool ok = end != val.c_str() && (v > 0.0f || (v == 0.0f && (n.value == &w.damage || n.value == &w.stamina)));
        if (ok) *n.value = v;
        else TraceLog(LOG_WARNING, "BRONIE: linia %d: zla wartosc '%s'", lineNo, val.c_str());
        return;
    }
    TraceLog(LOG_WARNING, "BRONIE: linia %d: nieznany klucz '%s'", lineNo, key.c_str());
}
} // namespace

const char* Weapon::Name() const
{
    return (CurrentLanguage() == Language::Polish ? namePl : nameEn).c_str();
}

bool WeaponList::Load(const std::string& iniPath, Shader shader)
{
    std::ifstream f(iniPath);
    if (!f) TraceLog(LOG_WARNING, "BRONIE: brak pliku %s", iniPath.c_str());

    std::vector<Weapon> read;
    std::string line;
    for (int lineNo = 1; std::getline(f, line); ++lineNo) {
        const size_t hash = line.find_first_of("#;");
        if (hash != std::string::npos) line = line.substr(0, hash);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            Weapon w;
            w.id = Trim(line.substr(1, line.size() - 2));
            w.file = w.id + ".glb";
            w.namePl = w.id;
            read.push_back(w);
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos || read.empty()) continue;
        SetValue(read.back(), Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)), lineNo);
    }

    const std::string dir = GetDirectoryPath(iniPath.c_str());
    for (Weapon& w : read) {
        if (w.nameEn.empty()) w.nameEn = w.namePl;
        const int i = IndexOf(w.id);
        if (i >= 0 && list_[i]->file == w.file) {  // znana broń: nowe liczby, ten sam model
            w.model = list_[i]->model;
            w.hitPoint = list_[i]->hitPoint;
            *list_[i] = w;
            continue;
        }
        const std::string path = dir + "/" + w.file;
        if (!FileExists(path.c_str())) {
            TraceLog(LOG_WARNING, "BRONIE: [%s] brak modelu %s", w.id.c_str(), path.c_str());
            continue;
        }
        w.model = LoadModel(path.c_str());
        for (int m = 0; m < w.model.materialCount; ++m) w.model.materials[m].shader = shader;
        const BoundingBox bb = GetModelBoundingBox(w.model);
        w.hitPoint = {(bb.min.x + bb.max.x) * 0.5f, bb.min.y + (bb.max.y - bb.min.y) * 0.8f, (bb.min.z + bb.max.z) * 0.5f};
        if (i >= 0) {
            UnloadModel(list_[i]->model);
            *list_[i] = w;
        } else {
            list_.push_back(std::make_unique<Weapon>(w));
        }
    }
    TraceLog(LOG_INFO, "BRONIE: %d na liscie", Count());
    return !list_.empty();
}

void WeaponList::Unload()
{
    for (auto& w : list_) UnloadModel(w->model);
    list_.clear();
}

int WeaponList::IndexOf(const std::string& id) const
{
    for (int i = 0; i < Count(); ++i) if (list_[i]->id == id) return i;
    return -1;
}

const Weapon* WeaponList::Find(const std::string& id) const
{
    const int i = IndexOf(id);
    if (i < 0) TraceLog(LOG_WARNING, "BRONIE: nie ma broni '%s'", id.c_str());
    return Get(i < 0 ? 0 : i);
}

const Weapon* WeaponList::Next(const Weapon* current) const
{
    for (int i = 0; i < Count(); ++i) if (list_[i].get() == current) return Get((i + 1) % Count());
    return Get(0);
}
