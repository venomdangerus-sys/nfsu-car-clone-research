#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Observes the actual road-goal selection chain; never calls a selector twice,
// substitutes an action, or writes controller/actor data. Entry trampolines are
// the only in-process code changes. Separate from the catalogue and race bridge.
extern "C" uintptr_t __attribute__((fastcall)) select_detour(void*, void*, uintptr_t*, int);
extern "C" uintptr_t __attribute__((fastcall)) goal_detour(void*, void*, void*, int, int);
extern "C" int __attribute__((regparm(1))) candidate_detour(void*, void*, void*, void*, void*, void*);
extern "C" unsigned char __attribute__((fastcall)) admit_detour(void*, void*, uint32_t, uint32_t);

namespace {
constexpr char kExe[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kSha[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
struct Hook { uintptr_t site; unsigned size; uint8_t bytes[8]; void* detour; void* original; bool active; };
Hook g_select{0x004624D0,7,{0x8B,0x44,0x24,0x08,0x83,0xF8,0x14}};
Hook g_goal{0x0044D8B0,7,{0x6A,0xFF,0x68,0xF8,0x65,0x68,0x00}};
Hook g_candidate{0x0044F8A0,6,{0x55,0x8B,0xEC,0x83,0xE4,0xF0}};
Hook g_admit{0x00462740,6,{0x51,0xA1,0x34,0xAD,0x73,0x00}};
using SelectFn = uintptr_t (__attribute__((thiscall)) *)(void*,uintptr_t*,int);
using GoalFn = uintptr_t (__attribute__((thiscall)) *)(void*,void*,int,int);
// 0044F8A0 receives its context in EAX and five output pointers on the stack;
// all five are caller-cleaned (ADD ESP,14 at 0044DAE1).
using CandidateFn = int (__attribute__((regparm(1))) *)(void*,void*,void*,void*,void*,void*);
using AdmitFn = unsigned char (__attribute__((thiscall)) *)(void*,uint32_t,uint32_t);
thread_local uintptr_t g_controller = 0;
thread_local uint32_t g_sequence = 0;
volatile LONG g_nextSequence = 0;
volatile LONG g_lock = 0;
char g_path[MAX_PATH]{};
struct Sample { uintptr_t controller; unsigned stage; DWORD tick; uint32_t count, result; };
Sample g_samples[256]{};

uint32_t read32(uintptr_t at) {
    uint32_t value=0; SIZE_T got=0;
    if (at >= 0x10000) ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),&value,4,&got);
    return got==4 ? value : 0;
}
int read8s(uintptr_t at) {
    signed char value=0; SIZE_T got=0;
    if (at >= 0x10000) ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),&value,1,&got);
    return got==1 ? value : 0;
}
void lock() { while (InterlockedCompareExchange(&g_lock,1,0)) Sleep(0); }
void unlock() { InterlockedExchange(&g_lock,0); }
void line(const char* body) {
    if (!g_path[0]) return;
    SYSTEMTIME st{}; GetLocalTime(&st);
    char out[2400]{};
    int n=snprintf(out,sizeof(out),"%04u-%02u-%02u %02u:%02u:%02u.%03u [AIActionSelectionProbe] %s\r\n",
        st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond,st.wMilliseconds,body);
    if (n<=0) return;
    lock();
    HANDLE f=CreateFileA(g_path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f!=INVALID_HANDLE_VALUE) {
        DWORD written=0; WriteFile(f,out,static_cast<DWORD>(n<static_cast<int>(sizeof(out))?n:sizeof(out)-1),&written,nullptr); CloseHandle(f);
    }
    unlock();
}
bool due(uintptr_t controller,unsigned stage,uint32_t result) {
    const DWORD now=GetTickCount(); bool answer=false;
    lock();
    for (auto& sample:g_samples) {
        if (!sample.controller || (sample.controller==controller && sample.stage==stage)) {
            if (!sample.controller) { sample.controller=controller; sample.stage=stage; }
            ++sample.count;
            answer=sample.count<=6 || result!=sample.result || now-sample.tick>=1000;
            sample.result=result;
            if (answer) sample.tick=now;
            break;
        }
    }
    unlock(); return answer;
}
void snapshot(const char* stage,unsigned stageId,uintptr_t controller,uintptr_t context,
              uintptr_t goal,int argA,int argB,uint32_t result,uintptr_t resultAction) {
    if (!controller || !due(controller,stageId,result)) return;
    const uintptr_t actor=read32(controller+4);
    const uintptr_t info=context ? context : controller+0x2C;
    const uintptr_t actualGoal=goal ? goal : read32(controller+0x3FC);
    const uintptr_t vt=read32(actualGoal);
    const uintptr_t current=read32(controller+0x3F8);
    const uintptr_t carData=read32(actor+0x14);
    const int tuningIndex=read8s(carData+0x735);
    const uintptr_t paramBase=0x77A004+static_cast<intptr_t>(tuningIndex)*0x54;
    const uintptr_t data=read32(info+0x3A8);
    char body[2100]{};
    snprintf(body,sizeof(body),
        "%s sequence=%lu controller=%08lX actor=%08lX context=%08lX contextActor=%08lX contextMatches=%u "
        "argA=%08lX argB=%08lX result=%08lX returnedAction=%08lX returnedType=%08lX "
        "currentAction=%08lX currentType=%08lX currentPriority=%08lX requested3f4=%08lX "
        "goal=%08lX goalVtable=%08lX goalType=%08lX goalChoose14=%08lX goalDefault18=%08lX "
        "controllerVtable=%08lX actorState28=%08lX actorBehavior34=%08lX "
        "ctxCount04=%08lX ctxCount388=%d ctxIndex394=%08lX ctxState398=%08lX,%08lX,%08lX,%08lX "
        "ctxData3a8=%08lX dataCount04=%08lX dataC0=%08lX "
        "admitLast4d0=%08lX admitTime4d4=%08lX tuningIndex=%d admitThresholdBits=%08lX "
        "g736090=%08lX g7360b8=%08lX statePtr=%08lX state=%08lX",
        stage,(unsigned long)g_sequence,(unsigned long)controller,(unsigned long)actor,(unsigned long)info,
        (unsigned long)read32(info),static_cast<unsigned>(info==controller+0x2C && read32(info)==actor),
        (unsigned long)argA,(unsigned long)argB,(unsigned long)result,(unsigned long)resultAction,
        (unsigned long)(resultAction?read32(resultAction+0x1F8):0),
        (unsigned long)current,(unsigned long)read32(current+0x1F8),(unsigned long)read32(current+0x1F4),
        (unsigned long)read32(controller+0x3F4),(unsigned long)actualGoal,(unsigned long)vt,
        (unsigned long)read32(actualGoal+0x14),(unsigned long)read32(vt+0x14),(unsigned long)read32(vt+0x18),
        (unsigned long)read32(controller),(unsigned long)read32(actor+0x28),(unsigned long)read32(actor+0x34),
        (unsigned long)read32(info+4),read8s(info+0x388),(unsigned long)read32(info+0x394),
        (unsigned long)read32(info+0x398),(unsigned long)read32(info+0x39C),
        (unsigned long)read32(info+0x3A0),(unsigned long)read32(info+0x3A4),
        (unsigned long)data,(unsigned long)read32(data+4),(unsigned long)read32(data+0xC0),
        (unsigned long)read32(controller+0x4D0),(unsigned long)read32(controller+0x4D4),tuningIndex,
        (unsigned long)read32(paramBase),(unsigned long)read32(0x736090),(unsigned long)read32(0x7360B8),
        (unsigned long)read32(0x73619C),(unsigned long)read32(read32(0x73619C)));
    line(body);
}

