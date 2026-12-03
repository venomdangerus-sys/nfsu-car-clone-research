// Fix for: Speed.exe crashes (0xC0000005) a few seconds after the FE window
// and Direct3D device are created, in the "R.G. Mechanics" repack copy at
// C:\Games\R.G. Mechanics -- копия\Need for Speed Underground (a different
// Speed.exe build than the project's main "NFSU Graphics Menu Test" install
// -- different timestamp/size/hash, so none of that install's hardcoded
// addresses apply here; this is a new, separate guard for this build only).
//
// Confirmed via Windows Event Viewer (reproducible, same fault address every
// time: 0xC0000005 at Speed.exe+0x19F5E7, i.e. VA 0x0059F5E7) and via
// WER LocalDumps + MinidumpAnalyze.exe (same tool used throughout this
// project): ExceptionRecord Param[0]=0 (read), Param[1]=0xFFFFFFF8.
//
// Faulting instruction at 0x0059F5E7: mov ecx,[ebx+eax*8] -- the midpoint
// dereference of a binary search over a sorted 8-byte-stride table. ebx is
// the table base (ds:0x00734994) and the search range is derived from a
// count at ds:0x0073498C. When that count is 0 (table not yet populated at
// this point in startup), "dec esi" underflows 0 to 0xFFFFFFFF, "shr eax,1"
// gives eax=0x7FFFFFFF, and eax*8 truncates (mod 2^32) to exactly
// 0xFFFFFFF8 -- matching Param[1] exactly, confirming this is the fault and
// not a coincidence. With ebx also 0 (table unallocated), the final address
// is 0 + 0xFFFFFFF8 = 0xFFFFFFF8.
//
// Full disassembly of the function (0x0059F5D0-0x0059F642) shows it already
// has its own genuine "key not found" exit: when the search range is
// exhausted (eax==edi, checked at 0x0059F607/0x0059F609), it jumps to
// 0x0059F63C, which does `pop edi; pop esi; pop ebp; xor eax,eax; pop ebx;
// ret` -- returning 0. Both call sites of this function (0x0059F650 and
// 0x0059F690) explicitly handle a 0 return by retrying the same lookup with
// a hardcoded fallback key (0xC01A6F63), so "not found" is an intended,
// well-exercised outcome here, not an untested edge case. Redirecting the
// fault straight to 0x0059F63C is safe: the stack is in the exact same
// shape there as at the fault site (both are reached after the function's
// own ebx/ebp/esi/edi prologue pushes, with nothing pushed or popped in
// between), so jumping there is equivalent to the search having legitimately
// found nothing.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\R.G. Mechanics \u2014 \u043a\u043e\u043f\u0438\u044f\\Need for Speed Underground\\Speed.exe";
static const DWORD kExpectedSize = 3183036;
// Updated 2026-12-03 after CarCountBoundTool.Patch() flipped 12 single
// bytes (cmp eax,0x23 -> cmp eax,0x24) in this exe to admit one more car
// into the resolver scan; no code was added/removed/moved, so every
// address below is unaffected -- only this hash needed to change.
static const char kExpectedSha256[] = "F83A42734C6D69367DCC75DF99D4AF0DF5027D8F86D5D877168F0D9892A9937F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kFaultVA = 0x0059F5E7;
static const uintptr_t kSkipTargetVA = 0x0059F63C;
static const uint8_t kExpectedFaultBytes[3] = { 0x8B, 0x0C, 0xC3 };

// Second, downstream site: 0x004AAB90 ("mov al,[esi+ecx*1]"), reached right
// after the lookup above. The caller at 0x004AAB61/0x004AABA1 looks up a
// string by key, and on a 0 (not-found) result already retries with a
// hardcoded fallback key (0xC01A6F63) -- exactly the pattern the comment
// above the first site described. But with the table still empty, BOTH the
// real key and the fallback key return 0, and this byte-copy loop then
// dereferences that 0 as if it were a valid string pointer (esi was
// computed as string_ptr - buffer_addr, so esi+ecx == string_ptr == 0 on
// the first iteration). ecx here is always the destination stack buffer's
// own address (lea ecx,[esp+4]), so it is always safe to write to. Writing
// a single NUL byte there and jumping to the loop's own shared exit
// (0x004AABDF, where both copy loops already converge once finished) is
// equivalent to the lookup having legitimately returned an empty string --
// the same kind of "finish the copy as empty" recovery as site4 in the main
// project's TrackLoadWorldNullGuard.cpp.
static const uintptr_t kFaultVA2 = 0x004AAB90;
static const uintptr_t kSkipTargetVA2 = 0x004AABDF;
static const uint8_t kExpectedFaultBytes2[3] = { 0x8A, 0x04, 0x0E };

