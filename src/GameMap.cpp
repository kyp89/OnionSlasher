#include "GameMap.hpp"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace {
constexpr int kVersion = 1;             // format uklad.mapa, taki sam numer zapisuje dodatek
constexpr float kDrawDistance = 95.0f;  // m, dalej wszystko zakrywa mgła (ToonShader::SetFog)

Vector2 Add(Vector2 a, Vector2 b) { return {a.x + b.x, a.y + b.y}; }
Vector2 Sub(Vector2 a, Vector2 b) { return {a.x - b.x, a.y - b.y}; }
Vector2 Mul(Vector2 a, float s) { return {a.x * s, a.y * s}; }
float Dot(Vector2 a, Vector2 b) { return a.x * b.x + a.y * b.y; }
float Len(Vector2 a) { return std::sqrt(Dot(a, a)); }
} // namespace

std::string GameMap::Selected(const std::string& iniPath)
{
    std::ifstream f(iniPath);
    std::string line;
    while (std::getline(f, line)) {
        line = line.substr(0, line.find_first_of("#;"));
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key, value;
        std::istringstream(line.substr(0, eq)) >> key;
        std::istringstream(line.substr(eq + 1)) >> value;
        if (key == "mapa") return value;
    }
    return "";
}

bool GameMap::Load(const std::string& folder, Shader shader)
{
    const std::string path = folder + "/uklad.mapa";
    std::ifstream f(path);
    if (!f) {
        TraceLog(LOG_ERROR, "MAPA: brak pliku %s", path.c_str());
        return false;
    }

    GameMap next;
    std::map<std::string, int> names;
    bool versionOk = false;
    std::string line;
    int lineNo = 0;
    while (std::getline(f, line)) {
        ++lineNo;
        std::istringstream in(line);
        std::string kind;
        if (!(in >> kind) || kind[0] == '#') continue;
        bool ok = true;
        if (kind == "mapa") {
            int v = 0;
            in >> v;
            versionOk = v == kVersion;
            if (!versionOk) {
                TraceLog(LOG_ERROR, "MAPA: %s ma format %d, gra zna %d", path.c_str(), v, kVersion);
                break;
            }
        } else if (kind == "trawa") {
            int v = 1;
            in >> v;
            next.grass_ = v != 0;
        } else if (kind == "klocek") {
            std::string name;
            in >> name;
            const std::string file = folder + "/klocki/" + name + ".glb";
            Block b{};
            if (FileExists(file.c_str())) b.model = LoadModel(file.c_str());
            if (b.model.meshCount == 0) {
                TraceLog(LOG_ERROR, "MAPA: nie moge wczytac klocka %s", file.c_str());
                continue;
            }
            for (int i = 0; i < b.model.materialCount; ++i) {
                Material& m = b.model.materials[i];
                m.shader = shader;
                Texture2D& tex = m.maps[MATERIAL_MAP_DIFFUSE].texture;
                if (tex.id > 0 && tex.id != rlGetTextureIdDefault()) {
                    GenTextureMipmaps(&tex);
                    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
                    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
                }
            }
            const BoundingBox box = GetModelBoundingBox(b.model);
            b.center = Vector3Scale(Vector3Add(box.min, box.max), 0.5f);
            b.radius = Vector3Distance(box.min, box.max) * 0.5f;
            names[name] = (int)next.blocks_.size();
            next.blocks_.push_back(b);
        } else if (kind == "obiekt") {
            std::string name;
            Matrix m = MatrixIdentity();
            ok = (bool)(in >> name >> m.m0 >> m.m4 >> m.m8 >> m.m12 >> m.m1 >> m.m5 >> m.m9 >> m.m13 >> m.m2 >> m.m6 >> m.m10 >> m.m14);
            const auto it = names.find(name);
            if (ok && it != names.end()) {
                const Block& b = next.blocks_[it->second];
                const float sx = Vector3Length({m.m0, m.m1, m.m2});
                const float sy = Vector3Length({m.m4, m.m5, m.m6});
                const float sz = Vector3Length({m.m8, m.m9, m.m10});
                next.objects_.push_back({it->second, m, Vector3Transform(b.center, m), b.radius * std::fmax(sx, std::fmax(sy, sz)),
                                         MatrixDeterminant(m) < 0.0f});
            }
        } else if (kind == "kolizja") {
            std::string shape;
            Collider c{};
            c.axis = {1.0f, 0.0f};
            in >> shape >> c.c.x >> c.c.y;
            c.round = shape == "walec";
            if (c.round) in >> c.half.x;
            else in >> c.axis.x >> c.axis.y >> c.half.x >> c.half.y;
            ok = (bool)(in >> c.y0 >> c.y1 >> c.camera);
            if (ok) next.colliders_.push_back(c);
        } else if (kind == "start" || kind == "wrog") {
            Spot s{};
            ok = (bool)(in >> s.pos.x >> s.pos.z >> s.yaw);
            if (ok && kind == "wrog") next.enemies_.push_back(s);
            else if (ok) next.start_ = s;
        }
        if (!ok) TraceLog(LOG_WARNING, "MAPA: %s, linia %d: nie rozumiem", path.c_str(), lineNo);
    }
    if (!versionOk || next.objects_.empty()) {
        TraceLog(LOG_ERROR, "MAPA: %s nie nadaje sie do gry", path.c_str());
        next.Unload();
        return false;
    }
    // te same klocki obok siebie: mniej przełączania materiałów
    std::stable_sort(next.objects_.begin(), next.objects_.end(), [](const Object& a, const Object& b) { return a.block < b.block; });

    Unload();
    *this = std::move(next);
    TraceLog(LOG_INFO, "MAPA: %s: klocki: %d, obiekty: %d, kolizje: %d, miejsca wrogow: %d", folder.c_str(), (int)blocks_.size(),
             (int)objects_.size(), (int)colliders_.size(), (int)enemies_.size());
    return true;
}

