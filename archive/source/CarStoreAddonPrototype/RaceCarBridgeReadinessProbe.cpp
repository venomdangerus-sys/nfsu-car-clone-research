#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Read-only probe for the RaceCarBridge readiness gate. It never writes to
// Speed.exe memory and never installs hooks or patches executable code.
namespace {
constexpr uintptr_t kRowsOperand = 0x004BC18D + 3;
constexpr uintptr_t kCountOperand = 0x004BC176 + 1;
constexpr uintptr_t kProfileCarKey = 0x00758C28;
constexpr uint32_t kRowStride = 0x348;
constexpr uint32_t kCoopersModel = 0xF74639DA;
constexpr uint32_t kCoopersFeKey = 0xDC54D8EB;
constexpr char kExe[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
char g_logPath[MAX_PATH]{};
volatile LONG g_lock = 0;

bool read_at(uintptr_t address, void* out, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, size, &got) && got == size;
}

void append(const char* line) {
    if (!g_logPath[0]) return;
    while (InterlockedCompareExchange(&g_lock, 1, 0)) Sleep(0);
    HANDLE h = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
        CloseHandle(h);
    }
    InterlockedExchange(&g_lock, 0);
}

bool exact_exe() {
    char path[MAX_PATH]{};
    return GetModuleFileNameA(nullptr, path, MAX_PATH) && lstrcmpiA(path, kExe) == 0 &&
        reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) == 0x00400000;
}

void sample(unsigned n) {
    uint32_t rows = 0, countPtr = 0, count = 0, model = 0, feKey = 0, profileKey = 0;
    const bool rowsOk = read_at(kRowsOperand, &rows, sizeof(rows));
    const bool countPtrOk = read_at(kCountOperand, &countPtr, sizeof(countPtr));
    const bool countOk = countPtrOk && countPtr >= 0x10000 && read_at(countPtr, &count, sizeof(count));
    uintptr_t row = 0;
    bool modelOk = false, keyOk = false;
    if (rowsOk && rows >= 0x10000) {
        row = static_cast<uintptr_t>(rows) + 20u * kRowStride;
        modelOk = read_at(row + 8, &model, sizeof(model));
        keyOk = read_at(row + 0x344, &feKey, sizeof(feKey));
    }
    const bool profileOk = read_at(kProfileCarKey, &profileKey, sizeof(profileKey));
    const bool ready = rowsOk && countOk && count == 21 && modelOk && keyOk &&
        model == kCoopersModel && feKey == kCoopersFeKey;
    char line[512]{};
    SYSTEMTIME t{}; GetLocalTime(&t);
    snprintf(line, sizeof(line),
        "%04u-%02u-%02u %02u:%02u:%02u.%03u sample=%u rows[%s]=%08X countPtr[%s]=%08X count[%s]=%u row20=%08X model[%s]=%08X feKey[%s]=%08X profileKey[%s]=%08X READY=%u\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,n,
        rowsOk?"ok":"bad",rows,countPtrOk?"ok":"bad",countPtr,countOk?"ok":"bad",count,
        static_cast<uint32_t>(row),modelOk?"ok":"bad",model,keyOk?"ok":"bad",feKey,
        profileOk?"ok":"bad",profileKey,ready?1:0);
    append(line);
}

DWORD WINAPI run_probe(void*) {
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return 0;
    snprintf(g_logPath, sizeof(g_logPath),
        "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\RaceCarBridgeReadinessProbe.log", profile);
    append("--- RaceCarBridgeReadinessProbe started; READ-ONLY; no hooks/patches ---\r\n");
    if (!exact_exe()) { append("REFUSED_EXE_MISMATCH\r\n"); return 0; }
    for (unsigned i = 0; i < 90; ++i) {
        sample(i);
        Sleep(2000);
    }
    append("PROBE_FINISHED after 180 seconds\r\n");
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, run_probe, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
