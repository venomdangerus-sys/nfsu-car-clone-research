#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Recovers from two specific internal ReShade (d3d9.dll 5.0.2.1429) crash
// sites (EXCEPTION_ACCESS_VIOLATION, 0xc0000005) instead of patching code.
//
//   Site A (RVA 0x7cd14): "movq [eax], xmm0" (4 bytes) -- writes a zeroed
//     result through eax, which can be invalid on the not-found path.
//   Site B (RVA 0x68325): "add eax, [ecx]" (2 bytes) -- dereferences ecx,
//     which can be invalid on the not-found path.
//
// An earlier attempt patched these instructions directly with a "check the
// pointer, then run the original instruction" trampoline. That still
// crashed intermittently: a second thread can free the object in the gap
// between the check and the instruction (a classic time-of-check-to-time-
// of-use race during parallel shader compilation), so no amount of
// pre-checking is reliable. A vectored exception handler has no such gap:
// it reacts to the fault itself, at the exact moment it happens, and simply
// advances past the one faulting instruction (leaving the destination/
// result unchanged, as if the lookup had failed cleanly) before resuming.
// d3d9.dll's code bytes are never modified; Speed.exe is not touched.
namespace {
constexpr uint32_t kDllSize = 3014944;
constexpr char kDllSha256[] = "CD17955D2D1B5E1F1AE5AE05AEEAED446485AABAB0027EBD2224B0C952EB546E";
constexpr uintptr_t kModuleBaseRva = 0x10000000; // d3d9.dll's own preferred base, used only to derive RVAs below
constexpr uintptr_t kSiteARva = 0x1007cd14 - kModuleBaseRva; // movq [eax],xmm0 (4 bytes)
constexpr uintptr_t kSiteBRva = 0x10068325 - kModuleBaseRva; // add eax,[ecx] (2 bytes)
constexpr uint8_t kSiteAExpected[4] = {0x66,0x0f,0xd6,0x00};
constexpr uint8_t kSiteBExpected[2] = {0x03,0x01};
constexpr uintptr_t kSiteALength = sizeof(kSiteAExpected);
constexpr uintptr_t kSiteBLength = sizeof(kSiteBExpected);
// Site C covers a whole run of sequential writes through the same object
// pointer (edx), clearing many fields one after another; skipping only the
// first faulting instruction just lands on the next one. Any fault in this
// range instead jumps straight to this function's own epilogue (its
// registers are all stack-saved from the prologue and untouched in between,
// so the jump is stack-consistent).
constexpr uintptr_t kSiteCStartRva = 0x10063d08 - kModuleBaseRva; // mov al,[edx+0x35] -- first read of the object
constexpr uintptr_t kSiteCEndRva = 0x10063dba - kModuleBaseRva;  // pop edi; pop esi; mov esp,ebp; pop ebp; mov esp,ebx; pop ebx; ret 4
constexpr uint8_t kSiteCStartExpected[3] = {0x8a,0x42,0x35};
constexpr uint8_t kSiteCEndExpected[3] = {0x5f,0x5e,0x8b};
// Site D: the same function Site B lives in also has a nested array-copy
// loop (matrix/annotation remap) a little earlier that dereferences a
// pointer loaded from a local without checking it; the value read feeds a
// later indexed write, so skipping just the one faulting instruction would
// leave a stale value in play and risk a silent wrong-address write instead
// of a clean recovery. The whole loop shares one frame with Site B (no
// push/pop inside it, so esp never moves), and Site B's own fall-through
// already proves 0x10068330 is that frame's real, stack-consistent exit, so
// any fault anywhere in this loop jumps straight there instead.
constexpr uintptr_t kSiteDStartRva = 0x10068200 - kModuleBaseRva;
constexpr uintptr_t kSiteDEndRva = 0x10068330 - kModuleBaseRva; // pop edi; pop esi; mov esp,ebp; pop ebp; ret 0x10
constexpr uint8_t kSiteDStartExpected[2] = {0x33,0xc0};
constexpr uint8_t kSiteDEndExpected[3] = {0x5f,0x5e,0x8b};

char g_logPath[MAX_PATH]{};
volatile uintptr_t g_siteA = 0;
volatile uintptr_t g_siteB = 0;
volatile uintptr_t g_siteCStart = 0;
volatile uintptr_t g_siteCEnd = 0;
volatile uintptr_t g_siteDStart = 0;
volatile uintptr_t g_siteDEnd = 0;
void* g_veh = nullptr;

// The "found nothing, write a zeroed result through eax" pattern (Site A)
// recurs: ReShade emits one near-identical resolver per lookup kind
// (techniques, uniforms, textures, samplers, ...). Rather than hunting each
// occurrence by hand one crash at a time, the whole .text section is
// scanned once for this exact 7-byte sequence ("xorps xmm0,xmm0" directly
// followed by "movq [eax],xmm0") and every match is guarded the same way.
constexpr uint8_t kScanPattern[7] = {0x0f,0x57,0xc0,0x66,0x0f,0xd6,0x00};
constexpr int kMaxScanSites = 64;
volatile uintptr_t g_scanSites[kMaxScanSites]{};
volatile int g_scanSiteCount = 0;

void log_line(const char* message) {
    if (!g_logPath[0]) return;
    HANDLE file = CreateFileA(g_logPath, FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        SYSTEMTIME st{}; GetLocalTime(&st);
        char line[512]{};
        int n = snprintf(line, sizeof(line),
            "%04u-%02u-%02u %02u:%02u:%02u.%03u [D3D9ResolverNullGuard] %s\r\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
            st.wMilliseconds, message);
        if (n > 0) {
            DWORD written = 0;
            WriteFile(file, line, static_cast<DWORD>(n < sizeof(line) ? n : sizeof(line)-1), &written, nullptr);
        }
        CloseHandle(file);
    }
}

bool set_log_path() {
    char profile[MAX_PATH]{};
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return false;
    int n = snprintf(g_logPath, sizeof(g_logPath),
        "%s\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\D3D9ResolverNullGuard.log",
        profile);
    return n > 0 && n < static_cast<int>(sizeof(g_logPath));
}

bool verify_module_file(HMODULE mod) {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(mod, path, MAX_PATH)) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    HCRYPTPROV provider = 0; HCRYPTHASH hash = 0;
    bool ok = false;
    if (GetFileSizeEx(file, &size) && size.QuadPart == kDllSize &&
        CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        uint8_t buffer[65536]{}; DWORD got = 0; bool readOk = true;
        while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got) {
            if (!CryptHashData(hash, buffer, got, 0)) { readOk = false; break; }
        }
        uint8_t digest[32]{}; DWORD digestSize = sizeof(digest);
        if (readOk && CryptGetHashParam(hash, HP_HASHVAL, digest, &digestSize, 0) && digestSize == sizeof(digest)) {
            char hex[65]{};
            for (unsigned i = 0; i < 32; ++i) snprintf(hex + 2*i, 3, "%02X", digest[i]);
            ok = lstrcmpiA(hex, kDllSha256) == 0;
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(file);
    return ok;
}

bool readable(uintptr_t address, size_t length) {
    if (!address || !length) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(address), &mbi, sizeof(mbi)) ||
        mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    const uintptr_t begin = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
    const uintptr_t end = begin + mbi.RegionSize;
    return address >= begin && address <= end && length <= end - address;
}

