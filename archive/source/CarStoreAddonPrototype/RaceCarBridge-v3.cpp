#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// English NFSU 1.4, exact executable only. The FE add-on creates COOPERS at
// sidecar row 20. The race player resolver still scans 20 embedded profile rows.
// This bridge changes only the seven player resolver calls in the race setup
// switch and one direct current-car builder call. Other keys use the original
// game functions with their original arguments. Unlike v2, hook installation
// does not wait for FE sidecar initialization; the sidecar is validated at the
// moment a COOPERS call is dispatched.
namespace {
constexpr uintptr_t kOriginal = 0x004AC0F0;
constexpr uintptr_t kBuildRide = 0x004AC5A0;
constexpr uintptr_t kRowsOperand = 0x004BC18D + 3;
constexpr uintptr_t kCountOperand = 0x004BC176 + 1;
constexpr uint32_t kCoopersKey = 0xDC54D8EB;
constexpr uint32_t kCoopersModel = 0xF74639DA;
constexpr uint32_t kProfile = 0x00758C28;
constexpr uint32_t kRowStride = 0x348;
constexpr char kExe[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kSha[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr uintptr_t kPlayerCalls[] = {
    0x004B4B9C, 0x004B4DDA, 0x004B500A, 0x004B5201,
    0x004B54DA, 0x004B590A, 0x004B5B71
};
constexpr uintptr_t kDirectCall = 0x004B60E3;
char g_logPath[MAX_PATH]{};
volatile LONG g_lock = 0;
volatile LONG g_hooksActive = 0;
uint32_t g_coopersRow = 0;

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
    int len = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u [RaceCarBridge v3] %s caller=%08X key=%08X player=%u output=%08X result=%08X\r\n",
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

bool sidecar_row(uint32_t* outRow, uint32_t* outRows, uint32_t* outCountPtr,
    uint32_t* outCount, uint32_t* outModel, uint32_t* outKey) {
    uint32_t rows=0,countPtr=0,count=0,model=0,key=0;
    const bool operandsOk = read_at(kRowsOperand,&rows,4) && read_at(kCountOperand,&countPtr,4);
    const bool countOk = operandsOk && rows >= 0x10000 && countPtr >= 0x10000 &&
        read_at(countPtr,&count,4) && count == 21;
    const uintptr_t row = countOk ? static_cast<uintptr_t>(rows) + 20*kRowStride : 0;
    const bool rowOk = row && read_at(row+8,&model,4) && read_at(row+0x344,&key,4) &&
        model == kCoopersModel && key == kCoopersKey;
    if (outRow) *outRow = rowOk ? static_cast<uint32_t>(row) : 0;
    if (outRows) *outRows = rows;
    if (outCountPtr) *outCountPtr = countPtr;
    if (outCount) *outCount = count;
    if (outModel) *outModel = model;
    if (outKey) *outKey = key;
    if (rowOk) g_coopersRow = static_cast<uint32_t>(row);
    return rowOk;
}
}

// 004AC0F0 takes EAX=key, ECX=profile, EDX=player, [ESP+4]=RideInfo output,
// and returns with RET 4. 004AC5A0 takes three stack arguments and RET 8;
// its caller drops the remaining output argument. Mirror that exact sequence.
extern "C" uint32_t __cdecl race_bridge_dispatch(uint32_t key,uint32_t profile,uint32_t player,uint32_t output,uint32_t caller) {
    uintptr_t target = kOriginal;
    uint32_t row = 0;
    bool bridge = key == kCoopersKey && profile == kProfile &&
        InterlockedCompareExchange(&g_hooksActive,0,0) == 1;
    if (bridge) {
        uint32_t rows=0,countPtr=0,count=0,model=0,actualKey=0;
        bridge = sidecar_row(&row,&rows,&countPtr,&count,&model,&actualKey);
        if (!bridge) {
            char detail[240]{};
            snprintf(detail,sizeof(detail),"COOPERS_NO_SIDECAR rows=%08X countPtr=%08X count=%u model=%08X feKey=%08X",
                rows,countPtr,count,model,actualKey);
            log_event(detail,key,player,output,0,caller);
        }
    }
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
        log_event("COOPERS_ROW_DISPATCHED",key,player,output,result,caller);
    } else {
        if (key == kCoopersKey) log_event("COOPERS_FELL_BACK",key,player,output,0,caller);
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
    uint32_t currentRow=0,rows=0,countPtr=0,count=0,model=0,actualKey=0;
    const bool bridge = selectedKey == kCoopersKey &&
        InterlockedCompareExchange(&g_hooksActive,0,0) == 1 &&
        sidecar_row(&currentRow,&rows,&countPtr,&count,&model,&actualKey);
    if (selectedKey == kCoopersKey && !bridge) {
        char detail[240]{};
        snprintf(detail,sizeof(detail),"COOPERS_DIRECT_NO_SIDECAR rows=%08X countPtr=%08X count=%u model=%08X feKey=%08X",
            rows,countPtr,count,model,actualKey);
        log_event(detail,selectedKey,player,output,0,caller);
    }
    const uint32_t actualRow = bridge ? currentRow : row;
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
    log_event(bridge ? "COOPERS_DIRECT_DISPATCHED" : "ORIGINAL_DIRECT_BUILDER",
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
    snprintf(g_logPath,sizeof(g_logPath),"%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\RaceCarBridge-v3.log",profile);
    log_event("DLL_LOADED");
    if (!exact_exe()) { log_event("REFUSED_EXE_MISMATCH"); return 0; }
    // Do not wait on pointers patched by another ASI. v2 could sit here
    // indefinitely even though the FE sidecar later became valid.
    for (const uintptr_t site : kPlayerCalls) {
        if (!valid_call(site,kOriginal)) { log_event("REFUSED_PLAYER_SIGNATURE",0,0,0,0,static_cast<uint32_t>(site)); return 0; }
    }
    if (!valid_call(kDirectCall,kBuildRide)) { log_event("REFUSED_DIRECT_SIGNATURE"); return 0; }
    size_t applied = 0;
    for (const uintptr_t site : kPlayerCalls) {
        if (!patch_call(site,reinterpret_cast<uintptr_t>(&race_bridge_hook))) {
            while (applied) {
                --applied;
                patch_call(kPlayerCalls[applied],kOriginal);
            }
            log_event("PLAYER_CALL_PATCH_FAILED_ROLLED_BACK",0,0,0,0,static_cast<uint32_t>(site)); return 0;
        }
        ++applied;
    }
    if (!patch_call(kDirectCall,reinterpret_cast<uintptr_t>(&race_direct_hook))) {
        while (applied) {
            --applied;
            patch_call(kPlayerCalls[applied],kOriginal);
        }
        log_event("DIRECT_CALL_PATCH_FAILED_ROLLED_BACK",0,0,0,0,static_cast<uint32_t>(kDirectCall)); return 0;
    }
    InterlockedExchange(&g_hooksActive,1);
    uint32_t row=0,rows=0,countPtr=0,count=0,model=0,key=0;
    const bool readyNow=sidecar_row(&row,&rows,&countPtr,&count,&model,&key);
    log_event(readyNow ? "ACTIVE_ALL_RACE_PATHS_SIDECAR_READY" : "ACTIVE_ALL_RACE_PATHS_WAITING_FOR_SIDECAR",
        key,0,row,count,0);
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
