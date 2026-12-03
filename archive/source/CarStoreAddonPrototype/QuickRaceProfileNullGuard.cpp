#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" __attribute__((naked)) void profile_resolver_guard_hook();

namespace {
constexpr uintptr_t kCallSite = 0x004DF8A8;
constexpr uintptr_t kResolver = 0x004AC060;
constexpr uintptr_t kImageBase = 0x00400000;
constexpr uint32_t kExeSize = 3178496;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kExeSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr char kLogName[] = "QuickRaceProfileNullGuard.log";
constexpr uintptr_t kFirstRowKeyImmediate = 0x004DF889;
constexpr uintptr_t kEndRowKeyImmediate = 0x004DF89A;
constexpr uint32_t kRowStride = 0x348;
constexpr uint32_t kOriginalRows = 20;
constexpr uint32_t kExtendedRows = 21;
constexpr uint32_t kCoopersModelHash = 0xF74639DA;
constexpr uint32_t kCoopersFeKey = 0xDC54D8EB;
HANDLE g_log = INVALID_HANDLE_VALUE;
volatile LONG g_lock = 0;

bool read_mem(uintptr_t address, void* out, size_t size) {
    SIZE_T got = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(address), out, size, &got) && got == size;
}

uint32_t read32(uintptr_t address) {
    uint32_t value = 0xFFFFFFFFu;
    if (read_mem(address, &value, sizeof(value))) return value;
    return 0xFFFFFFFFu;
}

void log_line(const char* fmt, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    while (InterlockedCompareExchange(&g_lock, 1, 0)) Sleep(0);
    char line[512]{};
    SYSTEMTIME st{}; GetLocalTime(&st);
    int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u  ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (n > 0 && static_cast<size_t>(n) < sizeof(line) - 2) {
        va_list args; va_start(args, fmt);
        int m = vsnprintf(line + n, sizeof(line) - static_cast<size_t>(n) - 2, fmt, args);
        va_end(args);
        if (m > 0) {
            size_t len = static_cast<size_t>(n) + static_cast<size_t>(m);
            if (len > sizeof(line) - 2) len = sizeof(line) - 2;
            line[len++] = '\r'; line[len++] = '\n';
            DWORD written = 0;
            WriteFile(g_log, line, static_cast<DWORD>(len), &written, nullptr);
            FlushFileBuffers(g_log);
        }
    }
    InterlockedExchange(&g_lock, 0);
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

bool install_hook() {
    const uint8_t expected[5] = {0xE8,0xB3,0xC7,0xFC,0xFF};
    uint8_t actual[5]{};
    if (!read_mem(kCallSite, actual, sizeof(actual)) || memcmp(actual, expected, sizeof(actual)) != 0) {
        log_line("REFUSED callsite signature mismatch at %08X", static_cast<unsigned>(kCallSite));
        return false;
    }
    int32_t originalDisp = 0;
    memcpy(&originalDisp, actual + 1, sizeof(originalDisp));
    if (static_cast<uintptr_t>(kCallSite + 5 + originalDisp) != kResolver) {
        log_line("REFUSED call target mismatch at %08X", static_cast<unsigned>(kCallSite));
        return false;
    }
    const intptr_t distance = static_cast<intptr_t>(reinterpret_cast<uintptr_t>(&profile_resolver_guard_hook)) -
        static_cast<intptr_t>(kCallSite + 5);
    if (distance < INT32_MIN || distance > INT32_MAX) return false;
    uint8_t patch[5] = {0xE8,0,0,0,0};
    const int32_t rel = static_cast<int32_t>(distance);
    memcpy(patch + 1, &rel, sizeof(rel));
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(kCallSite), sizeof(patch), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        log_line("REFUSED VirtualProtect error=%lu", GetLastError());
        return false;
    }
    memcpy(reinterpret_cast<void*>(kCallSite), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kCallSite), sizeof(patch));
    DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(kCallSite), sizeof(patch), oldProtect, &ignored);
    log_line("GUARD_ACTIVE site=%08X resolver=%08X exact Speed.exe v1.4", static_cast<unsigned>(kCallSite), static_cast<unsigned>(kResolver));
    return true;
}

