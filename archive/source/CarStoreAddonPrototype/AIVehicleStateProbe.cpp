// Diagnostic probe: is the AIActionTypeGateFix patch actually reaching the
// vehicle+0x28==2 gate, and what value does vehicle+0x28 hold for frozen AI?
//
// Installs a classic software breakpoint (INT3 via VEH, restore+single-step
// +re-arm) at 0x005835C1 (right after the actionType1f8 gate removed by
// AIActionTypeGateFix.asi). On every hit, logs the vehicle pointer (= [ebp+4]
// at that point) and the DWORD at vehicle+0x28 (the state this code compares
// against 2) and vehicle+0x34 (current behavior-object pointer).
//
// Read-only diagnostic: never changes any value, only observes.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kTargetRva = 0x005835C1 - kImageBase;
static const uint8_t kOriginalByte = 0x8B;

static uint8_t* g_target = nullptr;
static volatile bool g_armed = false;
static CRITICAL_SECTION g_logLock;
static FILE* g_logFile = nullptr;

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
        char msg[256];
        uint32_t vehiclePtr = 0;
        bool haveVehicle = readable_dword((void*)(ctx->Ebp + 4), &vehiclePtr);
        if (haveVehicle && vehiclePtr != 0) {
            uint32_t state28 = 0, behavior34 = 0;
            bool haveState = readable_dword((void*)(uintptr_t)(vehiclePtr + 0x28), &state28);
            bool haveBehavior = readable_dword((void*)(uintptr_t)(vehiclePtr + 0x34), &behavior34);
            char stateStr[16], behaviorStr[16];
            if (haveState) sprintf(stateStr, "%u", state28); else sprintf(stateStr, "unreadable");
            if (haveBehavior) sprintf(behaviorStr, "%08X", behavior34); else sprintf(behaviorStr, "unreadable");
            sprintf(msg, "HIT ebp=%08X vehicle=%08X state28=%s behavior34=%s", (unsigned)ctx->Ebp, vehiclePtr, stateStr, behaviorStr);
        } else {
            sprintf(msg, "HIT vehicle=unreadable ebp=%08X", (unsigned)ctx->Ebp);
        }
        log_line(msg);

        ctx->Eip = (DWORD)(uintptr_t)g_target;
        *g_target = kOriginalByte;
        ctx->EFlags |= 0x100; // TF: single-step over the restored instruction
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
            swprintf(path, MAX_PATH, L"%ls\\AIVehicleStateProbe.log", dir);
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
        log_line("ARMED: breakpoint at 0x005835C1 (post actionType1f8 gate)");
    }
    return TRUE;
}
