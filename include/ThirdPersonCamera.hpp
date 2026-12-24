#pragma once

#include <raylib.h>

// Kamera TPP "zza pleców": orbituje wokół postaci, yaw/pitch sterowane myszą lub prawą gałką.
class ThirdPersonCamera {
public:
    float yaw      = 0.0f;   // rad, 0 = kamera patrzy w +Z
    float pitch    = 0.35f;  // rad, >0 = kamera nad postacią, patrzy w dół
    float distance = 5.5f;
    float minDistance = 2.5f, maxDistance = 12.0f;
    float minPitch = -0.15f, maxPitch = 1.25f;
    float targetHeight = 1.5f;     // na jakiej wysokości nad stopami celuje kamera
    float shoulderOffset = 0.0f;   // >0 przesuwa kamerę w prawo (widok "przez ramię")
    float followSharpness = 12.0f; // im większe, tym ciaśniej kamera trzyma się postaci

    // --- celowanie z broni palnej: bliżej, nad prawym ramieniem ---
    float aimDistance = 2.3f, aimShoulder = 0.75f, aimFov = 45.0f;
    float aimMinPitch = -0.6f;     // przy celowaniu można patrzeć wyżej
    float aimSharpness = 14.0f;    // jak szybko kamera przechodzi za ramię i wraca
    float shoulderRoom = 1.0f;     // 0..1, ile miejsca jest po prawej (mniej przy ścianie)
    void SetAim(bool on);
    bool IsAiming() const { return aiming_; }
    // Obraca kamerę tak, żeby środek ekranu trafiał w punkt (k 0..1 = jaką część drogi teraz)
    void TurnTo(Vector3 point, float k);

    void Init(Vector3 targetPos, float initialYaw);
    void Update(Vector3 targetPos, Vector2 lookDelta, float zoom, float dt);

    // Po Update: przysuwa kamerę do postaci, gdy za plecami jest ściana (clear 0..1 = wolna część drogi).
    // Przysuwa od razu, odsuwa płynnie
    void PullIn(float clear, float dt);

    // Kierunki płaskie (XZ) do przeliczania sterowania względem kamery
    Vector3 Forward() const;
    Vector3 Right() const;

    const Camera3D& Get() const { return cam_; }

private:
    Camera3D cam_{};
    Vector3 smoothTarget_{0, 0, 0};
    float pull_ = 1.0f;
    bool aiming_ = false;
    float aimW_ = 0.0f;
    float restPitch_ = 0.35f;   // pochylenie sprzed celowania, wraca po nim
    bool restoring_ = false;
};
