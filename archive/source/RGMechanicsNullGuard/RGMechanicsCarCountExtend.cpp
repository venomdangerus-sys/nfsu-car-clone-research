// Extends the retail car-count bound (35, 0x23) to 36 (0x24) at every
// verified occurrence of the compiler-duplicated "find CarTypeInfo by model
// hash" routine in this specific R.G. Mechanics Speed.exe build (size
// 3183036, SHA-256 1B232D7A5BCF3D2FE8E1F816F8AF185308F450280DE1EDAF8CE8F933
// F83EBBF6 -- same target() gate as RGMechanicsBinaryLookupGuard.cpp).
//
// Each site has the identical shape (confirmed via objdump across all 7):
//   xor eax,eax
//   lea ecx,[esi+0xD0]      ; esi = ds:0x734AE8 (CarTypeInfo array base),
//                           ; +0xD0 is the model-hash field, stride 0xC90
//   loop:
//   cmp [ecx],edx           ; edx = the model hash being searched for
//   je found
//   inc eax                ; eax = index
//   add ecx,0xC90
//   cmp eax,0x23            ; <-- bound: only scans the stock 35 records
//   jl loop
//   xor eax,eax             ; not found
//
// This is the game's own "resolve model hash -> CarTypeInfo index" utility,
// used broadly (profile/preset resolution, car selection, etc.) -- the
// same class of hardcoded stock-roster-size constant this project has
// repeatedly found and relaxed in the main install's CarStoreAddonPrototype
// .cpp (there: 0x23 -> 0x2D to cover up through the then-current car
// count). Here only one additional car (GT500, CarTypeInfo index 35) was
// added via CarArchiveInstaller's clone mode, so 0x23 -> 0x24 is the
// minimal safe increment: it lets the scan also match index 35 without
// touching any of the other 34 existing comparisons or the array itself.
//
// Patched directly at DLL_PROCESS_ATTACH (not reactively via VEH): each
// site's exact 3 bytes (83 F8 23) are verified before the single byte at
// offset+2 is flipped to 0x24, matching the byte-patch convention already
// used throughout CarStoreAddonPrototype.cpp for the same kind of bound
// relaxation. Nothing else in these functions is touched.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\R.G. Mechanics \u2014 \u043a\u043e\u043f\u0438\u044f\\Need for Speed Underground\\Speed.exe";
static const DWORD kExpectedSize = 3183036;
static const char kExpectedSha256[] = "1B232D7A5BCF3D2FE8E1F816F8AF185308F450280DE1EDAF8CE8F933F83EBBF6";
static const uintptr_t kImageBase = 0x00400000;

static const uintptr_t kSites[] = {
    0x004AC621, 0x004ACC0F, 0x004AD32D,
    0x004BC6FB, 0x004BC92B, 0x004BCA4B,
    0x004C6BBB,
};
static const int kSiteCount = sizeof(kSites) / sizeof(kSites[0]);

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

static void patch_sites() {
    char msg[200];
    for (int i = 0; i < kSiteCount; i++) {
        uint8_t* at = (uint8_t*)kSites[i];
        if (at[0] != 0x83 || at[1] != 0xF8 || at[2] != 0x23) {
            sprintf(msg, "SKIP site %d (0x%08X): unexpected bytes %02X %02X %02X", i, (unsigned)kSites[i], at[0], at[1], at[2]);
            log_line(msg);
            continue;
        }
        DWORD oldProtect = 0;
        if (!VirtualProtect(at, 3, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            sprintf(msg, "SKIP site %d (0x%08X): VirtualProtect failed", i, (unsigned)kSites[i]);
            log_line(msg);
            continue;
        }
        at[2] = 0x24;
        DWORD ignored;
        VirtualProtect(at, 3, oldProtect, &ignored);
        FlushInstructionCache(GetCurrentProcess(), at, 3);
        sprintf(msg, "PATCHED site %d: 0x%08X cmp eax,0x23 -> cmp eax,0x24", i, (unsigned)kSites[i]);
        log_line(msg);
    }
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t dir[MAX_PATH];
        const wchar_t* userProfile = _wgetenv(L"USERPROFILE");
        if (userProfile) {
            swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\RGMechanicsNullGuard\\logs", userProfile);
            CreateDirectoryW(dir, nullptr);
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"%ls\\RGMechanicsCarCountExtend.log", dir);
            g_log = _wfopen(path, L"a");
        }
        if (!exact_exe()) {
            log_line("TARGET MISMATCH: not the expected R.G. Mechanics Speed.exe (size/hash/path); not patching.");
            return TRUE;
        }
        log_line("ARMED: patching 7 car-count-resolver sites from 35 to 36.");
        patch_sites();
    }
    return TRUE;
}
