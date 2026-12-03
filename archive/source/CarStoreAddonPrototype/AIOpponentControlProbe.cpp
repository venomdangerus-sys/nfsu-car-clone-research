#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void __attribute__((fastcall)) control_sink_detour(
    void*, void*, uint32_t, uint32_t, uint32_t, uint32_t);

// Diagnostic-only probe for the sink method referenced by AI controller
// vtable slots +0x38 in the current English NFSU1 v1.4 test executable.
namespace {
constexpr uintptr_t kImageBase = 0x00400000;
constexpr uintptr_t kSinkSite = 0x0045E180;
constexpr size_t kPatchLength = 8; // two complete instructions
constexpr uint32_t kExeSize = 3178496;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kExeSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr char kLogName[] = "AIOpponentStateGateProbe.log";
constexpr uint8_t kExpected[kPatchLength] = {0x8B,0x44,0x24,0x04,0x8B,0x54,0x24,0x08};
constexpr uintptr_t kModePointerGlobal = 0x0073619C;
constexpr uintptr_t kGateBGlobal = 0x0078A368;
constexpr uintptr_t kGateAGlobal = 0x0078A344;
constexpr uintptr_t kGateDGlobal = 0x007361A8;

using SinkFn = void (__attribute__((thiscall)) *)(void*, uint32_t, uint32_t, uint32_t, uint32_t);
void* g_trampoline = nullptr;
bool g_installed = false;
volatile LONG g_logLock = 0;
char g_logPath[MAX_PATH]{};

struct RateSlot { uintptr_t self{}; uintptr_t caller{}; DWORD last{}; uint32_t calls{}; };
RateSlot g_slots[128]{};

void lock_log() { while (InterlockedCompareExchange(&g_logLock, 1, 0) != 0) Sleep(0); }
void unlock_log() { InterlockedExchange(&g_logLock, 0); }

void log_line(const char* message) {
    if (!g_logPath[0]) return;
    lock_log();
    HANDLE file = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        SYSTEMTIME st{}; GetLocalTime(&st);
        char line[1600]{};
        int n = snprintf(line, sizeof(line),
            "%04u-%02u-%02u %02u:%02u:%02u.%03u [AIOpponentControlProbe] %s\r\n",
            st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,st.wMilliseconds,message);
        if (n > 0) { DWORD written=0; WriteFile(file,line,static_cast<DWORD>(n<sizeof(line)?n:sizeof(line)-1),&written,nullptr); }
        CloseHandle(file);
    }
    unlock_log();
}

bool readable(uintptr_t address, size_t length) {
    if (!address || !length) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(address),&mbi,sizeof(mbi)) ||
        mbi.State!=MEM_COMMIT || (mbi.Protect&(PAGE_NOACCESS|PAGE_GUARD))) return false;
    uintptr_t begin=reinterpret_cast<uintptr_t>(mbi.BaseAddress), end=begin+mbi.RegionSize;
    return address>=begin && address<=end && length<=end-address;
}

template<class T> bool read_value(uintptr_t address,T& value) {
    if (!readable(address,sizeof(T))) return false;
    value=*reinterpret_cast<const T*>(address); return true;
}

bool exact_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr,path,MAX_PATH) || lstrcmpiA(path,kExePath)!=0 ||
        reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))!=kImageBase) return false;
    HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; HCRYPTPROV provider=0; HCRYPTHASH hash=0; bool ok=false;
    if (GetFileSizeEx(file,&size) && size.QuadPart==kExeSize &&
        CryptAcquireContextA(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)) {
        uint8_t buffer[65536]{}; DWORD got=0; bool readOk=true;
        while(ReadFile(file,buffer,sizeof(buffer),&got,nullptr)&&got) if(!CryptHashData(hash,buffer,got,0)){readOk=false;break;}
        uint8_t digest[32]{}; DWORD digestSize=sizeof(digest);
        if(readOk&&CryptGetHashParam(hash,HP_HASHVAL,digest,&digestSize,0)&&digestSize==sizeof(digest)) {
            char hex[65]{}; for(unsigned i=0;i<32;++i) snprintf(hex+2*i,3,"%02X",digest[i]);
            ok=lstrcmpiA(hex,kExeSha256)==0;
        }
    }
    if(hash) CryptDestroyHash(hash); if(provider) CryptReleaseContext(provider,0); CloseHandle(file); return ok;
}

