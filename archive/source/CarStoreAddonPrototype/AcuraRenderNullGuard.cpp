// NFS Underground 1.4: let the render constructor skip only an absent wheel part.
// Confirmed fault site: Speed.exe+0x16A370, where ECX is RideInfo+0x490 and
// the original code unconditionally reads [ECX+0x14].
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstring>

namespace {
char logPath[MAX_PATH]{};
volatile LONG logged = 0;
constexpr uintptr_t site = 0x0056A364;
constexpr uintptr_t continueAfterWheel = 0x0056A36D;
constexpr uintptr_t skipMissingWheel = 0x0056A394;

bool read(uintptr_t p, void* out, size_t n) {
    SIZE_T got = 0;
    return p >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(p), out, n, &got) && got == n;
}
uint32_t word(uintptr_t p) { uint32_t v = 0; read(p, &v, 4); return v; }
void log_status(const char* line) {
    HANDLE f = CreateFileA(logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) { DWORD done = 0; WriteFile(f, line, static_cast<DWORD>(strlen(line)), &done, nullptr); CloseHandle(f); }
}
bool target() {
    char path[MAX_PATH]{};
    if (reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) != 0x400000 ||
        !GetModuleFileNameA(nullptr, path, MAX_PATH) ||
        lstrcmpiA(path, "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe")) return false;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    HCRYPTPROV provider = 0; HCRYPTHASH hash = 0; bool ok = false;
    if (GetFileSize(f, nullptr) == 3178496 &&
        CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        BYTE buf[16384]{}, digest[32]{}; DWORD n = 0, sz = sizeof(digest); bool good = true;
        for (;;) {
            if (!ReadFile(f, buf, sizeof(buf), &n, nullptr)) { good = false; break; }
            if (!n) break;
            if (!CryptHashData(hash, buf, n, 0)) { good = false; break; }
        }
        if (good && CryptGetHashParam(hash, HP_HASHVAL, digest, &sz, 0) && sz == sizeof(digest)) {
            static const BYTE expected[32] = {
                0x35,0x65,0x4F,0x40,0x13,0x83,0xBE,0x9A,0xF0,0xDB,0xFF,0x0D,0x11,0xA9,0x22,0x20,
                0xA1,0x75,0x79,0xA0,0x10,0x30,0x00,0x5D,0xE6,0x94,0x3E,0x63,0xE0,0x3F,0x46,0x0F
            };
            ok = memcmp(digest, expected, sizeof(expected)) == 0;
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(f);
    return ok;
}
void append_hex(char*& p, uint32_t v) {
    static const char digits[] = "0123456789ABCDEF";
    for (int i = 7; i >= 0; --i) *p++ = digits[(v >> (i * 4)) & 15];
}
extern "C" __attribute__((force_align_arg_pointer)) void log_missing_wheel(uintptr_t object) {
    if (InterlockedIncrement(&logged) > 32) return;
    uintptr_t ride = word(object + 4);
    char line[160]{}; char* p = line;
    const char* a = "[AcuraRenderNullGuard] NULL_WHEEL object=";
    memcpy(p, a, strlen(a)); p += strlen(a); append_hex(p, static_cast<uint32_t>(object));
    const char* b = " ride=";
    memcpy(p, b, strlen(b)); p += strlen(b); append_hex(p, static_cast<uint32_t>(ride));
    const char* c = " carIndex=";
    memcpy(p, c, strlen(c)); p += strlen(c); append_hex(p, word(ride));
    const char* d = " selector=";
    memcpy(p, d, strlen(d)); p += strlen(d); append_hex(p, word(0x758C28));
    *p++ = '\r'; *p++ = '\n';
    HANDLE f = CreateFileA(logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) { DWORD done = 0; WriteFile(f, line, static_cast<DWORD>(p - line), &done, nullptr); CloseHandle(f); }
}
}

extern "C" __attribute__((naked)) void wheel_guard_hook() {
    __asm__ __volatile__(
        "movl %%eax,0x8(%%esi)\n\t"
        "movl 0x490(%%ecx),%%ecx\n\t"
        "testl %%ecx,%%ecx\n\t"
        "jnz 1f\n\t"
        "pushfl\n\tpushal\n\t"
        "movl 0x4(%%esp),%%eax\n\t"
        "pushl %%eax\n\tcall _log_missing_wheel\n\taddl $4,%%esp\n\t"
        "popal\n\tpopfl\n\t"
        "jmp *%0\n\t"
        "1: jmp *%1\n\t"
        :: "m"(skipMissingWheel), "m"(continueAfterWheel) : "memory");
}

DWORD WINAPI worker(void*) {
    if (!target()) { log_status("[AcuraRenderNullGuard] REFUSED executable identity\r\n"); return 0; }
    const uint8_t expected[9] = {0x89,0x46,0x08,0x8B,0x89,0x90,0x04,0x00,0x00};
    uint8_t actual[9]{};
    if (!read(site, actual, sizeof(actual)) || memcmp(actual, expected, sizeof(expected))) { log_status("[AcuraRenderNullGuard] REFUSED site bytes at 0056A364\r\n"); return 0; }
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), sizeof(actual), PAGE_EXECUTE_READWRITE, &oldProtect)) { log_status("[AcuraRenderNullGuard] REFUSED page protection\r\n"); return 0; }
    uint8_t patch[9] = {0xE9,0,0,0,0,0x90,0x90,0x90,0x90};
    int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&wheel_guard_hook) - site - 5);
    memcpy(patch + 1, &rel, 4);
    memcpy(reinterpret_cast<void*>(site), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), sizeof(patch));
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(site), sizeof(actual), oldProtect, &ignored);
    HANDLE f = CreateFileA(logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        static const char active[] = "[AcuraRenderNullGuard] ACTIVE site=0056A364 continue=0056A36D nullBranch=0056A394 exeSha=35654F401383BE9A\r\n";
        DWORD done = 0; WriteFile(f, active, sizeof(active) - 1, &done, nullptr); CloseHandle(f);
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        GetModuleFileNameA(module, logPath, MAX_PATH);
        char* slash = strrchr(logPath, '\\');
        if (!slash) return TRUE;
        strcpy(slash + 1, "AcuraRenderNullGuard.log");
        HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
