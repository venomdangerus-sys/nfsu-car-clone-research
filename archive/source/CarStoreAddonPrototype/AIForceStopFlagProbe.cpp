// Diagnostic probe: logs the global flags that gate AICarController::Tick's
// forced-type-7 branch (0x0044B8CF: if ds:0x736090 != 0, the controller is
// forced to keep requesting action type 7 "stop" forever, instead of calling
// the real next-action logic at 0x44BC30). Also logs ds:0x7360B8, which
// gates an equivalent bypass inside AI_COMMAND_BUILD (0x0044C596).
//
// Read-only: samples both globals once per second and appends to a log.
// Never writes game memory.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kFlag736090 = 0x00736090;
static const uintptr_t kFlag7360B8 = 0x007360B8;
static const uintptr_t kStrategyPoolPtr = 0x0073609C;
static const uintptr_t kActionPoolPtr = 0x00736098;

static FILE* g_log = nullptr;

static void log_line(const char* msg) {
    if (!g_log) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(g_log, "%04d-%02d-%02d %02d:%02d:%02d.%03d %s\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    fflush(g_log);
}

static bool exact_exe() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    if (lstrcmpiW(path, kExePathW) != 0) return false;
    if (GetModuleHandleW(nullptr) != (HMODULE)kImageBase) return false;

    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    GetFileSizeEx(hFile, &size);
    if ((DWORD)size.QuadPart != kExpectedSize) { CloseHandle(hFile); return false; }

    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    bool ok = false;
    if (CryptAcquireContextW(&hProv, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        if (CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
            BYTE buf[65536];
            DWORD read = 0;
            while (ReadFile(hFile, buf, sizeof(buf), &read, nullptr) && read > 0) {
                CryptHashData(hHash, buf, read, 0);
            }
            BYTE digest[32];
            DWORD digestLen = sizeof(digest);
            if (CryptGetHashParam(hHash, HP_HASHVAL, digest, &digestLen, 0) && digestLen == 32) {
                char hex[65];
                for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02X", digest[i]);
                hex[64] = 0;
                ok = (lstrcmpiA(hex, kExpectedSha256) == 0);
            }
            CryptDestroyHash(hHash);
        }
        CryptReleaseContext(hProv, 0);
    }
    CloseHandle(hFile);
    return ok;
}

static bool readable(const void* addr, uint32_t* out) {
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_EXECUTE)) return false;
    *out = *(const uint32_t*)addr;
    return true;
}

static DWORD WINAPI watch_thread(LPVOID) {
    for (;;) {
        Sleep(1000);
        uint32_t v736090 = *(volatile uint32_t*)kFlag736090;
        uint32_t v7360b8 = *(volatile uint32_t*)kFlag7360B8;
        uint32_t strategyPool = *(volatile uint32_t*)kStrategyPoolPtr;
        uint32_t actionPool = *(volatile uint32_t*)kActionPoolPtr;
        char msg[256];
        if (strategyPool != 0) {
            uint32_t freelist = 0, flags = 0, count = 0, maxcount = 0;
            readable((void*)(uintptr_t)(strategyPool + 0x10), &freelist);
            readable((void*)(uintptr_t)(strategyPool + 0x14), &flags);
            readable((void*)(uintptr_t)(strategyPool + 0x18), &count);
            readable((void*)(uintptr_t)(strategyPool + 0x1c), &maxcount);
            sprintf(msg, "[AIForceStopFlagProbe] flag736090=%u flag7360B8=%u strategyPool=%08X freelist=%08X flags=%08X count=%u max=%u",
                    v736090, v7360b8, strategyPool, freelist, flags, count, maxcount);
        } else {
            sprintf(msg, "[AIForceStopFlagProbe] flag736090=%u flag7360B8=%u strategyPool=NULL actionPool=%08X",
                    v736090, v7360b8, actionPool);
        }
        log_line(msg);
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t dir[MAX_PATH];
        const wchar_t* userProfile = _wgetenv(L"USERPROFILE");
        if (userProfile) {
            swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs", userProfile);
            CreateDirectoryW(dir, nullptr);
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"%ls\\AIForceStopFlagProbe.log", dir);
            _wfopen_s(&g_log, path, L"a");
        }
        if (!exact_exe()) {
            log_line("REFUSED: executable path/hash/size/base mismatch");
            return TRUE;
        }
        log_line("ACTIVE: watching ds:0x736090 and ds:0x7360B8 every 1s");
        CreateThread(nullptr, 0, watch_thread, nullptr, 0, nullptr);
    }
    return TRUE;
}
