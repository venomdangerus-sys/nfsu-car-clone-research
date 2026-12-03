#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// English Speed.exe 1.4, test installation only. GLOBALB.BUN contains the
// 0x34A07 block for 31 runtime objects. Restore its data and object links
// when the game tries to construct them with a missing global pointer.
// The same null pointer was observed for both COOPERS and stock CIVIC.
extern "C" __attribute__((naked)) void flag_table_guard_hook();
extern "C" void __cdecl restore_resource();

namespace {
constexpr uintptr_t kSite = 0x00436818;
constexpr uintptr_t kResume = 0x00436820;
constexpr uintptr_t kImageBase = 0x00400000;
constexpr uint32_t kExeSize = 3178496;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kBunPath[] = "C:\\Games\\NFSU Graphics Menu Test\\Global\\GLOBALB.BUN";
constexpr char kExeSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr char kLogName[] = "CoopersFlagTableGuard.log";
constexpr DWORD kBunOffset = 0x215080;
constexpr DWORD kPayloadSize = 31 * 0x20;
alignas(16) uint8_t g_payload[kPayloadSize]{};
volatile LONG g_repairs = 0;
char g_logPath[MAX_PATH]{};

void log_line(const char* message) {
    if (!g_logPath[0]) return;
    HANDLE h = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st{}; GetLocalTime(&st);
    char line[256]{};
    const int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u  %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, message);
    if (n > 0 && n < static_cast<int>(sizeof(line))) {
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(n), &written, nullptr);
    }
    CloseHandle(h);
}

bool exact_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH) || lstrcmpiA(path, kExePath) != 0 ||
        reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) != kImageBase) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = false;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    if (GetFileSizeEx(file, &size) && size.QuadPart == kExeSize &&
        CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        BYTE buffer[65536]{};
        DWORD got = 0;
        bool readOk = true;
        while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got) {
            if (!CryptHashData(hash, buffer, got, 0)) { readOk = false; break; }
        }
        BYTE digest[32]{}; DWORD digestSize = sizeof(digest);
        if (readOk && CryptGetHashParam(hash, HP_HASHVAL, digest, &digestSize, 0) && digestSize == sizeof(digest)) {
            char hex[65]{};
            for (unsigned i = 0; i < 32; ++i) snprintf(hex + 2 * i, 3, "%02X", digest[i]);
            ok = lstrcmpiA(hex, kExeSha256) == 0;
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(file);
    return ok;
}

DWORD WINAPI install(void* instance) {
    if (GetModuleFileNameA(static_cast<HMODULE>(instance), g_logPath, MAX_PATH)) {
        char* slash = strrchr(g_logPath, '\\');
        if (slash && static_cast<size_t>(slash - g_logPath) + 1 + strlen(kLogName) < MAX_PATH)
            strcpy(slash + 1, kLogName);
        else g_logPath[0] = '\0';
    }
    if (!exact_exe()) { log_line("REFUSED executable path/hash/base mismatch"); return 0; }
    HANDLE file = CreateFileA(kBunPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { log_line("REFUSED GLOBALB.BUN missing"); return 0; }
    LARGE_INTEGER size{}, position{};
    position.QuadPart = kBunOffset;
    uint8_t chunk[16 + kPayloadSize]{};
    DWORD got = 0;
    const bool valid = GetFileSizeEx(file, &size) && size.QuadPart == 2361176 &&
        SetFilePointerEx(file, position, nullptr, FILE_BEGIN) &&
        ReadFile(file, chunk, sizeof(chunk), &got, nullptr) && got == sizeof(chunk) &&
        *reinterpret_cast<uint32_t*>(chunk) == 0x00034A07 &&
        *reinterpret_cast<uint32_t*>(chunk + 4) == 0x3E8 &&
        *reinterpret_cast<uint32_t*>(chunk + 8) == 0x11111111 &&
        *reinterpret_cast<uint32_t*>(chunk + 12) == 0x11111111;
    CloseHandle(file);
    if (!valid) { log_line("REFUSED GLOBALB.BUN resource mismatch"); return 0; }
    memcpy(g_payload, chunk + 16, kPayloadSize);
    // Previously slept a flat 1000ms before even checking the site, purely
    // out of caution. That is a race: the game can reach 00436818 (and read
    // the still-null 00736198 pointer, for COOPERS or CIVIC) well within
    // that first second, before this thread ever gets to patch it -- the
    // flag_table_guard_hook's own null-check only helps once it is actually
    // installed. Poll for the expected signature at a much finer grain
    // instead, so the patch lands as soon as the bytes are ready rather than
    // after a fixed worst-case delay; same safety (still refuses if the
    // signature never matches), far smaller window for the race.
    const uint8_t expected[8] = {0xA1,0x98,0x61,0x73,0x00,0x89,0x5E,0x3C};
    bool matched = false;
    for (int attempt = 0; attempt < 400; ++attempt) {
        if (memcmp(reinterpret_cast<const void*>(kSite), expected, sizeof(expected)) == 0) { matched = true; break; }
        Sleep(5);
    }
    if (!matched) {
        log_line("REFUSED 00436818 signature mismatch"); return 0;
    }
    const intptr_t distance = reinterpret_cast<uintptr_t>(&flag_table_guard_hook) - (kSite + 5);
    if (distance < INT32_MIN || distance > INT32_MAX) {
        log_line("REFUSED detour out of range"); return 0;
    }
    uint8_t patch[8] = {0xE9,0,0,0,0,0x90,0x90,0x90};
    const int32_t rel = static_cast<int32_t>(distance);
    memcpy(patch + 1, &rel, sizeof(rel));
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(kSite), sizeof(patch), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        log_line("REFUSED VirtualProtect failed"); return 0;
    }
    memcpy(reinterpret_cast<void*>(kSite), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kSite), sizeof(patch));
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(kSite), sizeof(patch), oldProtect, &ignored);
    log_line("ACTIVE resource bridge at 00436818; GLOBALB.BUN 0x34A07 validated");
    return 0;
}
}

extern "C" void __cdecl restore_resource() {
    *reinterpret_cast<uint8_t**>(0x00736198) = g_payload;
    const LONG count = InterlockedIncrement(&g_repairs);
    if (count <= 3) {
        char line[128]{};
        snprintf(line, sizeof(line), "RESOURCE_RESTORED count=%ld payload=%p", count, g_payload);
        log_line(line);
    }
}

extern "C" __attribute__((naked)) void flag_table_guard_hook() {
    __asm__ __volatile__(
        "cmpl $0, 0x00736198\n\t"
        "jnz 1f\n\t"
        "pushfl\n\t"
        "pushal\n\t"
        "call _restore_resource\n\t"
        "popal\n\t"
        "popfl\n\t"
        "1:\n\t"
        "movl 0x00736198, %%eax\n\t"
        "movl %%ebx, 0x3c(%%esi)\n\t"
        "pushl $0x00436820\n\t"
        "ret\n\t" : : : "memory");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, install, instance, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