bool find_text_section(HMODULE mod, uintptr_t& start, size_t& size) {
    auto base = reinterpret_cast<uint8_t*>(mod);
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (memcmp(section->Name, ".text", 5) == 0) {
            start = reinterpret_cast<uintptr_t>(base) + section->VirtualAddress;
            size = section->Misc.VirtualSize;
            return true;
        }
    }
    return false;
}

void scan_for_sites(HMODULE mod) {
    uintptr_t textStart = 0; size_t textSize = 0;
    if (!find_text_section(mod, textStart, textSize)) { log_line("SCAN_SKIPPED: .text section not found"); return; }
    if (!readable(textStart, textSize)) { log_line("SCAN_SKIPPED: .text not readable"); return; }
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(textStart);
    int found = 0;
    for (size_t i = 0; i + sizeof(kScanPattern) <= textSize && found < kMaxScanSites; ++i) {
        if (memcmp(bytes + i, kScanPattern, sizeof(kScanPattern)) == 0) {
            g_scanSites[found++] = textStart + i + 3; // address of the movq, not the preceding xorps
        }
    }
    g_scanSiteCount = found;
    char line[96]{};
    snprintf(line, sizeof(line), "SCAN found %d matching resolver sites in .text", found);
    log_line(line);
}

// A minimal x86 instruction-length decoder, deliberately limited to the
// handful of simple forms every crash site found so far has used: an
// optional operand-size prefix, a one- or two-byte opcode, then a ModRM
// byte (with its SIB byte and displacement, when present) that always
// turned out to be mod!=3 reg-to/from-memory addressing with no SIB. It
// returns 0 ("don't know, don't touch it") for anything it doesn't
// recognize rather than guess, since guessing wrong here would corrupt
// execution far worse than leaving the crash unhandled.
size_t decode_length(const uint8_t* p) {
    size_t i = 0;
    if (p[i] == 0x66) ++i; // operand-size prefix (seen before SSE movq forms)
    uint8_t opcode = p[i++];
    bool hasModrm = false;
    size_t immSize = 0;
    switch (opcode) {
        case 0x00: case 0x01: case 0x02: case 0x03: // add
        case 0x88: case 0x89: case 0x8a: case 0x8b: // mov
        case 0x20: case 0x21: case 0x22: case 0x23: // and
        case 0x28: case 0x29: case 0x2a: case 0x2b: // sub
            hasModrm = true;
            break;
        case 0xc6: hasModrm = true; immSize = 1; break; // mov r/m8, imm8
        case 0xc7: hasModrm = true; immSize = 4; break; // mov r/m32, imm32
        case 0x0f: {
            uint8_t opcode2 = p[i++];
            if (opcode2 == 0xd6 || opcode2 == 0x57 || opcode2 == 0x10 || opcode2 == 0x11 ||
                opcode2 == 0x28 || opcode2 == 0x29 || opcode2 == 0xb6 || opcode2 == 0xb7) {
                hasModrm = true;
            } else {
                return 0;
            }
            break;
        }
        default:
            return 0;
    }
    if (hasModrm) {
        uint8_t modrm = p[i++];
        uint8_t mod = modrm >> 6;
        uint8_t rm = modrm & 0x7;
        if (mod != 3 && rm == 4) ++i; // SIB byte present
        if (mod == 1) i += 1;        // disp8
        else if (mod == 2) i += 4;   // disp32
        else if (mod == 0 && rm == 5) i += 4; // disp32, no base
    }
    i += immSize;
    return i;
}

