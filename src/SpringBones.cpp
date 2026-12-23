#include "SpringBones.hpp"

#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>

namespace {
constexpr float kStep = 1.0f / 120.0f;  // stały podział klatki, żeby ruch nie zależał od FPS
constexpr float kDefaultLength = 0.4f;  // pojedyncza kość: glTF nie zapisuje jej długości (jednostki modelu)

std::map<std::string, SpringBones::Params>& Table()
{
    static std::map<std::string, SpringBones::Params> table;
    return table;
}

const SpringBones::Params& ParamsFor(const std::string& kind)
{
    static const SpringBones::Params fallback;
    const auto it = Table().find(kind);
    return it != Table().end() ? it->second : fallback;
}

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

Vector3 Up(Quaternion q) { return Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, q); }  // kość biegnie wzdłuż +Y

// Kierunek dir odchylony od rest najwyżej o maxAngle (radiany)
Vector3 LimitAngle(Vector3 rest, Vector3 dir, float maxAngle)
{
    const float angle = Vector3Angle(rest, dir);
    if (angle <= maxAngle) return dir;
    const Vector3 axis = Vector3CrossProduct(rest, dir);
    if (Vector3Length(axis) < 1e-5f) return rest;
    return Vector3RotateByAxisAngle(rest, Vector3Normalize(axis), maxAngle);
}
} // namespace

bool SpringBones::LoadSettings(const std::string& path)
{
    std::ifstream f(path);
    if (!f) {
        TraceLog(LOG_WARNING, "SPRINGS: brak pliku %s", path.c_str());
        return false;
    }
    auto& table = Table();
    table.clear();
    std::string line, section;
    while (std::getline(f, line)) {
        line = Trim(line.substr(0, line.find_first_of("#;")));
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = Trim(line.substr(1, line.size() - 2));
            table[section];
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos || section.empty()) continue;
        const std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        std::replace(val.begin(), val.end(), ',', '.');  // pozwól na przecinek dziesiętny
        const float v = std::strtof(val.c_str(), nullptr);
        Params& p = table[section];
        if (key == "czestotliwosc") p.frequency = std::fmax(v, 0.0f);
        else if (key == "tlumienie") p.damping = std::fmax(v, 0.0f);
        else if (key == "opor") p.drag = Clamp(v, 0.0f, 1.0f);
        else if (key == "grawitacja") p.gravity = v;
        else if (key == "kat_max") p.maxAngle = Clamp(v, 0.0f, 175.0f);
        else if (key == "wiatr") p.wind = v;
        else if (key == "odstep") p.margin = v;
        else TraceLog(LOG_WARNING, "SPRINGS: nieznany klucz [%s] %s", section.c_str(), key.c_str());
    }
    return true;
}

void SpringBones::Build(const Model& model, const AnimLibrary& lib)
{
    joints_.clear();
    reset_ = true;
    body_ = lib.BoneIndex("cialo");
    const int n = lib.BoneCount();
    std::vector<int> jointOf(n, -1);
    // rodzice przed dziećmi, niezależnie od kolejności kości w pliku
    for (bool added = true; added;) {
        added = false;
        for (int b = 0; b < n; ++b) {
            const char* name = model.skeleton.bones[b].name;
            if (jointOf[b] >= 0 || std::strncmp(name, "fiz_", 4) != 0) continue;
            const int p = lib.Parent(b);
            if (p < 0) continue;
            const bool parentIsSpring = std::strncmp(model.skeleton.bones[p].name, "fiz_", 4) == 0;
            if (parentIsSpring && jointOf[p] < 0) continue;
            Joint j{};
            j.bone = b;
            j.parent = p;
            j.parentJoint = jointOf[p];
            const std::string rest(name + 4);
            j.kind = rest.substr(0, rest.find('_'));
            jointOf[b] = (int)joints_.size();
            joints_.push_back(j);
            added = true;
        }
    }
    if (joints_.empty()) return;

    // Długość kości = odległość do następnej w łańcuchu; ostatnia ma długość poprzedniej
    for (Joint& j : joints_) {
        j.length = 0.0f;
        for (const Joint& c : joints_)
            if (c.parent == j.bone) j.length = std::fmax(j.length, Vector3Length(lib.BindLocal()[c.bone].translation));
        if (j.length <= 0.01f) j.length = j.parentJoint >= 0 ? joints_[j.parentJoint].length : kDefaultLength;
    }

    MeasureHull(model);
    for (Joint& j : joints_) {
        const Transform& bind = model.skeleton.bindPose[j.bone];
        const Vector3 tip = Vector3Add(bind.translation, Vector3Scale(Up(bind.rotation), j.length));
        j.restClearance = std::hypot(tip.x, tip.z) - HullRadius(tip);
    }
    TraceLog(LOG_INFO, "SPRINGS: kosci: %d", (int)joints_.size());
}

