#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Read-only observer: no Speed.exe code/data patches and no debugger attachment.
static char g_logPath[MAX_PATH]{};
static DWORD g_pid = 0;
static DWORD g_observerTid = 0;

static void log_line(const char* message) {
    HANDLE file = CreateFileA(g_logPath, FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[1200]{};
    const int size = snprintf(line, sizeof(line),
        "%04u-%02u-%02u %02u:%02u:%02u.%03u [RaceHangObserver v3 pid=%lu] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        st.wMilliseconds, g_pid, message);
    DWORD written = 0;
    if (size > 0) WriteFile(file, line,
        static_cast<DWORD>(size < static_cast<int>(sizeof(line)) ? size : sizeof(line) - 1),
        &written, nullptr);
    CloseHandle(file);
}

static uint64_t cpu_ms(const FILETIME& kernel, const FILETIME& user) {
    ULARGE_INTEGER k{}, u{};
    k.LowPart = kernel.dwLowDateTime;
    k.HighPart = kernel.dwHighDateTime;
    u.LowPart = user.dwLowDateTime;
    u.HighPart = user.dwHighDateTime;
    return (k.QuadPart + u.QuadPart) / 10000;
}

static const char* module_name(uintptr_t address, char* output, size_t capacity) {
    HMODULE module = nullptr;
    if (!address || !GetModuleHandleExA(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCSTR>(address), &module)) {
        snprintf(output, capacity, "unknown");
        return output;
    }
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(module, path, MAX_PATH)) {
        snprintf(output, capacity, "unknown");
        return output;
    }
    const char* name = strrchr(path, '\\');
    snprintf(output, capacity, "%s", name ? name + 1 : path);
    return output;
}

static void snapshot_thread(DWORD tid, unsigned sample, DWORD elapsed) {
    HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
        THREAD_QUERY_INFORMATION, FALSE, tid);
    if (!thread) return;
    FILETIME created{}, exited{}, kernel{}, user{};
    const bool gotTimes = GetThreadTimes(thread, &created, &exited, &kernel, &user);
    CONTEXT context{};
    context.ContextFlags = CONTEXT_CONTROL;
    DWORD stack[12]{};
    SIZE_T stackBytes = 0;
    bool gotContext = false;
    if (SuspendThread(thread) != static_cast<DWORD>(-1)) {
        gotContext = GetThreadContext(thread, &context) != FALSE;
        if (gotContext) ReadProcessMemory(GetCurrentProcess(),
            reinterpret_cast<LPCVOID>(context.Esp), stack, sizeof(stack), &stackBytes);
        ResumeThread(thread);
    }
    CloseHandle(thread);
    char name[80]{};
    if (gotContext) module_name(context.Eip, name, sizeof(name));
    else snprintf(name, sizeof(name), "unknown");
    char line[900]{};
    snprintf(line, sizeof(line),
        "THREAD sample=%u elapsed=%us tid=%lu cpuMs=%llu eip=%08X module=%s esp=%08X ebp=%08X context=%u stackBytes=%lu stack=%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X",
        sample, elapsed, tid,
        static_cast<unsigned long long>(gotTimes ? cpu_ms(kernel, user) : 0),
        gotContext ? context.Eip : 0, name,
        gotContext ? context.Esp : 0, gotContext ? context.Ebp : 0,
        gotContext ? 1u : 0u, static_cast<unsigned long>(stackBytes),
        stack[0], stack[1], stack[2], stack[3], stack[4], stack[5],
        stack[6], stack[7], stack[8], stack[9], stack[10], stack[11]);
    log_line(line);
}

static void snapshot_all(unsigned sample, DWORD elapsed) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        log_line("THREAD_SNAPSHOT_FAILED");
        return;
    }
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    DWORD tids[128]{};
    unsigned count = 0;
    if (Thread32First(snapshot, &entry)) do {
        if (entry.th32OwnerProcessID == g_pid && entry.th32ThreadID != g_observerTid &&
            count < sizeof(tids) / sizeof(tids[0])) tids[count++] = entry.th32ThreadID;
    } while (Thread32Next(snapshot, &entry));
    CloseHandle(snapshot);
    char header[100]{};
    snprintf(header, sizeof(header), "SNAPSHOT sample=%u elapsed=%us threads=%u", sample, elapsed, count);
    log_line(header);
    for (unsigned i = 0; i < count; ++i) snapshot_thread(tids[i], sample, elapsed);
}

static DWORD WINAPI observe(void*) {
    char exe[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    const char* name = strrchr(exe, '\\');
    if (_stricmp(name ? name + 1 : exe, "Speed.exe")) return 0;
    g_pid = GetCurrentProcessId();
    g_observerTid = GetCurrentThreadId();
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return 0;
    snprintf(g_logPath, sizeof(g_logPath),
        "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\RaceHangObserver-v3.log",
        profile);
    log_line("START; read-only all-thread CPU/context/stack sampling every 5s from elapsed 15s to 600s");
    const DWORD start = GetTickCount();
    for (unsigned sample = 1; sample <= 118; ++sample) {
        const DWORD due = 10000u + sample * 5000u;
        while (GetTickCount() - start < due) Sleep(200);
        snapshot_all(sample, due / 1000u);
    }
    log_line("STOP; observation complete");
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
