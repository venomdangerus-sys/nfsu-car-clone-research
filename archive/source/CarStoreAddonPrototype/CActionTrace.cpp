#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>

extern "C" void __cdecl capture_b2330_entry(const uint32_t*);
extern "C" void __cdecl capture_b1530_entry(const uint32_t*);
extern "C" void __cdecl capture_b1530_return_site(const uint32_t*);
extern "C" void __cdecl capture_refresh_entry(const uint32_t*);
extern "C" void __cdecl capture_refresh_return(const uint32_t*);
extern "C" void __cdecl capture_lookup_entry(const uint32_t*);
extern "C" void __cdecl capture_quickrace_null_guard(const uint32_t*);
extern "C" LONG WINAPI capture_unhandled_exception(EXCEPTION_POINTERS*);
extern "C" __declspec(naked) void caction_b2330_hook();
extern "C" __declspec(naked) void caction_b1530_hook();
extern "C" __declspec(naked) void caction_b1530_return_hook();
extern "C" __declspec(naked) void caction_refresh_hook();
extern "C" __declspec(naked) void caction_refresh_return_hook();
extern "C" __declspec(naked) void caction_lookup_entry_hook();
extern "C" __declspec(naked) void quickrace_null_guard_hook();

namespace {
constexpr uintptr_t kB2330Call = 0x004BD1F2;
constexpr uintptr_t kB1530Call = 0x004BD1FE;
constexpr uintptr_t kB1530ReturnSite = 0x004BD203;
constexpr uintptr_t kRefreshCall = 0x004BD2C6;
constexpr uintptr_t kRefreshReturnSite = 0x004BD2CB;
constexpr uintptr_t kRefreshReturnContinuation = 0x004BD2D4;
constexpr uintptr_t kLookupEntry = 0x004AC5A0;
constexpr uintptr_t kLookupContinuation = 0x004AC5A6;
constexpr uintptr_t kQuickRaceNullSite = 0x004BC378;
constexpr uintptr_t kQuickRaceNullContinue = 0x004BC37D;
constexpr uintptr_t kQuickRaceMatched = 0x004BC38A;
constexpr uintptr_t kB2330 = 0x004B2330;
constexpr uintptr_t kB1530 = 0x004B1530;
constexpr uintptr_t kRefresh = 0x004C6970;
constexpr uintptr_t kCarInfoGlobal = 0x00734588;
constexpr uintptr_t kFEGlobalA = 0x00758C28;
constexpr uintptr_t kFEGlobalB = 0x00758C2C;
constexpr uint32_t kCarInfoStride = 0xC90;
constexpr uint32_t kCoopersIndex = 35;
constexpr uint32_t kCivicIndex = 3;
constexpr char kExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr char kLogPath[] = "C:\\Users\\PUBLIC_PROFILE\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\CActionTrace.log";

HANDLE g_log = INVALID_HANDLE_VALUE;
volatile LONG g_watchTuneCalls = 0;
volatile LONG g_watchTuneUntil = 0;
volatile LONG g_lookupLogCount = 0;
struct HookPatch { uintptr_t address; uint8_t expected[9]; uint8_t length; uintptr_t target; bool isJump; };

bool read_mem(uintptr_t address, void* out, size_t size) {
    SIZE_T got = 0;
    return address >= 0x10000 && ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(address), out, size, &got) && got == size;
}

uint32_t read32(uintptr_t address, uint32_t fallback = 0xFFFFFFFFu) {
    uint32_t value = fallback;
    if (read_mem(address, &value, sizeof(value))) return value;
    return fallback;
}

void log_line(const char* fmt, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char line[1200];
    SYSTEMTIME st{};
    GetLocalTime(&st);
    int n = snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u  ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (n < 0 || static_cast<size_t>(n) >= sizeof(line)) return;
    va_list args; va_start(args, fmt);
    const int m = vsnprintf(line + n, sizeof(line) - n - 2, fmt, args);
    va_end(args);
    if (m < 0) return;
    size_t len = static_cast<size_t>(n) + static_cast<size_t>(m);
    if (len + 2 > sizeof(line)) len = sizeof(line) - 2;
    line[len++] = '\r'; line[len++] = '\n';
    DWORD written = 0;
    WriteFile(g_log, line, static_cast<DWORD>(len), &written, nullptr);
    FlushFileBuffers(g_log);
}

