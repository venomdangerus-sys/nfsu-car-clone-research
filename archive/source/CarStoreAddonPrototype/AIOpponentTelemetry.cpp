#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void __attribute__((fastcall)) ai_tick_detour(void*, void*, float);
extern "C" void __attribute__((cdecl)) command_build_detour(void*);

// Diagnostic-only hooks for the English NFSU1 v1.4 test executable.
// The hooks forward unchanged arguments to the original functions. They only
// read controller/action state and actor coordinates; they never write game data.
namespace {
constexpr uintptr_t kImageBase = 0x00400000;
constexpr uintptr_t kAiTickSite = 0x0044B1B0;
constexpr uintptr_t kCommandBuildSite = 0x0044C550;
constexpr uint32_t kExeSize = 3178496;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kExeSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
// Keep the original telemetry journal intact: the deeper state snapshot has
// its own file so old captures remain comparable.
constexpr char kLogName[] = "AIOpponentStateDetail.log";
constexpr size_t kPatchLength = 6;
constexpr uint32_t kControllerAction = 0x3F8;
constexpr uint32_t kControllerActor = 0x04;
constexpr uint32_t kControllerSink = 0x08;
constexpr uint32_t kActorPosition = 0x60;
constexpr uint32_t kActionFields = 0x1E4;

using AiTickFn = void (__attribute__((thiscall)) *)(void*, float);
using CommandBuildFn = void (__attribute__((cdecl)) *)(void*);

struct Hook {
    uintptr_t site{};
    uint8_t expected[kPatchLength]{};
    void* detour{};
    void* trampoline{};
    bool installed{};
};

struct ControllerSlot {
    uintptr_t controller{};
    uintptr_t actor{};
    DWORD lastTickLog{};
    DWORD lastBuildLog{};
    uint32_t tickCalls{};
    uint32_t buildCalls{};
    float lastX{}, lastY{}, lastZ{};
    bool hasPosition{};
};

Hook g_tickHook{kAiTickSite, {0x55,0x8B,0xEC,0x83,0xE4,0xF0}, nullptr, nullptr, false};
Hook g_buildHook{kCommandBuildSite, {0x55,0x8B,0xEC,0x83,0xE4,0xF0}, nullptr, nullptr, false};
ControllerSlot g_slots[64]{};
volatile LONG g_lock = 0;
char g_logPath[MAX_PATH]{};

void lock_log() {
    while (InterlockedCompareExchange(&g_lock, 1, 0) != 0) Sleep(0);
}
void unlock_log() { InterlockedExchange(&g_lock, 0); }

void log_line(const char* message) {
    if (!g_logPath[0]) return;
    lock_log();
    HANDLE file = CreateFileA(g_logPath, FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        SYSTEMTIME st{}; GetLocalTime(&st);
        char line[1400]{};
        int n = snprintf(line, sizeof(line),
            "%04u-%02u-%02u %02u:%02u:%02u.%03u [AIOpponentTelemetry] %s\r\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
            st.wMilliseconds, message);
        if (n > 0) {
            DWORD written = 0;
            WriteFile(file, line, static_cast<DWORD>(n < sizeof(line) ? n : sizeof(line)-1), &written, nullptr);
        }
        CloseHandle(file);
    }
    unlock_log();
}

bool readable(uintptr_t address, size_t length) {
    if (!address || !length) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(address), &mbi, sizeof(mbi)) ||
        mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    const uintptr_t begin = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
    const uintptr_t end = begin + mbi.RegionSize;
    return address >= begin && address <= end && length <= end - address;
}

template <typename T> bool read_value(uintptr_t address, T& value) {
    if (!readable(address, sizeof(T))) return false;
    value = *reinterpret_cast<const T*>(address);
    return true;
}

