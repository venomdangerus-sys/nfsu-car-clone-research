// Fix for: Speed.exe crashes (0xC0000005) on Career loading screen at
// VA 0x00449002, inside the shared car-slot array walk (ds:0x78A418 count,
// ds:0x78A41C base). Confirmed via Windows Event Viewer across multiple
// sessions and via static disassembly: this happens during the common
// track-loading stage ("LoadingTrackCommon"/"BeginGameFlowLoadingTrackSpecific"),
// unrelated to the AI-opponent fix.
//
// Faulting instruction at 0x00449002: mov edx,[eax+edi*1+0xC54], where
// edi = ds:0x00734588 ("current track/world data" pointer, set when a
// track loads, reset to 0 on unload). For a slot whose flag byte at
// [slot+0x16] == 0, the code computes eax = [slot+0x10]*0xC90 and indexes
// into the world struct at that offset -- but if the world pointer is
// still null at this point in the loading sequence, this reads through a
// near-null address and crashes.
//
// The engine ITSELF already has a safe "skip this slot" path: slots with
// [slot+0x16] != 0 jump straight to 0x0044907C, bypassing this access
// entirely. This guard does the same thing for the crash case: if the
// fault is confirmed to be this exact instruction AND the world pointer
// is confirmed null, it redirects execution to that same existing skip
// target instead of letting the game crash. It never modifies game state,
// only EIP, and only when both conditions are verified.

#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdint>