// Third site: 0x004AABD0, the exact same shape as site2 one instruction
// earlier ("mov al,[esi+ecx*1]") but for the SECOND string copy in this same
// function (key 0xD87133BD instead of 0xD87133BC) -- it shares the same
// 0x004AABDF exit. Same cause, same fix.
static const uintptr_t kFaultVA3 = 0x004AABD0;
static const uintptr_t kSkipTargetVA3 = 0x004AABDF;
static const uint8_t kExpectedFaultBytes3[3] = { 0x8A, 0x04, 0x0E };

static FILE* g_log = nullptr;

static void log_line(const char* msg) {
    if (!g_log) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(g_log, "%04d-%02d-%02d %02d:%02d:%02d.%03d %s\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    fflush(g_log);
}

static LONG CALLBACK veh_handler(PEXCEPTION_POINTERS info) {
    PEXCEPTION_RECORD rec = info->ExceptionRecord;
    PCONTEXT ctx = info->ContextRecord;

    if (rec->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;

    if ((uintptr_t)rec->ExceptionAddress == kFaultVA) {
        const uint8_t* at = (const uint8_t*)kFaultVA;
        bool bytesMatch = true;
        for (int i = 0; i < 3; i++) {
            if (at[i] != kExpectedFaultBytes[i]) { bytesMatch = false; break; }
        }
        char msg[220];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED: fault at 0x%08X (empty-table binary search, ebx=0x%08X esi=0x%08X), redirecting to 0x%08X",
                    (unsigned)kFaultVA, (unsigned)ctx->Ebx, (unsigned)ctx->Esi, (unsigned)kSkipTargetVA);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED: fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if ((uintptr_t)rec->ExceptionAddress == kFaultVA2) {
        const uint8_t* at = (const uint8_t*)kFaultVA2;
        bool bytesMatch = true;
        for (int i = 0; i < 3; i++) {
            if (at[i] != kExpectedFaultBytes2[i]) { bytesMatch = false; break; }
        }
        char msg[220];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site2): fault at 0x%08X (empty string copy, ecx=0x%08X), writing NUL and redirecting to 0x%08X",
                    (unsigned)kFaultVA2, (unsigned)ctx->Ecx, (unsigned)kSkipTargetVA2);
            log_line(msg);
            *(uint8_t*)(uintptr_t)ctx->Ecx = 0;
            ctx->Eip = (DWORD)kSkipTargetVA2;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site2): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA2);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if ((uintptr_t)rec->ExceptionAddress == kFaultVA3) {
        const uint8_t* at = (const uint8_t*)kFaultVA3;
        bool bytesMatch = true;
        for (int i = 0; i < 3; i++) {
            if (at[i] != kExpectedFaultBytes3[i]) { bytesMatch = false; break; }
        }
        char msg[220];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site3): fault at 0x%08X (empty string copy, ecx=0x%08X), writing NUL and redirecting to 0x%08X",
                    (unsigned)kFaultVA3, (unsigned)ctx->Ecx, (unsigned)kSkipTargetVA3);
            log_line(msg);
            *(uint8_t*)(uintptr_t)ctx->Ecx = 0;
            ctx->Eip = (DWORD)kSkipTargetVA3;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site3): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA3);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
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
            swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\RGMechanicsNullGuard\\logs", userProfile);
            CreateDirectoryW(dir, nullptr);
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"%ls\\RGMechanicsBinaryLookupGuard.log", dir);
            g_log = _wfopen(path, L"a");
        }
        if (!exact_exe()) {
            log_line("TARGET MISMATCH: not the expected R.G. Mechanics Speed.exe (size/hash/path); guard not armed.");
            return TRUE;
        }
        AddVectoredExceptionHandler(1, veh_handler);
        log_line("ARMED: watching for access violation at 0x0059F5E7 (empty-table binary search) and 0x004AAB90 (empty string copy)");
    }
    return TRUE;
}
