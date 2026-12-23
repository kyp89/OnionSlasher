#pragma once

#include <raylib.h>
#include <string>
#include <vector>

#include "AnimPose.hpp"

// Luźne elementy postaci (końce bandany, włosy, wstążki, biust) poruszane sprężynami.
//
// Działa na każdej postaci bez wpisywania jej do kodu: bierze kości o nazwach
// "fiz_<rodzaj>_<łańcuch>_<numer>" (np. fiz_opaska_1_0). Koniec każdej kości to punkt, który sprężyna
// ciągnie do miejsca z modelu; ruch, obrót i skok postaci zostawiają go z tyłu. Kształt z Blendera jest
// kształtem w równowadze. Liczby dla rodzajów: assets/fizyka.ini (F5 w grze).
class SpringBones {
public:
    struct Params {
        float frequency = 1.5f;   // Hz, sztywność (mniej = luźniej)
        float damping = 0.25f;    // 0 = kołysze się bez końca, 1 = wraca bez kołysania
        float drag = 0.4f;        // 0..1, opór powietrza: jak mocno ruch postaci rozwiewa element
        float gravity = 6.0f;     // m/s^2, gdy postać się przechyla albo przewraca
        float maxAngle = 60.0f;   // stopnie odchylenia jednej kości od kształtu z modelu
        float wind = 0.0f;        // m/s^2, lekki ruch w miejscu
        float margin = 0.03f;     // m, odstęp od głowy i tułowia
    };
    static bool LoadSettings(const std::string& path);

    void Build(const Model& model, const AnimLibrary& lib);
    bool Empty() const { return joints_.empty(); }
    // Po przeniesieniu postaci: następna klatka zaczyna od kształtu z modelu
    void Reset() { reset_ = true; }
    // Zmienia w pozie (lokalnej) obroty kości fiz_*. world = macierz, którą rysowana jest postać
    void Update(const AnimLibrary& lib, const Matrix& world, float dt, LocalPose& pose);

private:
    struct Joint {
        int bone, parent;          // indeksy kości modelu
        int parentJoint;           // indeks w joints_ (-1 = zaczep do ciała)
        std::string kind;
        float length;              // jednostki modelu
        float restClearance;       // odstęp końca od ciała w pozie spoczynkowej (jednostki modelu)
        Vector3 head{0, 0, 0}, tip{0, 0, 0}, velocity{0, 0, 0};  // świat
        Vector3 restTip{0, 0, 0};                            // koniec kości w kształcie z modelu (świat)
        Vector3 localDir{0, 1, 0};                           // kierunek względem kształtu z modelu
        float bend = 0.0f;                                   // odchylenie, 1 = największe dozwolone
        Vector3 anchorPrev{0, 0, 0};                         // zaczep w poprzedniej klatce
        Quaternion parentPrev{0, 0, 0, 1};
        Vector3 anchorVelocity{0, 0, 0};                     // m/s, wspólna dla całego łańcucha
        Quaternion rotation{0, 0, 0, 1};                     // wynik (świat)
    };
    std::vector<Joint> joints_;    // rodzice przed dziećmi
    bool reset_ = true;
    float time_ = 0.0f;
    std::vector<Transform> global_;

    // Obrys głowy i tułowia (kość "cialo"): promień dla wysokości i kąta, zmierzony z siatki
    static constexpr int kAngles = 24, kHeights = 48;
    int body_ = -1;
    float hullMin_ = 0.0f, hullStep_ = 0.0f;
    std::vector<float> hull_;
    void MeasureHull(const Model& model);
    float HullRadius(Vector3 bodyLocal) const;
};
