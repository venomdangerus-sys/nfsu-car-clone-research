// NFSU 1.4: scoped starter-Acura availability and Mustang donor-engine attachment.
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
    int n=snprintf(line,sizeof(line),"%04u-%02u-%02u %02u:%02u:%02u.%03u [AddonPresentationFix] %s\r\n",
        t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds,body);
    HANDLE f=CreateFileA(logPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,0,nullptr);
    if(f!=INVALID_HANDLE_VALUE) { DWORD done=0;if(n>0&&n<int(sizeof(line)))WriteFile(f,line,n,&done,nullptr);CloseHandle(f); }
    InterlockedExchange(&logLock,0);
}
bool expected_game_file(const char* path) {
    constexpr BYTE expected[32]={0x35,0x65,0x4F,0x40,0x13,0x83,0xBE,0x9A,0xF0,0xDB,0xFF,0x0D,0x11,0xA9,0x22,0x20,0xA1,0x75,0x79,0xA0,0x10,0x30,0x00,0x5D,0xE6,0x94,0x3E,0x63,0xE0,0x3F,0x46,0x0F};
    HANDLE f=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    HCRYPTPROV provider=0;HCRYPTHASH hash=0;bool ok=false;
    if(GetFileSize(f,nullptr)==3178496 && CryptAcquireContextA(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
       CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)) {
        BYTE buf[16384]{},digest[sizeof(expected)]{};DWORD n=0,sz=sizeof(digest);bool good=true;
        for(;;) {
            if(!ReadFile(f,buf,sizeof(buf),&n,nullptr)){good=false;break;}
            if(!n)break;
            if(!CryptHashData(hash,buf,n,0)){good=false;break;}
        }
        ok=good && CryptGetHashParam(hash,HP_HASHVAL,digest,&sz,0) &&
           sz==sizeof(expected) && memcmp(digest,expected,sizeof(expected))==0;
    }
    if(hash)CryptDestroyHash(hash);
    if(provider)CryptReleaseContext(provider,0);
    CloseHandle(f);
    return ok;
}
bool target() {
    char path[MAX_PATH]{};
    return reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))==0x400000 &&
           GetModuleFileNameA(nullptr,path,MAX_PATH) &&
           !lstrcmpiA(path,"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe") &&
           expected_game_file(path);
}

struct FpState { alignas(16) unsigned char state[512]; FpState(){__asm__ __volatile__("fxsave %0":"=m"(state));} ~FpState(){__asm__ __volatile__("fxrstor %0"::"m"(state));} };
uintptr_t ctorTrampoline=0;
constexpr uintptr_t quickContinue=0x004BC355,careerContinue=0x004E0FA6;