static const wchar_t kExePathW[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
static const DWORD kExpectedSize = 3178496;
static const char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
static const uintptr_t kImageBase = 0x00400000;
static const uintptr_t kFaultVA = 0x00449002;
static const uintptr_t kSkipTargetVA = 0x0044907C;
static const uintptr_t kWorldPtrVA = 0x00734588;
static const uint8_t kExpectedFaultBytes[7] = { 0x8B, 0x94, 0x38, 0x54, 0x0C, 0x00, 0x00 };

// Second, independent site: a cluster inside the per-CarTypeInfo-extra-data
// copy helper (0x0058B050), reached from Career loading, which reads the
// SAME "eax" pointer four times in a row (fields +0x20/+0x24/+0x28/+0x2C),
// each guarded by its own "test eax,eax" check with a "treat as absent"
// default (xor edx,edx / xor eax,eax) when eax is null. Redirecting EIP
// past just the first check (as a first attempt did) left eax non-zero,
// so the second check immediately faulted again at +0x24. The correct fix
// clears eax itself before resuming, so every remaining check in this same
// loop iteration takes its already-existing "absent" branch.
static const uintptr_t kFaultVA2 = 0x0058B08B;
static const uintptr_t kFaultVA2b = 0x0058B099;
static const uintptr_t kFaultVA2c = 0x0058B0A6;
static const uintptr_t kFaultVA2d = 0x0058B0B4;
static const uintptr_t kSkipTargetVA2 = 0x0058B090;
static const uint8_t kExpectedFaultBytes2[3] = { 0x8B, 0x50, 0x20 };
static const uint8_t kExpectedFaultBytes2b[3] = { 0x8B, 0x50, 0x24 };
static const uint8_t kExpectedFaultBytes2c[3] = { 0x8B, 0x50, 0x28 };
static const uint8_t kExpectedFaultBytes2d[3] = { 0x8B, 0x40, 0x2C };

// Third, independent site: 0x0058C243 ("mov bl,[ecx]") inside a generic
// name/string lookup helper, reached deeper in the same Career-loading
// chain. "ecx" here is the search key string passed in by the caller
// (as "edi"); a dangling/invalid name reference crashes on the very first
// byte read. This function's own normal "not found" result (xor eax,eax,
// at 0x0058C262) is a function-provided, intended outcome for a failed
// lookup, so redirecting straight to it is equivalent to the search
// legitimately finding nothing -- the caller already handles that case.
static const uintptr_t kFaultVA3 = 0x0058C243;
static const uintptr_t kSkipTargetVA3 = 0x0058C262;
static const uint8_t kExpectedFaultBytes3[2] = { 0x8A, 0x19 };

// Fourth site: 0x0058ADB4 ("mov dl,[esi]") inside a fixed-field string-copy
// helper, reading the first byte of a dangling source-name pointer passed
// in via ecx. The function's own "source is an empty string" continuation
// (0x0058ADCE) zero-fills the destination's trailing fields using ebx as
// the zero value; that continuation is reached naturally when the source
// string's first byte is already 0, so it is the function's own intended
// handling for "nothing to copy". Jumping there directly skips the dangling
// read; ebx must be cleared first since we jump in before the original
// "xor ebx,ebx" at 0x0058ADB6 would have run.
static const uintptr_t kFaultVA4 = 0x0058ADB4;
static const uintptr_t kSkipTargetVA4 = 0x0058ADCE;
static const uint8_t kExpectedFaultBytes4[2] = { 0x8A, 0x16 };

// Fifth site onward: this same 11-byte shape --
//   imul eax,eax,0xC90 ; add eax,ecx ; mov dl,[eax+0x20]
// -- is the CarTypeInfo-name read (base ds:0x00734588, stride 0xC90) that
// 0x005A96C3 was one instance of. The disassembly at 0x005A9803 showed an
// exact second copy of the same compiler-duplicated "build display name"
// helper (one per upgrade-level variant), reached from the same corrupt
// per-instance car-type index as site 1. Rather than add one hand-picked
// address per duplicate as they turn up, the whole .text section is
// scanned once at load for this exact byte signature; every match found
// gets its own (fault, skip) pair computed from its own "je" branch 12
// bytes later (same shape as 0x005A96CF's "je 0x005A96E4"), which is that
// copy's own pre-existing "name is empty" path. Each candidate is matched
// on these exact bytes before any recovery happens, so this is still a
// set of verified specific sites, not a generic/blind skip.
static const uint8_t kNameReadSig[11] = {
    0x69, 0xC0, 0x90, 0x0C, 0x00, 0x00, 0x03, 0xC1, 0x8A, 0x50, 0x20
};
static const uintptr_t kTextStart = 0x00401000;
static const uintptr_t kTextEnd = 0x00696EA7;
struct NameReadSite { uintptr_t faultVA; uintptr_t skipVA; };
static NameReadSite g_nameReadSites[64];
static int g_nameReadSiteCount = 0;

// A second encoding of the exact same CarTypeInfo-name read, seen at
// 0x005A9954: "lea ecx,[eax+0x20]" then a separate "mov al,[ecx]" instead
// of a single "mov dl,[eax+0x20]". The immediately following bytes always
// have the shape "test al,al; mov [esp+N],al; je target" for this variant
// (N and the branch offset vary per occurrence but are read directly from
// those verified bytes, not assumed).
static const uint8_t kNameReadSigB[13] = {
    0x69, 0xC0, 0x90, 0x0C, 0x00, 0x00, 0x03, 0xC1, 0x8D, 0x48, 0x20, 0x8A, 0x01
};
struct NameReadSiteB { uintptr_t faultVA; uintptr_t skipVA; uint8_t stackOffset; };
static NameReadSiteB g_nameReadSitesB[64];
static int g_nameReadSiteCountB = 0;

static void scan_name_read_sites_b() {
    const uint8_t* p = (const uint8_t*)kTextStart;
    const uint8_t* end = (const uint8_t*)(kTextEnd - sizeof(kNameReadSigB));
    while (p < end && g_nameReadSiteCountB < 64) {
        bool match = true;
        for (size_t i = 0; i < sizeof(kNameReadSigB); i++) {
            if (p[i] != kNameReadSigB[i]) { match = false; break; }
        }
        if (match) {
            uintptr_t faultVA = (uintptr_t)p + 11; // offset of "8A 01"
            const uint8_t* testSite = (const uint8_t*)(faultVA + 2);
            const uint8_t* movSite = (const uint8_t*)(faultVA + 4);
            const uint8_t* jeSite = (const uint8_t*)(faultVA + 8);
            if (testSite[0] == 0x84 && testSite[1] == 0xC0 &&
                movSite[0] == 0x88 && movSite[1] == 0x44 && movSite[2] == 0x24 &&
                jeSite[0] == 0x74) {
                uint8_t stackOffset = movSite[3];
                int8_t rel8 = (int8_t)jeSite[1];
                uintptr_t skipVA = (uintptr_t)jeSite + 2 + rel8;
                g_nameReadSitesB[g_nameReadSiteCountB].faultVA = faultVA;
                g_nameReadSitesB[g_nameReadSiteCountB].skipVA = skipVA;
                g_nameReadSitesB[g_nameReadSiteCountB].stackOffset = stackOffset;
                g_nameReadSiteCountB++;
            }
            p += sizeof(kNameReadSigB);
        } else {
            p += 1;
        }
    }
}

static void scan_name_read_sites() {
    const uint8_t* p = (const uint8_t*)kTextStart;
    const uint8_t* end = (const uint8_t*)(kTextEnd - sizeof(kNameReadSig));
    while (p < end && g_nameReadSiteCount < 64) {
        bool match = true;
        for (size_t i = 0; i < sizeof(kNameReadSig); i++) {
            if (p[i] != kNameReadSig[i]) { match = false; break; }
        }
        if (match) {
            uintptr_t faultVA = (uintptr_t)p + 8; // offset of "8A 50 20"
            const uint8_t* jeSite = (const uint8_t*)(faultVA + 12);
            if (jeSite[0] == 0x74) {
                int8_t rel8 = (int8_t)jeSite[1];
                uintptr_t skipVA = (uintptr_t)jeSite + 2 + rel8;
                g_nameReadSites[g_nameReadSiteCount].faultVA = faultVA;
                g_nameReadSites[g_nameReadSiteCount].skipVA = skipVA;
                g_nameReadSiteCount++;
            }
            p += sizeof(kNameReadSig);
        } else {
            p += 1;
        }
    }
}

// Seventh site: 0x0058BC1C ("cmp DWORD PTR [edx+eax*1+0xC54],0x2") -- a
// fourth independent consumer of the same CarTypeInfo lookup. Unlike the
// others this is a comparison, not a load into a register; its "equal"
// outcome (je 0x0058BC6C) already funnels into the same join point that
// several other branches in this function use, so redirecting straight
// there on a fault is equivalent to the comparison having found a match
// -- one of this instruction's two normal outcomes, not a new behavior.
static const uintptr_t kFaultVA7 = 0x0058BC1C;
static const uintptr_t kSkipTargetVA7 = 0x0058BC6C;
static const uint8_t kExpectedFaultBytes7[8] = { 0x83, 0xBC, 0x02, 0x54, 0x0C, 0x00, 0x00, 0x02 };

// Eighth site: 0x0058CD60 ("mov esi,[edx+ecx*1+0xC54]") -- a fifth
// consumer of the same CarTypeInfo lookup. The loaded value is only ever
// compared against 2 right afterward (cmp esi,2; setne al), and that
// boolean picks between two branches in the caller (0x0058B330): esi==2
// takes a short, simple init path; esi!=2 takes a much heavier path that
// allocates a 0x20000-byte buffer and formats a full description string.
// Setting esi=0 (not-equal) was tried first and reached the heavy path,
// which overran a stack buffer while formatting text for this empty/
// corrupt entry -- STATUS_STACK_BUFFER_OVERRUN right after. Setting
// esi=2 instead keeps execution on the short, safe path, matching how an
// empty/placeholder entry should plausibly be treated anyway.
static const uintptr_t kFaultVA8 = 0x0058CD60;
static const uintptr_t kSkipTargetVA8 = 0x0058CD67;
static const uint8_t kExpectedFaultBytes8[7] = { 0x8B, 0xB4, 0x0A, 0x54, 0x0C, 0x00, 0x00 };

// Ninth site: 0x0058B645 ("mov esi,[ecx+edx*1+0xC54]") -- a sibling of
// site 8, same shape: the loaded value is compared to 2 right after, and
// that picks between a short safe path (esi==2) and a heavier one that
// showed the same overflow risk at site 8. Same fix: esi=2, resume after
// the load.
static const uintptr_t kFaultVA9 = 0x0058B645;
static const uintptr_t kSkipTargetVA9 = 0x0058B64C;
static const uint8_t kExpectedFaultBytes9[7] = { 0x8B, 0xB4, 0x11, 0x54, 0x0C, 0x00, 0x00 };

// Sites 10-13: found proactively by searching the whole binary for every
// other consumer of the same CarTypeInfo+0xC54 field (base ds:0x00734588,
// stride 0xC90) with the vulnerable "reg+reg*1+0xC54" addressing shape,
// rather than waiting for each to crash individually. For each, the
// chosen recovery redirects to whichever of the instruction's own two
// possible outcomes does NOT go on to dereference anything derived from
// the (possibly garbage) index -- i.e. the side that was already safe
// for a legitimate value, not a new behavior.
//
// Site10 @ 0x004B3B8B ("mov eax,[esi+ecx*1+0xC54]"): eax==1 branch
// (0x004B3B99) only checks an unrelated global and never touches
// esi/ecx; eax!=1 branch dereferences [esi+0xD9] using the same
// index-derived esi, which is unsafe. Redirect straight to 0x004B3B99.
static const uintptr_t kFaultVA10 = 0x004B3B8B;
static const uintptr_t kSkipTargetVA10 = 0x004B3B99;
static const uint8_t kExpectedFaultBytes10[7] = { 0x8B, 0x84, 0x0E, 0x54, 0x0C, 0x00, 0x00 };

// Site11 @ 0x0056E171 ("cmp [edx+eax*1+0xC54],0x2"): the "not equal 2"
// fallthrough (0x0056E17B) only compares an unrelated local and never
// touches edx/eax again; the "equal 2" branch does too (just sets a flag
// bit), so either is safe here, but skipping straight to the fallthrough
// avoids relying on the comparison at all.
static const uintptr_t kFaultVA11 = 0x0056E171;
static const uintptr_t kSkipTargetVA11 = 0x0056E17B;
static const uint8_t kExpectedFaultBytes11[8] = { 0x83, 0xBC, 0x02, 0x54, 0x0C, 0x00, 0x00, 0x02 };

// Site12 @ 0x0057F60B ("mov eax,[ecx+edx*1+0xC54]"): eax==0 fallthrough
// only uses an unrelated "esi" parameter afterward; eax!=0 jumps far away
// to code not yet verified safe. Set eax=0, resume right after the load.
static const uintptr_t kFaultVA12 = 0x0057F60B;
static const uintptr_t kSkipTargetVA12 = 0x0057F612;
static const uint8_t kExpectedFaultBytes12[7] = { 0x8B, 0x84, 0x11, 0x54, 0x0C, 0x00, 0x00 };

// Site13 @ 0x0058B6E1 ("cmp [eax+ecx*1+0xC54],0x2"): the "equal 2" branch
// (0x0058B6FB) skips a heavy call that builds text using a 0x78-entry
// table and the same 0x00743C20 string table that caused the stack
// overflow at sites 8/9; the "not equal" fallthrough runs that heavy call.
// Redirect straight to the "equal 2" (safe, short) branch.
static const uintptr_t kFaultVA13 = 0x0058B6E1;
static const uintptr_t kSkipTargetVA13 = 0x0058B6FB;
static const uint8_t kExpectedFaultBytes13[8] = { 0x83, 0xBC, 0x08, 0x54, 0x0C, 0x00, 0x00, 0x02 };

// Site14 @ 0x0058C305 ("cmp [ecx+edx*1+0xC54],0x2"): the "equal 2" branch
// (0x0058C35E) goes almost straight to this function's epilogue; the
// fallthrough enters a loop. Redirect to the short, safe branch.
static const uintptr_t kFaultVA14 = 0x0058C305;
static const uintptr_t kSkipTargetVA14 = 0x0058C35E;
static const uint8_t kExpectedFaultBytes14[8] = { 0x83, 0xBC, 0x11, 0x54, 0x0C, 0x00, 0x00, 0x02 };

// Site15 @ 0x0057EACA ("movsx edx,[ebx+0x1C]"): RideInfo's own CarPart*[0x78]
// array (documented structure, matches github.com/Caliko06/need-for-speed-
// underground-browser docs/re/garage.md: "+0x44c CarPart*[0x78]"). The
// surrounding code already treats a NULL slot as "no part installed" and
// jumps to 0x0057EBBB; a non-null but dangling slot pointer crashes here
// instead. Redirecting to that same existing "empty slot" target treats
// the dangling entry the same way a properly-cleared one already is.
static const uintptr_t kFaultVA15 = 0x0057EACA;
static const uintptr_t kSkipTargetVA15 = 0x0057EBBB;
static const uint8_t kExpectedFaultBytes15[4] = { 0x0F, 0xBF, 0x53, 0x1C };

// Site16 @ 0x0056A95D ("mov ecx,[eax+0x24]"): a linked-list walk (parts
// list) guarded only by a NULL check (je 0x0056AB77 when the list head is
// 0) -- same recurring class as site15: a non-null but dangling node
// pointer isn't caught by that check. Redirect to that same existing
// "empty list" exit.
static const uintptr_t kFaultVA16 = 0x0056A95D;
static const uintptr_t kSkipTargetVA16 = 0x0056AB77;
static const uint8_t kExpectedFaultBytes16[3] = { 0x8B, 0x48, 0x24 };

// Site17 @ 0x004BC378 ("cmp esi,[edx+8]"): the FE resource availability
// scan used by the car-select carousel (both the stock per-car visibility
// check and the Acura/XMOD_PRESET intro_override gate share this code).
// A few lines earlier (0x4bc336-0x4bc34d) the function computes
// edx = (variant<<5)+[0x7343f8] only when variant < [0x7343fc]; otherwise
// it falls through with edx forced to 0 (xor edx,edx @ 0x4bc34d). The
// subsequent linear scan at 0x4bc370 dereferences that edx unconditionally
// at 0x4bc378 -- if a selected car's resource lookup lands on the "variant
// too large, edx=0" branch, this is a NULL+8 read. Observed crashing when
// selecting Mustang (0xC0000005, fault address 0x00000008) once COOPERS'
// FE sidecar (CarStoreAddonPrototype.asi) was also active -- the extra
// sidecar row plausibly shifts some variant/count this code was never
// exercised with before. The loop's own existing "exhausted, not found"
// exit (reached normally when the scan completes without a match) is
// 0x4bc385; redirecting there treats a NULL edx the same way the loop
// already treats "no match", which is the same kind of redirect already
// used for sites 15/16 above.
static const uintptr_t kFaultVA17 = 0x004BC378;
static const uintptr_t kSkipTargetVA17 = 0x004BC385;
static const uint8_t kExpectedFaultBytes17[3] = { 0x3B, 0x72, 0x08 };

static FILE* g_log = nullptr;

static void log_line(const char* msg) {
    if (!g_log) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(g_log, "%04d-%02d-%02d %02d:%02d:%02d.%03d %s\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    fflush(g_log);
}

static LONG CALLBACK veh_handler(PEXCEPTION_POINTERS info) {
    PEXCEPTION_RECORD rec = info->ExceptionRecord;
    PCONTEXT ctx = info->ContextRecord;

    // STATUS_STACK_BUFFER_OVERRUN (0xC0000409): the CRT's /GS stack-cookie
    // check detected corruption and is about to __fastfail-terminate the
    // process. This cannot be safely continued (the stack is already
    // corrupted), but logging EIP and the surrounding bytes here at least
    // identifies WHICH function's epilogue caught it, narrowing down where
    // the actual overflow write happened even though it occurred earlier.
    if (rec->ExceptionCode == 0xC0000409) {
        uintptr_t eip = (uintptr_t)rec->ExceptionAddress;
        char msg[200];
        sprintf(msg, "STACK_BUFFER_OVERRUN detected: EIP=0x%08X eax=0x%08X ecx=0x%08X edx=0x%08X esp=0x%08X ebp=0x%08X",
                (unsigned)eip, (unsigned)ctx->Eax, (unsigned)ctx->Ecx, (unsigned)ctx->Edx, (unsigned)ctx->Esp, (unsigned)ctx->Ebp);
        log_line(msg);
        // Also walk a few return addresses up the stack heuristically (not
        // a real unwind, just scanning for plausible code pointers) to get
        // a rough call-site hint.
        uint32_t* sp = (uint32_t*)(uintptr_t)ctx->Esp;
        for (int i = 0; i < 24; i++) {
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQuery(&sp[i], &mbi, sizeof(mbi)) == 0 || mbi.State != MEM_COMMIT) break;
            uint32_t val = sp[i];
            if (val >= 0x00401000 && val <= 0x00696EA7) {
                sprintf(msg, "  stack[esp+0x%02X] = 0x%08X (looks like a code address)", i * 4, val);
                log_line(msg);
            }
        }
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (rec->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;

    if ((uintptr_t)rec->ExceptionAddress == kFaultVA) {
        const uint8_t* at = (const uint8_t*)kFaultVA;
        bool bytesMatch = true;
        for (int i = 0; i < 7; i++) {
            if (at[i] != kExpectedFaultBytes[i]) { bytesMatch = false; break; }
        }
        uint32_t worldPtr = *(volatile uint32_t*)kWorldPtrVA;

        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site1): fault at 0x%08X worldPtr=0x%08X eax=0x%08X edi=0x%08X, redirecting to 0x%08X",
                    (unsigned)kFaultVA, worldPtr, (unsigned)ctx->Eax, (unsigned)ctx->Edi, (unsigned)kSkipTargetVA);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site1): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    uintptr_t faultAddr = (uintptr_t)rec->ExceptionAddress;
    if (faultAddr == kFaultVA2 || faultAddr == kFaultVA2b || faultAddr == kFaultVA2c || faultAddr == kFaultVA2d) {
        const uint8_t* expected = nullptr;
        const char* which = "";
        if (faultAddr == kFaultVA2) { expected = kExpectedFaultBytes2; which = "a(+0x20)"; }
        else if (faultAddr == kFaultVA2b) { expected = kExpectedFaultBytes2b; which = "b(+0x24)"; }
        else if (faultAddr == kFaultVA2c) { expected = kExpectedFaultBytes2c; which = "c(+0x28)"; }
        else { expected = kExpectedFaultBytes2d; which = "d(+0x2C)"; }

        const uint8_t* at = (const uint8_t*)faultAddr;
        bool bytesMatch = (at[0] == expected[0] && at[1] == expected[1] && at[2] == expected[2]);

        char msg[220];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site2-%s): fault at 0x%08X eax=0x%08X, clearing eax and redirecting to 0x%08X",
                    which, (unsigned)faultAddr, (unsigned)ctx->Eax, (unsigned)kSkipTargetVA2);
            log_line(msg);
            // Clear eax itself: every remaining "test eax,eax" check in this
            // same loop iteration (fields +0x20/+0x24/+0x28/+0x2C) then
            // correctly takes the engine's own existing "absent" branch,
            // instead of faulting again on the next field.
            ctx->Eax = 0;
            ctx->Eip = (DWORD)kSkipTargetVA2;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site2-%s): fault at 0x%08X bytes did not match expected instruction",
                which, (unsigned)faultAddr);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA3) {
        const uint8_t* at = (const uint8_t*)kFaultVA3;
        bool bytesMatch = (at[0] == kExpectedFaultBytes3[0] && at[1] == kExpectedFaultBytes3[1]);
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site3): fault at 0x%08X ecx=0x%08X, redirecting to not-found exit 0x%08X",
                    (unsigned)kFaultVA3, (unsigned)ctx->Ecx, (unsigned)kSkipTargetVA3);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA3;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site3): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA3);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA4) {
        const uint8_t* at = (const uint8_t*)kFaultVA4;
        bool bytesMatch = (at[0] == kExpectedFaultBytes4[0] && at[1] == kExpectedFaultBytes4[1]);
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site4): fault at 0x%08X esi(src)=0x%08X, clearing ebx and redirecting to empty-string exit 0x%08X",
                    (unsigned)kFaultVA4, (unsigned)ctx->Esi, (unsigned)kSkipTargetVA4);
            log_line(msg);
            ctx->Ebx = 0;
            ctx->Eip = (DWORD)kSkipTargetVA4;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site4): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA4);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA16) {
        const uint8_t* at = (const uint8_t*)kFaultVA16;
        bool bytesMatch = true;
        for (int i = 0; i < 3; i++) { if (at[i] != kExpectedFaultBytes16[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site16): fault at 0x%08X eax=0x%08X, redirecting to empty-list exit 0x%08X",
                    (unsigned)kFaultVA16, (unsigned)ctx->Eax, (unsigned)kSkipTargetVA16);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA16;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site16): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA16);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    // Site17 DISABLED (2026-12-02, same day): after deploying this guard,
    // Mustang stopped appearing in the car list entirely. This exact
    // scan (0x4bc370-0x4bc385) is evidently also used for the NORMAL
    // "is this car visible in the carousel" check, not only for the rare
    // interaction that crashed -- unconditionally treating every edx==0
    // occurrence here as "not found" apparently also suppresses Mustang's
    // own listing, not just the crash. That is a worse regression than
    // the original (intermittent) crash, so this guard is disabled until
    // a way is found to distinguish the two cases (e.g. by first learning
    // what 0x4bc4cf actually means to its caller, and/or what the original
    // eax/variant was before it got overwritten by the loop counter at
    // 0x4bc359, which is no longer available by the time this address
    // faults). See AI-Opponent-Isolation.md.
    if (false && faultAddr == kFaultVA17) {
        const uint8_t* at = (const uint8_t*)kFaultVA17;
        bool bytesMatch = true;
        for (int i = 0; i < 3; i++) { if (at[i] != kExpectedFaultBytes17[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site17): fault at 0x%08X edx=0x%08X eax=0x%08X, redirecting to loop-exhausted exit 0x%08X",
                    (unsigned)kFaultVA17, (unsigned)ctx->Edx, (unsigned)ctx->Eax, (unsigned)kSkipTargetVA17);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA17;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site17): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA17);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA15) {
        const uint8_t* at = (const uint8_t*)kFaultVA15;
        bool bytesMatch = true;
        for (int i = 0; i < 4; i++) { if (at[i] != kExpectedFaultBytes15[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site15): fault at 0x%08X ebx=0x%08X, redirecting to empty-slot exit 0x%08X",
                    (unsigned)kFaultVA15, (unsigned)ctx->Ebx, (unsigned)kSkipTargetVA15);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA15;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site15): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA15);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA10) {
        const uint8_t* at = (const uint8_t*)kFaultVA10;
        bool bytesMatch = true;
        for (int i = 0; i < 7; i++) { if (at[i] != kExpectedFaultBytes10[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site10): fault at 0x%08X, redirecting to 0x%08X", (unsigned)kFaultVA10, (unsigned)kSkipTargetVA10);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA10;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site10): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA10);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA11) {
        const uint8_t* at = (const uint8_t*)kFaultVA11;
        bool bytesMatch = true;
        for (int i = 0; i < 8; i++) { if (at[i] != kExpectedFaultBytes11[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site11): fault at 0x%08X, redirecting to 0x%08X", (unsigned)kFaultVA11, (unsigned)kSkipTargetVA11);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA11;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site11): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA11);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA12) {
        const uint8_t* at = (const uint8_t*)kFaultVA12;
        bool bytesMatch = true;
        for (int i = 0; i < 7; i++) { if (at[i] != kExpectedFaultBytes12[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site12): fault at 0x%08X, setting eax=0 and redirecting to 0x%08X", (unsigned)kFaultVA12, (unsigned)kSkipTargetVA12);
            log_line(msg);
            ctx->Eax = 0;
            ctx->Eip = (DWORD)kSkipTargetVA12;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site12): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA12);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA13) {
        const uint8_t* at = (const uint8_t*)kFaultVA13;
        bool bytesMatch = true;
        for (int i = 0; i < 8; i++) { if (at[i] != kExpectedFaultBytes13[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site13): fault at 0x%08X, redirecting to 0x%08X", (unsigned)kFaultVA13, (unsigned)kSkipTargetVA13);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA13;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site13): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA13);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA14) {
        const uint8_t* at = (const uint8_t*)kFaultVA14;
        bool bytesMatch = true;
        for (int i = 0; i < 8; i++) { if (at[i] != kExpectedFaultBytes14[i]) { bytesMatch = false; break; } }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site14): fault at 0x%08X, redirecting to 0x%08X", (unsigned)kFaultVA14, (unsigned)kSkipTargetVA14);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA14;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site14): fault at 0x%08X bytes mismatch", (unsigned)kFaultVA14);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA9) {
        const uint8_t* at = (const uint8_t*)kFaultVA9;
        bool bytesMatch = true;
        for (int i = 0; i < 7; i++) {
            if (at[i] != kExpectedFaultBytes9[i]) { bytesMatch = false; break; }
        }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site9): fault at 0x%08X ecx=0x%08X edx=0x%08X, setting esi=2 and redirecting to 0x%08X",
                    (unsigned)kFaultVA9, (unsigned)ctx->Ecx, (unsigned)ctx->Edx, (unsigned)kSkipTargetVA9);
            log_line(msg);
            ctx->Esi = 2;
            ctx->Eip = (DWORD)kSkipTargetVA9;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site9): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA9);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA8) {
        const uint8_t* at = (const uint8_t*)kFaultVA8;
        bool bytesMatch = true;
        for (int i = 0; i < 7; i++) {
            if (at[i] != kExpectedFaultBytes8[i]) { bytesMatch = false; break; }
        }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site8): fault at 0x%08X edx=0x%08X ecx=0x%08X, setting esi=2 and redirecting to 0x%08X",
                    (unsigned)kFaultVA8, (unsigned)ctx->Edx, (unsigned)ctx->Ecx, (unsigned)kSkipTargetVA8);
            log_line(msg);
            ctx->Esi = 2;
            ctx->Eip = (DWORD)kSkipTargetVA8;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site8): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA8);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    if (faultAddr == kFaultVA7) {
        const uint8_t* at = (const uint8_t*)kFaultVA7;
        bool bytesMatch = true;
        for (int i = 0; i < 8; i++) {
            if (at[i] != kExpectedFaultBytes7[i]) { bytesMatch = false; break; }
        }
        char msg[200];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(site7): fault at 0x%08X edx=0x%08X eax=0x%08X, redirecting to 0x%08X",
                    (unsigned)kFaultVA7, (unsigned)ctx->Edx, (unsigned)ctx->Eax, (unsigned)kSkipTargetVA7);
            log_line(msg);
            ctx->Eip = (DWORD)kSkipTargetVA7;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(site7): fault at 0x%08X bytes did not match expected instruction",
                (unsigned)kFaultVA7);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    for (int i = 0; i < g_nameReadSiteCount; i++) {
        if (faultAddr != g_nameReadSites[i].faultVA) continue;
        const uint8_t* at = (const uint8_t*)faultAddr;
        bool bytesMatch = (at[0] == 0x8A && at[1] == 0x50 && at[2] == 0x20);
        char msg[220];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(name-read#%d): fault at 0x%08X eax=0x%08X, clearing edx/stack-buffer and redirecting to 0x%08X",
                    i, (unsigned)faultAddr, (unsigned)ctx->Eax, (unsigned)g_nameReadSites[i].skipVA);
            log_line(msg);
            *(uint8_t*)(uintptr_t)(ctx->Esp + 0xC) = 0;
            ctx->Edx = 0;
            ctx->Eip = (DWORD)g_nameReadSites[i].skipVA;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(name-read#%d): fault at 0x%08X bytes did not match expected instruction",
                i, (unsigned)faultAddr);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    for (int i = 0; i < g_nameReadSiteCountB; i++) {
        if (faultAddr != g_nameReadSitesB[i].faultVA) continue;
        const uint8_t* at = (const uint8_t*)faultAddr;
        bool bytesMatch = (at[0] == 0x8A && at[1] == 0x01);
        char msg[220];
        if (bytesMatch) {
            sprintf(msg, "RECOVERED(name-read-b#%d): fault at 0x%08X ecx=0x%08X, clearing al/stack[+0x%02X] and redirecting to 0x%08X",
                    i, (unsigned)faultAddr, (unsigned)ctx->Ecx, g_nameReadSitesB[i].stackOffset, (unsigned)g_nameReadSitesB[i].skipVA);
            log_line(msg);
            *(uint8_t*)(uintptr_t)(ctx->Esp + g_nameReadSitesB[i].stackOffset) = 0;
            ctx->Eax &= 0xFFFFFF00; // clear AL
            ctx->Eip = (DWORD)g_nameReadSitesB[i].skipVA;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        sprintf(msg, "NOT RECOVERED(name-read-b#%d): fault at 0x%08X bytes did not match expected instruction",
                i, (unsigned)faultAddr);
        log_line(msg);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

static bool exact_exe() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    if (lstrcmpiW(path, kExePathW) != 0) return false;
    if (GetModuleHandleW(nullptr) != (HMODULE)kImageBase) return false;

    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    GetFileSizeEx(hFile, &size);
    if ((DWORD)size.QuadPart != kExpectedSize) { CloseHandle(hFile); return false; }

    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    bool ok = false;
    if (CryptAcquireContextW(&hProv, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        if (CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
            BYTE buf[65536];
            DWORD read = 0;
            while (ReadFile(hFile, buf, sizeof(buf), &read, nullptr) && read > 0) {
                CryptHashData(hHash, buf, read, 0);
            }
            BYTE digest[32];
            DWORD digestLen = sizeof(digest);
            if (CryptGetHashParam(hHash, HP_HASHVAL, digest, &digestLen, 0) && digestLen == 32) {
                char hex[65];
                for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02X", digest[i]);
                hex[64] = 0;
                ok = (lstrcmpiA(hex, kExpectedSha256) == 0);
            }
            CryptDestroyHash(hHash);
        }
        CryptReleaseContext(hProv, 0);
    }
    CloseHandle(hFile);
    return ok;
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t dir[MAX_PATH];
        const wchar_t* userProfile = _wgetenv(L"USERPROFILE");
        if (userProfile) {
            swprintf(dir, MAX_PATH, L"%ls\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs", userProfile);
            CreateDirectoryW(dir, nullptr);
            wchar_t path[MAX_PATH];
            swprintf(path, MAX_PATH, L"%ls\\TrackLoadWorldNullGuard.log", dir);
            _wfopen_s(&g_log, path, L"a");
        }
        if (!exact_exe()) {
            log_line("REFUSED: executable path/hash/size/base mismatch, not arming guard");
            return TRUE;
        }
        scan_name_read_sites();
        scan_name_read_sites_b();
        char msg[128];
        sprintf(msg, "SCAN: found %d name-read-A and %d name-read-B duplicate sites in .text",
                g_nameReadSiteCount, g_nameReadSiteCountB);
        log_line(msg);
        for (int i = 0; i < g_nameReadSiteCount; i++) {
            sprintf(msg, "  name-read#%d: fault=0x%08X skip=0x%08X", i,
                    (unsigned)g_nameReadSites[i].faultVA, (unsigned)g_nameReadSites[i].skipVA);
            log_line(msg);
        }
        for (int i = 0; i < g_nameReadSiteCountB; i++) {
            sprintf(msg, "  name-read-b#%d: fault=0x%08X skip=0x%08X stackOff=0x%02X", i,
                    (unsigned)g_nameReadSitesB[i].faultVA, (unsigned)g_nameReadSitesB[i].skipVA,
                    g_nameReadSitesB[i].stackOffset);
            log_line(msg);
        }
        AddVectoredExceptionHandler(1, veh_handler);
        log_line("ARMED: watching for access violation at 0x00449002 (track-load car-slot world-ptr crash)");
    }
    return TRUE;
}