bool set_log_path() {
    char profile[MAX_PATH]{};
    if(!GetEnvironmentVariableA("USERPROFILE",profile,MAX_PATH)) return false;
    int n=snprintf(g_logPath,sizeof(g_logPath),
        "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\%s",profile,kLogName);
    return n>0&&n<static_cast<int>(sizeof(g_logPath));
}

bool install_hook() {
    if(!readable(kSinkSite,kPatchLength)||memcmp(reinterpret_cast<const void*>(kSinkSite),kExpected,kPatchLength)!=0) return false;
    g_trampoline=VirtualAlloc(nullptr,kPatchLength+5,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
    if(!g_trampoline) return false;
    memcpy(g_trampoline,reinterpret_cast<const void*>(kSinkSite),kPatchLength);
    auto* tramp=static_cast<uint8_t*>(g_trampoline); tramp[kPatchLength]=0xE9;
    int32_t back=static_cast<int32_t>((kSinkSite+kPatchLength)-(reinterpret_cast<uintptr_t>(tramp)+kPatchLength+5));
    memcpy(tramp+kPatchLength+1,&back,sizeof(back));
    intptr_t delta=reinterpret_cast<uintptr_t>(&control_sink_detour)-(kSinkSite+5);
    if(delta<INT32_MIN||delta>INT32_MAX){VirtualFree(g_trampoline,0,MEM_RELEASE);g_trampoline=nullptr;return false;}
    uint8_t patch[kPatchLength]={0xE9,0,0,0,0,0x90,0x90,0x90}; int32_t rel=static_cast<int32_t>(delta);
    memcpy(patch+1,&rel,sizeof(rel)); DWORD oldProtect=0;
    if(!VirtualProtect(reinterpret_cast<void*>(kSinkSite),kPatchLength,PAGE_EXECUTE_READWRITE,&oldProtect)){
        VirtualFree(g_trampoline,0,MEM_RELEASE);g_trampoline=nullptr;return false;
    }
    memcpy(reinterpret_cast<void*>(kSinkSite),patch,sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(kSinkSite),kPatchLength);
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(kSinkSite),kPatchLength,oldProtect,&ignored);
    g_installed=true;return true;
}

void remove_hook() {
    if(g_installed){DWORD oldProtect=0;if(VirtualProtect(reinterpret_cast<void*>(kSinkSite),kPatchLength,PAGE_EXECUTE_READWRITE,&oldProtect)){
        memcpy(reinterpret_cast<void*>(kSinkSite),kExpected,kPatchLength);
        FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(kSinkSite),kPatchLength);
        DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(kSinkSite),kPatchLength,oldProtect,&ignored);
    }g_installed=false;}
    if(g_trampoline){VirtualFree(g_trampoline,0,MEM_RELEASE);g_trampoline=nullptr;}
}