bool has_intro_preset(){
 uintptr_t node=word(0x748844);
 for(unsigned i=0;i<512 && node && node!=0x748844;i++){
  char name[32]{},model[32]{};
  if(!read(node+0x28,name,31)||!read(node+8,model,31))return false;
  if(!strcmp(name,"XMOD_PRESET")&&!strcmp(model,"INTEGRA"))return true;
  uintptr_t next=word(node);if(next==node)break;node=next;
 }
 return false;
}
extern "C" __attribute__((force_align_arg_pointer)) int intro_override(uint32_t variant,uint32_t resource,uint32_t site){
 FpState fp;
 if(variant!=0x69 || word(0x7343FC)!=114 || word(0x75EEF4)<5 || word(0x75EEF4)>15)return 0;
 uintptr_t table=word(0x7343F8),meta=0x75EE04+4*16;
 if(!table || resource!=table+0x69*32 || (word(resource+4)&65535)!=3 || word(resource+8)!=0xE3685AA9 ||
    word(meta)!=0x30C5850D || word(meta+4)!=0xE3685AA9 || word(meta+12)!=0x69 || !has_intro_preset())return 0;
 static LONG shown=0;if(InterlockedIncrement(&shown)<=12)log("INTRO_ACURA_ALLOWED site=%08X variant=69 selector=30C5850D preset=E3685AA9 originalUnlock=%u",site,word(0x758B41)&255);
 return 1;
}
uintptr_t find_stock_part(uint32_t model,uint32_t key,uint32_t slot,uint32_t lodA,uint32_t lodB){
 uintptr_t node=word(0x73AD40);
 for(unsigned bank=0;bank<128 && node && node!=0x73AD40;bank++){
  uintptr_t start=word(node+0xC);uint32_t count=word(node+0x10);
  if(count>20000 || (count && !start))return 0;
  for(uint32_t i=0;i<count;i++){
   uintptr_t p=start+i*0x30;
   if(word(p+4)==model && word(p+8)==key && (word(p+0x10)&0xFFFFFF)==slot &&
      word(p+0x20)==lodA && word(p+0x24)==lodB)return p;
  }
  uintptr_t next=word(node);if(next==node)break;node=next;
 }
 return 0;
}
extern "C" __attribute__((force_align_arg_pointer)) void attach_required_parts(uint32_t ride){
 FpState fp;uint32_t index=word(ride);uintptr_t cars=word(0x734588);
 if(!cars)return;
 if(word(0x758C28)==0x30C5850D){
  static LONG checks=0;
  if(InterlockedIncrement(&checks)<=24){
   uint32_t model=index<45?word(cars+index*0xC90+0xD0):0;
   log("INTRO_ACURA_RIDE ride=%08X index=%u model=%08X wheel=%08X stockWheel=%08X",
       ride,index,model,word(ride+0x490),
       find_stock_part(0xC322F889,0x4CB0A5C4,17,0x3B713344,0x3B713345));
  }
  // The restored XMOD_PRESET arrives as a RideInfo for index 0 with no
  // wheel. The renderer dereferences slot 17 unconditionally at 0056A370.
  // REVERTED (2026-12-01, same evening): tried repairing only the wheel
  // pointer and leaving word(ride) at its original 0 (GOLF). User-tested
  // result: the car body no longer renders at all -- only its shadow. So
  // index==0 is NOT a safe/neutral state for this preset; whatever draws
  // the body apparently keys off word(ride) for more than just material
  // lookup (likely bounding box / LOD selection too), and GOLF's own
  // values are wrong in a way that drops the body from the main render
  // pass entirely (worse than the texture mismatch this was meant to
  // fix). Restored the original behavior: rebind word(ride) to 14
  // (Integra) so a body actually renders, even though its materials then
  // resolve against Integra's catalog entry (textures still wrong, but a
  // body shows up). Revisit only with a fix that does not regress this.
  if(index==0 && word(0x7343FC)==114 && word(0x75EE04+4*16)==0x30C5850D &&
     word(0x75EE04+4*16+4)==0xE3685AA9 &&
     word(cars+14*0xC90+0xD0)==0xC322F889 && has_intro_preset() &&
     !word(ride+0x490)){
   uint32_t original=0;
   if(read(ride,&original,4) && original==0){
    uintptr_t part=find_stock_part(0xC322F889,0x4CB0A5C4,17,0x3B713344,0x3B713345);
    if(part){
     SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part),integra=14;uint8_t enabled=1;
     if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x490),&p,4,&n) && n==4 &&
        WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B5),&enabled,1,&n) && n==1 &&
        WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride),&integra,4,&n) && n==4){
       index=14;
       log("INTRO_ACURA_RIDE_REPAIRED ride=%08X index=14 wheel=%08X model=C322F889",ride,p);
        // XMOD_PRESET arrives with every body slot empty. Rebinding its index
        // alone leaves the renderer with no BASE/BODY solids. Invoke the
        // game's verified one-argument, RET 4 stock builder before the render
        // constructor runs. Only this exact preset and empty BASE use it.
        if(!word(ride+0x44C)){
          using StockBuilder=void(__attribute__((stdcall)) *)(uint32_t);
          reinterpret_cast<StockBuilder>(0x0057D340)(ride);
          log("INTRO_ACURA_STOCK_BUILT ride=%08X base=%08X body=%08X wheel=%08X",
              ride,word(ride+0x44C),word(ride+0x460),word(ride+0x490));
        }
     }else log("INTRO_ACURA_RIDE_REPAIR_FAILED ride=%08X",ride);
    }
   }
  }
 }
 if(index==40 && word(cars+40*0xC90+0xD0)==0x07560F1E){
  // Mustang (car index 40) was added to the catalog with its own ENGINE,
  // WHEEL, HEADLIGHT and FRONT_BUMPER DBModelPart records already present
  // (confirmed via NikkiInspect against the live GlobalB.lzc), but no
  // default/stock pick was ever wired into those slots for a freshly
  // constructed ride -- so RideInfo+0x44c+slot*4 (CarPart*[0x78], slot
  // numbers per DBModelPart's CarPartGroupID) stayed null for all of
  // them. User-confirmed symptom: headlights/grille area rendered as a
  // solid black void, engine and wheels did not render at all; manually
  // picking an aftermarket wheel in Tuning DID make a wheel appear (just
  // parented with the wrong offset) -- proving the parts/geometry/texture
  // data itself is fine and this is purely a missing default assignment,
  // not a texture or geometry problem. Each attach below only fires if
  // that exact slot is still empty (never overwrites a real pick, e.g.
  // after the player customizes and saves), using Mustang's own stock
  // part (never a donor from another car, unlike the Acura wheel repair
  // above). enabled-byte offset = ride+0x6A4+slot (verified against the
  // two already-working sites: engine slot 12 -> 0x6B0, Integra wheel
  // slot 17 -> 0x6B5, both 0x6A4+slot).
  static LONG shown=0;bool report=InterlockedIncrement(&shown)<=24;
  if(!word(ride+0x47C)){ // ENGINE, slot 12, ride+0x44c+12*4=0x47C, enabled 0x6B0
   uintptr_t part=find_stock_part(0x07560F1E,0x5043B088,12,0xF9A4C66F,0xF9A4C670);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x47C),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B0),&enabled,1,&n);
     if(report)log("MUSTANG_ENGINE_ATTACHED ride=%08X part=%08X key=5043B088",ride,p);
    }
   }
  }
  if(!word(ride+0x480)){ // HEADLIGHT, slot 13, ride+0x44c+13*4=0x480, enabled 0x6B1
   uintptr_t part=find_stock_part(0x07560F1E,0xA3AD1B1C,13,0x43605E9C,0x43605E9D);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x480),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B1),&enabled,1,&n);
     if(report)log("MUSTANG_HEADLIGHT_ATTACHED ride=%08X part=%08X key=A3AD1B1C",ride,p);
    }
   }
  }
  if(!word(ride+0x450)){ // FRONT_BUMPER, slot 1, ride+0x44c+1*4=0x450, enabled 0x6A5
   uintptr_t part=find_stock_part(0x07560F1E,0xCD7842E5,1,0x0C949CA5,0x0C949CA6);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x450),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6A5),&enabled,1,&n);
     if(report)log("MUSTANG_FRONTBUMPER_ATTACHED ride=%08X part=%08X key=CD7842E5",ride,p);
    }
   }
  }
  if(!word(ride+0x490)){ // WHEEL, slot 17, ride+0x44c+17*4=0x490, enabled 0x6B5
   uintptr_t part=find_stock_part(0x07560F1E,0xBDDF99A7,17,0xB42CABE7,0xB42CABE7);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x490),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B5),&enabled,1,&n);
     if(report)log("MUSTANG_WHEEL_ATTACHED ride=%08X part=%08X key=BDDF99A7",ride,p);
    }
   }
  }
 }
 if(index==35 && word(cars+35*0xC90+0xD0)==0xF74639DA){
  // RE-ENABLED (2026-12-02, later pass): disassembled the live constructor
  // at 0x0056A130 itself -- the exact function this file's ctor_hook
  // wraps -- and found the real "solid" resolver: a loop at
  // 0x0056A950-0x0056AB93 that, for slot=0..29, reads ride+0x44c+slot*4
  // (this same array) and, if non-null, walks that CarPart's own LOD
  // sub-pointers at part+0x20/0x24/0x28 and resolves each into
  // obj+0xE6C+slot*0x60+0xC/0x24/0x3C ("solid") via a call to 0x00540680.
  // That loop runs INSIDE 0x0056A130, i.e. AFTER attach_required_parts()
  // (which fires at the function's very entry, before the trampoline
  // resumes the real body) -- so timing was never the problem; our
  // injected pointer is visible to this loop by the time it runs.
  // Cross-checking ModelAssemblyProbe.log against OTHER cars/slots we
  // never touch shows this same resolver already succeeds whenever
  // partLOD[i]==renderLOD[i] for a non-zero entry (e.g. COOPERS'
  // own slot=16/18), and ALSO fails (solid stays 0) for Mustang's own
  // ROOF/HOOD (slot 7/8, never attached by any code in this file)
  // whenever partLOD[i] and renderLOD[i] disagree -- i.e. solid=0 is a
  // pre-existing, data-dependent limitation of this resolver itself (a
  // per-LOD geometry bank lookup miss), not something attach_required_parts
  // causes. Re-enabling this block is a grounded attempt built on that
  // understanding, not a repeat of the earlier blind guess -- but check
  // the new ModelAssemblyProbe.log's partLOD/renderLOD/solid columns
  // slot by slot, since an individual COOPERS part could still hit the
  // same kind of bank-lookup miss independently of this fix. See
  // AI-Opponent-Isolation.md for the full writeup.
  static LONG shownCoopers=0;bool reportCoopers=InterlockedIncrement(&shownCoopers)<=24;
  if(!word(ride+0x44c)){ // BASE, slot 0, ride+0x44c+0*4=0x44c, enabled 0x6A4
   uintptr_t part=find_stock_part(0xF74639DA,0x6C72DA74,0,0x549353F4,0x698F6602);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x44c),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6A4),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_BASE_ATTACHED ride=%08X part=%08X key=6C72DA74",ride,p);
    }
   }
  }
  if(!word(ride+0x454)){ // REAR_BUMPER, slot 2, enabled 0x6A6
   uintptr_t part=find_stock_part(0xF74639DA,0xBE8E4774,2,0x9B3E00F4,0x700A4022);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x454),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6A6),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_REARBUMPER_ATTACHED ride=%08X part=%08X key=BE8E4774",ride,p);
    }
   }
  }
  if(!word(ride+0x460)){ // BODY, slot 5, enabled 0x6A9 (single-LOD part, LodB=0)
   uintptr_t part=find_stock_part(0xF74639DA,0x4DE39CEE,5,0x553E9CEE,0);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x460),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6A9),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_BODY_ATTACHED ride=%08X part=%08X key=4DE39CEE",ride,p);
    }
   }
  }
  if(!word(ride+0x468)){ // ROOF, slot 7, enabled 0x6AB
   uintptr_t part=find_stock_part(0xF74639DA,0x4DEC6456,7,0x7A96DE56,0xDD8D8624);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x468),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6AB),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_ROOF_ATTACHED ride=%08X part=%08X key=4DEC6456",ride,p);
    }
   }
  }
  if(!word(ride+0x46C)){ // HOOD, slot 8, enabled 0x6AC
   uintptr_t part=find_stock_part(0xF74639DA,0x4DE6E88A,8,0x63433F8A,0xC639E758);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x46C),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6AC),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_HOOD_ATTACHED ride=%08X part=%08X key=4DE6E88A",ride,p);
    }
   }
  }
  if(!word(ride+0x478)){ // SPOILER, slot 11, enabled 0x6AF (2nd variant: 1st has no geometry)
   uintptr_t part=find_stock_part(0xF74639DA,0x9107FFAC,11,0xF306A72C,0x0B6F371A);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x478),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6AF),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_SPOILER_ATTACHED ride=%08X part=%08X key=9107FFAC",ride,p);
    }
   }
  }
  if(!word(ride+0x480)){ // HEADLIGHT, slot 13, enabled 0x6B1 (1st variant: 2nd has no geometry)
   uintptr_t part=find_stock_part(0xF74639DA,0xF1A6B10A,13,0xF617280A,0x0E7FB7F8);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x480),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B1),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_HEADLIGHT_ATTACHED ride=%08X part=%08X key=F1A6B10A",ride,p);
    }
   }
  }
  if(!word(ride+0x484)){ // BRAKELIGHT, slot 14, enabled 0x6B2
   uintptr_t part=find_stock_part(0xF74639DA,0x034A123D,14,0xFE17A1FD,0x23922F8B);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x484),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B2),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_BRAKELIGHT_ATTACHED ride=%08X part=%08X key=034A123D",ride,p);
    }
   }
  }
  if(!word(ride+0x490)){ // WHEEL, slot 17, enabled 0x6B5
   uintptr_t part=find_stock_part(0xF74639DA,0x0BCF6895,17,0x3D4BEE55,0xFF178FC3);
   if(part){
    SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x490),&p,4,&n) && n==4){
     WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B5),&enabled,1,&n);
     if(reportCoopers)log("COOPERS_WHEEL_ATTACHED ride=%08X part=%08X key=0BCF6895",ride,p);
    }
   }
  }
 }
 if(index==14 && word(cars+14*0xC90+0xD0)==0xC322F889){
  uintptr_t old=word(ride+0x490);uint32_t check=0;
  if(old && read(old+0x10,&check,4) && (check&255)==17)return;
  uintptr_t part=find_stock_part(0xC322F889,0x4CB0A5C4,17,0x3B713344,0x3B713345);
  if(!part)return;
  SIZE_T n=0;uint32_t p=static_cast<uint32_t>(part);uint8_t enabled=1;
  if(!WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x490),&p,4,&n)||n!=4)return;
  WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ride+0x6B5),&enabled,1,&n);
  static LONG shown=0;if(InterlockedIncrement(&shown)<=24)log("INTEGRA_WHEEL_REPAIRED ride=%08X original=%08X part=%08X key=4CB0A5C4",ride,old,p);
 }
}
extern "C" __attribute__((naked)) void ctor_hook(){
 __asm__ __volatile__("pushfl\n\tpushal\n\tmovl 0x2C(%%esp),%%eax\n\tpushl %%eax\n\tcall _attach_required_parts\n\taddl $4,%%esp\n\tpopal\n\tpopfl\n\tjmp *%0\n\t"::"m"(ctorTrampoline):"memory");
}
extern "C" __attribute__((naked)) void quick_hook(){
 __asm__ __volatile__("movb 0x758AD8(%%eax),%%cl\n\tpushfl\n\tpushal\n\tmovl 0x1C(%%esp),%%eax\n\tmovl 0x14(%%esp),%%edx\n\tpushl $0x004BC34F\n\tpushl %%edx\n\tpushl %%eax\n\tcall _intro_override\n\taddl $12,%%esp\n\ttestl %%eax,%%eax\n\tjz 1f\n\tmovb $1,0x18(%%esp)\n\t1: popal\n\tpopfl\n\tjmp *%0\n\t"::"m"(quickContinue):"memory");
}
extern "C" __attribute__((naked)) void career_hook(){
 __asm__ __volatile__("movb 0x758AD8(%%eax),%%cl\n\tpushfl\n\tpushal\n\tmovl 0x1C(%%esp),%%eax\n\tmovl 0x14(%%esp),%%edx\n\tpushl $0x004E0FA0\n\tpushl %%edx\n\tpushl %%eax\n\tcall _intro_override\n\taddl $12,%%esp\n\ttestl %%eax,%%eax\n\tjz 1f\n\tmovb $1,0x18(%%esp)\n\t1: popal\n\tpopfl\n\tjmp *%0\n\t"::"m"(careerContinue):"memory");
}

