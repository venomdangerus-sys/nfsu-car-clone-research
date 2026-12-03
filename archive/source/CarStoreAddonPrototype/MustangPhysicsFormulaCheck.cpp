#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <fstream>
#include <iterator>
std::vector<unsigned char> load(const char* p){std::ifstream f(p,std::ios::binary);return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)),{});}
uintptr_t va(unsigned char* image,uint32_t address){return reinterpret_cast<uintptr_t>(image)+(address-0x400000);}
void init(void* p,uintptr_t fn){uintptr_t d=reinterpret_cast<uintptr_t>(p);__asm__ __volatile__("call *%1":"+d"(d):"r"(fn):"eax","ecx","memory");}
void recalc(void* p,uintptr_t fn){uintptr_t d=reinterpret_cast<uintptr_t>(p);__asm__ __volatile__("pushl $0\n\tcall *%1":"+D"(d):"r"(fn):"eax","ecx","edx","memory");}
float rating(void* p,uintptr_t fn){float r;uintptr_t x=reinterpret_cast<uintptr_t>(p);__asm__ __volatile__("call *%2":"=t"(r),"+a"(x):"r"(fn):"ecx","edx","memory");return r;}
void bounds(void* p,uintptr_t fn){uintptr_t x=reinterpret_cast<uintptr_t>(p);__asm__ __volatile__("call *%1":"+c"(x):"r"(fn):"eax","edx","memory");}
int main(int argc,char** argv){
 if(argc!=3)return 2;
 MEMORY_BASIC_INFORMATION m{};SIZE_T q=VirtualQuery(reinterpret_cast<void*>(0x400000),&m,sizeof(m));printf("SELF=%p Q=%u STATE=%08lx TYPE=%08lx ALLOC=%p BASE=%p SIZE=%lu PROT=%08lx\n",GetModuleHandleA(nullptr),(unsigned)q,(unsigned long)m.State,(unsigned long)m.Type,m.AllocationBase,m.BaseAddress,(unsigned long)m.RegionSize,(unsigned long)m.Protect); fflush(stdout);
 auto image=static_cast<unsigned char*>(VirtualAlloc(reinterpret_cast<void*>(0x400000),0x394368,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
 if(!image){printf("EARLY_MAP_FAIL %lu\n",GetLastError());return 5;}
 auto exe=load(argv[1]),db=load(argv[2]);
 if(exe.size()!=3178496||db.size()<0x1F6DE0+0xC90)return 3;
 auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(exe.data());if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return 4;
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS*>(exe.data()+dos->e_lfanew);
 if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.ImageBase!=0x400000||nt->OptionalHeader.SizeOfImage!=0x394368)return 4;
 memcpy(image,exe.data(),nt->OptionalHeader.SizeOfHeaders);
 auto sec=IMAGE_FIRST_SECTION(nt);
 for(unsigned i=0;i<nt->FileHeader.NumberOfSections;i++)if(sec[i].SizeOfRawData)memcpy(image+sec[i].VirtualAddress,exe.data()+sec[i].PointerToRawData,sec[i].SizeOfRawData);
 uintptr_t pInit=va(image,0x417600),pRecalc=va(image,0x57F2B0),pAccel=va(image,0x5802C0),pSpeed=va(image,0x5801B0),pHandling=va(image,0x580400),pBounds=va(image,0x581D30);
 auto cars=db.data()+0x1F6DE0-40*0xC90;
 *reinterpret_cast<uintptr_t*>(va(image,0x734588))=reinterpret_cast<uintptr_t>(cars);
 for(unsigned i=0;i<35;i++)if(*reinterpret_cast<uint32_t*>(cars+i*0xC90+0xC54)==0)bounds(cars+i*0xC90+0x110,pBounds);
 printf("MAPPED base=%p\n",image);
 printf("NORMALIZERS");for(unsigned i=0;i<10;i++)printf(" %.9g",*reinterpret_cast<float*>(va(image,0x6F0D30)+i*4));puts("");
 alignas(16) unsigned char perf[0x740]{};init(perf,pInit);*reinterpret_cast<uint32_t*>(perf)=40;recalc(perf,pRecalc);
 printf("RATINGS acceleration=%.9g speed=%.9g handling=%.9g\n",rating(perf,pAccel),rating(perf,pSpeed),rating(perf,pHandling));
 for(unsigned o:{0x13c,0x140,0x15c,0x160,0x170,0x1d4,0x1e0,0x1f4,0x200,0x220,0x2d4,0x2d8})printf("FIELD %X %.9g\n",o,*reinterpret_cast<float*>(perf+o));
 return 0;
}