bool exact_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH) ||
        lstrcmpiA(path, kExePath) != 0 ||
        reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) != kImageBase) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    HCRYPTPROV provider = 0; HCRYPTHASH hash = 0;
    bool ok = false;
    if (GetFileSizeEx(file, &size) && size.QuadPart == kExeSize &&
        CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        uint8_t buffer[65536]{}; DWORD got = 0; bool readOk = true;
        while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got) {
            if (!CryptHashData(hash, buffer, got, 0)) { readOk = false; break; }
        }
        uint8_t digest[32]{}; DWORD digestSize = sizeof(digest);
        if (readOk && CryptGetHashParam(hash, HP_HASHVAL, digest, &digestSize, 0) && digestSize == sizeof(digest)) {
            char hex[65]{};
            for (unsigned i = 0; i < 32; ++i) snprintf(hex + 2*i, 3, "%02X", digest[i]);
            ok = lstrcmpiA(hex, kExeSha256) == 0;
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(file);
    return ok;
}

bool set_log_path() {
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return false;
    int n = snprintf(g_logPath, sizeof(g_logPath),
        "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\%s",
        profile, kLogName);
    return n > 0 && n < static_cast<int>(sizeof(g_logPath));
}

bool install_hook(Hook& hook) {
    if (!readable(hook.site, kPatchLength) ||
        memcmp(reinterpret_cast<const void*>(hook.site), hook.expected, kPatchLength) != 0) return false;
    hook.trampoline = VirtualAlloc(nullptr, kPatchLength + 5, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!hook.trampoline) return false;
    memcpy(hook.trampoline, reinterpret_cast<const void*>(hook.site), kPatchLength);
    uint8_t* tramp = static_cast<uint8_t*>(hook.trampoline);
    tramp[kPatchLength] = 0xE9;
    const int32_t back = static_cast<int32_t>((hook.site + kPatchLength) -
        (reinterpret_cast<uintptr_t>(tramp) + kPatchLength + 5));
    memcpy(tramp + kPatchLength + 1, &back, sizeof(back));

    const intptr_t delta = reinterpret_cast<uintptr_t>(hook.detour) - (hook.site + 5);
    if (delta < INT32_MIN || delta > INT32_MAX) { VirtualFree(hook.trampoline, 0, MEM_RELEASE); hook.trampoline = nullptr; return false; }
    uint8_t patch[kPatchLength] = {0xE9,0,0,0,0,0x90};
    const int32_t rel = static_cast<int32_t>(delta);
    memcpy(patch + 1, &rel, sizeof(rel));
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(hook.site), kPatchLength, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        VirtualFree(hook.trampoline, 0, MEM_RELEASE); hook.trampoline = nullptr; return false;
    }
    memcpy(reinterpret_cast<void*>(hook.site), patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(hook.site), kPatchLength);
    DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(hook.site), kPatchLength, oldProtect, &ignored);
    hook.installed = true;
    return true;
}

void remove_hook(Hook& hook) {
    if (hook.installed) {
        DWORD oldProtect = 0;
        if (VirtualProtect(reinterpret_cast<void*>(hook.site), kPatchLength, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            memcpy(reinterpret_cast<void*>(hook.site), hook.expected, kPatchLength);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(hook.site), kPatchLength);
            DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(hook.site), kPatchLength, oldProtect, &ignored);
        }
        hook.installed = false;
    }
    if (hook.trampoline) { VirtualFree(hook.trampoline, 0, MEM_RELEASE); hook.trampoline = nullptr; }
}

ControllerSlot* slot_for(uintptr_t controller) {
    for (auto& slot : g_slots) if (slot.controller == controller) return &slot;
    for (auto& slot : g_slots) if (slot.controller == 0) { slot.controller = controller; return &slot; }
    return nullptr;
}