// Test builds can substitute the original function and the CarTypeInfo global.
#ifndef MUSTANG_PREFETCH_NATIVE
#define MUSTANG_PREFETCH_NATIVE 0x00580B00
#endif
#ifndef MUSTANG_PREFETCH_CAR_GLOBAL
#define MUSTANG_PREFETCH_CAR_GLOBAL 0x00734588
#endif
constexpr uint32_t mustangTextureKeys[] = {0x00A4EE90u,0x0F4F76D2u,0x145191EFu,0x164D2C34u,0x1CBE44F7u,0x2482E599u,0x3C54E585u,0x3DE69873u,0x48410611u,0x4AAA1270u,0x4DD31358u,0x54EF02B8u,0x76CA6E1Du,0x7A1676BFu,0x7A5DF09Fu,0x91D6683Au,0x98B16807u,0xB3785564u,0xB979375Eu,0xBC9651FEu,0xBF9EED85u,0xC02B0297u,0xC13AAFF7u,0xCC6747D2u,0xE31FE97Cu,0xE45B2B12u,0xEDAD4B75u,0xF11CF3F9u};
extern "C" __attribute__((force_align_arg_pointer)) uintptr_t __cdecl mustang_prefetch(uintptr_t output,uintptr_t ride,uint32_t mode) {
    using Native=uintptr_t (__cdecl*)(uintptr_t,uintptr_t,uint32_t);
    const uintptr_t cars=word(MUSTANG_PREFETCH_CAR_GLOBAL);
    const bool mustang=word(ride)==40 && cars && word(cars+40*0xC90+0xD0)==0x07560F1E;
    // Attach the engine before the normal resource lists are constructed.
    if(mustang)attach_required_parts(static_cast<uint32_t>(ride));
    const uintptr_t result=reinterpret_cast<Native>(MUSTANG_PREFETCH_NATIVE)(output,ride,mode);
    if(!mustang)return result;
    FpState fp;
    uint32_t keys[120]{},count=0;
    if(!read(output,keys,sizeof(keys)) || !read(output+0x3C0,&count,4) || count>120) {
        log("MUSTANG_PREFETCH_REFUSED invalid output=%08X",output);return result;
    }
    const uint32_t before=count;
    for(uint32_t key:mustangTextureKeys) {
        bool found=false;for(uint32_t i=0;i<count;i++)if(keys[i]==key){found=true;break;}
        if(found)continue;
        if(count==120){log("MUSTANG_PREFETCH_REFUSED capacity before=%u required=%u",before,unsigned(sizeof(mustangTextureKeys)/4));return result;}
        keys[count++]=key;
    }
    SIZE_T done=0;
    if(WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(output+before*4),keys+before,(count-before)*4,&done) &&
       done==(count-before)*4 &&
       WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(output+0x3C0),&count,4,&done) && done==4) {
        static LONG shown=0;if(InterlockedIncrement(&shown)<=32)
          log("MUSTANG_TEXTURE_PREFETCH ride=%08X output=%08X before=%u after=%u added=%u",ride,output,before,count,count-before);
    }else log("MUSTANG_PREFETCH_REFUSED output write");
    return result;
}
DWORD WINAPI worker(void*){
 if(!target()){log("REFUSED executable identity");return 0;}
 constexpr uintptr_t sites[]={0x0056A130,0x004BC34F,0x004E0FA0,0x0058AEBE};
 constexpr unsigned sizes[]={6,6,6,5};
 constexpr uint8_t bytes[][6]={{0x53,0x8B,0xDC,0x83,0xEC,0x08},{0x8A,0x88,0xD8,0x8A,0x75,0x00},{0x8A,0x88,0xD8,0x8A,0x75,0x00},{0xE8,0x3D,0x5C,0xFF,0xFF,0x00}};
 for(unsigned i=0;i<4;i++){uint8_t actual[6]{};if(!read(sites[i],actual,sizes[i])||memcmp(actual,bytes[i],sizes[i])){log("REFUSED bytes site=%08X",sites[i]);return 0;}}
 uint8_t* thunk=static_cast<uint8_t*>(VirtualAlloc(nullptr,11,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
 if(!thunk){log("REFUSED trampoline allocation");return 0;}
 memcpy(thunk,bytes[0],6);thunk[6]=0xE9;int32_t rel=int32_t(sites[0]+6-reinterpret_cast<uintptr_t>(thunk)-11);memcpy(thunk+7,&rel,4);
 DWORD ignored=0;if(!VirtualProtect(thunk,11,PAGE_EXECUTE_READ,&ignored)){VirtualFree(thunk,0,MEM_RELEASE);return 0;}
 FlushInstructionCache(GetCurrentProcess(),thunk,11);ctorTrampoline=reinterpret_cast<uintptr_t>(thunk);
 DWORD protect[4]{};
 for(unsigned i=0;i<4;i++)if(!VirtualProtect(reinterpret_cast<void*>(sites[i]),sizes[i],PAGE_EXECUTE_READWRITE,&protect[i])){
  for(unsigned j=0;j<i;j++)VirtualProtect(reinterpret_cast<void*>(sites[j]),sizes[j],protect[j],&ignored);
  VirtualFree(thunk,0,MEM_RELEASE);log("REFUSED page protection");return 0;
 }
 uintptr_t hooks[]={reinterpret_cast<uintptr_t>(&ctor_hook),reinterpret_cast<uintptr_t>(&quick_hook),reinterpret_cast<uintptr_t>(&career_hook),reinterpret_cast<uintptr_t>(&mustang_prefetch)};
 for(unsigned i=0;i<4;i++){
  uint8_t patch[6]={uint8_t(i==3?0xE8:0xE9),0,0,0,0,0x90};rel=int32_t(hooks[i]-sites[i]-5);memcpy(patch+1,&rel,4);
  memcpy(reinterpret_cast<void*>(sites[i]),patch,sizes[i]);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(sites[i]),sizes[i]);
  VirtualProtect(reinterpret_cast<void*>(sites[i]),sizes[i],protect[i],&ignored);
 }
  log("ACTIVE Mustang engine and 28 private texture prefetch keys; Integra stock-body repair; XMOD_PRESET availability override");return 0;
}
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(module);GetModuleFileNameA(module,logPath,MAX_PATH);char* slash=strrchr(logPath,'\\');if(!slash)return TRUE;strcpy(slash+1,"AddonPresentationFix.log");HANDLE t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;
}
