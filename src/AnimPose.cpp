#include "AnimPose.hpp"

#include <raymath.h>
#include <cmath>
#include <cstring>

namespace {
Transform Lerp(const Transform& a, const Transform& b, float t)
{
    Transform r;
    r.translation = Vector3Lerp(a.translation, b.translation, t);
    r.rotation    = QuaternionSlerp(a.rotation, b.rotation, t);  // slerp wybiera krótszą drogę
    r.scale       = Vector3Lerp(a.scale, b.scale, t);
    return r;
}

Vector3 SafeDiv(Vector3 v, Vector3 s)
{
    return {s.x != 0.0f ? v.x / s.x : v.x, s.y != 0.0f ? v.y / s.y : v.y, s.z != 0.0f ? v.z / s.z : v.z};
}
} // namespace

Matrix TransformToMatrix(const Transform& t)
{
    return MatrixMultiply(MatrixMultiply(MatrixScale(t.scale.x, t.scale.y, t.scale.z),
                                         QuaternionToMatrix(t.rotation)),
                          MatrixTranslate(t.translation.x, t.translation.y, t.translation.z));
}

void AnimLibrary::GlobalToLocal(const Transform* g, LocalPose& out) const
{
    out.resize(boneCount_);
    for (int i = 0; i < boneCount_; ++i) {
        const int p = parents_[i];
        if (p < 0) { out[i] = g[i]; continue; }
        const Quaternion invP = QuaternionInvert(g[p].rotation);
        out[i].rotation    = QuaternionNormalize(QuaternionMultiply(invP, g[i].rotation));
        out[i].translation = SafeDiv(Vector3RotateByQuaternion(Vector3Subtract(g[i].translation, g[p].translation), invP), g[p].scale);
        out[i].scale       = SafeDiv(g[i].scale, g[p].scale);
    }
}

void AnimLibrary::ToGlobal(const LocalPose& local, std::vector<Transform>& g) const
{
    g.resize(boneCount_);
    std::vector<char> done(boneCount_, 0);
    // rodzice w glTF zwykle są przed dziećmi, ale nie zakładamy tego
    for (int pass = 0; pass < boneCount_; ++pass) {
        bool all = true;
        for (int i = 0; i < boneCount_; ++i) {
            if (done[i]) continue;
            const int p = parents_[i];
            if (p >= 0 && !done[p]) { all = false; continue; }
            if (p < 0) g[i] = local[i];
            else {
                g[i].rotation    = QuaternionNormalize(QuaternionMultiply(g[p].rotation, local[i].rotation));
                g[i].translation = Vector3Add(g[p].translation,
                    Vector3RotateByQuaternion(Vector3Multiply(local[i].translation, g[p].scale), g[p].rotation));
                g[i].scale       = Vector3Multiply(g[p].scale, local[i].scale);
            }
            done[i] = 1;
        }
        if (all) break;
    }
}

bool AnimLibrary::Build(const Model& model, const ModelAnimation* anims, int animCount)
{
    boneCount_ = (int)model.skeleton.boneCount;
    if (boneCount_ <= 0 || anims == nullptr) return false;

    parents_.resize(boneCount_);
    names_.resize(boneCount_);
    for (int i = 0; i < boneCount_; ++i) {
        parents_[i] = model.skeleton.bones[i].parent;
        names_[i] = model.skeleton.bones[i].name;
    }
    GlobalToLocal(model.skeleton.bindPose, bindLocal_);

    frames_.resize(animCount);
    animNames_.resize(animCount);
    for (int a = 0; a < animCount; ++a) {
        animNames_[a] = anims[a].name;
        frames_[a].resize(anims[a].keyframeCount);
        for (int f = 0; f < anims[a].keyframeCount; ++f) GlobalToLocal(anims[a].keyframePoses[f], frames_[a][f]);
    }
    return true;
}

int AnimLibrary::BoneIndex(const char* name) const
{
    for (int i = 0; i < boneCount_; ++i) if (names_[i] == name) return i;
    return -1;
}

int AnimLibrary::Find(const char* animName) const
{
    for (int i = 0; i < (int)animNames_.size(); ++i) if (animNames_[i] == animName) return i;
    return -1;
}

float AnimLibrary::Length(int anim) const
{
    if (anim < 0 || anim >= (int)frames_.size()) return 1.0f;
    return (float)frames_[anim].size();
}

void AnimLibrary::MakeLoop(int anim)
{
    if (anim < 0 || anim >= (int)frames_.size()) return;
    auto& fr = frames_[anim];
    auto same = [](const LocalPose& a, const LocalPose& b) {
        for (size_t i = 0; i < a.size(); ++i) {
            const Quaternion p = a[i].rotation, q = b[i].rotation;
            if (Vector3Distance(a[i].translation, b[i].translation) > 1e-5f) return false;
            if (std::fabs(p.x - q.x) + std::fabs(p.y - q.y) + std::fabs(p.z - q.z) + std::fabs(p.w - q.w) > 1e-5f) return false;
        }
        return true;
    };
    // Blender liczy klatki od 1, więc plik zaczyna się w 1/24 s, a raylib wypełnia ten czas pierwszą pozą.
    // Ostatnia klatka cyklu to znowu pierwsza poza, dlatego cały ten postój jest zbędny.
    size_t held = 1;
    while (held < fr.size() && same(fr[0], fr[held])) ++held;
    if (held > 1 && held < fr.size()) fr.erase(fr.begin(), fr.begin() + (std::ptrdiff_t)held);
    else if (fr.size() > 2 && same(fr.front(), fr.back())) fr.pop_back();
}

void AnimLibrary::Sample(int anim, float frame, bool loop, LocalPose& out) const
{
    if (anim < 0 || anim >= (int)frames_.size() || frames_[anim].empty()) { out = bindLocal_; return; }
    const auto& fr = frames_[anim];
    const int n = (int)fr.size();
    if (loop) {
        frame = std::fmod(frame, (float)n);
        if (frame < 0.0f) frame += (float)n;
    } else {
        frame = Clamp(frame, 0.0f, (float)(n - 1));
    }
    const int i0 = (int)frame;
    const int i1 = loop ? (i0 + 1) % n : (i0 + 1 < n ? i0 + 1 : n - 1);
    const float t = frame - (float)i0;
    out.resize(boneCount_);
    for (int b = 0; b < boneCount_; ++b) out[b] = Lerp(fr[i0][b], fr[i1][b], t);
}

void BlendPose(LocalPose& a, const LocalPose& b, float w)
{
    if (w <= 0.0f) return;
    if (w >= 1.0f) { a = b; return; }
    for (size_t i = 0; i < a.size(); ++i) a[i] = Lerp(a[i], b[i], w);
}

void BlendPoseMasked(LocalPose& a, const LocalPose& b, float w, const std::vector<float>& mask)
{
    if (w <= 0.0f) return;
    for (size_t i = 0; i < a.size(); ++i) {
        const float wi = w * mask[i];
        if (wi > 0.0f) a[i] = Lerp(a[i], b[i], wi);
    }
}
