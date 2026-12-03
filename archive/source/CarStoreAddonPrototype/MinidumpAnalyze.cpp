// Standalone tool (not an ASI): parses a full minidump (Windows MINIDUMP
// format) to extract the crashing thread's register context and scan its
// stack for pointers into the Speed.exe code range, to find which
// function's /GS check actually detected the stack corruption (Windows
// Error Reporting only attributes the crash to KERNEL32.DLL, which is
// just where __fastfail's internal raise happens, not useful on its own).
//
// Usage: MinidumpAnalyze.exe <path-to-dmp>

#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstdint>
#include <vector>

static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kTextStart = 0x00401000;
static const uintptr_t kTextEnd = 0x00696EA7;

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage: %s <dump.dmp>\n", argv[0]);
        return 1;
    }

    HANDLE hFile = CreateFileA(argv[1], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        printf("cannot open file, err=%lu\n", GetLastError());
        return 1;
    }
    HANDLE hMap = CreateFileMappingA(hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!hMap) { printf("CreateFileMapping failed, err=%lu\n", GetLastError()); return 1; }
    uint8_t* base = (uint8_t*)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
    if (!base) { printf("MapViewOfFile failed, err=%lu\n", GetLastError()); return 1; }

    MINIDUMP_HEADER* hdr = (MINIDUMP_HEADER*)base;
    if (hdr->Signature != MINIDUMP_SIGNATURE) {
        printf("not a minidump (sig=0x%08X)\n", hdr->Signature);
        return 1;
    }
    printf("Minidump OK: %u streams, flags=0x%llX\n", hdr->NumberOfStreams, (unsigned long long)hdr->Flags);

    MINIDUMP_DIRECTORY* dir = (MINIDUMP_DIRECTORY*)(base + hdr->StreamDirectoryRva);

    MINIDUMP_EXCEPTION_STREAM* exStream = nullptr;
    MINIDUMP_THREAD_LIST* threadList = nullptr;
    MINIDUMP_MEMORY64_LIST* mem64List = nullptr;
    MINIDUMP_MODULE_LIST* modList = nullptr;

    for (ULONG32 i = 0; i < hdr->NumberOfStreams; i++) {
        MINIDUMP_DIRECTORY& d = dir[i];
        switch (d.StreamType) {
            case ExceptionStream: exStream = (MINIDUMP_EXCEPTION_STREAM*)(base + d.Location.Rva); break;
            case ThreadListStream: threadList = (MINIDUMP_THREAD_LIST*)(base + d.Location.Rva); break;
            case Memory64ListStream: mem64List = (MINIDUMP_MEMORY64_LIST*)(base + d.Location.Rva); break;
            case ModuleListStream: modList = (MINIDUMP_MODULE_LIST*)(base + d.Location.Rva); break;
        }
    }

    if (!exStream) { printf("no exception stream found\n"); return 1; }
    printf("Exception: ThreadId=%lu Code=0x%08lX Address=0x%08llX\n",
           exStream->ThreadId, exStream->ExceptionRecord.ExceptionCode,
           (unsigned long long)exStream->ExceptionRecord.ExceptionAddress);
    for (ULONG32 i = 0; i < exStream->ExceptionRecord.NumberParameters && i < EXCEPTION_MAXIMUM_PARAMETERS; i++) {
        printf("  Param[%lu] = 0x%08llX\n", i, (unsigned long long)exStream->ExceptionRecord.ExceptionInformation[i]);
    }

    // Build a helper to resolve a VA to a file offset via Memory64List.
    auto resolveVA = [&](uint64_t va, uint64_t len) -> const uint8_t* {
        if (!mem64List) return nullptr;
        RVA64 rva = mem64List->BaseRva;
        for (ULONG64 i = 0; i < mem64List->NumberOfMemoryRanges; i++) {
            MINIDUMP_MEMORY_DESCRIPTOR64& r = mem64List->MemoryRanges[i];
            if (va >= r.StartOfMemoryRange && va + len <= r.StartOfMemoryRange + r.DataSize) {
                uint64_t off = va - r.StartOfMemoryRange;
                return base + rva + off;
            }
            rva += r.DataSize;
        }
        return nullptr;
    };

    if (threadList) {
        for (ULONG32 i = 0; i < threadList->NumberOfThreads; i++) {
            MINIDUMP_THREAD& t = threadList->Threads[i];
            if (t.ThreadId != exStream->ThreadId) continue;
            const uint8_t* ctxBytes = resolveVA(t.ThreadContext.Rva ? 0 : 0, 0); // placeholder, unused
            (void)ctxBytes;
            // ThreadContext location is a direct (non-VA) MINIDUMP_LOCATION_DESCRIPTOR
            CONTEXT* ctx = (CONTEXT*)(base + t.ThreadContext.Rva);
            printf("\nCrashing thread context (x86):\n");
            printf("  Eip=0x%08lX Esp=0x%08lX Ebp=0x%08lX\n", ctx->Eip, ctx->Esp, ctx->Ebp);
            printf("  Eax=0x%08lX Ebx=0x%08lX Ecx=0x%08lX Edx=0x%08lX Esi=0x%08lX Edi=0x%08lX\n",
                   ctx->Eax, ctx->Ebx, ctx->Ecx, ctx->Edx, ctx->Esi, ctx->Edi);

            printf("\nScanning stack from Esp for pointers into Speed.exe .text (0x%08zX-0x%08zX):\n",
                   kTextStart, kTextEnd);
            uint64_t esp = ctx->Esp;
            for (int w = 0; w < 4096; w++) {
                uint64_t va = esp + (uint64_t)w * 4;
                const uint8_t* p = resolveVA(va, 4);
                if (!p) continue;
                uint32_t val = *(const uint32_t*)p;
                if (val >= kTextStart && val <= kTextEnd) {
                    printf("  [esp+0x%04X] (VA=0x%08llX) = 0x%08X  (Speed.exe+0x%06X)\n",
                           w * 4, (unsigned long long)va, val, val - (uint32_t)kImageBase);
                }
            }
            break;
        }
    } else {
        printf("no thread list found\n");
    }

    if (modList) {
        printf("\nModules near exception address:\n");
        for (ULONG32 i = 0; i < modList->NumberOfModules; i++) {
            MINIDUMP_MODULE& m = modList->Modules[i];
            if (exStream->ExceptionRecord.ExceptionAddress >= m.BaseOfImage &&
                exStream->ExceptionRecord.ExceptionAddress < m.BaseOfImage + m.SizeOfImage) {
                const char* nameRva = (const char*)(base); // MINIDUMP_STRING is UTF-16, handled below
                MINIDUMP_STRING* nm = (MINIDUMP_STRING*)(base + m.ModuleNameRva);
                wprintf(L"  %s base=0x%08llX size=0x%08X\n", nm->Buffer, (unsigned long long)m.BaseOfImage, m.SizeOfImage);
                (void)nameRva;
            }
        }
    }

    return 0;
}
