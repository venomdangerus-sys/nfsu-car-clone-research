// Fix for: Speed.exe STATUS_STACK_BUFFER_OVERRUN (0xC0000409) crash deep
// inside Career loading, downstream of the CarTypeInfo lookup. Traced via
// a full memory dump (WER LocalDumps) and manual call-chain verification:
// the crash is a /GS stack-cookie failure inside a shared CRT-style text
// formatter, reached from a description-cache-building function at
// 0x0058C3B0 that unconditionally tries to build a full description the
// first time a given car's cache slot is touched -- regardless of the
// "category" checks used elsewhere in this same area (sites 7/8/9/13 in
// TrackLoadWorldNullGuard.cpp).
//
// Root cause at this specific site: 0x0058C470 ("mov eax,[edi]") reads a
// per-instance car-type index with NO bounds check, then at 0x0058C478
// multiplies it by the CarTypeInfo stride (0xC90) and adds the catalog
// base (ds:0x00734588), caching the resulting pointer. When the index is
// garbage (the same class of corrupt per-instance index documented
// throughout this investigation), the cached pointer is wild; later code
// (0x0058BB50 and friends) treats it as a real CarTypeInfo and formats a
// "description" from whatever garbage it points to, overflowing a shared
// ~0xF80-byte scratch buffer used throughout the game for text formatting.
//
// Fix: a software breakpoint at 0x0058C470 (restore+single-step+re-arm,
// the same safe pattern used by this project's earlier diagnostic
// probes) reads edi's index BEFORE the multiply; if it is not a
// plausible catalog index (0..199), it substitutes 0 (CarTypeInfo[0], a
// real stock record) so the cache ends up pointing at valid data instead
// of a wild address. Never touches memory other than the CPU register
// state; never modifies the catalog itself.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kTargetRva = 0x0058C470 - kImageBase;
static const uint8_t kOriginalByte = 0x8B; // mov eax,[edi]
static const uint32_t kMaxPlausibleIndex = 199;

static uint8_t* g_target = nullptr;
static volatile bool g_armed = false;
static FILE* g_log = nullptr;

static void log_line(const char* msg) {
    if (!g_log) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(g_log, "%04d-%02d-%02d %02d:%02d:%02d.%03d %s\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    fflush(g_log);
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
        uint32_t idx = 0;
        bool ok = readable_dword((void*)(uintptr_t)ctx->Edi, &idx);
        if (ok && idx > kMaxPlausibleIndex) {
            char msg[160];
            sprintf(msg, "CLAMPED: [edi=0x%08X] index=%u (implausible) -> forcing cached lookup to index 0",
                    (unsigned)ctx->Edi, idx);
            log_line(msg);
            *(uint32_t*)(uintptr_t)ctx->Edi = 0;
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
        wchar_t dir[MAX_PATH];
        const wchar_t* userProfile = _wgetenv(L"USERPROFILE");
        if (userProfile) {
            swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs", userProfile);
            CreateDirectoryW(dir, nullptr);
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"%ls\\CarCacheIndexClamp.log", dir);
            _wfopen_s(&g_log, path, L"a");
        }
        if (!exact_exe()) {
            log_line("REFUSED: executable path/hash/size/base mismatch, not arming");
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
        log_line("ARMED: clamping car-cache index at 0x0058C470 before it can produce a wild CarTypeInfo pointer");
    }
    return TRUE;
}