void GameMap::Unload()
{
    for (Block& b : blocks_) {
        // UnloadModel nie zwalnia tekstur; bez tego każde F5 zostawiałoby je w pamięci karty
        for (int i = 0; i < b.model.materialCount; ++i) {
            const Texture2D tex = b.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture;
            if (tex.id > 0 && tex.id != rlGetTextureIdDefault()) UnloadTexture(tex);
        }
        UnloadModel(b.model);
    }
    *this = GameMap{};
}

void GameMap::Draw(const Camera3D& cam, float aspect) const
{
    // Stożek widzenia: kula klocka jest pominięta, gdy cała leży poza jedną z płaszczyzn
    const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, cam.up));
    const Vector3 up = Vector3CrossProduct(right, fwd);
    const float tv = std::tan(cam.fovy * DEG2RAD * 0.5f), th = tv * aspect;
    const float cv = std::sqrt(1.0f + tv * tv), ch = std::sqrt(1.0f + th * th);

    drawn_ = 0;
    for (const Object& o : objects_) {
        const Vector3 d = Vector3Subtract(o.center, cam.position);
        const float z = Vector3DotProduct(d, fwd);
        if (z < -o.radius || Vector3Length(d) - o.radius > kDrawDistance) continue;
        if (std::fabs(Vector3DotProduct(d, right)) - z * th > o.radius * ch) continue;
        if (std::fabs(Vector3DotProduct(d, up)) - z * tv > o.radius * cv) continue;

        if (o.mirrored) {  // odbicie lustrzane odwraca ściany
            rlDrawRenderBatchActive();
            rlSetCullFace(RL_CULL_FACE_FRONT);
        }
        const Model& m = blocks_[o.block].model;
        for (int i = 0; i < m.meshCount; ++i) DrawMesh(m.meshes[i], m.materials[m.meshMaterial[i]], o.transform);
        if (o.mirrored) rlSetCullFace(RL_CULL_FACE_BACK);
        ++drawn_;
    }
}

// ---------------------------------------------------------------------------------------------
// Kolizje
// ---------------------------------------------------------------------------------------------
Vector2 GameMap::ToLocal(const Collider& c, Vector2 p)
{
    const Vector2 d = Sub(p, c.c);
    return {Dot(d, c.axis), Dot(d, {-c.axis.y, c.axis.x})};
}

Vector3 GameMap::PushOut(Vector3 pos) const
{
    Vector2 p = {pos.x, pos.z};
    for (int pass = 0; pass < 4; ++pass) {  // kilka razy, bo wyjście z jednej ściany może wejść w drugą (narożnik)
        bool moved = false;
        for (const Collider& c : colliders_) {
            if (!c.Body()) continue;
            Vector2 l = ToLocal(c, p);
            if (c.round) {
                const float r = c.half.x + BODY_RADIUS, len = Len(l);
                if (len >= r) continue;
                l = len > 0.0001f ? Mul(l, r / len) : Vector2{r, 0.0f};
            } else {
                const Vector2 q = {Clamp(l.x, -c.half.x, c.half.x), Clamp(l.y, -c.half.y, c.half.y)};
                const Vector2 d = Sub(l, q);
                const float len = Len(d);
                if (len >= BODY_RADIUS) continue;
                if (len > 0.0001f) {
                    l = Add(q, Mul(d, BODY_RADIUS / len));
                } else {  // środek postaci w ścianie: wyjdź najbliższym bokiem
                    const float ox = c.half.x - std::fabs(l.x), oy = c.half.y - std::fabs(l.y);
                    if (ox < oy) l.x = std::copysign(c.half.x + BODY_RADIUS, l.x);
                    else l.y = std::copysign(c.half.y + BODY_RADIUS, l.y);
                }
            }
            p = Add(c.c, Add(Mul(c.axis, l.x), Mul({-c.axis.y, c.axis.x}, l.y)));
            moved = true;
        }
        if (!moved) break;
    }
    return {p.x, pos.y, p.y};
}

