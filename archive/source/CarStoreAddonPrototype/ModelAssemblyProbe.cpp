// NFSU 1.4. Read-only observations after the stock render constructor.
// Two CALL destinations change, but all three arguments and RET 0xC remain native.
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <initializer_list>

namespace {
char logPath[MAX_PATH]{};
volatile LONG logLock=0;
volatile LONG records=0;
constexpr uintptr_t calls[]={0x005699CA,0x0056A0A7};
constexpr uint8_t originals[][5]={{0xE8,0x61,0x07,0,0},{0xE8,0x84,0,0,0}};
constexpr uintptr_t freePatternSite=0x005654C0;
constexpr uint8_t freePatternOriginal[5]={0xB8,0xEE,0xEE,0xEE,0xEE};
uintptr_t trackedOwners[128]{};
volatile LONG trackedOwnerCount=0;
volatile LONG trackedOwnerLock=0;

bool read(uintptr_t p,void* data,size_t n) {
    SIZE_T got=0;
    return p>=0x10000 && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),data,n,&got) && got==n;
}
uint32_t word(uintptr_t p) { uint32_t v=0; read(p,&v,4); return v; }
void log(const char* fmt,...) {
    while(InterlockedCompareExchange(&logLock,1,0)) Sleep(0);
    char body[1800]{},line[1900]{};
    va_list args;va_start(args,fmt);vsnprintf(body,sizeof(body),fmt,args);va_end(args);
    SYSTEMTIME t{};GetLocalTime(&t);
    int n=snprintf(line,sizeof(line),"%04u-%02u-%02u %02u:%02u:%02u.%03u [ModelAssemblyProbe] %s\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,body);
    HANDLE f=CreateFileA(logPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,0,nullptr);
    if(f!=INVALID_HANDLE_VALUE) { DWORD done=0;if(n>0&&n<int(sizeof(line)))WriteFile(f,line,n,&done,nullptr);CloseHandle(f); }
    InterlockedExchange(&logLock,0);
}
bool target() {
    char path[MAX_PATH]{};
    if(reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))!=0x400000 ||
       !GetModuleFileNameA(nullptr,path,MAX_PATH) ||
       lstrcmpiA(path,"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe"))return false;
    HANDLE f=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    HCRYPTPROV provider=0;HCRYPTHASH hash=0;bool ok=false;
    if(GetFileSize(f,nullptr)==3178496 && CryptAcquireContextA(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
       CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)) {
        BYTE buf[16384]{},digest[32]{};DWORD n=0,sz=32;bool good=true;
        for(;;) {if(!ReadFile(f,buf,sizeof(buf),&n,nullptr)){good=false;break;}if(!n)break;
            if(!CryptHashData(hash,buf,n,0)){good=false;break;} }
        if(good && CryptGetHashParam(hash,HP_HASHVAL,digest,&sz,0) && sz==32) {
            char text[65]{};for(int i=0;i<32;i++)snprintf(text+2*i,3,"%02X",digest[i]);
            ok=!strcmp(text,"35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F");
        }
    }
    if(hash)CryptDestroyHash(hash);
    if(provider)CryptReleaseContext(provider,0);
    CloseHandle(f);
    return ok;
}
void track_owner(uintptr_t obj) {
    while(InterlockedCompareExchange(&trackedOwnerLock,1,0)) Sleep(0);
    LONG n=InterlockedCompareExchange(&trackedOwnerCount,0,0);
    for(LONG i=0;i<n;i++)if(trackedOwners[i]==obj){InterlockedExchange(&trackedOwnerLock,0);return;}
    if(n<128){trackedOwners[n]=obj;MemoryBarrier();InterlockedExchange(&trackedOwnerCount,n+1);}
    InterlockedExchange(&trackedOwnerLock,0);
}
void render_snapshot(uintptr_t obj) {
    track_owner(obj);
    uint32_t ride=word(obj+4),index=word(ride);
    if(index>=45 || InterlockedIncrement(&records)>64)return;
    log("RENDER_READY object=%08X ride=%08X carIndex=%u materialPaint=%08X tint=%08X brakePaint=%08X exhaustPaint=%08X rimPaint=%08X spoilerPaint=%08X wheelDraw=%u/%u/%u/%u",
        obj,ride,index,word(obj+0x4D0),word(obj+0x4D4),word(obj+0x4D8),word(obj+0x4DC),word(obj+0x4E0),word(obj+0x4E4),
        word(obj+0x1C18)&255,word(obj+0x1C38)&255,word(obj+0x1C58)&255,word(obj+0x1C78)&255);
    for(unsigned slot: {0u,5u,7u,8u,11u,13u,14u,16u,17u,18u,115u}) {
        uintptr_t p=word(ride+0x44C+slot*4);uint8_t enabled=0;read(ride+0x6A4+slot,&enabled,1);
        uintptr_t entry=obj+0xE6C+slot*0x60;
        log("PART carIndex=%u slot=%u enabled=%u part=%08X partKey=%08X partLOD=%08X/%08X/%08X renderLOD=%08X/%08X/%08X solid=%08X/%08X/%08X",
            index,slot,enabled,p,word(p+8),word(p+0x20),word(p+0x24),word(p+0x28),
            slot<30?word(entry+8):0,slot<30?word(entry+0x20):0,slot<30?word(entry+0x38):0,
            slot<30?word(entry+0xC):0,slot<30?word(entry+0x24):0,slot<30?word(entry+0x3C):0);
        if(slot>=30)continue;
        uintptr_t solid=word(entry+0xC);uint8_t nt=0,nm=0;
        if(!read(solid+0x19,&nt,1)||!read(solid+0x1A,&nm,1)||nt>64||nm>64)continue;
        uintptr_t textures=word(solid+0x2C),materials=word(solid+0x3C);
        for(unsigned i=0;i<nt;i++)log("TEXTURE carIndex=%u slot=%u key=%08X resolved=%08X",index,slot,word(textures+8*i),word(textures+8*i+4));
        for(unsigned i=0;i<nm;i++)log("MATERIAL carIndex=%u slot=%u key=%08X resolved=%08X",index,slot,word(materials+8*i),word(materials+8*i+4));
    }
}
extern "C" void __cdecl observe_free(uintptr_t start,uintptr_t size,uintptr_t caller) {
    if(start<0x10000 || size==0 || size>0x100000 || start+size<start)return;
    uintptr_t end=start+size;
    LONG n=InterlockedCompareExchange(&trackedOwnerCount,0,0);if(n>128)n=128;
    for(LONG i=0;i<n;i++){
        uintptr_t owner=trackedOwners[i];
        uint32_t key=word(owner+0x4B0),resource=word(owner+0x4B4);
        if(key==0xEFF514E1 && resource>=start && uintptr_t(resource)<end){
            uintptr_t ride=word(owner+4);
            log("FREE_WITH_LIVE_SENTRA_SHADOW owner=%08X ride=%08X carIndex=%u key=%08X resource=%08X freedRange=%08X-%08X size=%08X caller=%08X",
                owner,ride,word(ride),key,resource,start,end,size,caller);
        }
    }
}
__attribute__((naked)) void free_pattern_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%eax\n\t"
        "movl 12(%%eax), %%ecx\n\t"
        "addl $4, %%ecx\n\t"
        "movl (%%ecx), %%ecx\n\t"
        "movl 4(%%eax), %%edx\n\t"
        "movl 0(%%eax), %%eax\n\t"
        "pushl %%ecx\n\t"
        "pushl %%edx\n\t"
        "pushl %%eax\n\t"
        "call _observe_free\n\t"
        "addl $12, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "movl $0xEEEEEEEE, %%eax\n\t"
        "pushl $0x005654C5\n\t"
        "ret\n\t"
        : : : "memory");
}
using Constructor=uintptr_t (__stdcall*)(uintptr_t,uintptr_t,uintptr_t);
uintptr_t __stdcall observed_constructor(uintptr_t object,uintptr_t ride,uintptr_t flags) {
    uintptr_t result=reinterpret_cast<Constructor>(0x0056A130)(object,ride,flags);
    if(result)render_snapshot(result);
    return result;
}
DWORD WINAPI worker(void*) {
    if(!target()){log("REFUSED executable path, base or SHA-256 mismatch");return 0;}
    for(unsigned i=0;i<2;i++) {uint8_t actual[5]{};if(!read(calls[i],actual,5)||memcmp(actual,originals[i],5)) {
        log("REFUSED constructor call bytes at %08X",calls[i]);return 0;} }
    uint8_t fillActual[5]{};if(!read(freePatternSite,fillActual,5)||memcmp(fillActual,freePatternOriginal,5)){
        log("REFUSED free-fill bytes at %08X",freePatternSite);return 0;}
    DWORD protections[2]{},fillProtection=0;
    for(unsigned i=0;i<2;i++)if(!VirtualProtect(reinterpret_cast<void*>(calls[i]),5,PAGE_EXECUTE_READWRITE,&protections[i])) {
        for(unsigned j=0;j<i;j++){DWORD ignored;VirtualProtect(reinterpret_cast<void*>(calls[j]),5,protections[j],&ignored);}
        log("REFUSED VirtualProtect constructor call");return 0;
    }
    if(!VirtualProtect(reinterpret_cast<void*>(freePatternSite),5,PAGE_EXECUTE_READWRITE,&fillProtection)){
        for(unsigned j=0;j<2;j++){DWORD ignored;VirtualProtect(reinterpret_cast<void*>(calls[j]),5,protections[j],&ignored);}
        log("REFUSED VirtualProtect free-fill site");return 0;
    }
    for(unsigned i=0;i<2;i++) {
        uint8_t patch[5]={0xE8};int32_t rel=int32_t(reinterpret_cast<uintptr_t>(&observed_constructor)-calls[i]-5);
        memcpy(patch+1,&rel,4);memcpy(reinterpret_cast<void*>(calls[i]),patch,5);
        FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(calls[i]),5);
        DWORD ignored;VirtualProtect(reinterpret_cast<void*>(calls[i]),5,protections[i],&ignored);
    }
    uint8_t fillPatch[5]={0xE9};int32_t fillRel=int32_t(reinterpret_cast<uintptr_t>(&free_pattern_hook)-freePatternSite-5);
    memcpy(fillPatch+1,&fillRel,4);memcpy(reinterpret_cast<void*>(freePatternSite),fillPatch,5);
    FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(freePatternSite),5);
    {DWORD ignored;VirtualProtect(reinterpret_cast<void*>(freePatternSite),5,fillProtection,&ignored);}
    log("ACTIVE read-only constructors and free-fill trace; only SENTRA_SHADOWIG owners are logged before 0xEE poisoning");
    uint32_t previous[7]{};
    for(unsigned sample=0;sample<600;sample++) {
        uint32_t data[7]={word(0x7343F8),word(0x7343FC),word(0x75EEF4),word(0x777B4C),word(0x758B41)&255,word(0x748844),word(0x758C28)};
        if(memcmp(data,previous,sizeof(data))) {
            memcpy(previous,data,sizeof(data));
            log("SPECIAL table=%08X count=%u metaCount=%u mode=%u introUnlock=%u presetHead=%08X selected=%08X",data[0],data[1],data[2],data[3],data[4],data[5],data[6]);
            if(data[1]>0x69 && data[1]<=256)log("INTRO_RESOURCE variant=69 type=%u presetKey=%08X",word(data[0]+0x69*32+4)&65535,word(data[0]+0x69*32+8));
            for(unsigned i=0;i<data[2] && i<15;i++) {
                uintptr_t p=0x75EE04+16*i;
                log("SELECTOR_META index=%u key=%08X lookup=%08X mask=%08X variant=%08X",i,word(p),word(p+4),word(p+8),word(p+12));
            }
        }
        Sleep(500);
    }
    return 0;
}
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);GetModuleFileNameA(module,logPath,MAX_PATH);
        char* slash=strrchr(logPath,'\\');if(!slash)return TRUE;
        strcpy(slash+1,"ModelAssemblyProbe.log");
        HANDLE thread=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(thread)CloseHandle(thread);
    }
    return TRUE;
}
