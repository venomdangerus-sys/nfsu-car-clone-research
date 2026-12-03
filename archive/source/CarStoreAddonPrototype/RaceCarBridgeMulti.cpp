#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Resolve validated COOPERS and MUSTANG rows in English NFSU 1.4.
namespace {
constexpr uintptr_t kOriginal = 0x004AC0F0;
constexpr uintptr_t kBuildRide = 0x004AC5A0;
constexpr uintptr_t kRowsOperand = 0x004BC18D + 3;
constexpr uintptr_t kCountOperand = 0x004BC176 + 1;
constexpr uint32_t kProfile = 0x00758C28;
constexpr uint32_t kRowStride = 0x348;
constexpr uint32_t kOriginalRows = 20;
constexpr uint32_t kRequiredRows = 22;
constexpr uint32_t kCoopersKey = 0xDC54D8EB;
constexpr uint32_t kMustangKey = 0xEC64AE2F;
constexpr uint32_t kCoopersModel = 0xF74639DA;
constexpr uint32_t kMustangModel = 0x07560F1E;
constexpr char kExe[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kSha[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr uintptr_t kPlayerCalls[] = {
    0x004B4B9C, 0x004B4DDA, 0x004B500A, 0x004B5201,
    0x004B54DA, 0x004B590A, 0x004B5B71
};
constexpr uintptr_t kDirectCall = 0x004B60E3;
char g_logPath[MAX_PATH]{};
volatile LONG g_lock = 0;
volatile LONG g_ready = 0;
uint32_t g_rowsBase = 0;
bool read_at(uintptr_t address, void* out, size_t size);

uint32_t find_addon_row(uint32_t feKey) {
    if (feKey != kCoopersKey && feKey != kMustangKey) return 0;
    const bool isMustang = feKey == kMustangKey;
    const uintptr_t row = g_rowsBase + (kOriginalRows + isMustang) * kRowStride;
    uint32_t header = 0, model = 0, key = 0;
    if (!read_at(row, &header, 4) || !read_at(row + 8, &model, 4) ||
        !read_at(row + 0x344, &key, 4) || header != 1 ||
        model != (isMustang ? kMustangModel : kCoopersModel) || key != feKey) return 0;
    return static_cast<uint32_t>(row);
}

bool read_at(uintptr_t address, void* out, size_t size) {
    SIZE_T read = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), out, size, &read) && read == size;
}

void log_event(const char* text, uint32_t key = 0, uint32_t player = 0, uint32_t output = 0, uint32_t result = 0, uint32_t caller = 0) {
    if (!g_logPath[0]) return;
    while (InterlockedCompareExchange(&g_lock, 1, 0)) Sleep(0);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[400]{};
    int len = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u [RaceCarBridge Multi] %s caller=%08X key=%08X player=%u output=%08X result=%08X\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,
        text,caller,key,player,output,result);
    HANDLE h = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        if (len > 0 && len < static_cast<int>(sizeof(line))) WriteFile(h, line, static_cast<DWORD>(len), &written, nullptr);
        CloseHandle(h);
    }
    InterlockedExchange(&g_lock, 0);
}

bool exact_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr,path,MAX_PATH) || lstrcmpiA(path,kExe)) return false;
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    bool ok = false;
    if (GetFileSize(h,nullptr) == 3178496 &&
        CryptAcquireContextA(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)) {
        BYTE buffer[65536]{};
        DWORD got = 0;
        bool readOk = true;
        while (ReadFile(h,buffer,sizeof(buffer),&got,nullptr) && got) {
            if (!CryptHashData(hash,buffer,got,0)) { readOk = false; break; }
        }
        BYTE digest[32]{};
        DWORD digestSize = sizeof(digest);
        if (readOk && CryptGetHashParam(hash,HP_HASHVAL,digest,&digestSize,0) && digestSize == sizeof(digest)) {
            char hex[65]{};
            for (unsigned i=0;i<32;i++) snprintf(hex+2*i,3,"%02X",digest[i]);
            ok = lstrcmpiA(hex,kSha) == 0;
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider,0);
    CloseHandle(h);
    return ok && reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) == 0x00400000;
}

bool sidecar_ready() {
    uint32_t rows=0,countPtr=0,count=0;
    if (!read_at(kRowsOperand,&rows,4) || !read_at(kCountOperand,&countPtr,4) ||
        rows < 0x10000 || countPtr < 0x10000 || !read_at(countPtr,&count,4) ||
        count != kRequiredRows) return false;
    g_rowsBase = rows;
    if (!find_addon_row(kCoopersKey) || !find_addon_row(kMustangKey)) return false;
    return true;
}
}

// 004AC0F0 takes EAX=key, ECX=profile, EDX=player, [ESP+4]=RideInfo output,
// and returns with RET 4. 004AC5A0 takes three stack arguments and RET 8;
// its caller drops the remaining output argument. Mirror that exact sequence.
extern "C" uint32_t __cdecl race_bridge_dispatch(uint32_t key,uint32_t profile,uint32_t player,uint32_t output,uint32_t caller) {
    uintptr_t target = kOriginal;
    uint32_t row = 0;
    bool bridge = profile == kProfile && InterlockedCompareExchange(&g_ready,0,0) == 1;
    if (bridge) row=find_addon_row(key);
    bridge = bridge && row != 0;
    uint32_t result=0;
    if (bridge) {
        target = kBuildRide;
        __asm__ __volatile__(
            "pushl %[out]\n\t"
            "pushl %[player]\n\t"
            "pushl %[row]\n\t"
            "call *%[fn]\n\t"
            "addl $4, %%esp\n\t"
            : "=a" (result)
            : [out]"m"(output),[player]"m"(player),[row]"m"(row),[fn]"m"(target)
            : "ecx","edx","memory","cc");
        log_event("ADDON_ROW_DISPATCHED",key,player,output,result,caller);
    } else {
        __asm__ __volatile__(
            "pushl %[out]\n\t"
            "movl %[key], %%eax\n\t"
            "movl %[profile], %%ecx\n\t"
            "movl %[player], %%edx\n\t"
            "call *%[fn]\n\t"
            : "=a" (result)
            : [out]"m"(output),[key]"m"(key),[profile]"m"(profile),[player]"m"(player),[fn]"m"(target)
            : "ecx","edx","memory","cc");
        log_event("ORIGINAL_RESOLVER",key,player,output,result,caller);
    }
    return result;
}