void log_state(const char* stage, uintptr_t controller, float dt, bool hasDt) {
    if (!readable(controller, 0x4A4)) return;
    uintptr_t actor = 0, sink = 0, action = 0, actionVtable = 0, sinkVtable = 0;
    read_value(controller + kControllerActor, actor);
    read_value(controller + kControllerSink, sink);
    read_value(controller + kControllerAction, action);
    if (readable(action, 4)) read_value(action, actionVtable);
    if (readable(sink, 4)) read_value(sink, sinkVtable);
    uintptr_t sink38 = 0, sink3c = 0;
    if (sinkVtable) { read_value(sinkVtable + 0x38, sink38); read_value(sinkVtable + 0x3C, sink3c); }
    float x = 0, y = 0, z = 0, a = 0, b = 0, c = 0;
    const bool havePos = read_value(actor + kActorPosition, x) &&
        read_value(actor + kActorPosition + 4, y) && read_value(actor + kActorPosition + 8, z);
    if (readable(action, kActionFields + 12)) {
        read_value(action + kActionFields, a); read_value(action + kActionFields + 4, b); read_value(action + kActionFields + 8, c);
    }
    uint8_t state0 = 0, state1 = 0, state2 = 0, state3 = 0;
    uint32_t actionMode = 0, actionArg0 = 0;
    if (readable(action, 0x1F4)) {
        read_value(action + 0x1F0, state0); read_value(action + 0x1F1, state1); read_value(action + 0x1F2, state2);
        read_value(action + 0x1F3, state3);
    }
    if (readable(action, 0x1FC)) {
        read_value(action + 0x1F8, actionMode);
        read_value(action + 0x1F4, actionArg0);
    }
    uint8_t ctrlGate46c = 0, ctrl410 = 0, ctrl4d0 = 0, ctrl4d1 = 0;
    uint32_t ctrlRoute470 = 0, ctrlChoice478 = 0;
    read_value(controller + 0x46C, ctrlGate46c);
    read_value(controller + 0x410, ctrl410);
    read_value(controller + 0x4D0, ctrl4d0);
    read_value(controller + 0x4D1, ctrl4d1);
    read_value(controller + 0x470, ctrlRoute470);
    read_value(controller + 0x478, ctrlChoice478);
    uintptr_t actorContext = 0, actorContext18 = 0;
    read_value(controller + 0x04, actorContext);
    if (actorContext) read_value(actorContext + 0x18, actorContext18);
    uint8_t gateA = 0; uint32_t gateB = 0, gateC = 0, gateD = 0;
    read_value(0x0078A344, gateA); read_value(0x007361A8, gateB);
    read_value(0x00736090, gateC); read_value(0x007360B8, gateD);
    uint32_t controllerTime = 0, global7360ac = 0, global7361c4 = 0, global78a320 = 0;
    uintptr_t global7361f0Ptr = 0; uint32_t global7361f0State = 0;
    float controllerTimer = 0;
    read_value(controller + 0x420, controllerTime); read_value(controller + 0x4A0, controllerTimer);
    read_value(0x007360AC, global7360ac); read_value(0x007361C4, global7361c4);
    read_value(0x0078A320, global78a320); read_value(0x007361F0, global7361f0Ptr);
    if (global7361f0Ptr) read_value(global7361f0Ptr, global7361f0State);

    lock_log();
    ControllerSlot* slot = slot_for(controller);
    if (!slot) { unlock_log(); return; }
    const DWORD now = GetTickCount();
    uint32_t count = 0; float dx = 0, dy = 0, dz = 0;
    bool due = false;
    if (strcmp(stage, "AI_TICK") == 0) {
        count = ++slot->tickCalls;
        due = slot->lastTickLog == 0 || now - slot->lastTickLog >= 1000;
        if (due) {
            slot->lastTickLog = now;
            if (havePos && slot->hasPosition && slot->actor == actor) {
                dx=x-slot->lastX; dy=y-slot->lastY; dz=z-slot->lastZ;
            }
            if (havePos) { slot->actor=actor; slot->lastX=x; slot->lastY=y; slot->lastZ=z; slot->hasPosition=true; }
        }
    } else {
        count = ++slot->buildCalls;
        due = slot->lastBuildLog == 0 || now - slot->lastBuildLog >= 1000;
        if (due) slot->lastBuildLog = now;
    }
    if (due) {
        char line[2200]{};
        snprintf(line, sizeof(line),
            "%s controller=%08lX calls=%lu dt=%s%.4f actor=%08lX pos=%s%.3f,%.3f,%.3f dpos=%.3f,%.3f,%.3f sink=%08lX sinkVtable=%08lX sink38=%08lX sink3C=%08lX action=%08lX actionVtable=%08lX actionFloats=%.3f,%.3f,%.3f actionFlags=%02X,%02X,%02X,%02X actionData1f4=%08lX actionType1f8=%08lX ctrlGate46c=%02X ctrl410=%02X ctrl4d0=%02X ctrl4d1=%02X ctrlRoute470=%08lX ctrlChoice478=%08lX actorContext=%08lX actorContext18=%08lX gates=%02X,%08lX,%08lX,%08lX ctrlTime=%lu ctrlTimer=%.3f g7360ac=%08lX g7361c4=%08lX g78a320=%08lX g7361f0Ptr=%08lX g7361f0State=%08lX",
            stage, static_cast<unsigned long>(controller), static_cast<unsigned long>(count), hasDt ? "" : "na/", dt,
            static_cast<unsigned long>(actor), havePos ? "" : "unreadable/", x,y,z, dx,dy,dz,
            static_cast<unsigned long>(sink), static_cast<unsigned long>(sinkVtable), static_cast<unsigned long>(sink38), static_cast<unsigned long>(sink3c),
            static_cast<unsigned long>(action), static_cast<unsigned long>(actionVtable), a,b,c, state0,state1,state2,state3,
            static_cast<unsigned long>(actionArg0), static_cast<unsigned long>(actionMode),
            static_cast<unsigned>(ctrlGate46c), static_cast<unsigned>(ctrl410), static_cast<unsigned>(ctrl4d0), static_cast<unsigned>(ctrl4d1),
            static_cast<unsigned long>(ctrlRoute470), static_cast<unsigned long>(ctrlChoice478),
            static_cast<unsigned long>(actorContext), static_cast<unsigned long>(actorContext18),
            gateA, static_cast<unsigned long>(gateB), static_cast<unsigned long>(gateC), static_cast<unsigned long>(gateD),
            static_cast<unsigned long>(controllerTime), controllerTimer,
            static_cast<unsigned long>(global7360ac), static_cast<unsigned long>(global7361c4),
            static_cast<unsigned long>(global78a320), static_cast<unsigned long>(global7361f0Ptr),
            static_cast<unsigned long>(global7361f0State));
        // log_line uses the same lock, so write this line inline while holding it.
        HANDLE file = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            SYSTEMTIME st{}; GetLocalTime(&st); char timestamped[2400]{};
            int n = snprintf(timestamped, sizeof(timestamped), "%04u-%02u-%02u %02u:%02u:%02u.%03u [AIOpponentTelemetry] %s\r\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, line);
            DWORD written=0; if (n>0) WriteFile(file,timestamped,static_cast<DWORD>(n<sizeof(timestamped)?n:sizeof(timestamped)-1),&written,nullptr);
            CloseHandle(file);
        }
    }
    unlock_log();
}