Vector3 GameMap::Move(Vector3 from, Vector3 to) const
{
    if (colliders_.empty()) return to;
    // krótkie odcinki, żeby szybki unik przy małej liczbie klatek nie przeskoczył cienkiej ściany
    const Vector2 d = {to.x - from.x, to.z - from.z};
    const int steps = std::max(1, (int)std::ceil(Len(d) / (BODY_RADIUS * 0.5f)));
    Vector3 p = from;
    for (int i = 0; i < steps; ++i) p = PushOut({p.x + d.x / (float)steps, to.y, p.z + d.y / (float)steps});
    return p;
}

// Czy odcinek a-b wchodzi w przeszkodę powiększoną o grow; t = gdzie (0..1)
bool GameMap::Hit(const Collider& c, Vector2 a, Vector2 b, float grow, float& t)
{
    const Vector2 la = ToLocal(c, a), lb = ToLocal(c, b), d = Sub(lb, la);
    if (c.round) {
        const float r = c.half.x + grow;
        const float A = Dot(d, d), B = Dot(la, d), C = Dot(la, la) - r * r;
        if (C <= 0.0f) { t = 0.0f; return true; }
        const float disc = B * B - A * C;
        if (A < 1e-8f || disc < 0.0f) return false;
        t = (-B - std::sqrt(disc)) / A;
        return t >= 0.0f && t <= 1.0f;
    }
    float t0 = 0.0f, t1 = 1.0f;
    const float o[2] = {la.x, la.y}, v[2] = {d.x, d.y}, h[2] = {c.half.x + grow, c.half.y + grow};
    for (int i = 0; i < 2; ++i) {
        if (std::fabs(v[i]) < 1e-8f) {
            if (std::fabs(o[i]) >= h[i]) return false;
            continue;
        }
        const float a0 = (-h[i] - o[i]) / v[i], a1 = (h[i] - o[i]) / v[i];
        t0 = std::fmax(t0, std::fmin(a0, a1));
        t1 = std::fmin(t1, std::fmax(a0, a1));
        if (t0 >= t1) return false;
    }
    t = t0;
    return true;
}

bool GameMap::Detour(Vector3 from, Vector3 to, Vector3& waypoint) const
{
    const float grow = BODY_RADIUS * 0.9f;  // trochę mniej niż promień postaci, żeby stojący przy ścianie nie był "w środku"
    const Vector2 a = {from.x, from.z}, b = {to.x, to.z};
    const Collider* wall = nullptr;
    float best = 2.0f, t = 0.0f;
    for (const Collider& c : colliders_)
        if (c.Body() && Hit(c, a, b, grow, t) && t < best) { best = t; wall = &c; }
    if (!wall) return false;

    // najkrótsza droga przez któryś narożnik przeszkody, do którego da się dojść prosto
    const float hx = wall->half.x + BODY_RADIUS + 0.15f;
    const float hy = (wall->round ? wall->half.x : wall->half.y) + BODY_RADIUS + 0.15f;
    float bestCost = -1.0f;
    for (int i = 0; i < 4; ++i) {
        const float lx = (i & 1) ? hx : -hx, ly = (i & 2) ? hy : -hy;
        const Vector2 p = Add(wall->c, Add(Mul(wall->axis, lx), Mul({-wall->axis.y, wall->axis.x}, ly)));
        if (Len(Sub(p, a)) < 0.12f) continue;  // już tu jest
        bool blocked = false;
        for (const Collider& c : colliders_)
            if (c.Body() && Hit(c, a, p, grow, t)) { blocked = true; break; }
        if (blocked) continue;
        // z narożnika dalej zasłonięte przez tę samą przeszkodę = trzeba obejść jeszcze jeden
        const float again = Hit(*wall, p, b, grow, t) ? 2.0f * std::fmin(hx, hy) : 0.0f;
        const float cost = Len(Sub(p, a)) + Len(Sub(b, p)) + again;
        if (bestCost < 0.0f || cost < bestCost) { bestCost = cost; waypoint = {p.x, 0.0f, p.y}; }
    }
    return bestCost >= 0.0f;
}

float GameMap::CameraClear(Vector3 from, Vector3 to) const
{
    float clear = 1.0f, t = 0.0f;
    for (const Collider& c : colliders_) {
        if (!c.camera || (c.round && c.half.x < 0.45f)) continue;  // cienki słup nie szarpie kamerą
        if (!Hit(c, {from.x, from.z}, {to.x, to.z}, 0.2f, t) || t >= clear) continue;
        const float y = from.y + (to.y - from.y) * t;
        if (y < c.y1 + 0.2f && y > c.y0 - 0.2f) clear = t;  // kamera ponad niską przeszkodą przechodzi
    }
    return clear;
}