bool is_relevant_car(uint32_t handler, uint32_t* nodeOut, uint32_t* infoOut,
                     uint32_t* indexOut) {
    const uint32_t node = read32(static_cast<uintptr_t>(handler) + 0x48);
    const uint32_t info = read32(static_cast<uintptr_t>(node) + 0x730);
    const uint32_t index = read32(static_cast<uintptr_t>(info) + 0xC50);
    if (nodeOut) *nodeOut = node;
    if (infoOut) *infoOut = info;
    if (indexOut) *indexOut = index;
    return index == kCoopersIndex || index == kCivicIndex;
}

void log_context(const char* phase, const uint32_t* s, uint32_t eaxOverride, bool hasOverride) {
    // pushad memory order: EDI, ESI, EBP, saved ESP, EBX, EDX, ECX, EAX.
    const uint32_t handler = s[4];
    uint32_t node = 0, info = 0, index = 0xFFFFFFFFu, event = 0xFFFFFFFFu;
    if (!is_relevant_car(handler, &node, &info, &index)) return;
    event = read32(static_cast<uintptr_t>(s[2]) + 8);
    const uint32_t modelHash = read32(static_cast<uintptr_t>(info) + 0xD0);
    const uint32_t flag = read32(static_cast<uintptr_t>(info) + 0xC54);
    const uint32_t self = read32(static_cast<uintptr_t>(info) + 0xC50);
    const uint32_t nodeKey = read32(static_cast<uintptr_t>(node) + 0x738);
    const uint32_t arrayBase = read32(kCarInfoGlobal);
    const uint32_t expectedInfo = arrayBase + index * kCarInfoStride;
    const uint32_t esp = s[3] + (hasOverride ? 8 : 4); // original stack before probe saves
    const uint32_t returnAddress = read32(esp);
    const uint32_t stack0 = read32(static_cast<uintptr_t>(esp) + 4);
    const uint32_t stack1 = read32(static_cast<uintptr_t>(esp) + 8);
    if (strcmp(phase, "B2330_ENTER") == 0 && index == kCoopersIndex) {
        InterlockedExchange(&g_watchTuneCalls, 1);
        InterlockedExchange(&g_watchTuneUntil, static_cast<LONG>(GetTickCount() + 15000));
        InterlockedExchange(&g_lookupLogCount, 0);
    }
    log_line("%s: event=%08X handler=%08X node=%08X nodeKey=%08X info=%08X idx=%u self=%u C54=%08X modelHash=%08X arrayBase=%08X expectedInfo=%08X matches=%u EAX=%08X%s ESI=%08X EDI=%08X ECX=%08X EDX=%08X stackRet=%08X stack+4=%08X stack+8=%08X FEglobal={%08X,%08X}",
        phase, event, handler, node, nodeKey, info, index, self, flag, modelHash,
        arrayBase, expectedInfo, info == expectedInfo ? 1u : 0u,
        hasOverride ? eaxOverride : s[7], hasOverride ? "(result)" : "",
        s[1], s[0], s[6], s[5], returnAddress, stack0, stack1,
        read32(kFEGlobalA), read32(kFEGlobalB));
}

bool write_call(uintptr_t site, const uint8_t* expected, uint8_t length, uintptr_t target) {
    uint8_t actual[9]{};
    if (!read_mem(site, actual, length) || memcmp(actual, expected, length) != 0) return false;
    uint8_t replacement[9]{};
    replacement[0] = 0xE8;
    const int32_t rel = static_cast<int32_t>(target - (site + 5));
    memcpy(replacement + 1, &rel, sizeof(rel));
    for (uint8_t i = 5; i < length; ++i) replacement[i] = 0x90;
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), length, PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
    memcpy(reinterpret_cast<void*>(site), replacement, length);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), length);
    DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(site), length, oldProtect, &ignored);
    return true;
}

bool write_jump(uintptr_t site, const uint8_t* expected, uint8_t length, uintptr_t target) {
    uint8_t actual[9]{};
    if (length < 5 || !read_mem(site, actual, length) || memcmp(actual, expected, length) != 0) return false;
    uint8_t replacement[9];
    memset(replacement, 0x90, sizeof(replacement));
    replacement[0] = 0xE9;
    const int32_t rel = static_cast<int32_t>(target - (site + 5));
    memcpy(replacement + 1, &rel, sizeof(rel));
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(site), length, PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
    memcpy(reinterpret_cast<void*>(site), replacement, length);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(site), length);
    DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(site), length, oldProtect, &ignored);
    return true;
}