LONG WINAPI veh_handler(PEXCEPTION_POINTERS info) {
    if (info->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t eip = reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress);
    // A fault with EIP at or very near address 0 is not a bad memory
    // read/write; it means some code did "call [pointer+small_offset]"
    // where pointer was null (or a vtable dispatch through a null object,
    // landing at [0 + vtable_slot]), and the CPU tried to execute inside
    // Windows' reserved, always-unmapped null-page region (the first 64KB).
    // This is a different failure shape from the specific sites below, but
    // it is generic: a CALL instruction always pushes its return address
    // before jumping, so that address is still sitting at [ESP]. Emulating
    // an immediate "ret 0" -- pop that return address into EIP and treat
    // the call's result as 0/false, the ordinary "not found" value for
    // nearly every resolver in this family -- recovers it without needing
    // to know which specific call site or vtable slot this was.
    // Widened from "eip < 0x10000": the actual bytes at these addresses
    // differ from run to run (confirmed by dumping them), which means this
    // is not fixed code at all -- it is an ordinary heap/private memory
    // address that a corrupted function pointer landed on, and whatever
    // garbage happened to be sitting there got partially executed as if it
    // were instructions until it faulted. The reliable test is the memory
    // region's own type: legitimate code in this 32-bit, non-JIT process
    // only ever lives in a loaded module (MEM_IMAGE); a transfer of control
    // into MEM_PRIVATE memory is never valid code, regardless of address.
    bool eipIsBogusMemory = false;
    {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(reinterpret_cast<const void*>(eip), &mbi, sizeof(mbi)) && mbi.Type != MEM_IMAGE) {
            eipIsBogusMemory = true;
        }
    }
    if (eipIsBogusMemory && readable(static_cast<uintptr_t>(info->ContextRecord->Esp), 4)) {
        const uint32_t returnAddress = *reinterpret_cast<const uint32_t*>(info->ContextRecord->Esp);
        info->ContextRecord->Esp += 4;
        info->ContextRecord->Eip = returnAddress;
        info->ContextRecord->Eax = 0;
        log_line("RECOVERED_NULL_CALL: emulated an immediate return 0 from a call through a null pointer");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    const uintptr_t siteA = g_siteA, siteB = g_siteB;
    if (siteA && eip == siteA) {
        info->ContextRecord->Eip = static_cast<DWORD>(eip + kSiteALength);
        log_line("RECOVERED_SITE_A: skipped faulting movq, result left unset");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    const int scanCount = g_scanSiteCount;
    for (int i = 0; i < scanCount; ++i) {
        if (eip == g_scanSites[i]) {
            info->ContextRecord->Eip = static_cast<DWORD>(eip + kSiteALength);
            log_line("RECOVERED_SCANNED_SITE: skipped faulting movq, result left unset");
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    if (siteB && eip == siteB) {
        info->ContextRecord->Eip = static_cast<DWORD>(eip + kSiteBLength);
        log_line("RECOVERED_SITE_B: skipped faulting add, treated as +0");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    const uintptr_t cStart = g_siteCStart, cEnd = g_siteCEnd;
    if (cStart && eip >= cStart && eip < cEnd) {
        info->ContextRecord->Eip = static_cast<DWORD>(cEnd);
        log_line("RECOVERED_SITE_C: jumped to function epilogue, skipped field-clear block");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    const uintptr_t dStart = g_siteDStart, dEnd = g_siteDEnd;
    if (dStart && eip >= dStart && eip < dEnd) {
        info->ContextRecord->Eip = static_cast<DWORD>(dEnd);
        log_line("RECOVERED_SITE_D: jumped to shared function exit, skipped array-copy loop");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    // A generic "decode and skip any instruction" fallback was tried here
    // and removed: after a chain of successful skips it eventually guessed
    // one instruction's length wrong, and execution silently drifted off
    // into the middle of string data instead of the next real instruction.
    // That is worse than refusing -- it would have surfaced as an even
    // stranger crash later, with no way to tell it apart from a genuine new
    // site. Only the specific, individually verified sites above are
    // trusted to resume execution; anything else is left to crash visibly.
    const uintptr_t faultAddr = static_cast<uintptr_t>(info->ExceptionRecord->ExceptionInformation[1]);
    char line[200]{};
    if (readable(eip, 16)) {
        const uint8_t* b = reinterpret_cast<const uint8_t*>(eip);
        snprintf(line, sizeof(line), "UNHANDLED eip=%08lX faultAddr=%08lX flags=%lu bytes=%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X",
            static_cast<unsigned long>(eip), static_cast<unsigned long>(faultAddr),
            static_cast<unsigned long>(info->ExceptionRecord->ExceptionInformation[0]),
            b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8],b[9],b[10],b[11],b[12],b[13],b[14],b[15]);
    } else {
        snprintf(line, sizeof(line), "UNHANDLED eip=%08lX faultAddr=%08lX flags=%lu (eip not readable)",
            static_cast<unsigned long>(eip), static_cast<unsigned long>(faultAddr),
            static_cast<unsigned long>(info->ExceptionRecord->ExceptionInformation[0]));
    }
    log_line(line);
    return EXCEPTION_CONTINUE_SEARCH;
}

DWORD WINAPI install_worker(void*) {
    if (!set_log_path()) return 0;
    log_line("LOADED; waiting for d3d9.dll");
    HMODULE mod = nullptr;
    for (int i = 0; i < 3000 && !mod; ++i) { mod = GetModuleHandleA("d3d9.dll"); if (!mod) Sleep(10); }
    if (!mod) { log_line("REFUSED: d3d9.dll never loaded"); return 0; }
    if (!verify_module_file(mod)) { log_line("REFUSED: d3d9.dll size/hash mismatch"); return 0; }
    const uintptr_t base = reinterpret_cast<uintptr_t>(mod);
    const uintptr_t siteA = base + kSiteARva;
    const uintptr_t siteB = base + kSiteBRva;
    if (!readable(siteA, kSiteALength) || memcmp(reinterpret_cast<const void*>(siteA), kSiteAExpected, kSiteALength) != 0) {
        log_line("SITE_A_SKIPPED: bytes did not match expected signature");
    } else {
        g_siteA = siteA;
    }
    if (!readable(siteB, kSiteBLength) || memcmp(reinterpret_cast<const void*>(siteB), kSiteBExpected, kSiteBLength) != 0) {
        log_line("SITE_B_SKIPPED: bytes did not match expected signature");
    } else {
        g_siteB = siteB;
    }
    const uintptr_t siteCStart = base + kSiteCStartRva;
    const uintptr_t siteCEnd = base + kSiteCEndRva;
    if (!readable(siteCStart, sizeof(kSiteCStartExpected)) ||
        memcmp(reinterpret_cast<const void*>(siteCStart), kSiteCStartExpected, sizeof(kSiteCStartExpected)) != 0 ||
        !readable(siteCEnd, sizeof(kSiteCEndExpected)) ||
        memcmp(reinterpret_cast<const void*>(siteCEnd), kSiteCEndExpected, sizeof(kSiteCEndExpected)) != 0) {
        log_line("SITE_C_SKIPPED: bytes did not match expected signature");
    } else {
        g_siteCStart = siteCStart;
        g_siteCEnd = siteCEnd;
    }
    const uintptr_t siteDStart = base + kSiteDStartRva;
    const uintptr_t siteDEnd = base + kSiteDEndRva;
    if (!readable(siteDStart, sizeof(kSiteDStartExpected)) ||
        memcmp(reinterpret_cast<const void*>(siteDStart), kSiteDStartExpected, sizeof(kSiteDStartExpected)) != 0 ||
        !readable(siteDEnd, sizeof(kSiteDEndExpected)) ||
        memcmp(reinterpret_cast<const void*>(siteDEnd), kSiteDEndExpected, sizeof(kSiteDEndExpected)) != 0) {
        log_line("SITE_D_SKIPPED: bytes did not match expected signature");
    } else {
        g_siteDStart = siteDStart;
        g_siteDEnd = siteDEnd;
    }
    char line[220]{};
    snprintf(line, sizeof(line), "ARMED base=%08lX siteA=%08lX siteB=%08lX siteC=%08lX..%08lX siteD=%08lX..%08lX",
        static_cast<unsigned long>(base), static_cast<unsigned long>(g_siteA), static_cast<unsigned long>(g_siteB),
        static_cast<unsigned long>(g_siteCStart), static_cast<unsigned long>(g_siteCEnd),
        static_cast<unsigned long>(g_siteDStart), static_cast<unsigned long>(g_siteDEnd));
    log_line(line);
    scan_for_sites(mod);
    return 0;
}
} // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        // The crash sites found so far are all the same underlying problem:
        // a shared object being read by one thread while another thread
        // (also compiling/registering effects) frees or resizes it. Pinning
        // the whole process to a single CPU core does not fix the missing
        // synchronization, but it removes true simultaneous execution, so a
        // second thread can only interleave at a context switch rather than
        // run at the exact same instant -- that is expected to make this
        // specific race far less likely to land in the middle of the
        // vulnerable read, on top of (not instead of) the exception
        // recoveries above for whatever manages to occur anyway.
        SetProcessAffinityMask(GetCurrentProcess(), 1);
        g_veh = AddVectoredExceptionHandler(1, veh_handler);
        HANDLE thread = CreateThread(nullptr, 0, install_worker, module, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
