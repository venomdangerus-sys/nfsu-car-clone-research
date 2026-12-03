#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>

extern "C" void __cdecl capture_null_row(const uint32_t*);
extern "C" __declspec(naked) void quickrace_null_guard_hook();

namespace {
constexpr uintptr_t kPatchSite = 0x004BC378;
constexpr uintptr_t kContinue = 0x004BC37D;
constexpr uintptr_t kMatched = 0x004BC38A;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kLogPath[] = "C:\\Users\\PUBLIC_PROFILE\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\QuickRaceNullGuard.log";
HANDLE g_log = INVALID_HANDLE_VALUE;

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
    char line[768];
    SYSTEMTIME st{}; GetLocalTime(&st);
    int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u  ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (n < 0 || static_cast<size_t>(n) >= sizeof(line)) return;
    va_list args; va_start(args, fmt);
    int m = vsnprintf(line + n, sizeof(line) - n - 2, fmt, args);
    va_end(args);
    if (m < 0) return;
    size_t len = static_cast<size_t>(n) + static_cast<size_t>(m);
    if (len + 2 > sizeof(line)) len = sizeof(line) - 2;
    line[len++] = '\r'; line[len++] = '\n';
    DWORD written = 0; WriteFile(g_log, line, static_cast<DWORD>(len), &written, nullptr);
    FlushFileBuffers(g_log);
}

bool install_guard() {
    const uint8_t expected[] = {0x3B,0x72,0x08,0x74,0x0D};
    uint8_t actual[sizeof(expected)]{};
    if (!read_mem(kPatchSite, actual, sizeof(actual)) || memcmp(actual, expected, sizeof(actual)) != 0) {
        log_line("REFUSED signature mismatch at %08X", static_cast<unsigned>(kPatchSite));
        return false;
    }
    uint8_t patch[sizeof(expected)];
    memset(patch, 0x90, sizeof(patch)); patch[0] = 0xE9;
    const int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&quickrace_null_guard_hook) - (kPatchSite + 5));
    memcpy(patch + 1, &rel, sizeof(rel));
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(kPatchSite), sizeof(patch), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        log_line("REFUSED VirtualProtect error=%lu", GetLastError());
        return false;
    }
    memcpy(reinterpret_cast<void*>(kPatchSite), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kPatchSite), sizeof(patch));
    DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(kPatchSite), sizeof(patch), oldProtect, &ignored);
    log_line("GUARD_ACTIVE site=%08X continue=%08X match=%08X expected=3B 72 08 74 0D exe=Speed.exe v1.4",
        static_cast<unsigned>(kPatchSite), static_cast<unsigned>(kContinue), static_cast<unsigned>(kMatched));
    return true;
}

DWORD WINAPI init_thread(void*) {
    char path[MAX_PATH]{}; GetModuleFileNameA(nullptr, path, sizeof(path));
    if (_stricmp(path, kExePath) != 0) return 0;
    g_log = CreateFileA(kLogPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) return 0;
    log_line("SESSION_BEGIN pid=%lu exe=%s", GetCurrentProcessId(), path);
    Sleep(1000);
    install_guard();
    return 0;
}
}

extern "C" void __cdecl capture_null_row(const uint32_t* s) {
    // PUSHFD/PUSHAD save order: EDI, ESI, EBP, ESP, EBX, EDX, ECX, EAX.
    if (s[5] != 0) return;
    const uint32_t ebp = s[2];
    const uint32_t locals[4] = {read32(ebp - 0x10), read32(ebp - 0x0C), read32(ebp - 8), read32(ebp - 4)};
    const uint32_t selector = locals[2];
    const uint32_t words[4] = {read32(selector - 8), read32(selector - 4), read32(selector), read32(selector + 4)};
    const uint32_t carIndex = words[2];
    const uint32_t flag = carIndex < 0x100 ? read32(0x00758AD8 + carIndex) : 0xFFFFFFFFu;
    log_line("NULL_ROW: EAX=%08X EBX=%08X ECX=%08X ESI=%08X EBP=%08X locals[-10,-C,-8,-4]={%08X,%08X,%08X,%08X} selector=%08X words[-2,-1,0,+1]={%08X,%08X,%08X,%08X} carTable={%08X,%08X} unlockTable={%08X,%08X} flag[%08X]=%08X",
        s[7], s[4], s[6], s[1], ebp, locals[0], locals[1], locals[2], locals[3], selector,
        words[0], words[1], words[2], words[3], read32(0x007343F8), read32(0x007343FC),
        read32(0x00737668), read32(0x0073766C), carIndex, flag);
}

extern "C" __declspec(naked) void quickrace_null_guard_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_null_row\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        // For a null row, skip this equality check as a non-match. Otherwise,
        // execute the original CMP/JE behavior exactly.
        "testl %%edx, %%edx\n\t"
        "jz 1f\n\t"
        "cmpl 8(%%edx), %%esi\n\t"
        "je 2f\n\t"
        "1: jmp *%0\n\t"
        "2: jmp *%1\n\t"
        : : "m" (kContinue), "m" (kMatched) : "memory");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, init_thread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
