#pragma once

// Różnice między wersją na Windows a wersją w przeglądarce (Emscripten/WebAssembly)
namespace platform {

#if defined(__EMSCRIPTEN__)
constexpr bool WEB = true;
#else
constexpr bool WEB = false;
#endif

// Czeka na następną klatkę. Zwraca false, gdy gracz zamyka okno (tylko desktop).
// W przeglądarce oddaje sterowanie stronie do requestAnimationFrame (wymaga -sASYNCIFY).
bool NextFrame();

// Przechwycenie myszy do sterowania kamerą / zwolnienie jej
void LockCursor();
void UnlockCursor();
bool WantsCursorLock();

// Przeglądarka: gra chce przechwycić mysz, ale jej nie ma (start albo Esc).
// Przeglądarka pozwala przechwycić mysz tylko po kliknięciu - do tego czasu gra stoi.
// Na desktopie zawsze false.
bool CursorLockLost();

// Stan myszy w tej klatce. Windows: z raylib. Przeglądarka: prosto ze zdarzeń strony
// (web/shell.html) - niezależnie od obsługi myszy w raylib, która przy przechwyconej myszy zawodzi.
struct MouseFrame {
    float dx = 0.0f, dy = 0.0f;  // ruch (piksele)
    float wheel = 0.0f;          // >0 = od siebie
    bool down[3] = {false, false, false};     // 0 lewy, 1 prawy, 2 środkowy
    bool pressed[3] = {false, false, false};  // wciśnięty w tej klatce
};
MouseFrame PollMouse();

} // namespace platform
