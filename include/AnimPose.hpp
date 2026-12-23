#pragma once

#include <raylib.h>
#include <string>
#include <vector>

// Narzędzia do mieszania animacji szkieletowych na poziomie kości.
//
// Raylib trzyma klatki animacji jako transformacje GLOBALNE (w przestrzeni modelu).
// Żeby np. nogi brać z chodu, a ręce z ataku, zamieniamy je na lokalne (względem rodzica),
// mieszamy per kość i składamy z powrotem w globalne.
using LocalPose = std::vector<Transform>;

class AnimLibrary {
public:
    bool Build(const Model& model, const ModelAnimation* anims, int animCount);

    int BoneCount() const { return boneCount_; }
    int BoneIndex(const char* name) const;
    int Parent(int bone) const { return parents_[bone]; }

    int Find(const char* animName) const;
    float Length(int anim) const;  // w klatkach raylib (60 kl./s)

    // Przygotowuje animację do zapętlenia: usuwa powtórzoną pozę, na której postać zamierała co cykl
    void MakeLoop(int anim);

    // Próbka animacji w danej klatce (z interpolacją), jako poza lokalna
    void Sample(int anim, float frame, bool loop, LocalPose& out) const;

    const LocalPose& BindLocal() const { return bindLocal_; }

    // Lokalne -> globalne (przestrzeń modelu)
    void ToGlobal(const LocalPose& local, std::vector<Transform>& global) const;

private:
    int boneCount_ = 0;
    std::vector<int> parents_;
    std::vector<std::string> names_;
    std::vector<std::string> animNames_;
    std::vector<std::vector<LocalPose>> frames_;  // [anim][klatka] -> poza lokalna
    LocalPose bindLocal_;

    void GlobalToLocal(const Transform* global, LocalPose& out) const;
};

// Operacje na pozach
void BlendPose(LocalPose& a, const LocalPose& b, float w);                 // a = lerp(a, b, w)
void BlendPoseMasked(LocalPose& a, const LocalPose& b, float w, const std::vector<float>& mask);
Matrix TransformToMatrix(const Transform& t);
