#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cwchar>
#include <cstdint>
#include <initializer_list>
bool rd(HANDLE h,uintptr_t p,void* v,size_t n){SIZE_T r=0;return p>=0x10000&&ReadProcessMemory(h,(void*)p,v,n,&r)&&r==n;}
uint32_t w(HANDLE h,uintptr_t p){uint32_t v=0;rd(h,p,&v,4);return v;}
int main(){HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);PROCESSENTRY32W p{};p.dwSize=sizeof(p);DWORD pid=0;if(Process32FirstW(s,&p))do{if(!_wcsicmp(p.szExeFile,L"speed.exe")){pid=p.th32ProcessID;break;}}while(Process32NextW(s,&p));CloseHandle(s);if(!pid){puts("GAME_CLOSED");return 0;}HANDLE h=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!h){printf("VM_READ_DENIED pid=%lu error=%lu\n",pid,GetLastError());return 0;}wchar_t path[MAX_PATH]{};DWORD n=MAX_PATH;if(!QueryFullProcessImageNameW(h,0,path,&n)){puts("PATH_QUERY_FAILED");CloseHandle(h);return 1;}wchar_t normalized[MAX_PATH]{};GetFullPathNameW(path,MAX_PATH,normalized,nullptr);if(_wcsicmp(normalized,L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe")){puts("OTHER_GAME_PATH");CloseHandle(h);return 0;}for(int j=0;j<3;j++){for(uintptr_t obj:{uintptr_t(0x04798A58),uintptr_t(0x0479A820)}){uintptr_t ride=w(h,obj+4);uint32_t index=w(h,ride);if(index>=45)continue;printf("LIVE pid=%lu obj=%08X ride=%08X index=%u wheelFlags=%u/%u/%u/%u wheelKey=%08X solid=%08X/%08X/%08X\n",pid,unsigned(obj),unsigned(ride),index,w(h,obj+0x1C18)&255,w(h,obj+0x1C38)&255,w(h,obj+0x1C58)&255,w(h,obj+0x1C78)&255,w(h,w(h,ride+0x490)+8),w(h,obj+0x14D8),w(h,obj+0x14F0),w(h,obj+0x1508));uintptr_t solid=w(h,obj+0x14D8),t=w(h,solid+0x2C);printf("WHEEL_TEXTURES %08X=%08X %08X=%08X\n",w(h,t),w(h,t+4),w(h,t+8),w(h,t+12));}Sleep(200);}CloseHandle(h);return 0;}