DWORD WINAPI install_worker(void* module) {
    if (!set_log_path()) return 0;
    log_line("LOADED; verifying target and hook signatures");
    if (!exact_exe()) { log_line("REFUSED: executable path/hash/base mismatch"); return 0; }
    g_tickHook.detour = reinterpret_cast<void*>(&ai_tick_detour);
    g_buildHook.detour = reinterpret_cast<void*>(&command_build_detour);
    if (!install_hook(g_tickHook)) { log_line("REFUSED: AI tick hook signature/install failed at 0044B1B0"); return 0; }
    if (!install_hook(g_buildHook)) {
        remove_hook(g_tickHook);
        log_line("REFUSED: command builder hook failed at 0044C550; first hook rolled back");
        return 0;
    }
    char line[256]{};
    snprintf(line,sizeof(line),"ACTIVE pid=%lu exeSha256=%s sites=0044B1B0,0044C550 signatures=55 8B EC 83 E4 F0 / 55 8B EC 83 E4 F0",
        GetCurrentProcessId(),kExeSha256);
    log_line(line);
    return 0;
}
} // namespace

extern "C" void __attribute__((fastcall)) ai_tick_detour(void* self, void*, float dt) {
    log_state("AI_TICK", reinterpret_cast<uintptr_t>(self), dt, true);
    auto original = reinterpret_cast<AiTickFn>(g_tickHook.trampoline);
    original(self, dt);
}

extern "C" void __attribute__((cdecl)) command_build_detour(void* self) {
    log_state("AI_COMMAND_BUILD", reinterpret_cast<uintptr_t>(self), 0.0f, false);
    auto original = reinterpret_cast<CommandBuildFn>(g_buildHook.trampoline);
    original(self);
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(nullptr, 0, install_worker, module, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