void log_control(uintptr_t self, uintptr_t caller, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    lock_log();
    RateSlot* slot=nullptr;
    for(auto& s:g_slots) if(s.self==self&&s.caller==caller){slot=&s;break;}
    if(!slot) for(auto& s:g_slots) if(!s.self){slot=&s;s.self=self;s.caller=caller;break;}
    if(!slot){unlock_log();return;}
    ++slot->calls; DWORD now=GetTickCount();
    if(slot->last && now-slot->last<1000){unlock_log();return;}
    slot->last=now;
    float fa=0,fb=0,fc=0; memcpy(&fa,&a,4);memcpy(&fb,&b,4);memcpy(&fc,&c,4);
    uint32_t storedA=0,storedB=0,storedC=0;uint8_t storedD=0;
    bool fields=read_value(self+0x200,storedA)&&read_value(self+0x204,storedB)&&
        read_value(self+0x208,storedC)&&read_value(self+0x20C,storedD);
    uintptr_t modePtr=0; uint32_t modeState=0, gateB=0, gateD=0; uint8_t gateA=0;
    const bool modePtrRead=read_value(kModePointerGlobal,modePtr);
    const bool modeStateRead=modePtrRead&&read_value(modePtr,modeState);
    const bool gateBRead=read_value(kGateBGlobal,gateB);
    const bool gateARead=read_value(kGateAGlobal,gateA);
    const bool gateDRead=read_value(kGateDGlobal,gateD);
    char line[1300]{};
    snprintf(line,sizeof(line),"SINK_SET caller=%08lX self=%08lX calls=%lu args=%08lX,%08lX,%08lX,%08lX floats=%.6g,%.6g,%.6g byte=%02X fields=%s%08lX,%08lX,%08lX,%02X statePtr=%s%08lX state=%s%08lX gate78A368=%s%08lX gate78A344=%s%02X gate7361A8=%s%08lX",
        static_cast<unsigned long>(caller),static_cast<unsigned long>(self),static_cast<unsigned long>(slot->calls),
        static_cast<unsigned long>(a),static_cast<unsigned long>(b),static_cast<unsigned long>(c),static_cast<unsigned long>(d),
        fa,fb,fc,static_cast<unsigned>(d&0xFF),fields?"":"unreadable/",
        static_cast<unsigned long>(storedA),static_cast<unsigned long>(storedB),static_cast<unsigned long>(storedC),static_cast<unsigned>(storedD),
        modePtrRead?"":"unreadable/",static_cast<unsigned long>(modePtr),
        modeStateRead?"":"unreadable/",static_cast<unsigned long>(modeState),
        gateBRead?"":"unreadable/",static_cast<unsigned long>(gateB),
        gateARead?"":"unreadable/",static_cast<unsigned>(gateA),
        gateDRead?"":"unreadable/",static_cast<unsigned long>(gateD));
    // Write directly while the rate table lock is held.
    if(g_logPath[0]){
        HANDLE file=CreateFileA(g_logPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE){SYSTEMTIME st{};GetLocalTime(&st);char out[1500]{};
            int n=snprintf(out,sizeof(out),"%04u-%02u-%02u %02u:%02u:%02u.%03u [AIOpponentControlProbe] %s\r\n",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,st.wMilliseconds,line);
            DWORD written=0;if(n>0)WriteFile(file,out,static_cast<DWORD>(n<sizeof(out)?n:sizeof(out)-1),&written,nullptr);CloseHandle(file);}
    }
    unlock_log();
}

DWORD WINAPI install_worker(void*) {
    if(!set_log_path()) return 0;
    log_line("LOADED; verifying target and sink method signature; logging 0044B354 global state gates");
    if(!exact_exe()){log_line("REFUSED: executable path/hash/base mismatch");return 0;}
    if(!install_hook()){log_line("REFUSED: 0045E180 signature/install failed; expected 8B 44 24 04 8B 54 24 08");return 0;}
    char active[256]{}; snprintf(active,sizeof(active),"ACTIVE pid=%lu hook=0045E180 signature=8B 44 24 04 8B 54 24 08; records args and stored fields after original call",GetCurrentProcessId()); log_line(active);
    return 0;
}
} // namespace

extern "C" void __attribute__((fastcall)) control_sink_detour(
    void* self, void*, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    const uintptr_t caller=reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    auto original=reinterpret_cast<SinkFn>(g_trampoline);
    original(self,a,b,c,d);
    log_control(reinterpret_cast<uintptr_t>(self),caller,a,b,c,d);
}

BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(module);HANDLE thread=CreateThread(nullptr,0,install_worker,module,0,nullptr);if(thread)CloseHandle(thread);}
    else if(reason==DLL_PROCESS_DETACH) remove_hook();
    return TRUE;
}
