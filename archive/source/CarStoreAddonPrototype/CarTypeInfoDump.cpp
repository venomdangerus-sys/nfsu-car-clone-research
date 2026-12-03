// Diagnostic probe: once the CarTypeInfo catalog base (ds:0x00734588,
// confirmed from CarStoreAddonPrototype.cpp's own kCarInfoGlobal/
// kCarInfoStride constants) is populated, dump the 30-entry sub-table at
// [record+0x44C] for a sample of stock records (0, 20, 34) and every
// extended record (35..44, the COOPERS/MINI additions physically baked
// into this test folder's GlobalB.lzc) so stock vs added can be compared
// by eye. Read-only: never modifies memory.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kCarInfoGlobal = 0x00734588;
static const uint32_t kCarInfoStride = 0xC90;
static const uint32_t kSubTableOffset = 0x44C;
static const uint32_t kSubTableCount = 30;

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

static void dump_record(uint32_t base, uint32_t index) {
    uint32_t rec = base + index * kCarInfoStride;
    char hdr[64];
    sprintf(hdr, "CarTypeInfo[%u] @ %08X", index, rec);
    log_line(hdr);
    for (uint32_t i = 0; i < kSubTableCount; i++) {
        uint32_t val = 0;
        bool ok = readable_dword((void*)(uintptr_t)(rec + kSubTableOffset + i * 4), &val);
        char line[96];
        if (ok) sprintf(line, "  [%u] +0x%03X = %08X", i, kSubTableOffset + i * 4, val);
        else sprintf(line, "  [%u] +0x%03X = UNREADABLE", i, kSubTableOffset + i * 4);
        log_line(line);
    }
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

static DWORD WINAPI watch_thread(LPVOID) {
    for (int tries = 0; tries < 120; tries++) {
        Sleep(1000);
        uint32_t base = 0;
        if (!readable_dword((void*)kCarInfoGlobal, &base) || base < 0x10000) continue;

        log_line("=== CarTypeInfo catalog base found ===");
        char baseMsg[64];
        sprintf(baseMsg, "base=%08X stride=0x%X", base, kCarInfoStride);
        log_line(baseMsg);

        dump_record(base, 0);
        dump_record(base, 20);
        dump_record(base, 34);
        for (uint32_t idx = 35; idx <= 44; idx++) {
            dump_record(base, idx);
        }
        log_line("=== dump complete ===");
        return 0;
    }
    log_line("TIMEOUT: CarTypeInfo base never became non-null within 120s");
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
            swprintf(path, MAX_PATH, L"%ls\\CarTypeInfoDump.log", dir);
            _wfopen_s(&g_log, path, L"a");
        }
        if (!exact_exe()) {
            log_line("REFUSED: executable path/hash/size/base mismatch");
            return TRUE;
        }
        log_line("ARMED: waiting for CarTypeInfo catalog to load");
        CreateThread(nullptr, 0, watch_thread, nullptr, 0, nullptr);
    }
    return TRUE;
}