// Obrys liczony z wierzchołków sztywno przypiętych do kości "cialo" (głowa, tułów), w pozie spoczynkowej
void SpringBones::MeasureHull(const Model& model)
{
    hull_.assign(kAngles * kHeights, 0.0f);
    hullStep_ = 0.0f;
    if (body_ < 0) return;
    auto forEachVertex = [&](auto&& fn) {
        for (int m = 0; m < model.meshCount; ++m) {
            const Mesh& mesh = model.meshes[m];
            if (!mesh.vertices || !mesh.boneIndices || !mesh.boneWeights) continue;
            for (int v = 0; v < mesh.vertexCount; ++v) {
                float w = 0.0f;
                for (int k = 0; k < 4; ++k)
                    if (mesh.boneIndices[v * 4 + k] == body_) w += mesh.boneWeights[v * 4 + k];
                if (w > 0.99f) fn(Vector3{mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]});
            }
        }
    };
    float lo = 1e9f, hi = -1e9f;
    forEachVertex([&](Vector3 p) { lo = std::fmin(lo, p.y); hi = std::fmax(hi, p.y); });
    if (hi <= lo) return;
    hullMin_ = lo;
    hullStep_ = (hi - lo) / (float)(kHeights - 1);
    forEachVertex([&](Vector3 p) {
        const int h = (int)std::lround((p.y - lo) / hullStep_);
        const int a = ((int)std::lround((std::atan2(p.x, p.z) / (2.0f * PI) + 1.0f) * kAngles)) % kAngles;
        float& r = hull_[h * kAngles + a];
        r = std::fmax(r, std::hypot(p.x, p.z));
    });
    // Rzadka siatka zostawia puste pola: uzupełnij z sąsiadów na tej samej wysokości
    for (int h = 0; h < kHeights; ++h) {
        float* row = &hull_[h * kAngles];
        for (int pass = 0; pass < kAngles; ++pass) {
            std::vector<float> old(row, row + kAngles);
            bool hole = false;
            for (int a = 0; a < kAngles; ++a) {
                if (old[a] > 0.0f) continue;
                row[a] = std::fmax(old[(a + 1) % kAngles], old[(a + kAngles - 1) % kAngles]);
                hole = true;
            }
            if (!hole) break;
        }
    }
}

float SpringBones::HullRadius(Vector3 p) const
{
    if (hullStep_ <= 0.0f) return 0.0f;
    const float h = (p.y - hullMin_) / hullStep_;
    if (h < 0.0f || h > (float)(kHeights - 1)) return 0.0f;
    const float a = (std::atan2(p.x, p.z) / (2.0f * PI) + 1.0f) * kAngles;
    const int h0 = (int)h, h1 = std::min(h0 + 1, kHeights - 1);
    const int a0 = (int)a % kAngles, a1 = (a0 + 1) % kAngles;
    const float th = h - (float)h0, ta = a - std::floor(a);
    return Lerp(Lerp(hull_[h0 * kAngles + a0], hull_[h0 * kAngles + a1], ta),
                Lerp(hull_[h1 * kAngles + a0], hull_[h1 * kAngles + a1], ta), th);
}

