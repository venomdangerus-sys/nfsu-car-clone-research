#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// The ASI loader enumerates every *.asi in the game's scripts directory.
// This inert DLL replaces the retained unsafe probe copy in that directory
// when Windows denies renaming/deletion. It deliberately installs no hooks.
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(instance);
    return TRUE;
}
