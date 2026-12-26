#pragma once

#include <raylib.h>

// Portal na arenę bossa i z powrotem: świecący pierścień, w który gracz musi wejść.
// Kiedy się otwiera, decyduje EnemyPool (OpenGate), a co się dzieje po wejściu, main.
class Portal {
public:
    void Open(Vector3 position, float yaw);  // yaw: w którą stronę patrzy
    void Close() { open_ = false; }
    bool IsOpen() const { return open_; }
    Vector3 Position() const { return pos_; }
    Vector3 Center() const;                  // środek pierścienia, dla napisów

    bool Update(Vector3 player, float dt);   // true = gracz właśnie wszedł
    void Draw() const;

private:
    bool open_ = false;
    Vector3 pos_{0, 0, 0};
    float yaw_ = 0.0f;
    float t_ = 0.0f;
};
