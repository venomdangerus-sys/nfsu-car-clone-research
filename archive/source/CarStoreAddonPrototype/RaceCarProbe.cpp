#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Independent, read-only race hand-off probe for the English Speed.exe v1.4.
// It changes only six prologue bytes at 004BCA40 in memory and restores them
// when unloaded. The existing add-on ASI and its AddonPrototype.log are untouched.
static constexpr uintptr_t kEntry = 0x004BCA40;
static constexpr uintptr_t kResume = 0x004BCA46;
static constexpr uintptr_t kCarInfoGlobal = 0x00734588;
static constexpr uint32_t kCarStride = 0xC90;
static const unsigned char kExpected[6] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0};
static char g_logPath[MAX_PATH]{};
static volatile LONG g_calls = 0;
static volatile LONG g_lock = 0;
static volatile LONG g_raceThread = 0;
static volatile LONG g_firstRaceTick = 0;
static bool g_installed = false;

static bool read_memory(uintptr_t address, void* dest, size_t size) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!address || !VirtualQuery(reinterpret_cast<void*>(address), &mbi, sizeof(mbi))) return false;
    const uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    if (mbi.State != MEM_COMMIT || address + size > end || address + size < address) return false;
    const DWORD protect = mbi.Protect & 0xFF;
    if (protect == PAGE_NOACCESS || protect == PAGE_EXECUTE || (mbi.Protect & PAGE_GUARD)) return false;
    memcpy(dest, reinterpret_cast<const void*>(address), size);
    return true;
}

static void log_event(const char* message) {
    if (!g_logPath[0]) return;
    while (InterlockedCompareExchange(&g_lock, 1, 0)) Sleep(0);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[600]{};
    const int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u [RaceCarProbe v1 pid=%lu] %s\r\n",
        t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
        GetCurrentProcessId(), message);
    HANDLE h = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        if (n > 0) WriteFile(h, line, static_cast<DWORD>(n < static_cast<int>(sizeof(line)) ? n : sizeof(line)-1), &written, nullptr);
        CloseHandle(h);
    }
    InterlockedExchange(&g_lock, 0);
}

extern "C" void __cdecl capture_race_car(uint32_t edi, uint32_t caller) {
    const LONG call = InterlockedIncrement(&g_calls);
    if (call > 256) return;
    InterlockedCompareExchange(&g_raceThread, static_cast<LONG>(GetCurrentThreadId()), 0);
    InterlockedCompareExchange(&g_firstRaceTick, static_cast<LONG>(GetTickCount()), 0);
    uint32_t index = 0xFFFFFFFF, base = 0, self = 0xFFFFFFFF, hash = 0, partKey = 0;
    char name[33]{};
    const bool rideRead = edi >= 0x10000 && read_memory(edi, &index, sizeof(index));
    const bool baseRead = read_memory(kCarInfoGlobal, &base, sizeof(base));
    if (rideRead && baseRead && base >= 0x10000 && index < 45) {
        const uintptr_t info = static_cast<uintptr_t>(base) + index * kCarStride;
        read_memory(info + 0x20, name, 32);
        name[32] = 0;
        for (char& ch : name) if (ch && (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) > 0x7E)) ch = '.';
        read_memory(info + 0xC50, &self, sizeof(self));
        read_memory(info + 0xD0, &hash, sizeof(hash));
        read_memory(info + 0xC5C, &partKey, sizeof(partKey));
    }
    char msg[360]{};
    snprintf(msg, sizeof(msg), "FUN_004BCA40[%ld] caller=%08X EDI=%08X rideRead=%u index=%08X name=%s carBase=%08X self=%08X hash=%08X partKey=%08X",
        call, caller, edi, rideRead ? 1u : 0u, index, name[0] ? name : "?", base, self, hash, partKey);
    log_event(msg);
}