bool exact_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr,path,MAX_PATH) || lstrcmpiA(path,kExe) ||
        reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))!=0x400000) return false;
    HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; HCRYPTPROV provider=0; HCRYPTHASH hash=0; bool ok=false;
    if (GetFileSizeEx(file,&size) && size.QuadPart==3178496 &&
        CryptAcquireContextA(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)) {
        BYTE buffer[65536]{}; DWORD got=0; bool readOk=true;
        for (;;) {
            if (!ReadFile(file,buffer,sizeof(buffer),&got,nullptr)) { readOk=false; break; }
            if (!got) break;
            if (!CryptHashData(hash,buffer,got,0)) { readOk=false; break; }
        }
        BYTE digest[32]{}; DWORD length=32;
        if (readOk && CryptGetHashParam(hash,HP_HASHVAL,digest,&length,0) && length==32) {
            char hex[65]{};
            for(unsigned i=0;i<32;++i) snprintf(hex+2*i,3,"%02X",digest[i]);
            ok=lstrcmpiA(hex,kSha)==0;
        }
    }
    if(hash) CryptDestroyHash(hash);
    if(provider) CryptReleaseContext(provider,0);
    CloseHandle(file); return ok;
}
bool signature(const Hook& h) {
    uint8_t bytes[8]{}; SIZE_T got=0;
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(h.site),bytes,h.size,&got) &&
        got==h.size && !memcmp(bytes,h.bytes,h.size);
}
bool install(Hook& h) {
    if (!signature(h)) return false;
    auto tramp=static_cast<uint8_t*>(VirtualAlloc(nullptr,h.size+5,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
    if (!tramp) return false;
    memcpy(tramp,h.bytes,h.size); tramp[h.size]=0xE9;
    const uint32_t back=static_cast<uint32_t>(h.site+h.size-(reinterpret_cast<uintptr_t>(tramp)+h.size+5));
    memcpy(tramp+h.size+1,&back,4);
    FlushInstructionCache(GetCurrentProcess(),tramp,h.size+5);
    uint8_t bytes[8]; memset(bytes,0x90,sizeof(bytes)); bytes[0]=0xE9;
    const uint32_t relative=static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h.detour)-(h.site+5));
    memcpy(bytes+1,&relative,4);
    DWORD old=0;
    if (!VirtualProtect(reinterpret_cast<void*>(h.site),h.size,PAGE_EXECUTE_READWRITE,&old)) {
        VirtualFree(tramp,0,MEM_RELEASE); return false;
    }
    h.original=tramp; // Publish before the jump becomes reachable.
    memcpy(reinterpret_cast<void*>(h.site),bytes,h.size);
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(h.site),h.size);
    DWORD unused=0; VirtualProtect(reinterpret_cast<void*>(h.site),h.size,old,&unused);
    h.active=true; return true;
}
void rollback(Hook& h) {
    if (!h.active) return;
    DWORD old=0;
    if (VirtualProtect(reinterpret_cast<void*>(h.site),h.size,PAGE_EXECUTE_READWRITE,&old)) {
        memcpy(reinterpret_cast<void*>(h.site),h.bytes,h.size);
        FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(h.site),h.size);
        DWORD unused=0; VirtualProtect(reinterpret_cast<void*>(h.site),h.size,old,&unused);
        h.active=false;
    }
    // Keep a published trampoline alive until process exit.
}
DWORD WINAPI worker(void*) {
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE",profile,MAX_PATH)) return 0;
    snprintf(g_path,sizeof(g_path),"%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\AIActionSelectionProbe.log",profile);
    line("LOADED; diagnostic-only selection/road-goal/candidate/admission chain");
    if (!exact_exe()) { line("REFUSED executable path/base/size/SHA256 mismatch"); return 0; }
    g_select.detour=reinterpret_cast<void*>(&select_detour);
    g_goal.detour=reinterpret_cast<void*>(&goal_detour);
    g_candidate.detour=reinterpret_cast<void*>(&candidate_detour);
    g_admit.detour=reinterpret_cast<void*>(&admit_detour);
    Hook* hooks[]={&g_select,&g_goal,&g_candidate,&g_admit};
    for(auto h:hooks) if(!signature(*h)) { line("REFUSED hook signature mismatch; nothing installed"); return 0; }
    for(auto h:hooks) if(!install(*h)) {
        for(auto prior:hooks) rollback(*prior);
        line("REFUSED install failed; installed hooks rolled back"); return 0;
    }
    char message[240]{};
    snprintf(message,sizeof(message),"ACTIVE pid=%lu exeSHA256=%s sites=004624D0,0044D8B0,0044F8A0,00462740; original arguments/results forwarded",GetCurrentProcessId(),kSha);
    line(message); return 0;
}
}