bool install_hooks() {
    const uint8_t b2330[] = {0xE8,0x39,0x51,0xFF,0xFF};
    const uint8_t b1530[] = {0xE8,0x2D,0x43,0xFF,0xFF};
    const uint8_t b1530ret[] = {0x8B,0x0D,0x3C,0xAD,0x73,0x00};
    const uint8_t refresh[] = {0xE8,0xA5,0x96,0x00,0x00};
    const uint8_t refreshReturn[] = {0x8B,0x4B,0x48,0x8B,0xB1,0x38,0x07,0x00,0x00};
    const uint8_t lookupEntry[] = {0x55,0x8B,0xEC,0x83,0xE4,0xF0};
    const uint8_t quickRaceNull[] = {0x3B,0x72,0x08,0x74,0x0D};
    const HookPatch sites[] = {
        {kB2330Call,{0xE8,0x39,0x51,0xFF,0xFF},5,reinterpret_cast<uintptr_t>(&caction_b2330_hook),false},
        {kB1530Call,{0xE8,0x2D,0x43,0xFF,0xFF},5,reinterpret_cast<uintptr_t>(&caction_b1530_hook),false},
        {kB1530ReturnSite,{0x8B,0x0D,0x3C,0xAD,0x73,0x00},6,reinterpret_cast<uintptr_t>(&caction_b1530_return_hook),false},
        {kRefreshCall,{0xE8,0xA5,0x96,0x00,0x00},5,reinterpret_cast<uintptr_t>(&caction_refresh_hook),false},
        {kRefreshReturnSite,{0x8B,0x4B,0x48,0x8B,0xB1,0x38,0x07,0x00,0x00},9,reinterpret_cast<uintptr_t>(&caction_refresh_return_hook),true},
        {kLookupEntry,{0x55,0x8B,0xEC,0x83,0xE4,0xF0},6,reinterpret_cast<uintptr_t>(&caction_lookup_entry_hook),true},
        {kQuickRaceNullSite,{0x3B,0x72,0x08,0x74,0x0D},5,reinterpret_cast<uintptr_t>(&quickrace_null_guard_hook),true},
    };
    for (const auto& p : sites) {
        uint8_t actual[9]{};
        if (!read_mem(p.address, actual, p.length) || memcmp(actual, p.expected, p.length) != 0) {
            log_line("REFUSED: signature mismatch at %08X", static_cast<unsigned>(p.address)); return false;
        }
    }
    // Preflight every site before changing any bytes. Roll back if a write fails.
    unsigned written = 0;
    for (const auto& p : sites) {
        const bool ok = p.isJump
            ? write_jump(p.address, p.expected, p.length, p.target)
            : write_call(p.address, p.expected, p.length, p.target);
        if (!ok) {
            while (written) {
                const auto& q = sites[--written]; DWORD oldProtect = 0;
                if (VirtualProtect(reinterpret_cast<void*>(q.address), q.length, PAGE_EXECUTE_READWRITE, &oldProtect)) {
                    memcpy(reinterpret_cast<void*>(q.address), q.expected, q.length);
                    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(q.address), q.length);
                    DWORD ignored = 0; VirtualProtect(reinterpret_cast<void*>(q.address), q.length, oldProtect, &ignored);
                }
            }
            log_line("REFUSED: write failed; prior hooks rolled back."); return false;
        }
        ++written;
    }
    (void)b2330; (void)b1530; (void)b1530ret; (void)refresh; (void)refreshReturn; (void)lookupEntry;
    log_line("HOOKS_ACTIVE: callsites=%08X,%08X,%08X,%08X returnSite=%08X lookupEntry=%08X quickRaceNullGuard=%08X target=Speed.exe v1.4",
        static_cast<unsigned>(kB2330Call), static_cast<unsigned>(kB1530Call),
        static_cast<unsigned>(kB1530ReturnSite), static_cast<unsigned>(kRefreshCall),
        static_cast<unsigned>(kRefreshReturnSite), static_cast<unsigned>(kLookupEntry),
        static_cast<unsigned>(kQuickRaceNullSite));
    return true;
}

DWORD WINAPI init_thread(void*) {
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, sizeof(path));
    if (_stricmp(path, kExePath) != 0) return 0;
    g_log = CreateFileA(kLogPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_log == INVALID_HANDLE_VALUE) return 0;
    log_line("SESSION_BEGIN pid=%lu exe=%s", GetCurrentProcessId(), path);
    SetUnhandledExceptionFilter(capture_unhandled_exception);
    Sleep(3000);
    install_hooks();
    return 0;
}
}