extern "C" __attribute__((naked)) void race_bridge_hook() {
    __asm__ __volatile__(
        "pushl (%%esp)\n\t"
        "pushl 8(%%esp)\n\t"
        "pushl %%edx\n\t"
        "pushl %%ecx\n\t"
        "pushl %%eax\n\t"
        "call _race_bridge_dispatch\n\t"
        "addl $20, %%esp\n\t"
        "ret $4\n\t" : : : "memory");
}

extern "C" uint32_t __cdecl race_direct_dispatch(uint32_t caller,uint32_t row,uint32_t player,uint32_t output) {
    uint32_t selectedKey = 0;
    read_at(kProfile,&selectedKey,4);
    const uint32_t addonRow = InterlockedCompareExchange(&g_ready,0,0) == 1 ? find_addon_row(selectedKey) : 0;
    const bool bridge = addonRow != 0;
    const uint32_t actualRow = bridge ? addonRow : row;
    uint32_t result = 0;
    const uintptr_t target = kBuildRide;
    __asm__ __volatile__(
        "pushl %[out]\n\t"
        "pushl %[player]\n\t"
        "pushl %[row]\n\t"
        "call *%[fn]\n\t"
        "addl $4, %%esp\n\t"
        : "=a" (result)
        : [out]"m"(output),[player]"m"(player),[row]"m"(actualRow),[fn]"m"(target)
        : "ecx","edx","memory","cc");
    log_event(bridge ? "ADDON_DIRECT_DISPATCHED" : "ORIGINAL_DIRECT_BUILDER",
        selectedKey,player,output,result,caller);
    return result;
}

extern "C" __attribute__((naked)) void race_direct_hook() {
    __asm__ __volatile__(
        // Original stack: return, row, player, output. Push a copy in cdecl order.
        "pushl 12(%%esp)\n\t"
        "pushl 12(%%esp)\n\t"
        "pushl 12(%%esp)\n\t"
        "pushl 12(%%esp)\n\t"
        "call _race_direct_dispatch\n\t"
        "addl $16, %%esp\n\t"
        "ret $8\n\t" : : : "memory");
}

static bool valid_call(uintptr_t site, uintptr_t target) {
    uint8_t actual[5]{};
    if (!read_at(site,actual,sizeof(actual)) || actual[0] != 0xE8) return false;
    int32_t displacement = 0;
    memcpy(&displacement,actual+1,4);
    return static_cast<uintptr_t>(site+5+displacement) == target;
}

static bool patch_call(uintptr_t site, uintptr_t hook) {
    const intptr_t distance = static_cast<intptr_t>(hook) - (site+5);
    if (distance < INT32_MIN || distance > INT32_MAX) return false;
    uint8_t bytes[5] = {0xE8,0,0,0,0};
    const int32_t rel = static_cast<int32_t>(distance);
    memcpy(bytes+1,&rel,4);
    DWORD protect=0;
    if (!VirtualProtect(reinterpret_cast<void*>(site),sizeof(bytes),PAGE_EXECUTE_READWRITE,&protect)) return false;
    memcpy(reinterpret_cast<void*>(site),bytes,sizeof(bytes));
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(site),sizeof(bytes));
    DWORD ignored=0;
    VirtualProtect(reinterpret_cast<void*>(site),sizeof(bytes),protect,&ignored);
    return true;
}

static DWORD WINAPI install(void*) {
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE",profile,MAX_PATH)) return 0;
    snprintf(g_logPath,sizeof(g_logPath),"%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\RaceCarBridgeMulti.log",profile);
    log_event("DLL_LOADED");
    if (!exact_exe()) { log_event("REFUSED_EXE_MISMATCH"); return 0; }
    for (;;) {
        if (sidecar_ready()) break;
        Sleep(500);
    }
    log_event("SIDECAR_READY",0,0,g_rowsBase,kRequiredRows);
    for (const uintptr_t site : kPlayerCalls) {
        if (!valid_call(site,kOriginal)) { log_event("REFUSED_PLAYER_SIGNATURE",0,0,0,0,static_cast<uint32_t>(site)); return 0; }
    }
    if (!valid_call(kDirectCall,kBuildRide)) { log_event("REFUSED_DIRECT_SIGNATURE"); return 0; }
    for (const uintptr_t site : kPlayerCalls) {
        if (!patch_call(site,reinterpret_cast<uintptr_t>(&race_bridge_hook))) {
            log_event("PLAYER_CALL_PATCH_FAILED",0,0,0,0,static_cast<uint32_t>(site)); return 0;
        }
    }
    if (!patch_call(kDirectCall,reinterpret_cast<uintptr_t>(&race_direct_hook))) {
        log_event("DIRECT_CALL_PATCH_FAILED",0,0,0,0,static_cast<uint32_t>(kDirectCall)); return 0;
    }
    InterlockedExchange(&g_ready,1);
    log_event("ACTIVE_ALL_RACE_PATHS");
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr,0,install,nullptr,0,nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
