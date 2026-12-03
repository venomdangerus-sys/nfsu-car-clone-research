#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Standalone observer. No writes to Speed.exe code, CarStore, or resources.
static char g_logPath[MAX_PATH]{};
static DWORD g_pid = 0;

static void log_line(const char* body) {
    HANDLE h = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[700]{};
    const int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u [RaceHangObserver v2 pid=%lu] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        g_pid, body);
    DWORD written = 0;
    if (n > 0) WriteFile(h, line,
        static_cast<DWORD>(n < static_cast<int>(sizeof(line)) ? n : sizeof(line) - 1), &written, nullptr);
    CloseHandle(h);
}

static DWORD earliest_process_thread() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    DWORD bestTid = 0;
    ULARGE_INTEGER bestTime{};
    bestTime.QuadPart = UINT64_MAX;
    if (Thread32First(snapshot, &entry)) do {
        if (entry.th32OwnerProcessID != g_pid || entry.th32ThreadID == GetCurrentThreadId()) continue;
        HANDLE t = OpenThread(THREAD_QUERY_INFORMATION, FALSE, entry.th32ThreadID);
        if (!t) continue;
        FILETIME created{}, exited{}, kernel{}, user{};
        if (GetThreadTimes(t, &created, &exited, &kernel, &user)) {
            ULARGE_INTEGER when{};
            when.LowPart = created.dwLowDateTime;
            when.HighPart = created.dwHighDateTime;
            if (when.QuadPart < bestTime.QuadPart) {
                bestTime = when;
                bestTid = entry.th32ThreadID;
            }
        }
        CloseHandle(t);
    } while (Thread32Next(snapshot, &entry));
    CloseHandle(snapshot);
    return bestTid;
}

static bool readable(uintptr_t address, size_t size) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!address || !VirtualQuery(reinterpret_cast<void*>(address), &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD)) return false;
    const DWORD p = mbi.Protect & 0xFF;
    if (p == PAGE_NOACCESS || p == PAGE_EXECUTE) return false;
    const uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return address + size >= address && address + size <= end;
}

static void snapshot(unsigned number, DWORD elapsed) {
    // Visible windows can belong to transient helper threads. The oldest
    // thread belongs to the game startup path and stays stable across frames.
    const DWORD tid = earliest_process_thread();
    if (!tid) { log_line("NO_GAME_THREAD"); return; }
    HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION,
        FALSE, tid);
    if (!thread) { log_line("OPEN_THREAD_FAILED"); return; }
    if (SuspendThread(thread) == static_cast<DWORD>(-1)) {
        CloseHandle(thread);
        log_line("SUSPEND_THREAD_FAILED");
        return;
    }
    CONTEXT context{};
    context.ContextFlags = CONTEXT_CONTROL;
    const BOOL got = GetThreadContext(thread, &context);
    uint32_t stack[8]{};
    const bool stackRead = got && readable(context.Esp, sizeof(stack));
    if (stackRead) memcpy(stack, reinterpret_cast<const void*>(context.Esp), sizeof(stack));
    ResumeThread(thread);
    CloseHandle(thread);
    char line[460]{};
    if (got) {
        snprintf(line, sizeof(line), "SAMPLE[%u] elapsed=%us tid=%lu source=%s EIP=%08X ESP=%08X EBP=%08X stackRead=%u stack=%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X",
            number, elapsed, tid, "earliest", context.Eip, context.Esp, context.Ebp,
            stackRead ? 1u : 0u, stack[0], stack[1], stack[2], stack[3], stack[4], stack[5], stack[6], stack[7]);
    } else {
        snprintf(line, sizeof(line), "SAMPLE[%u] elapsed=%us tid=%lu GET_CONTEXT_FAILED", number, elapsed, tid);
    }
    log_line(line);
}

static DWORD WINAPI observe(void*) {
    char exe[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    const char* name = strrchr(exe, '\\');
    if (_stricmp(name ? name + 1 : exe, "Speed.exe")) return 0;
    g_pid = GetCurrentProcessId();
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return 0;
    snprintf(g_logPath, sizeof(g_logPath), "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\RaceHangObserver-v2.log", profile);
    log_line("START; no code hooks; sample every 5s from elapsed 20s to 600s");
    const DWORD start = GetTickCount();
    for (unsigned n = 1; n <= 117; ++n) {
        const DWORD due = 15000u + n * 5000u;
        while (GetTickCount() - start < due) Sleep(200);
        snapshot(n, due / 1000u);
    }
    log_line("STOP; 600s observation complete");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(nullptr, 0, observe, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