extern "C" void __cdecl capture_b2330_entry(const uint32_t* s) { log_context("B2330_ENTER", s, 0, false); }
extern "C" void __cdecl capture_b1530_entry(const uint32_t* s) { log_context("B1530_ENTER", s, 0, false); }
extern "C" void __cdecl capture_b1530_return_site(const uint32_t* s) { log_context("B1530_RETURN_SITE", s, 0, false); }
extern "C" void __cdecl capture_refresh_entry(const uint32_t* s) { log_context("REFRESH_ENTER", s, 0, false); }
extern "C" void __cdecl capture_refresh_return(const uint32_t* s) {
    log_context("REFRESH_RETURN", s, 0, false);
}

extern "C" void __cdecl capture_lookup_entry(const uint32_t* s) {
    if (InterlockedCompareExchange(&g_watchTuneCalls, 0, 0) == 0) return;
    const DWORD now = GetTickCount();
    const DWORD until = static_cast<DWORD>(InterlockedCompareExchange(&g_watchTuneUntil, 0, 0));
    if (static_cast<LONG>(now - until) >= 0) {
        InterlockedExchange(&g_watchTuneCalls, 0);
        return;
    }
    // This hook is a JMP detour at function entry: saved ESP is entry ESP-4
    // because PUSHFD ran before PUSHAD. Read every pointed-to value safely.
    const uint32_t entryEsp = s[3] + 4;
    const uint32_t ret = read32(entryEsp);
    const uint32_t arg1 = read32(static_cast<uintptr_t>(entryEsp) + 4);
    const uint32_t arg2 = read32(static_cast<uintptr_t>(entryEsp) + 8);
    const uint32_t arg3 = read32(static_cast<uintptr_t>(entryEsp) + 12);
    uint32_t fields[8];
    memset(fields, 0xFF, sizeof(fields));
    const bool readable = arg1 >= 0x10000 && arg1 <= 0xFFFFFFDFu && read_mem(arg1, fields, sizeof(fields));
    uint32_t modelHash = 0xFFFFFFFFu, feKey = 0xFFFFFFFFu;
    const bool modelHashReadable = arg1 >= 0x10000 && arg1 <= 0xFFFFFFF7u && read_mem(static_cast<uintptr_t>(arg1) + 8, &modelHash, sizeof(modelHash));
    const bool feKeyReadable = arg1 >= 0x10000 && arg1 <= 0xFFFFFCBBu && read_mem(static_cast<uintptr_t>(arg1) + 0x344, &feKey, sizeof(feKey));
    // Ignore normal rows for other cars; keep null/unreadable pointers and the
    // COOPERS row so the capture window can span the transition into Customize.
    if (readable && modelHashReadable && feKeyReadable &&
        modelHash != 0xF74639DAu && feKey != 0xDC54D8EBu) return;
    if (InterlockedIncrement(&g_lookupLogCount) > 64) return;
    log_line("TUNE_ROW_LOOKUP: ret=%08X entryESP=%08X arg1=%08X arg2=%08X arg3=%08X arg1Readable=%u modelHashReadable=%u modelHash=%08X feKeyReadable=%u feKey=%08X fields0_1={%08X,%08X} fieldsC_1C={%08X,%08X,%08X,%08X,%08X}",
        ret, entryEsp, arg1, arg2, arg3, readable ? 1u : 0u,
        modelHashReadable ? 1u : 0u, modelHash, feKeyReadable ? 1u : 0u, feKey,
        fields[0], fields[1], fields[3], fields[4], fields[5], fields[6], fields[7]);
}

extern "C" void __cdecl capture_quickrace_null_guard(const uint32_t* s) {
    // pushad order: EDI, ESI, EBP, saved ESP, EBX, EDX, ECX, EAX.
    if (s[5] != 0) return;
    const uint32_t ebp = s[2];
    const uint32_t frameLocals[4] = {
        read32(static_cast<uintptr_t>(ebp) - 0x10),
        read32(static_cast<uintptr_t>(ebp) - 0x0C),
        read32(static_cast<uintptr_t>(ebp) - 0x08),
        read32(static_cast<uintptr_t>(ebp) - 0x04),
    };
    const uint32_t tablePtr = read32(0x007343F8);
    const uint32_t tableCount = read32(0x007343FC);
    const uint32_t unlockPtr = read32(0x00737668);
    const uint32_t unlockCount = read32(0x0073766C);
    const uint32_t selectorPtr = frameLocals[2]; // decompile's local_8 points into the selector records
    const uint32_t selectorWords[4] = {
        read32(static_cast<uintptr_t>(selectorPtr) - 8),
        read32(static_cast<uintptr_t>(selectorPtr) - 4),
        read32(selectorPtr),
        read32(static_cast<uintptr_t>(selectorPtr) + 4),
    };
    const uint32_t carIndex = selectorWords[2];
    const uint32_t indexFlag = carIndex < 0x100u
        ? read32(0x00758AD8 + carIndex) : 0xFFFFFFFFu;
    log_line("QUICKRACE_NULL_ROW: EAX=%08X EBX=%08X ECX=%08X ESI=%08X EBP=%08X locals[-10,-C,-8,-4]={%08X,%08X,%08X,%08X} selectorPtr=%08X selector[-2,-1,0,+1]={%08X,%08X,%08X,%08X} carTable={ptr:%08X count:%08X} unlockTable={ptr:%08X count:%08X} flagByte[index=%08X]=%08X",
        s[7], s[4], s[6], s[1], ebp,
        frameLocals[0], frameLocals[1], frameLocals[2], frameLocals[3],
        selectorPtr, selectorWords[0], selectorWords[1], selectorWords[2], selectorWords[3],
        tablePtr, tableCount, unlockPtr, unlockCount, carIndex, indexFlag);
}

