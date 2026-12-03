// Diagnostic probe: breakpoint right before the car-slot array loop starts
// (0x00448FCD, inside the function that crashes at 0x00449002 during
// Career loading). At that point, safely dump every slot's own fields
// (flag+0x16, index+0x10) WITHOUT following the second indirection through
// the world pointer that actually crashes. Read-only: never modifies
// memory, never redirects execution.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kTargetRva = 0x00448FCD - kImageBase;
static const uint8_t kOriginalByte = 0xA1; // mov eax, ds:moffs32
static const uintptr_t kCountVA = 0x0078A41C;
static const uintptr_t kBaseVA = 0x0078A418;
static const uintptr_t kSlotStride = 0xC90;

static uint8_t* g_target = nullptr;
static volatile bool g_armed = false;
static volatile LONG g_hitCount = 0;
static FILE* g_log = nullptr;

static void log_line(const char* msg) {
    if (!g_log) return;
    fprintf(g_log, "%s\n", msg);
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

static bool readable_byte(const void* addr, uint8_t* out) {
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_EXECUTE)) return false;
    *out = *(const uint8_t*)addr;
    return true;
}

static LONG CALLBACK veh_handler(PEXCEPTION_POINTERS info) {
    PEXCEPTION_RECORD rec = info->ExceptionRecord;
    PCONTEXT ctx = info->ContextRecord;

    if (rec->ExceptionCode == EXCEPTION_BREAKPOINT && rec->ExceptionAddress == g_target) {
        LONG n = InterlockedIncrement(&g_hitCount);
        if (n <= 20) {
            uint32_t count = 0, base = 0;
            readable_dword((void*)kCountVA, &count);
            readable_dword((void*)kBaseVA, &base);
            char hdr[128];
            sprintf(hdr, "DUMP#%ld count=%u base=%08X", n, count, base);
            log_line(hdr);

            if (base != 0 && count > 0 && count < 500) {
                for (uint32_t i = 0; i < count; i++) {
                    uintptr_t rec_addr = (uintptr_t)base + i * kSlotStride;
                    uint8_t flag16 = 0;
                    uint32_t idx10 = 0;
                    bool haveFlag = readable_byte((void*)(rec_addr + 0x16), &flag16);
                    bool haveIdx = readable_dword((void*)(rec_addr + 0x10), &idx10);
                    char line[160];
                    char f[8], v[16];
                    if (haveFlag) sprintf(f, "%u", flag16); else sprintf(f, "ERR");
                    if (haveIdx) sprintf(v, "%u", idx10); else sprintf(v, "ERR");
                    sprintf(line, "  slot[%u] addr=%08X flag16=%s index10=%s", i, (unsigned)rec_addr, f, v);
                    log_line(line);
                }
            }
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
            swprintf(path, MAX_PATH, L"%ls\\CarSlotArrayDump.log", dir);
            _wfopen_s(&g_log, path, L"a");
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
        log_line("ARMED: breakpoint at 0x00448FCD (car-slot array dump, read-only)");
    }
    return TRUE;
}