extern "C" uintptr_t __attribute__((fastcall)) select_detour(void* self,void*,uintptr_t* output,int request) {
    const uintptr_t savedController=g_controller; const uint32_t savedSequence=g_sequence;
    g_controller=reinterpret_cast<uintptr_t>(self);
    g_sequence=static_cast<uint32_t>(InterlockedIncrement(&g_nextSequence));
    snapshot("SELECT_ENTER",1,g_controller,0,0,request,0,request,0);
    const uintptr_t value=reinterpret_cast<SelectFn>(g_select.original)(self,output,request);
    const uintptr_t action=read32(reinterpret_cast<uintptr_t>(output));
    snapshot("SELECT_RETURN",2,g_controller,0,0,request,0,action?read32(action+0x1F8):0xFFFFFFFF,action);
    g_controller=savedController; g_sequence=savedSequence; return value;
}
extern "C" uintptr_t __attribute__((fastcall)) goal_detour(void* self,void*,void* context,int type,int priority) {
    const uintptr_t info=reinterpret_cast<uintptr_t>(context);
    const uintptr_t controller=g_controller ? g_controller : read32(read32(info)+0x2C);
    const uintptr_t value=reinterpret_cast<GoalFn>(g_goal.original)(self,context,type,priority);
    snapshot("ROAD_GOAL_RETURN",3,controller,info,reinterpret_cast<uintptr_t>(self),type,priority,
        value?read32(value+0x1F8):0xFFFFFFFF,value);
    return value;
}
extern "C" int __attribute__((regparm(1))) candidate_detour(void* context,void* outA,void* outB,void* outC,void* outD,void* outE) {
    const uintptr_t info=reinterpret_cast<uintptr_t>(context);
    const uintptr_t controller=g_controller ? g_controller : read32(read32(info)+0x2C);
    const int value=reinterpret_cast<CandidateFn>(g_candidate.original)(context,outA,outB,outC,outD,outE);
    snapshot("CANDIDATE_F8A0_RETURN",4,controller,info,0,read32(reinterpret_cast<uintptr_t>(outA)),
        read32(reinterpret_cast<uintptr_t>(outB)),static_cast<uint32_t>(value),0);
    return value;
}
extern "C" unsigned char __attribute__((fastcall)) admit_detour(void* self,void*,uint32_t target,uint32_t arg2) {
    const unsigned char value=reinterpret_cast<AdmitFn>(g_admit.original)(self,target,arg2);
    snapshot("ADMISSION_RETURN",5,reinterpret_cast<uintptr_t>(self),0,0,target,arg2,value,0);
    return value;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread=CreateThread(nullptr,0,worker,nullptr,0,nullptr);
        if(thread) CloseHandle(thread);
    }
    return TRUE;
}