DWORD WINAPI init_thread(void* instance) {
    char logPath[MAX_PATH]{};
    if (!GetModuleFileNameA(static_cast<HMODULE>(instance), logPath, MAX_PATH)) return 0;
    char* slash = strrchr(logPath, '\\');
    if (!slash || static_cast<size_t>(slash - logPath) + 1 + strlen(kLogName) >= MAX_PATH) return 0;
    strcpy(slash + 1, kLogName);
    g_log = CreateFileA(logPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) return 0;
    log_line("SESSION_BEGIN pid=%lu", GetCurrentProcessId());
    if (!exact_exe()) { log_line("REFUSED executable path/hash/base mismatch"); return 0; }
    Sleep(1000);
    install_hook();
    return 0;
}
}

extern "C" uint32_t __cdecl profile_null_fallback(uint32_t result) {
    if (result) return result;
    const uint32_t mode = read32(0x00777B4C);
    const uint32_t selectedKey = read32(0x00758C28 + (mode == 8 ? 4 : 0));
    if (selectedKey != kCoopersFeKey) {
        log_line("PROFILE_NULL_UNMAPPED caller=004DF8A8 selectedKey=%08X mode=%08X resolverResult=0",
            selectedKey, mode);
        return 0;
    }

    // CarStoreAddonPrototype patches the 21-row FE key scan at 004DF888/899.
    // Derive the live sidecar base from those exact immediates instead of
    // guessing a heap address or fabricating a zero-filled FE row.
    uint32_t firstRowKey = 0, endRowKey = 0, modelHash = 0, feKey = 0;
    if (!read_mem(kFirstRowKeyImmediate, &firstRowKey, sizeof(firstRowKey)) ||
        !read_mem(kEndRowKeyImmediate, &endRowKey, sizeof(endRowKey)) ||
        firstRowKey < 0x344 || firstRowKey > 0x7FFFFFFFu) {
        log_line("PROFILE_ROW_BRIDGE_REFUSED caller=004DF8A8 key=%08X reason=sidecar_operands_unreadable",
            selectedKey);
        return 0;
    }
    const uintptr_t rows = static_cast<uintptr_t>(firstRowKey - 0x344);
    const uintptr_t expectedEnd = rows + kExtendedRows * kRowStride + 0x344;
    if (rows < 0x10000 || rows > 0x7FFFFFFFu || endRowKey != expectedEnd) {
        log_line("PROFILE_ROW_BRIDGE_REFUSED caller=004DF8A8 key=%08X rows=%08X end=%08X expectedEnd=%08X",
            selectedKey, static_cast<uint32_t>(rows), endRowKey, static_cast<uint32_t>(expectedEnd));
        return 0;
    }

    const uintptr_t row = rows + kOriginalRows * kRowStride;
    const uint32_t first = read32(row + 0x000);
    const uint32_t rowModelHash = read32(row + 0x008);
    const uint32_t rowFeKey = read32(row + 0x344);
    const uint32_t field2F0 = read32(row + 0x2F0);
    modelHash = rowModelHash;
    feKey = rowFeKey;
    if (first != 1 || modelHash != kCoopersModelHash || feKey != kCoopersFeKey) {
        log_line("PROFILE_ROW_BRIDGE_REFUSED caller=004DF8A8 key=%08X row=%08X header=%08X modelHash=%08X feKey=%08X",
            selectedKey, static_cast<uint32_t>(row), first, modelHash, feKey);
        return 0;
    }

    log_line("PROFILE_ROW_BRIDGE caller=004DF8A8 selectedKey=%08X mode=%08X row=%08X modelHash=%08X feKey=%08X field2F0=%08X source=validated_sidecar",
        selectedKey, mode, static_cast<uint32_t>(row), modelHash, feKey, field2F0);
    return static_cast<uint32_t>(row);
}

extern "C" __attribute__((naked)) void profile_resolver_guard_hook() {
    __asm__ __volatile__(
        "movl $0x004AC060, %%edx\n\t"
        "call *%%edx\n\t"
        "pushl %%eax\n\t"
        "call _profile_null_fallback\n\t"
        "addl $4, %%esp\n\t"
        "ret\n\t" : : : "memory");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, init_thread, instance, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
