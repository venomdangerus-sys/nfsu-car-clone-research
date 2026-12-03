// Fix for: AI opponents freeze in Quick Race (Speed.exe AICarController dispatch).
//
// Root cause (confirmed by static disassembly of Speed.exe):
//   0x005835AC..0x005835CF only calls 0x00426110 (AI "enter driving state" —
//   creates/activates the per-vehicle drive-behavior object and advances
//   vehicle+0x28 from state 2 to state 3) when action->actionType(+0x1F8)
//   equals 9, 1 or 3. Stuck AI opponents have actionType1f8 == 7, so the
//   call is always skipped and the drive-behavior object is never created.
//
// Fix: turn the conditional jump at 0x005835BF (JNE, 2 bytes: 75 13) into
// a 2-byte NOP, in place. Same length, same location, nothing downstream
// moves — this just removes the "actionType must be 9/1/3" gate so the
// existing "vehicle+0x28 == 2" check below still guards the call, but any
// actionType value (including the observed stuck value 7) can now reach it.
//
// Safety: only patches if the exact exe path/hash/size/imagebase match and
// the two bytes at the target address are exactly 75 13 (JNE) beforehand.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kPatchRva = 0x005835BF - kImageBase;
static const uint8_t kExpectedBytes[2] = { 0x75, 0x13 };
static const uint8_t kPatchedBytes[2] = { 0x90, 0x90 };

static void log_line(const char* msg) {
    wchar_t dir[MAX_PATH];
    const wchar_t* userProfile = _wgetenv(L"USERPROFILE");
    if (!userProfile) return;
    swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs", userProfile);
    CreateDirectoryW(dir, nullptr);
    wchar_t path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%ls\\AIActionTypeGateFix.log", dir);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"a") == 0 && f) {
        fprintf(f, "%s\n", msg);
        fclose(f);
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

static void apply_patch() {
    uint8_t* target = (uint8_t*)kImageBase + kPatchRva;

    if (target[0] != kExpectedBytes[0] || target[1] != kExpectedBytes[1]) {
        char msg[256];
        sprintf(msg, "ABORT: bytes at 0x%p are %02X %02X, expected %02X %02X",
                target, target[0], target[1], kExpectedBytes[0], kExpectedBytes[1]);
        log_line(msg);
        return;
    }

    DWORD oldProtect = 0;
    if (!VirtualProtect(target, 2, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        log_line("ABORT: VirtualProtect failed");
        return;
    }
    target[0] = kPatchedBytes[0];
    target[1] = kPatchedBytes[1];
    DWORD dummy;
    VirtualProtect(target, 2, oldProtect, &dummy);
    FlushInstructionCache(GetCurrentProcess(), target, 2);

    log_line("PATCHED: 0x005835BF JNE -> NOP NOP (AI actionType1f8 gate removed, ecx=3 call to 0x00426110 now reachable for all action types)");
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (exact_exe()) {
            apply_patch();
        } else {
            log_line("REFUSED: executable path/hash/size/base mismatch, not patching");
        }
    }
    return TRUE;
}