static void capture_thread_state(unsigned sample) {
    const DWORD tid = static_cast<DWORD>(InterlockedCompareExchange(&g_raceThread, 0, 0));
    if (!tid) return;
    HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
    if (!thread) { log_event("THREAD_OPEN_FAILED"); return; }
    if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
        CloseHandle(thread);
        log_event("THREAD_SUSPEND_FAILED");
        return;
    }
    CONTEXT context{};
    context.ContextFlags = CONTEXT_CONTROL;
    const BOOL got = GetThreadContext(thread, &context);
    uint32_t stack[8]{};
    const bool stackRead = got && read_memory(context.Esp, stack, sizeof(stack));
    ResumeThread(thread);
    CloseHandle(thread);
    char msg[360]{};
    if (got) {
        snprintf(msg, sizeof(msg), "THREAD_SAMPLE[%u] tid=%lu EIP=%08X ESP=%08X EBP=%08X stackRead=%u stack=%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X",
            sample, tid, context.Eip, context.Esp, context.Ebp, stackRead ? 1u : 0u,
            stack[0], stack[1], stack[2], stack[3], stack[4], stack[5], stack[6], stack[7]);
    } else {
        snprintf(msg, sizeof(msg), "THREAD_SAMPLE[%u] tid=%lu GET_CONTEXT_FAILED", sample, tid);
    }
    log_event(msg);
}

static DWORD WINAPI watchdog(void*) {
    // Three bounded snapshots distinguish a transient loading function from a
    // stable hang without leaving the game thread suspended.
    for (unsigned sample = 1; sample <= 3; ++sample) {
        while (!InterlockedCompareExchange(&g_firstRaceTick, 0, 0)) Sleep(250);
        const DWORD start = static_cast<DWORD>(InterlockedCompareExchange(&g_firstRaceTick, 0, 0));
        const DWORD due = sample * 20000u;
        while (GetTickCount() - start < due) Sleep(250);
        capture_thread_state(sample);
    }
    return 0;
}

extern "C" __attribute__((naked)) void race_car_entry_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%ebp\n\t"
        "pushl 0x24(%%ebp)\n\t" // return address / caller
        "pushl 0x00(%%ebp)\n\t" // saved EDI / RideInfo pointer
        "call _capture_race_car\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "pushl %%ebp\n\t"     // replay original six prologue bytes
        "movl %%esp, %%ebp\n\t"
        "andl $-16, %%esp\n\t"
        "jmp 0x004BCA46\n\t"
        : : : "memory");
}

static DWORD WINAPI install(void*) {
    char exe[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    const char* base = strrchr(exe, '\\');
    if (_stricmp(base ? base + 1 : exe, "Speed.exe")) return 0;
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return 0;
    snprintf(g_logPath, sizeof(g_logPath), "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\RaceCarProbe.log", profile);
    if (memcmp(reinterpret_cast<const void*>(kEntry), kExpected, sizeof(kExpected))) {
        log_event("ENTRY_SIGNATURE_MISMATCH; hook not installed");
        return 0;
    }
    const intptr_t rel = reinterpret_cast<intptr_t>(&race_car_entry_hook) - (kEntry + 5);
    if (rel < INT32_MIN || rel > INT32_MAX) {
        log_event("HOOK_OUT_OF_REL32_RANGE; hook not installed");
        return 0;
    }
    unsigned char patch[6] = {0xE9, 0, 0, 0, 0, 0x90};
    const int32_t displacement = static_cast<int32_t>(rel);
    memcpy(patch + 1, &displacement, sizeof(displacement));
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(kEntry), sizeof(patch), PAGE_EXECUTE_READWRITE, &oldProtect)) {
        log_event("VIRTUAL_PROTECT_FAILED; hook not installed");
        return 0;
    }
    memcpy(reinterpret_cast<void*>(kEntry), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kEntry), sizeof(patch));
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(kEntry), sizeof(patch), oldProtect, &ignored);
    g_installed = true;
    log_event("HOOK_INSTALLED entry=004BCA40 original=55 8B EC 83 E4 F0");
    HANDLE watch = CreateThread(nullptr, 0, watchdog, nullptr, 0, nullptr);
    if (watch) CloseHandle(watch);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(nullptr, 0, install, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    } else if (reason == DLL_PROCESS_DETACH && g_installed) {
        DWORD oldProtect = 0;
        if (VirtualProtect(reinterpret_cast<void*>(kEntry), sizeof(kExpected), PAGE_EXECUTE_READWRITE, &oldProtect)) {
            memcpy(reinterpret_cast<void*>(kEntry), kExpected, sizeof(kExpected));
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kEntry), sizeof(kExpected));
            DWORD ignored = 0;
            VirtualProtect(reinterpret_cast<void*>(kEntry), sizeof(kExpected), oldProtect, &ignored);
        }
    }
    return TRUE;
}