void SpringBones::Update(const AnimLibrary& lib, const Matrix& world, float dt, LocalPose& pose)
{
    if (joints_.empty()) return;
    lib.ToGlobal(pose, global_);

    // Postać jest skalowana równo we wszystkich osiach
    const float scale = Vector3Length({world.m0, world.m1, world.m2});
    const Quaternion worldRot = QuaternionFromMatrix(MatrixMultiply(MatrixScale(1.0f / scale, 1.0f / scale, 1.0f / scale), world));
    auto toWorldRot = [&](int bone) { return QuaternionNormalize(QuaternionMultiply(worldRot, global_[bone].rotation)); };

    // Układ ciała: do kolizji z głową i tułowiem (obrys jest w pozie spoczynkowej)
    Matrix fromWorld = MatrixIdentity(), toWorld = MatrixIdentity();
    Quaternion bodyRot = worldRot;  // obrót ciała względem postaci stojącej prosto (śmierć, przewrót)
    const bool collide = body_ >= 0 && hullStep_ > 0.0f;
    if (collide) {
        Transform bind = lib.BindLocal()[body_];
        for (int p = lib.Parent(body_); p >= 0; p = lib.Parent(p)) {
            const Transform& t = lib.BindLocal()[p];
            bind.translation = Vector3Add(t.translation, Vector3RotateByQuaternion(bind.translation, t.rotation));
            bind.rotation = QuaternionMultiply(t.rotation, bind.rotation);
        }
        toWorld = MatrixMultiply(MatrixMultiply(MatrixInvert(TransformToMatrix(bind)), TransformToMatrix(global_[body_])), world);
        fromWorld = MatrixInvert(toWorld);
        bodyRot = QuaternionMultiply(worldRot, QuaternionMultiply(global_[body_].rotation, QuaternionInvert(bind.rotation)));
    }

    const Vector3 bodyUp = Vector3RotateByQuaternion({0.0f, 1.0f, 0.0f}, bodyRot);
    const float floorY = std::fmin(0.0f, world.m13) + 0.02f;  // ziemia; niżej, gdy postać jest pod nią (odrodzenie)

    const int steps = std::max(1, (int)std::ceil(std::fmin(dt, 0.1f) / kStep - 0.01f));
    const float h = std::fmin(dt, 0.1f) / (float)steps;
    time_ += dt;

    // Zaczepy: bieżące położenie i obrót rodzica (tylko pierwsze kości łańcuchów)
    std::vector<Vector3> anchorNow(joints_.size());
    std::vector<Quaternion> parentNow(joints_.size());
    for (size_t i = 0; i < joints_.size(); ++i) {
        Joint& j = joints_[i];
        anchorNow[i] = Vector3Transform(global_[j.bone].translation, world);
        parentNow[i] = toWorldRot(j.parent);
        if (j.parentJoint >= 0) j.anchorVelocity = joints_[j.parentJoint].anchorVelocity;
        else if (reset_ || dt <= 0.0f) j.anchorVelocity = {0.0f, 0.0f, 0.0f};
        else j.anchorVelocity = Vector3Scale(Vector3Subtract(anchorNow[i], j.anchorPrev), 1.0f / dt);
        if (!reset_) continue;
        j.anchorPrev = anchorNow[i];
        j.parentPrev = parentNow[i];
        j.rotation = toWorldRot(j.bone);
        j.tip = Vector3Add(anchorNow[i], Vector3Scale(Up(j.rotation), j.length * scale));
        j.velocity = {0.0f, 0.0f, 0.0f};
        j.restTip = j.tip;
        j.localDir = {0.0f, 1.0f, 0.0f};
        j.bend = 0.0f;
    }
    reset_ = false;

    for (int s = 1; s <= steps && h > 0.0f; ++s) {
        const float k = (float)s / (float)steps;
        for (size_t i = 0; i < joints_.size(); ++i) {
            Joint& j = joints_[i];
            const Params& p = ParamsFor(j.kind);
            Quaternion parentRot;
            if (j.parentJoint >= 0) {
                const Joint& pj = joints_[j.parentJoint];
                parentRot = pj.rotation;
                j.head = Vector3Add(pj.head, Vector3RotateByQuaternion(Vector3Scale(pose[j.bone].translation, scale), parentRot));
            } else {
                parentRot = QuaternionSlerp(j.parentPrev, parentNow[i], k);
                j.head = Vector3Lerp(j.anchorPrev, anchorNow[i], k);
            }
            const Vector3 head = j.head;
            const Quaternion restRot = QuaternionNormalize(QuaternionMultiply(parentRot, pose[j.bone].rotation));
            const Vector3 restDir = Up(restRot);
            const float len = j.length * scale;

            // Sprężyna do kształtu z modelu. Grawitacja liczy się tylko jako różnica względem postaci
            // stojącej prosto, bo model jest już narysowany ze zwisem
            const float omega = 2.0f * PI * p.frequency;
            // Im bliżej największego odchylenia, tym sztywniej, żeby element nie odbijał się od granicy
            const float stiffness = omega * omega * (1.0f + 3.0f * j.bend * j.bend);
            // Koniec i jego cel z tej samej chwili (poprzedni krok). Cel z bieżącego kroku byłby już przesunięty
            // o drogę postaci i w biegu wypychałby element do przodu, aż do kat_max
            Vector3 acc = Vector3Scale(Vector3Subtract(j.restTip, j.tip), stiffness);
            acc = Vector3Add(acc, Vector3Scale(Vector3Subtract(bodyUp, {0.0f, 1.0f, 0.0f}), p.gravity));
            if (p.wind != 0.0f) {
                const float phase = time_ * 2.1f + (float)i * 0.7f + head.x * 0.6f + head.z * 0.6f;
                acc = Vector3Add(acc, Vector3Scale({std::sin(phase), 0.3f * std::sin(phase * 1.7f), std::sin(phase * 0.8f + 1.0f)}, p.wind));
            }
            const Vector3 before = j.tip;
            // Tłumienie względem postaci, a część "drag" względem powietrza: w biegu element zostaje z tyłu
            const Vector3 carried = Vector3Scale(j.anchorVelocity, 1.0f - p.drag);
            const Vector3 relative = Vector3Subtract(Vector3Add(j.velocity, Vector3Scale(acc, h)), carried);
            j.velocity = Vector3Add(carried, Vector3Scale(relative, std::exp(-2.0f * p.damping * omega * h)));
            Vector3 tip = Vector3Add(j.tip, Vector3Scale(j.velocity, h));

            // Kolizja: koniec kości nie wchodzi w głowę ani tułów (głębiej niż w modelu)
            if (collide) {
                Vector3 local = Vector3Transform(tip, fromWorld);
                const float r = std::hypot(local.x, local.z);
                const float limit = HullRadius(local) + std::fmin(p.margin / scale, j.restClearance);
                if (r < limit && r > 1e-4f) {
                    local.x *= limit / r;
                    local.z *= limit / r;
                    tip = Vector3Transform(local, toWorld);
                }
            }

            // Ziemia (przewrót): koniec kości kładzie się na niej
            if (head.y > floorY) tip.y = std::fmax(tip.y, floorY);

            // Stała długość i największe odchylenie
            Vector3 dir = Vector3Subtract(tip, head);
            dir = Vector3Length(dir) > 1e-5f ? Vector3Normalize(dir) : restDir;
            dir = LimitAngle(restDir, dir, p.maxAngle * DEG2RAD);
            // Największa szybkość odchylania: 1,5 raza tyle, co w swobodnym kołysaniu od granicy do granicy.
            // Bez tego nagła zmiana pozy (start chodu, unik) przerzuca element na drugą stronę w jednej klatce
            const Vector3 local = Vector3RotateByQuaternion(dir, QuaternionInvert(restRot));
            j.localDir = LimitAngle(j.localDir, local, std::fmax(1.5f * p.maxAngle * DEG2RAD * omega * h, 1e-4f));
            dir = Vector3RotateByQuaternion(j.localDir, restRot);
            j.tip = Vector3Add(head, Vector3Scale(dir, len));
            j.velocity = Vector3Scale(Vector3Subtract(j.tip, before), 1.0f / h);
            j.restTip = Vector3Add(head, Vector3Scale(restDir, len));
            j.bend = p.maxAngle > 0.0f ? std::fmin(Vector3Angle(restDir, dir) * RAD2DEG / p.maxAngle, 1.0f) : 0.0f;
            j.rotation = QuaternionNormalize(QuaternionMultiply(QuaternionFromVector3ToVector3(restDir, dir), restRot));
        }
    }

    // Wynik wraca do pozy jako obroty lokalne
    for (size_t i = 0; i < joints_.size(); ++i) {
        Joint& j = joints_[i];
        const Quaternion parentRot = j.parentJoint >= 0 ? joints_[j.parentJoint].rotation : parentNow[i];
        pose[j.bone].rotation = QuaternionNormalize(QuaternionMultiply(QuaternionInvert(parentRot), j.rotation));
        j.anchorPrev = anchorNow[i];
        j.parentPrev = parentNow[i];
    }
}
