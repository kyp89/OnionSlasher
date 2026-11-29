#include "Platform.hpp"

#include <raylib.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>

// Pętla gry działa jak na desktopie (while), a ASYNCIFY zawiesza ją do następnej klatki przeglądarki.
EM_ASYNC_JS(void, WaitForAnimationFrame, (), {
    await new Promise(resolve => requestAnimationFrame(resolve));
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
    return WEB && g_wantsCursorLock && !IsCursorHidden();
}

} // namespace platform
