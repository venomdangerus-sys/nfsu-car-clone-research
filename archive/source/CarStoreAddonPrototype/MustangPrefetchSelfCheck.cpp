#include <windows.h>
#include <cstdint>
static uintptr_t test_cars=0;
static uintptr_t __cdecl fake_native(uintptr_t,uintptr_t,uint32_t);
#define MUSTANG_PREFETCH_NATIVE reinterpret_cast<uintptr_t>(&fake_native)
#define MUSTANG_PREFETCH_CAR_GLOBAL reinterpret_cast<uintptr_t>(&test_cars)
#include "AddonPresentationFix.texture-prefetch.cpp"
#include <cstdlib>
#include <vector>
static unsigned calls=0;
static uintptr_t __cdecl fake_native(uintptr_t out,uintptr_t ride,uint32_t mode) {
 if(!out||!ride||mode!=7)std::abort();
 ++calls;return out;
}
static void require(bool ok,const char* what){if(!ok){std::printf("FAIL %s\n",what);std::exit(1);}}
int main(int argc,char** argv){
 require(argc==2,"Speed.exe argument");
 require(expected_game_file(argv[1]),"real Speed.exe SHA-256");
 require(!expected_game_file("Z:\\missing-game-identity-test.exe"),"missing file rejected");
 char tempDir[MAX_PATH]{},tempFile[MAX_PATH]{};
 require(GetTempPathA(MAX_PATH,tempDir)&&GetTempFileNameA(tempDir,"nfh",0,tempFile),"negative hash fixture");
 HANDLE f=CreateFileA(tempFile,GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);require(f!=INVALID_HANDLE_VALUE,"negative file open");
 require(SetFilePointer(f,3178496,nullptr,FILE_BEGIN)!=INVALID_SET_FILE_POINTER&&SetEndOfFile(f),"negative file size");CloseHandle(f);
 const bool rejected=!expected_game_file(tempFile);DeleteFileA(tempFile);require(rejected,"wrong digest with correct size rejected");
 auto cars=static_cast<uint8_t*>(std::calloc(45,0xC90));auto ride=static_cast<uint8_t*>(std::calloc(1,0x800));
 test_cars=reinterpret_cast<uintptr_t>(cars);
 *reinterpret_cast<uint32_t*>(cars+40*0xC90+0xD0)=0x07560F1E;
 alignas(16) uint8_t output[0x480]{};uint32_t* keys=reinterpret_cast<uint32_t*>(output);
 uint32_t& n=*reinterpret_cast<uint32_t*>(output+0x3C0);
 auto invoke=[&](){return mustang_prefetch(reinterpret_cast<uintptr_t>(output),reinterpret_cast<uintptr_t>(ride),7);};
 *reinterpret_cast<uint32_t*>(ride)=19;n=10;
 std::vector<uint8_t> old(output,output+sizeof(output));
 require(invoke()==reinterpret_cast<uintptr_t>(output),"native return");
 require(!memcmp(old.data(),output,sizeof(output)),"stock car preserved");
 *reinterpret_cast<uint32_t*>(ride)=40;std::memset(output,0,sizeof(output));n=10;for(unsigned i=0;i<10;i++)keys[i]=i+1;
 output[0x1E0]=0x5A;invoke();require(n==38,"28 keys appended");require(output[0x1E0]==0x5A,"second array untouched");
 for(uint32_t k:mustangTextureKeys){bool found=false;for(unsigned i=0;i<n;i++)found|=keys[i]==k;require(found,"private key coverage");}
 old.assign(output,output+sizeof(output));invoke();require(n==38&&!memcmp(old.data(),output,sizeof(output)),"duplicate call idempotent");
 std::memset(output,0,sizeof(output));n=120;for(unsigned i=0;i<120;i++)keys[i]=i+1;old.assign(output,output+sizeof(output));invoke();
 require(!memcmp(old.data(),output,sizeof(output)),"full array rejected without writes");
 n=121;old.assign(output,output+sizeof(output));invoke();require(!memcmp(old.data(),output,sizeof(output)),"invalid count rejected");
 require(calls==5,"native called exactly once per invocation");
 puts("PREFETCH_SELF_CHECK_OK gameShaVerified=1 wrongDigestRejected=1 missingFileRejected=1 nativeCalls=5 stockPreserved=1 keysAdded=28 duplicateSafe=1 fullArraySafe=1 invalidCountSafe=1");
 return 0;
}
