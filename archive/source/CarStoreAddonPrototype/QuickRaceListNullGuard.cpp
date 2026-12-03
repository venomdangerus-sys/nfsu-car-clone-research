#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// NFSU v1.4: FUN_004BC170 scans 0x34-byte Quick Race records. A record
// without a backing row leaves EDX=0. The original comparison at 004BC378
// reads [EDX+8] and crashes. A missing row cannot match ESI, so continue the
// original scan at 004BC37D. All non-null rows retain the original comparison.
namespace {
constexpr uintptr_t kSite = 0x004BC378;
constexpr uintptr_t kNoMatch = 0x004BC37D;
constexpr uintptr_t kMatch = 0x004BC38A;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kExeSha[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr DWORD kExeSize = 3178496;
constexpr uint8_t kOriginal[5] = {0x3B, 0x72, 0x08, 0x74, 0x0D};
HANDLE g_log = INVALID_HANDLE_VALUE;
volatile LONG g_nullCount = 0;
volatile LONG g_logLock = 0;

void write_log(const char* message, DWORD a = 0, DWORD b = 0) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    while (InterlockedCompareExchange(&g_logLock, 1, 0)) Sleep(0);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char line[256]{};
    const int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u %s %08lX %08lX\r\n",
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
        now.wSecond, now.wMilliseconds, message, a, b);
    if (n > 0 && n < static_cast<int>(sizeof(line))) {
        DWORD written = 0;
        WriteFile(g_log, line, static_cast<DWORD>(n), &written, nullptr);
        FlushFileBuffers(g_log);
    }
    InterlockedExchange(&g_logLock, 0);
}

bool target_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, sizeof(path)) ||
        lstrcmpiA(path, kExePath) != 0 ||
        reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) != 0x00400000) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    bool ok = false;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(file, &size) && size.QuadPart == kExeSize &&
        CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        uint8_t buffer[65536]{};
        DWORD read = 0;
        BOOL readOk = TRUE;
        while (ReadFile(file, buffer, sizeof(buffer), &read, nullptr) && read) {
            if (!CryptHashData(hash, buffer, read, 0)) { readOk = FALSE; break; }
        }
        uint8_t digest[32]{};
        DWORD len = sizeof(digest);
        if (readOk && CryptGetHashParam(hash, HP_HASHVAL, digest, &len, 0) && len == sizeof(digest)) {
            char hex[65]{};
            for (unsigned i = 0; i < 32; ++i) snprintf(hex + 2 * i, 3, "%02X", digest[i]);
            ok = lstrcmpiA(hex, kExeSha) == 0;
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(file);
    return ok;
}

extern "C" void __cdecl record_null(const uint32_t* saved) {
    const LONG count = InterlockedIncrement(&g_nullCount);
    if (count <= 8 || (count & (count - 1)) == 0) {
        // PUSHAD layout: EDI, ESI, EBP, old ESP, EBX, EDX, ECX, EAX.
        write_log("NULL_ROW count/scan-index", static_cast<DWORD>(count), saved[7]);
    }
}

extern "C" __attribute__((naked)) void quickrace_list_null_hook() {
    __asm__ __volatile__(
        "testl %%edx, %%edx\n\t"
        "jnz 1f\n\t"
        "pushfl\n\tpushal\n\tpushl %%esp\n\t"
        "call _record_null\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        "jmp *%0\n\t"
        "1: cmpl 8(%%edx), %%esi\n\tje 2f\n\tjmp *%0\n\t"
        "2: jmp *%1\n\t"
        : : "m" (kNoMatch), "m" (kMatch) : "memory");
}

bool install() {
    uint8_t current[5]{};
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(kSite), current, 5, &got) ||
        got != 5 || memcmp(current, kOriginal, 5) != 0) {
        write_log("REFUSED site bytes changed", kSite, *reinterpret_cast<uint32_t*>(current));
        return false;
    }
    const intptr_t delta = reinterpret_cast<uintptr_t>(&quickrace_list_null_hook) - (kSite + 5);
    if (delta < INT32_MIN || delta > INT32_MAX) { write_log("REFUSED hook distance"); return false; }
    uint8_t patch[5] = {0xE9, 0, 0, 0, 0};
    const int32_t rel = static_cast<int32_t>(delta);
    memcpy(patch + 1, &rel, sizeof(rel));
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(kSite), 5, PAGE_EXECUTE_READWRITE, &old)) {
        write_log("REFUSED VirtualProtect", GetLastError()); return false;
    }
    memcpy(reinterpret_cast<void*>(kSite), patch, 5);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kSite), 5);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(kSite), 5, old, &ignored);
    write_log("ACTIVE site/target", kSite, reinterpret_cast<uintptr_t>(&quickrace_list_null_hook));
    return true;
}

DWORD WINAPI initialize(void* param) {
    char dll[MAX_PATH]{};
    if (!GetModuleFileNameA(static_cast<HMODULE>(param), dll, sizeof(dll))) return 0;
    char* slash = strrchr(dll, '\\');
    if (!slash) return 0;
    strcpy(slash + 1, "QuickRaceListNullGuard.log");
    g_log = CreateFileA(dll, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) return 0;
    write_log("SESSION pid/site", GetCurrentProcessId(), kSite);
    if (!target_exe()) { write_log("REFUSED exe path/hash/base"); return 0; }
    Sleep(3000); // Let the main car-store patch install before the menu opens.
    install();
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, initialize, instance, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
