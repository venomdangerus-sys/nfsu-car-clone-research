// Diagnostic probe: breakpoint at entry of 0x0044BC30 (the real
// "next action" decision function called from AICarController::Tick when
// the global bypass flag is zero). At entry, eax = controller pointer.
// Logs controller, controller+0x3F4 (the pending action-request type field
// this function reads/writes), and controller+0x3F8 (current action ptr).
// Read-only: never modifies memory.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kTargetRva = 0x0044BC30 - kImageBase;
static const uint8_t kOriginalByte = 0x51; // push ecx

static uint8_t* g_target = nullptr;
static volatile bool g_armed = false;
static CRITICAL_SECTION g_logLock;
static FILE* g_logFile = nullptr;
static volatile LONG g_hitCount = 0;

static void log_line(const char* msg) {
    if (!g_logFile) return;
    EnterCriticalSection(&g_logLock);
    fprintf(g_logFile, "%s\n", msg);
    fflush(g_logFile);
    LeaveCriticalSection(&g_logLock);
}

static bool readable_dword(const void* addr, uint32_t* out) {
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_EXECUTE)) return false;
    *out = *(const uint32_t*)addr;
    return true;
}

static LONG CALLBACK veh_handler(PEXCEPTION_POINTERS info) {
    PEXCEPTION_RECORD rec = info->ExceptionRecord;
    PCONTEXT ctx = info->ContextRecord;

    if (rec->ExceptionCode == EXCEPTION_BREAKPOINT && rec->ExceptionAddress == g_target) {
        LONG n = InterlockedIncrement(&g_hitCount);
        // Only log the first 200 hits to keep the file bounded.
        if (n <= 200) {
            uint32_t controller = ctx->Eax;
            uint32_t field3f4 = 0, field3f8 = 0, vtable = 0, slot84 = 0, action1f4 = 0;
            bool have3f4 = readable_dword((void*)(uintptr_t)(controller + 0x3F4), &field3f4);
            bool have3f8 = readable_dword((void*)(uintptr_t)(controller + 0x3F8), &field3f8);
            bool haveVt = readable_dword((void*)(uintptr_t)controller, &vtable);
            bool haveSlot = haveVt && readable_dword((void*)(uintptr_t)(vtable + 0x84), &slot84);
            bool haveAction1f4 = have3f8 && field3f8 != 0 && readable_dword((void*)(uintptr_t)(field3f8 + 0x1F4), &action1f4);
            char msg[320];
            char s1[16], s2[16], s3[16], s4[16], s5[16];
            if (have3f4) sprintf(s1, "%u", field3f4); else sprintf(s1, "unreadable");
            if (have3f8) sprintf(s2, "%08X", field3f8); else sprintf(s2, "unreadable");
            if (haveVt) sprintf(s3, "%08X", vtable); else sprintf(s3, "unreadable");
            if (haveSlot) sprintf(s4, "%08X", slot84); else sprintf(s4, "unreadable");
            if (haveAction1f4) sprintf(s5, "%u", action1f4); else sprintf(s5, "unreadable");
            sprintf(msg, "HIT#%ld controller=%08X field3F4=%s field3F8=%s vtable=%s vtable+84=%s action1F4=%s",
                    n, controller, s1, s2, s3, s4, s5);
            log_line(msg);
        }

        ctx->Eip = (DWORD)(uintptr_t)g_target;
        *g_target = kOriginalByte;
        ctx->EFlags |= 0x100;
        g_armed = true;
        return EXCEPTION_CONTINUE_EXECUTION;
    }

    if (rec->ExceptionCode == EXCEPTION_SINGLE_STEP && g_armed) {
        g_armed = false;
        *g_target = 0xCC;
        return EXCEPTION_CONTINUE_EXECUTION;
    }

    return EXCEPTION_CONTINUE_SEARCH;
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

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        InitializeCriticalSection(&g_logLock);
        wchar_t dir[MAX_PATH];
        const wchar_t* userProfile = _wgetenv(L"USERPROFILE");
        if (userProfile) {
            swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs", userProfile);
            CreateDirectoryW(dir, nullptr);
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"%ls\\AIActionRequestProbe.log", dir);
            _wfopen_s(&g_logFile, path, L"a");
        }

        if (!exact_exe()) {
            log_line("REFUSED: executable path/hash/size/base mismatch, not probing");
            return TRUE;
        }

        g_target = (uint8_t*)kImageBase + kTargetRva;
        if (*g_target != kOriginalByte) {
            char msg[128];
            sprintf(msg, "ABORT: byte at target is %02X, expected %02X", *g_target, kOriginalByte);
            log_line(msg);
            return TRUE;
        }

        DWORD oldProtect;
        VirtualProtect(g_target, 1, PAGE_EXECUTE_READWRITE, &oldProtect);
        *g_target = 0xCC;

        AddVectoredExceptionHandler(1, veh_handler);
        log_line("ARMED: breakpoint at 0x0044BC30 entry (real next-action decision)");
    }
    return TRUE;
}
