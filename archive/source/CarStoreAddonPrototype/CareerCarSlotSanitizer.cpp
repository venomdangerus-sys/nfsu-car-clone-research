// Fix for: Speed.exe crashes during Career loading (0x00449002 and a
// cascade of similar crashes elsewhere, e.g. 0x00575975) caused by a car
// slot in the shared slot array (ds:0x0078A418 base, ds:0x0078A41C count,
// stride 0xC90) whose flag byte at [slot+0x16] is 0 ("process me") while
// its index field at [slot+0x10] holds leftover/garbage data (observed:
// slot 0, index 4293264772 -- nowhere near a plausible slot count).
//
// Every other slot observed was either flag!=0 (engine already skips it)
// or flag==0 with a sane index==0. Rather than patching every consumer
// of this bad slot one at a time (confirmed to be more than one site),
// this sanitizes the DATA itself, once, right before the vulnerable
// track-loading walk begins: for any slot with flag==0 and an
// implausibly large index (>1000, far beyond the ~16-slot array itself),
// set its flag to 1 -- the exact same value the engine already uses to
// mean "skip this slot", used by slots 2/3/6/9 in the observed dump.
// This never touches slots that already look valid, and never invents a
// new code path; it only pre-empts the single corrupt entry using the
// engine's own existing "skip" convention.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kTargetRva = 0x00448FCD - kImageBase;
static const uint8_t kOriginalByte = 0xA1;
static const uintptr_t kCountVA = 0x0078A41C;
static const uintptr_t kBaseVA = 0x0078A418;
static const uintptr_t kSlotStride = 0xC90;
static const uint32_t kSaneIndexMax = 1000;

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
        uint32_t count = 0, base = 0;
        readable_dword((void*)kCountVA, &count);
        readable_dword((void*)kBaseVA, &base);

        if (base != 0 && count > 0 && count < 500) {
            uint32_t carInfoBase = 0;
            readable_dword((void*)0x00734588, &carInfoBase);

            for (uint32_t i = 0; i < count; i++) {
                uintptr_t rec_addr = (uintptr_t)base + i * kSlotStride;
                uint8_t* flagPtr = (uint8_t*)(rec_addr + 0x16);
                uint32_t idx10 = 0;
                if (!readable_dword((void*)(rec_addr + 0x10), &idx10)) continue;

                char nameBuf[16] = "?";
                if (carInfoBase != 0 && idx10 < 100) {
                    uintptr_t carRec = (uintptr_t)carInfoBase + idx10 * 0xC90;
                    MEMORY_BASIC_INFORMATION mbi;
                    if (VirtualQuery((void*)carRec, &mbi, sizeof(mbi)) != 0 && mbi.State == MEM_COMMIT) {
                        memcpy(nameBuf, (void*)carRec, 15);
                        nameBuf[15] = 0;
                        for (int k = 0; k < 15; k++) { if (nameBuf[k] < 32 || nameBuf[k] > 126) { nameBuf[k] = 0; break; } }
                    }
                }

                char dumpMsg[200];
                sprintf(dumpMsg, "SLOT_DUMP[%u] addr=%08X flag16=%u index10=%u name=%s",
                        i, (unsigned)rec_addr, *flagPtr, idx10, nameBuf);
                log_line(dumpMsg);

                if (*flagPtr == 0 && idx10 > kSaneIndexMax) {
                    char msg[160];
                    sprintf(msg, "SANITIZED: slot[%u] addr=%08X had flag16=0 index10=%u (implausible) -> flag16 set to 1 (skip)",
                            i, (unsigned)rec_addr, idx10);
                    log_line(msg);
                    *flagPtr = 1;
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
            swprintf(path, MAX_PATH, L"%ls\\CareerCarSlotSanitizer.log", dir);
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
        log_line("ARMED: will sanitize car-slot array at 0x00448FCD before the vulnerable walk");
    }
    return TRUE;
}
