#pragma once

#include <raylib.h>
#include <string>
#include <vector>

#include "SeeThrough.hpp"

// Mapa ułożona w Blenderze (dodatek claude_onionslasher_mapa): assets/mapy/<nazwa>/uklad.mapa + klocki/*.glb.
// Każdy klocek jest wczytany raz i rysowany w wielu miejscach; pomijane jest to, czego kamera nie widzi.
// Ziemia jest płaska (y = 0), kolizje to pudełka i walce oglądane z góry.
class GameMap {
public:
    struct Spot { Vector3 pos; float yaw; };
    struct Air { Color sky = SKYBLUE; float fogStart = 40.0f, fogEnd = 95.0f; };  // niebo i mgła (m od kamery)

    // Która mapa jest wybrana w assets/mapy/mapy.ini ("" = zielona arena)
    static std::string Selected(const std::string& iniPath);

    // Wczytuje mapę od nowa (też po F5). Przy błędzie zostaje to, co było, i zwraca false
    bool Load(const std::string& folder, Shader shader);
    void Unload();
    bool IsLoaded() const { return !objects_.empty(); }
    bool HasGrass() const { return grass_; }
    const Air& Weather() const { return air_; }           // linia "niebo" w uklad.mapa

    void Draw(const Camera3D& cam, float aspect) const;

    // Obiekty zasłaniające gracza robią się półprzezroczyste (opacity = ich krycie, 1 = wyłączone).
    // Raz na klatkę, gdy kamera jest już na miejscu
    void UpdateSeeThrough(const seethrough::Sight& sight, float opacity, float dt);
    void DrawSeeThrough(const Camera3D& cam) const;       // po Draw i po postaciach
    int ObjectCount() const { return (int)objects_.size(); }
    int DrawnObjects() const { return drawn_; }           // w ostatniej klatce (F1)

    Spot Start() const { return start_; }
    const std::vector<Spot>& EnemySpots() const { return enemies_; }

    // --- kolizje ---
    static constexpr float BODY_RADIUS = 0.4f;            // m, promień postaci przy ścianach
    // Ruch postaci z from do to: zatrzymuje na przeszkodach i ślizga się wzdłuż nich
    Vector3 Move(Vector3 from, Vector3 to) const;
    Vector3 PushOut(Vector3 pos) const;
    // Dokąd iść, żeby obejść przeszkodę na drodze do celu. false = droga wolna
    bool Detour(Vector3 from, Vector3 to, Vector3& waypoint) const;
    // Jaka część odcinka (0..1) od from do to jest wolna dla kamery. Przy seeThrough liczą się tylko
    // budynki i niewidoczne ściany: auto, kiosk czy tramwaj zrobi się przezroczysty, więc kamera zostaje na miejscu
    float CameraClear(Vector3 from, Vector3 to, bool seeThrough) const;
    // Jaka część odcinka (0..1) jest wolna dla kuli
    float ShotClear(Vector3 from, Vector3 to) const;

private:
    struct Block { Model model; BoundingBox box; Vector3 center; float radius; };
    struct Object { int block; Matrix transform; Vector3 center; float radius; bool mirrored; float opacity; };
    struct Collider {
        Vector2 c;            // środek (x, z)
        Vector2 axis;         // kierunek boku pudełka
        Vector2 half;         // połowy boków; walec: x = promień
        float y0, y1;
        bool round;
        bool camera;          // zatrzymuje też kamerę
        bool thin;            // należy do widocznego obiektu węższego niż budynek (CameraClear)
        bool Body() const { return y0 < 1.9f && y1 > 0.2f; }  // niski próg i belka nad głową nie przeszkadzają
    };

    std::vector<Block> blocks_;
    std::vector<Object> objects_;
    std::vector<Collider> colliders_;
    std::vector<Spot> enemies_;
    Spot start_{{0.0f, 0.0f, 0.0f}, 0.0f};
    bool grass_ = true;
    Air air_;
    mutable int drawn_ = 0;

    void DrawObject(const Object& o) const;
    bool Hides(const Object& o, const seethrough::Sight& sight) const;
    static Vector2 ToLocal(const Collider& c, Vector2 p);
    static bool Hit(const Collider& c, Vector2 a, Vector2 b, float grow, float& t);
};