extern "C" LONG WINAPI capture_unhandled_exception(EXCEPTION_POINTERS* p) {
    if (p && p->ExceptionRecord && p->ContextRecord) {
        const auto* c = p->ContextRecord;
        log_line("UNHANDLED_EXCEPTION: code=%08lX address=%08lX EIP=%08lX EAX=%08lX ECX=%08lX EDX=%08lX EBX=%08lX ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX",
            p->ExceptionRecord->ExceptionCode,
            static_cast<unsigned long>(reinterpret_cast<uintptr_t>(p->ExceptionRecord->ExceptionAddress)),
            c->Eip, c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esi, c->Edi, c->Ebp, c->Esp);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

extern "C" __declspec(naked) void caction_b2330_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_b2330_entry\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        // Tail-jump so the game's original caller/return address and any callee
        // stack cleanup remain exactly as in the uninstrumented call.
        "jmp *%0\n\t"
        : : "m" (kB2330) : "memory");
}

extern "C" __declspec(naked) void caction_b1530_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_b1530_entry\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        "jmp *%0\n\t" : : "m" (kB1530) : "memory");
}

extern "C" __declspec(naked) void caction_b1530_return_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_b1530_return_site\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        "movl 0x73AD3C, %%ecx\n\tret\n\t" : : : "memory");
}

extern "C" __declspec(naked) void caction_refresh_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_refresh_entry\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        // FUN_004C6970 has multiple RET N paths. A nested CALL/RET wrapper
        // would consume the game's arguments twice. Preserve the original
        // caller frame by tail-jumping into the function.
        "jmp *%0\n\t"
        : : "m" (kRefresh) : "memory");
}

extern "C" __declspec(naked) void caction_refresh_return_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_refresh_return\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        "movl 0x48(%%ebx), %%ecx\n\t"
        "movl 0x738(%%ecx), %%esi\n\t"
        "jmp *%0\n\t" : : "m" (kRefreshReturnContinuation) : "memory");
}

extern "C" __declspec(naked) void caction_lookup_entry_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tcmpl $0, %0\n\tje 1f\n\t"
        "pushl %%esp\n\tcall _capture_lookup_entry\n\taddl $4, %%esp\n\t"
        "1:\n\tpopal\n\tpopfl\n\t"
        // Replay the complete original prologue instructions that were
        // replaced by this JMP detour, then resume at the next instruction.
        "pushl %%ebp\n\tmovl %%esp, %%ebp\n\tandl $-16, %%esp\n\t"
        "jmp *%1\n\t" : : "m" (g_watchTuneCalls), "m" (kLookupContinuation) : "memory");
}

extern "C" __declspec(naked) void quickrace_null_guard_hook() {
    __asm__ __volatile__(
        "pushfl\n\tpushal\n\tpushl %%esp\n\tcall _capture_quickrace_null_guard\n\taddl $4, %%esp\n\tpopal\n\tpopfl\n\t"
        // A missing row cannot match any key. Preserve the vanilla path exactly
        // when EDX is valid; otherwise continue at the existing loop increment.
        "testl %%edx, %%edx\n\t"
        "jz 1f\n\t"
        "cmpl 8(%%edx), %%esi\n\t"
        "je 2f\n\t"
        "1: jmp *%0\n\t"
        "2: jmp *%1\n\t"
        : : "m" (kQuickRaceNullContinue), "m" (kQuickRaceMatched) : "memory");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, init_thread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
