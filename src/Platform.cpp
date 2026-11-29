#include "Platform.hpp"

#include <raylib.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// Pętla gry działa jak na desktopie (while), a ASYNCIFY zawiesza ją do następnej klatki przeglądarki.
EM_ASYNC_JS(void, WaitForAnimationFrame, (), {
    await new Promise(resolve => requestAnimationFrame(resolve));
});

// raylib 6.x w przeglądarce nie ustawia IsCursorHidden() po przechwyceniu myszy - pytamy przeglądarkę wprost
EM_JS(int, BrowserPointerLocked, (), {
    return document.pointerLockElement ? 1 : 0;
});

// Mysz zbierana przez web/shell.html (Module.mouse); każde wywołanie zwraca i zeruje zebrane wartości
EM_JS(void, TakeBrowserMouse, (float* out), {
    const m = Module.mouse;
    if (!m) { for (let i = 0; i < 9; ++i) HEAPF32[(out >> 2) + i] = 0; return; }
    const v = [m.dx, m.dy, m.wheel,
               (m.down & 1) ? 1 : 0, (m.down & 4) ? 1 : 0, (m.down & 2) ? 1 : 0,
               (m.pressed & 1) ? 1 : 0, (m.pressed & 4) ? 1 : 0, (m.pressed & 2) ? 1 : 0];
    for (let i = 0; i < 9; ++i) HEAPF32[(out >> 2) + i] = v[i];
    m.dx = 0; m.dy = 0; m.wheel = 0; m.pressed = 0;
});
#endif

namespace platform {

namespace {
bool g_wantsCursorLock = false;
}

bool NextFrame()
{
#if defined(__EMSCRIPTEN__)
    WaitForAnimationFrame();
    return true;
#else
    return !WindowShouldClose();
#endif
}

void LockCursor()
{
    g_wantsCursorLock = true;
#if defined(__EMSCRIPTEN__)
    // Strona (web/shell.html) przechwytuje mysz przy kliknięciu w canvas, gdy gra tego chce
    EM_ASM(Module.wantsPointerLock = true;);
#endif
    DisableCursor();
}

void UnlockCursor()
{
    g_wantsCursorLock = false;
#if defined(__EMSCRIPTEN__)
    EM_ASM(Module.wantsPointerLock = false;);
#endif
    EnableCursor();
}

bool WantsCursorLock() { return g_wantsCursorLock; }

bool CursorLockLost()
{
#if defined(__EMSCRIPTEN__)
    return g_wantsCursorLock && !BrowserPointerLocked();
#else
    return false;
#endif
}

MouseFrame PollMouse()
{
    MouseFrame m;
#if defined(__EMSCRIPTEN__)
    // kolejność przycisków w przeglądarce: 0 lewy, 1 środkowy, 2 prawy -> tu: 0 lewy, 1 prawy, 2 środkowy
    float v[9];
    TakeBrowserMouse(v);
    m.dx = v[0];
    m.dy = v[1];
    m.wheel = v[2];
    for (int i = 0; i < 3; ++i) {
        m.down[i] = v[3 + i] != 0.0f;
        m.pressed[i] = v[6 + i] != 0.0f;
    }
#else
    const Vector2 d = GetMouseDelta();
    m.dx = d.x;
    m.dy = d.y;
    m.wheel = GetMouseWheelMove();
    const int buttons[3] = {MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE};
    for (int i = 0; i < 3; ++i) {
        m.down[i] = IsMouseButtonDown(buttons[i]);
        m.pressed[i] = IsMouseButtonPressed(buttons[i]);
    }
#endif
    return m;
}

} // namespace platform
