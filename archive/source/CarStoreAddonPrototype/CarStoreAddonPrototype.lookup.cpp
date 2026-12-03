#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace {
constexpr uintptr_t kImageBase = 0x00400000;
constexpr uintptr_t kCarInfoGlobal = 0x00734588;
constexpr uintptr_t kOriginalCarStore = 0x0075AC60;
constexpr uintptr_t kOriginalCarStoreCount = 0x0075EE00;
constexpr uintptr_t kFEObject = 0x00758C28;
constexpr uintptr_t kInitCall = 0x0041CFA9;
constexpr uintptr_t kVehicleProbeSite = 0x0056A367;
constexpr uintptr_t kVehicleProbeContinue = 0x0056A36D;
constexpr uintptr_t kVehicleProbeEmptyList = 0x0056A394;
constexpr uintptr_t kStyleFormatCall = 0x0057DD50;
constexpr uintptr_t kStyleLookupCall = 0x0057DDAB;
constexpr uintptr_t kStyleResolverEntry = 0x0057D860;
constexpr uintptr_t kStyleGateSite = 0x0057DC9D;
constexpr uintptr_t kStyleResolverContinue = 0x0057D866;
constexpr uintptr_t kStyleGateContinue = 0x0057DCA2;
constexpr uintptr_t kStyleSelectSite = 0x0057DE4E;
constexpr uintptr_t kStyleSelectContinue = 0x0057DE56;
constexpr uintptr_t kStyleSelectEmpty = 0x0057DE7D;
constexpr uintptr_t kDbModelPartLookupCall = 0x0057CF0C;
constexpr uintptr_t kDbModelPartsRootLookupCall = 0x00504665;
constexpr uintptr_t kDbModelPartsNestedLookupCall = 0x005046BE;
constexpr uintptr_t kPartGroupRequestCall = 0x0057D291;
constexpr uintptr_t kPartGroupRequestCall2 = 0x00422451;
constexpr uintptr_t kPartGroupRequestCall3 = 0x00504726;
constexpr uintptr_t kPartGroupRequestCall4 = 0x0050475F;
constexpr uintptr_t kPartGroupRequestCall5 = 0x00504816;
constexpr uintptr_t kPartGroupRequestCall6 = 0x0050C681;
constexpr uintptr_t kPartGroupRequestCall7 = 0x0050C6C8;
constexpr uintptr_t kPartGroupRequestCall8 = 0x0051396C;
constexpr uintptr_t kPartGroupRequestCall9 = 0x0057D8CA;
constexpr uintptr_t kPartGroupRequestCall10 = 0x0057D8F8;
constexpr uintptr_t kRidePartsBuildCall1 = 0x0043CE15;
constexpr uintptr_t kRidePartsBuildCall2 = 0x004ACC4C;
constexpr uintptr_t kRidePartsBuildCall3 = 0x004B3C03;
constexpr uintptr_t kRidePartsBuildCall4 = 0x004B3CBC;
constexpr uintptr_t kRidePartsBuildCall5 = 0x004BCA91;
constexpr uintptr_t kRidePartsBuildCall6 = 0x004BD282;
constexpr uintptr_t kRidePartsBuildCall7 = 0x004C2DB7;
constexpr uintptr_t kRidePartsBuildCall8 = 0x004C428F;
constexpr uintptr_t kTextureProbeCall1 = 0x0056A3CD;
constexpr uintptr_t kTextureProbeCall2 = 0x0056A8A8;
constexpr uintptr_t kTextureProbeCall3 = 0x0056A8BF;
constexpr uintptr_t kTextureProbeCall4 = 0x0056AC67;
constexpr uintptr_t kTextureProbeCall5 = 0x0056ACB5;
constexpr uintptr_t kTextureProbeCall6 = 0x0056B07F;
constexpr uintptr_t kOriginalStyleFormat = 0x00565DA0;
constexpr uintptr_t kOriginalStyleLookup = 0x0053E400;
constexpr uintptr_t kOriginalInit = 0x004AC460;
constexpr uintptr_t kGameHash = 0x004F42F0;
constexpr uintptr_t kBuildCarRow = 0x004ACB90;
constexpr uint32_t kCarInfoStride = 0xC90;
constexpr uint32_t kCarStoreStride = 0x348;
constexpr uint32_t kOriginalRows = 20;
constexpr uint32_t kExtendedRows = 21;
constexpr uint32_t kCoopersIndex = 35;
constexpr uint32_t kExpectedExeSize = 3178496;
constexpr uint32_t kExpectedEntryRva = 0x270CB5;
constexpr char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr char kExpectedExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr uint32_t kExpectedCoopersHash = 0xF74639DA;
constexpr uint32_t kExpectedNeonHash = 0x0019DD0F;

using InitFn = void (__cdecl *)(void*, void*);
using HashFn = uint32_t (__cdecl *)(const char*, const char*);

struct Patch {
    uintptr_t address;
    std::vector<uint8_t> expected;
    std::vector<uint8_t> replacement;
};

HMODULE g_module = nullptr;
uint8_t* g_rows = nullptr;
uint32_t g_count = 0;
uint32_t g_coopersKey = 0;
volatile LONG g_initSeen = 0;
volatile LONG g_installState = 0;
volatile LONG g_activeTextureCarIndex = -1;
volatile LONG g_hookStatus = 0;
volatile LONG g_styleProbeStatus = 0;
volatile LONG g_initCalls = 0;
volatile LONG g_lastSelf = 0;
volatile LONG g_lastCarType = 0;
volatile LONG g_logLock = 0;
volatile LONG g_styleCandidateCount[2]{};
volatile LONG g_styleLookupCount[2]{};
volatile LONG g_resolverEntryCount = 0;
volatile LONG g_styleGateCount = 0;
volatile LONG g_styleRawCount = 0;
volatile LONG g_styleSelectCount[2]{};
volatile LONG g_lastStyleIndex = -1;
volatile LONG g_lastStyleHash = 0;
char g_lastStyle[64]{};
std::string g_logPath;

extern "C" void __cdecl capture_vehicle_context(uint32_t input, uint32_t self, uint32_t carInfo, uint32_t ebp);
extern "C" void __cdecl capture_style_candidate(const char* text, uint32_t carInfo);
extern "C" void __cdecl capture_style_lookup(uint32_t result);
extern "C" void __cdecl capture_style_resolver_entry(uint32_t carObject);
extern "C" void __cdecl capture_style_gate(uint32_t flag, uint32_t carObject);
extern "C" void __cdecl capture_style_select(uint32_t originalEsp, uint32_t ecx, uint32_t edx);
extern "C" __attribute__((naked)) void vehicle_probe_hook();
extern "C" __attribute__((naked)) void dbmodel_lookup_probe_hook();
extern "C" void __cdecl capture_dbmodel_lookup(uint32_t result, uint32_t key,
    uint32_t arg2, uint32_t arg3, uint32_t arg4, uint32_t arg5);
extern "C" __attribute__((naked)) void dbmodel_vehicle_lookup_probe_hook();
extern "C" void __cdecl capture_dbmodel_vehicle_lookup(uint32_t result, uint32_t caller,
    uint32_t manager, uint32_t key, uint32_t arg2, uint32_t arg3, uint32_t arg4, uint32_t arg5,
    uint32_t carIndex, uint32_t partGroup);
extern "C" __attribute__((naked)) void part_group_request_probe_hook();
extern "C" void __cdecl capture_part_group_request(uint32_t result, uint32_t caller,
    uint32_t carIndex, uint32_t arg1, uint32_t arg2);
extern "C" __attribute__((naked)) void ride_parts_build_probe_hook();
extern "C" void __cdecl capture_ride_parts_build(uint32_t param, uint32_t caller);
extern "C" __attribute__((naked)) void texture_lookup_probe_hook();
extern "C" void __cdecl capture_texture_lookup(uint32_t result, uint32_t caller,
    uint32_t hash, uint32_t arg2, uint32_t arg3);
extern "C" __attribute__((naked)) void style_format_probe_hook();
extern "C" __attribute__((naked)) void style_lookup_probe_hook();
extern "C" __attribute__((naked)) void style_resolver_entry_probe_hook();
extern "C" __attribute__((naked)) void style_gate_probe_hook();
extern "C" __attribute__((naked)) void style_select_probe_hook();

void log_line(const char* fmt, ...) {
    while (InterlockedCompareExchange(&g_logLock, 1, 0) != 0) Sleep(0);
    if (g_logPath.empty()) {
        char profile[MAX_PATH]{};
        DWORD n = GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH);
        if (!n || n >= MAX_PATH) { InterlockedExchange(&g_logLock, 0); return; }
        const std::string root = std::string(profile) + "\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype";
        CreateDirectoryA((std::string(profile) + "\\Documents\\Codex").c_str(), nullptr);
        CreateDirectoryA((std::string(profile) + "\\Documents\\Codex\\_nfs_research").c_str(), nullptr);
        CreateDirectoryA(root.c_str(), nullptr);
        const std::string logs = root + "\\logs";
        CreateDirectoryA(logs.c_str(), nullptr);
        g_logPath = logs + "\\AddonPrototype.log";
    }
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char body[1200]{};
    va_list args;
    va_start(args, fmt);
    vsnprintf(body, sizeof(body), fmt, args);
    va_end(args);
    char line[1500]{};
    snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u.%03u  %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    HANDLE h = CreateFileA(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
        CloseHandle(h);
    }
    InterlockedExchange(&g_logLock, 0);
}

bool hash_file(const char* path, char out[65]) {
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    HANDLE file = INVALID_HANDLE_VALUE;
    bool ok = false;
    if (!CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) goto done;
    if (!CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) goto done;
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) goto done;
    {
        BYTE buffer[65536];
        DWORD got = 0;
        while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got) {
            if (!CryptHashData(hash, buffer, got, 0)) goto done;
        }
        BYTE digest[32];
        DWORD size = sizeof(digest);
        if (!CryptGetHashParam(hash, HP_HASHVAL, digest, &size, 0) || size != sizeof(digest)) goto done;
        for (DWORD i = 0; i < size; ++i) snprintf(out + i * 2, 3, "%02X", digest[i]);
        out[64] = 0;
    }
    ok = true;
done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    return ok;
}

bool verify_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH) || lstrcmpiA(path, kExpectedExePath) != 0) {
        log_line("REFUSED: unexpected executable path.");
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &attr)) return false;
    const uint64_t size = (static_cast<uint64_t>(attr.nFileSizeHigh) << 32) | attr.nFileSizeLow;
    char sha[65]{};
    if (size != kExpectedExeSize || !hash_file(path, sha) || lstrcmpiA(sha, kExpectedSha256) != 0) {
        log_line("REFUSED: Speed.exe size/hash mismatch.");
        return false;
    }
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    if (reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) != kImageBase ||
        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(kImageBase), &dos, sizeof(dos), nullptr) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE ||
        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(kImageBase + dos.e_lfanew), &nt, sizeof(nt), nullptr) ||
        nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.AddressOfEntryPoint != kExpectedEntryRva) {
        log_line("REFUSED: PE base or entry point mismatch.");
        return false;
    }
    return true;
}

bool read_mem(uintptr_t address, void* data, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), data, size, &got) && got == size;
}

Patch bytes_patch(uintptr_t address, std::initializer_list<uint8_t> expected,
                  std::initializer_list<uint8_t> replacement) {
    return Patch{address, std::vector<uint8_t>(expected), std::vector<uint8_t>(replacement)};
}

Patch imm32_patch(uintptr_t address, std::initializer_list<uint8_t> expected,
                  size_t offset, uint32_t value) {
    Patch p{address, std::vector<uint8_t>(expected), std::vector<uint8_t>(expected)};
    if (offset + 4 <= p.replacement.size()) memcpy(p.replacement.data() + offset, &value, 4);
    return p;
}

Patch rel_jmp_patch(uintptr_t address, std::initializer_list<uint8_t> expected,
                    uintptr_t destination) {
    Patch p{address, std::vector<uint8_t>(expected), std::vector<uint8_t>(expected.size(), 0x90)};
    if (p.expected.size() < 5) return p;
    p.replacement[0] = 0xE9;
    const int32_t rel = static_cast<int32_t>(destination - (address + 5));
    memcpy(p.replacement.data() + 1, &rel, sizeof(rel));
    return p;
}

Patch rel_call_patch(uintptr_t address, std::initializer_list<uint8_t> expected,
                     uintptr_t destination) {
    Patch p{address, std::vector<uint8_t>(expected), std::vector<uint8_t>(expected)};
    if (p.expected.size() != 5) return p;
    p.replacement[0] = 0xE8;
    const int32_t rel = static_cast<int32_t>(destination - (address + 5));
    memcpy(p.replacement.data() + 1, &rel, sizeof(rel));
    return p;
}

bool apply_batch(const std::vector<Patch>& patches) {
    for (const Patch& p : patches) {
        std::vector<uint8_t> current(p.expected.size());
        if (p.expected.size() != p.replacement.size() || !read_mem(p.address, current.data(), current.size()) || current != p.expected) {
            log_line("REFUSED: code signature mismatch at 0x%08lX.", static_cast<unsigned long>(p.address));
            return false;
        }
    }
    size_t applied = 0;
    for (const Patch& p : patches) {
        DWORD oldProtect = 0;
        if (!VirtualProtect(reinterpret_cast<void*>(p.address), p.replacement.size(), PAGE_EXECUTE_READWRITE, &oldProtect)) break;
        memcpy(reinterpret_cast<void*>(p.address), p.replacement.data(), p.replacement.size());
        FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(p.address), p.replacement.size());
        DWORD ignored = 0;
        VirtualProtect(reinterpret_cast<void*>(p.address), p.replacement.size(), oldProtect, &ignored);
        ++applied;
    }
    if (applied == patches.size()) return true;
    while (applied) {
        --applied;
        const Patch& p = patches[applied];
        DWORD oldProtect = 0;
        if (VirtualProtect(reinterpret_cast<void*>(p.address), p.expected.size(), PAGE_EXECUTE_READWRITE, &oldProtect)) {
            memcpy(reinterpret_cast<void*>(p.address), p.expected.data(), p.expected.size());
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(p.address), p.expected.size());
            DWORD ignored = 0;
            VirtualProtect(reinterpret_cast<void*>(p.address), p.expected.size(), oldProtect, &ignored);
        }
    }
    log_line("REFUSED: patch write failed; rolled back applied code changes.");
    return false;
}

bool install_style_probes_early() {
    if (!verify_exe()) return false;
    std::vector<Patch> p;
    p.push_back(rel_jmp_patch(kStyleResolverEntry,
        {0x81,0xEC,0xA8,0x00,0x00,0x00},
        reinterpret_cast<uintptr_t>(&style_resolver_entry_probe_hook)));
    p.push_back(rel_jmp_patch(kStyleGateSite,
        {0x8B,0x44,0x24,0x14,0x85,0xC0},
        reinterpret_cast<uintptr_t>(&style_gate_probe_hook)));
    p.push_back(rel_jmp_patch(kStyleSelectSite,
        {0x8B,0x54,0x94,0x54,0x85},
        reinterpret_cast<uintptr_t>(&style_select_probe_hook)));
    if (!apply_batch(p)) return false;
    log_line("STYLE_PROBES: resolver/gate/select probes active; unsafe CALL-site wrappers are disabled.",
        static_cast<unsigned long>(kStyleFormatCall), static_cast<unsigned long>(kStyleLookupCall),
        static_cast<unsigned long>(kStyleResolverEntry), static_cast<unsigned long>(kStyleGateSite));
    log_line("STYLE_SELECT_PROBE: records the ten resolved style pointers at 0x%08lX without changing the selected pointer.",
        static_cast<unsigned long>(kStyleSelectSite));
    return true;
}

uint32_t call_game_hash(const char* format, const char* name) {
    return reinterpret_cast<HashFn>(kGameHash)(format, name);
}

void build_game_row(uint8_t* output, uint32_t key, uint32_t carIndex) {
    uintptr_t builder = kBuildCarRow;
    __asm__ __volatile__(
        "push %%ebx\n\t"
        "movl %0, %%ebx\n\t"
        "movl %1, %%eax\n\t"
        "movl %2, %%ecx\n\t"
        "call *%3\n\t"
        "pop %%ebx\n\t"
        :
        : "m" (output), "m" (key), "m" (carIndex), "m" (builder)
        : "eax", "ecx", "edx", "memory", "cc");
}

void install_coopers_sidecar() {
    if (InterlockedCompareExchange(&g_installState, 1, 0) != 0) return;
    log_line("FE CarStore constructor returned; preparing one COOPERS sidecar row.");
    if (!verify_exe()) { InterlockedExchange(&g_installState, -1); return; }

    uint32_t carBase = 0;
    if (!read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) || !carBase) {
        log_line("REFUSED: CarTypeInfo base unavailable."); InterlockedExchange(&g_installState, -1); return;
    }
    uint8_t car[0xD0 + 4]{};
    const uintptr_t coopers = static_cast<uintptr_t>(carBase) + kCoopersIndex * kCarInfoStride;
    if (!read_mem(coopers, car, sizeof(car)) || memcmp(car, "COOPERS", 7) != 0 ||
        *reinterpret_cast<uint32_t*>(car + 0xD0) != kExpectedCoopersHash) {
        log_line("REFUSED: CarTypeInfo[35] is not the expected COOPERS record."); InterlockedExchange(&g_installState, -1); return;
    }

    g_rows = static_cast<uint8_t*>(VirtualAlloc(nullptr, kExtendedRows * kCarStoreStride,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_rows) { log_line("REFUSED: sidecar allocation failed."); InterlockedExchange(&g_installState, -1); return; }
    if (!read_mem(kOriginalCarStore, g_rows, kOriginalRows * kCarStoreStride)) {
        log_line("REFUSED: could not copy the original 20 CarStore rows."); InterlockedExchange(&g_installState, -1); return;
    }
    memset(g_rows + kOriginalRows * kCarStoreStride, 0, kCarStoreStride);
    const char* name = reinterpret_cast<const char*>(coopers);
    g_coopersKey = call_game_hash("CUSTOMIZABLE_%s", name);
    if (!g_coopersKey) { log_line("REFUSED: game returned an empty COOPERS FE key."); InterlockedExchange(&g_installState, -1); return; }
    build_game_row(g_rows + kOriginalRows * kCarStoreStride, g_coopersKey, kCoopersIndex);
    uint32_t builtModelHash = 0, builtKey = 0;
    memcpy(&builtModelHash, g_rows + kOriginalRows * kCarStoreStride + 8, 4);
    memcpy(&builtKey, g_rows + kOriginalRows * kCarStoreStride + 0x344, 4);
    if (builtModelHash != kExpectedCoopersHash || builtKey != g_coopersKey) {
        log_line("REFUSED: native row builder produced unexpected fields (model=0x%08X key=0x%08X expectedKey=0x%08X).",
            builtModelHash, builtKey, g_coopersKey);
        InterlockedExchange(&g_installState, -1); return;
    }
    g_count = kExtendedRows;
    const uint32_t rows = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_rows));
    const uint32_t end = rows + kExtendedRows * kCarStoreStride;
    const uint32_t countPtr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_count));
    const uint32_t keyPtr = rows + 0x344;

    std::vector<Patch> p;
    // Quick Race and Customize Ride list builders: redirect the array/count/bounds.
    p.push_back(imm32_patch(0x004BC176, {0xA1,0x00,0xEE,0x75,0x00}, 1, countPtr));
    p.push_back(imm32_patch(0x004BC18D, {0xC7,0x45,0xF8,0x60,0xAC,0x75,0x00}, 3, rows));
    p.push_back(imm32_patch(0x004BC197, {0x3D,0x60,0xAC,0x75,0x00}, 1, rows));
    p.push_back(imm32_patch(0x004BC19E, {0x3D,0x00,0xEE,0x75,0x00}, 1, end));
    p.push_back(imm32_patch(0x004BC2C5, {0x8B,0x0D,0x00,0xEE,0x75,0x00}, 2, countPtr));
    p.push_back(imm32_patch(0x004C66D3, {0xA1,0x00,0xEE,0x75,0x00}, 1, countPtr));
    p.push_back(imm32_patch(0x004C66F2, {0xBB,0x60,0xAC,0x75,0x00}, 1, rows));
    p.push_back(imm32_patch(0x004C6700, {0x81,0xFB,0x60,0xAC,0x75,0x00}, 2, rows));
    p.push_back(imm32_patch(0x004C6708, {0x81,0xFB,0x00,0xEE,0x75,0x00}, 2, end));
    p.push_back(imm32_patch(0x004C6841, {0x8B,0x0D,0x00,0xEE,0x75,0x00}, 2, countPtr));
    // All verified car-hash lookups on these paths scan 45 records, allowing index 35.
    p.push_back(bytes_patch(0x004BC1CB,{0x83,0xF8,0x23},{0x83,0xF8,0x2D}));
    p.push_back(bytes_patch(0x004BC3FB,{0x83,0xF8,0x23},{0x83,0xF8,0x2D}));
    p.push_back(bytes_patch(0x004BC51B,{0x83,0xF8,0x23},{0x83,0xF8,0x2D}));
    p.push_back(bytes_patch(0x004C673B,{0x83,0xF8,0x23},{0x83,0xF8,0x2D}));
    p.push_back(bytes_patch(0x004AC5DF,{0x83,0xF8,0x23},{0x83,0xF8,0x2D}));
    // Shared FE key -> CarTypeInfo resolver used by other picker callbacks.
    p.push_back(bytes_patch(0x004ACCFD,{0x83,0xF8,0x23},{0x83,0xF8,0x2D}));
    // Generic key resolver reads the sidecar so selecting COOPERS resolves to its FE row.
    p.push_back(imm32_patch(0x004AC0B0,{0x8B,0x8E,0xD8,0x61,0x00,0x00},2,countPtr));
    p.back().replacement[1]=0x0D; // mov ecx,[absolute count]
    p.push_back(imm32_patch(0x004AC0BC,{0x8D,0x96,0x7C,0x23,0x00,0x00},1,keyPtr));
    p.back().replacement[0]=0xBA; p.back().replacement[5]=0x90; // mov edx,keys; nop
    p.push_back(imm32_patch(0x004AC0DA,{0x8D,0x84,0x30,0x38,0x20,0x00,0x00},2,rows));
    p.back().replacement[1]=0x80; p.back().replacement[6]=0x90; // lea eax,[eax+rows]; nop
    p.push_back(imm32_patch(0x004AC0FE,{0x8D,0x8E,0x7C,0x23,0x00,0x00},1,keyPtr));
    p.back().replacement[0]=0xB9; p.back().replacement[5]=0x90; // mov ecx,keys; nop
    p.push_back(bytes_patch(0x004AC10F,{0x83,0xF8,0x14},{0x83,0xF8,0x15}));

    // Core vehicle/model initialization still used the stock exclusive limit 35 (0x23).
    // These signatures were read from this exact Speed.exe 1.4 and checked against the
    // Unlimiter function map. Widen only these 16 verified bounds to the 45 CarTypeInfos
    // present in GlobalB; every patch is signature-gated by apply_batch.
    p.push_back(bytes_patch(0x0057C8F1,{0x83,0xFE,0x23},{0x83,0xFE,0x2D})); // LoaderCarInfo
    p.push_back(bytes_patch(0x0057CED2,{0x83,0xF9,0x23},{0x83,0xF9,0x2D})); // model helper
    p.push_back(bytes_patch(0x0057CF8B,{0x83,0xF8,0x23},{0x83,0xF8,0x2D})); // GetCarTypeInfo
    p.push_back(bytes_patch(0x0057CFA0,{0x83,0x7A,0x08,0x23},{0x83,0x7A,0x08,0x2D})); // GetCarTypeInfo scan start
    p.push_back(bytes_patch(0x0057CFED,{0x83,0x7A,0x08,0x23},{0x83,0x7A,0x08,0x2D})); // GetCarTypeInfo scan loop
    p.push_back(bytes_patch(0x0057D4BC,{0x83,0xFE,0x23},{0x83,0xFE,0x2D})); // RideInfo::SetStockParts
    p.push_back(bytes_patch(0x0057D528,{0x83,0xFE,0x23},{0x83,0xFE,0x2D}));
    p.push_back(bytes_patch(0x0057D598,{0x83,0xFE,0x23},{0x83,0xFE,0x2D}));
    p.push_back(bytes_patch(0x0057D608,{0x83,0xFE,0x23},{0x83,0xFE,0x2D}));
    p.push_back(bytes_patch(0x0057D678,{0x83,0xFE,0x23},{0x83,0xFE,0x2D}));
    p.push_back(bytes_patch(0x0057D6E8,{0x83,0xFE,0x23},{0x83,0xFE,0x2D}));
    p.push_back(bytes_patch(0x0057D745,{0x83,0xF9,0x23},{0x83,0xF9,0x2D}));
    p.push_back(bytes_patch(0x0057EDAB,{0x83,0xFD,0x23},{0x83,0xFD,0x2D})); // UpdatePartsEnabled
    p.push_back(bytes_patch(0x0057EE15,{0x83,0xFD,0x23},{0x83,0xFD,0x2D}));
    p.push_back(bytes_patch(0x0057EE83,{0x83,0xFD,0x23},{0x83,0xFD,0x2D}));
    p.push_back(bytes_patch(0x0057EEF2,{0x83,0xFD,0x23},{0x83,0xFD,0x2D}));

    // GetModelParts treats index 0x23 as the stock end sentinel and skips
    // hashing CarTypeInfo[index]+0x20 in two branches. Add-on index 35 is now
    // valid; move both sentinel comparisons to the new count (45 / 0x2D).
    p.push_back(bytes_patch(0x0050463E,{0x83,0xFF,0x23},{0x83,0xFF,0x2D}));
    p.push_back(bytes_patch(0x0050467C,{0x83,0xFF,0x23},{0x83,0xFF,0x2D}));

    // Focused null guard and diagnostic at a verified optional-list traversal.
    // When the nested list owner is absent, follow the native empty-list branch.
    p.push_back(rel_jmp_patch(kVehicleProbeSite,
        {0x8B,0x89,0x90,0x04,0x00,0x00},
        reinterpret_cast<uintptr_t>(&vehicle_probe_hook)));
    // Observe the DBModelParts lookup immediately after the car hash has been
    // selected. The wrapper calls the original routine unchanged and only logs
    // the result for COOPERS/NEON records.
    p.push_back(rel_call_patch(kDbModelPartLookupCall,
        {0xE8,0xFF,0xFE,0xFF,0xFF},
        reinterpret_cast<uintptr_t>(&dbmodel_lookup_probe_hook)));
    // Trace both resolver calls used by GetModelParts (0x504630): first to find
    // the per-car DBModelParts collection, then to resolve an individual part.
    // The replacement wrapper calls 0x57CE10 with identical arguments, records
    // its result and returns that result without changing the caller's stack.
    p.push_back(rel_call_patch(kDbModelPartsRootLookupCall,
        {0xE8,0xA6,0x87,0x07,0x00},
        reinterpret_cast<uintptr_t>(&dbmodel_vehicle_lookup_probe_hook)));
    p.push_back(rel_call_patch(kDbModelPartsNestedLookupCall,
        {0xE8,0x4D,0x87,0x07,0x00},
        reinterpret_cast<uintptr_t>(&dbmodel_vehicle_lookup_probe_hook)));
    // Observe per-category requests from GetModelParts. This captures the
    // caller's car index/category and the returned DBModelParts row without
    // changing the result or the caller's stack cleanup.
    p.push_back(rel_call_patch(kPartGroupRequestCall,
        {0xE8,0x9A,0x73,0xF8,0xFF},
        reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    // GetModelParts has several direct callers. Hook every verified CALL so
    // the trace includes stock-parts construction, paint/style paths and the
    // direct BRAKES/DECAL paths, instead of one early generic caller only.
    p.push_back(rel_call_patch(kPartGroupRequestCall2,{0xE8,0xDA,0x21,0x0E,0x00},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall3,{0xE8,0x05,0xFF,0xFF,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall4,{0xE8,0xCC,0xFE,0xFF,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall5,{0xE8,0x15,0xFE,0xFF,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall6,{0xE8,0xAA,0x7F,0xFF,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall7,{0xE8,0x63,0x7F,0xFF,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall8,{0xE8,0xBF,0x0C,0xFF,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall9,{0xE8,0x61,0x6D,0xF8,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));
    p.push_back(rel_call_patch(kPartGroupRequestCall10,{0xE8,0x33,0x6D,0xF8,0xFF},reinterpret_cast<uintptr_t>(&part_group_request_probe_hook)));

    // Trace every direct call into FUN_0057D340, the routine that builds the
    // 120 RideInfo part-category slots by calling FUN_0057D280. The wrapper
    // calls the native builder with the original stack argument/registers,
    // then records the actual CarTypeInfo index and resulting slot bitmap.
    p.push_back(rel_call_patch(kRidePartsBuildCall1,{0xE8,0x26,0x05,0x14,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall2,{0xE8,0xEF,0x06,0x0D,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall3,{0xE8,0x38,0x97,0x0C,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall4,{0xE8,0x7F,0x96,0x0C,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall5,{0xE8,0xAA,0x08,0x0C,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall6,{0xE8,0xB9,0x00,0x0C,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall7,{0xE8,0x84,0xA5,0x0B,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));
    p.push_back(rel_call_patch(kRidePartsBuildCall8,{0xE8,0xAC,0x90,0x0B,0x00},reinterpret_cast<uintptr_t>(&ride_parts_build_probe_hook)));

    // These six GetTextureInfo callers are in the car-rendering region. The
    // wrapper preserves the three cdecl arguments and result, logging only
    // requested hash, caller, flags and returned texture pointer.
    p.push_back(rel_call_patch(kTextureProbeCall1,{0xE8,0xEE,0xBD,0xFD,0xFF},reinterpret_cast<uintptr_t>(&texture_lookup_probe_hook)));
    p.push_back(rel_call_patch(kTextureProbeCall2,{0xE8,0x13,0xB9,0xFD,0xFF},reinterpret_cast<uintptr_t>(&texture_lookup_probe_hook)));
    p.push_back(rel_call_patch(kTextureProbeCall3,{0xE8,0xFC,0xB8,0xFD,0xFF},reinterpret_cast<uintptr_t>(&texture_lookup_probe_hook)));
    p.push_back(rel_call_patch(kTextureProbeCall4,{0xE8,0x54,0xB5,0xFD,0xFF},reinterpret_cast<uintptr_t>(&texture_lookup_probe_hook)));
    p.push_back(rel_call_patch(kTextureProbeCall5,{0xE8,0x06,0xB5,0xFD,0xFF},reinterpret_cast<uintptr_t>(&texture_lookup_probe_hook)));
    p.push_back(rel_call_patch(kTextureProbeCall6,{0xE8,0x3C,0xB1,0xFD,0xFF},reinterpret_cast<uintptr_t>(&texture_lookup_probe_hook)));

    if (!apply_batch(p)) { InterlockedExchange(&g_installState, -1); return; }
    log_line("MODEL_BOUNDS: 16 signature-verified loader/GetCarTypeInfo/RideInfo limits now scan CarTypeInfo[0..44]; native null-part branch retained, previous-car fallback is OFF.");
    log_line("GET_MODELPARTS_SENTINEL: patched 0x0050463E and 0x0050467C from index 35 to count 45, allowing CarTypeInfo[35..44] to hash their model names.");
    log_line("ACTIVE: sidecar=%p rows=%u countPtr=%p COOPERS CarTypeInfo[%u] modelHash=0x%08X key=0x%08X. Quick Race/Customize Ride list and FE-key lookup redirected.",
        g_rows, g_count, &g_count, kCoopersIndex, builtModelHash, g_coopersKey);
    log_line("PART_REQUEST_PROBE: 10 signature-verified direct GetModelParts callers are wrapped; original calls and arguments are preserved.");
    log_line("RIDE_PARTS_BUILD_PROBE: 8 signature-verified FUN_0057D340 callers are wrapped; original builder call/registers are preserved.");
    log_line("TEXTURE_LOOKUP_PROBE: 6 car-render GetTextureInfo callers are wrapped; requested hash and returned texture pointer are logged.");
    InterlockedExchange(&g_installState, 2);
}

extern "C" void __cdecl capture_vehicle_context(uint32_t input, uint32_t self, uint32_t carInfo, uint32_t ebp) {
    static volatile LONG loggedCoopers = 0;
    static volatile LONG loggedNeon = 0;
    uint32_t carBase = 0;
    if (!read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) ||
        carInfo < carBase || ((carInfo - carBase) % kCarInfoStride) != 0) return;
    const uint32_t index = (carInfo - carBase) / kCarInfoStride;
    if (index < 45) InterlockedExchange(&g_activeTextureCarIndex, static_cast<LONG>(index));
    if (index != kCoopersIndex && index != 3) return;

    volatile LONG* perCarCounter = index == kCoopersIndex ? &loggedCoopers : &loggedNeon;
    const LONG recordNumber = InterlockedIncrement(perCarCounter);
    if (recordNumber > 16) return;

    uint32_t inputIndex = 0, nested = 0, nested14 = 0, nested18 = 0, nested1c = 0;
    uint32_t selfCarInfo = 0, returnAddress = 0;
    uint32_t in00 = 0, in04 = 0, in08 = 0, in0c = 0, in10 = 0, in20 = 0;
    uint32_t in488 = 0, in48c = 0, in494 = 0, in498 = 0, in49c = 0;
    if (input >= 0x10000) {
        const uintptr_t p = static_cast<uintptr_t>(input);
        read_mem(p + 0x00, &in00, sizeof(in00)); inputIndex = in00;
        read_mem(p + 0x04, &in04, sizeof(in04));
        read_mem(p + 0x08, &in08, sizeof(in08));
        read_mem(p + 0x0C, &in0c, sizeof(in0c));
        read_mem(p + 0x10, &in10, sizeof(in10));
        read_mem(p + 0x20, &in20, sizeof(in20));
        read_mem(p + 0x488, &in488, sizeof(in488));
        read_mem(p + 0x48C, &in48c, sizeof(in48c));
        read_mem(p + 0x490, &nested, sizeof(nested));
        read_mem(p + 0x494, &in494, sizeof(in494));
        read_mem(p + 0x498, &in498, sizeof(in498));
        read_mem(p + 0x49C, &in49c, sizeof(in49c));
        if (nested >= 0x10000) {
            read_mem(static_cast<uintptr_t>(nested) + 0x14, &nested14, sizeof(nested14));
            read_mem(static_cast<uintptr_t>(nested) + 0x18, &nested18, sizeof(nested18));
            read_mem(static_cast<uintptr_t>(nested) + 0x1C, &nested1c, sizeof(nested1c));
        }
    }
    if (self >= 0x10000) read_mem(static_cast<uintptr_t>(self) + 8, &selfCarInfo, sizeof(selfCarInfo));
    if (ebp >= 0x10000) read_mem(static_cast<uintptr_t>(ebp) + 4, &returnAddress, sizeof(returnAddress));
    log_line("VEHICLE_PROBE[%s:%ld]: input=%08X index=%u fields=%08X/%08X/%08X/%08X/%08X/%08X input+488..49C=%08X/%08X/%08X/%08X/%08X/%08X nested=%08X nested+14/+18/+1C=%08X/%08X/%08X self=%08X selfCarInfo=%08X carInfo=%08X return=%08X",
        index == kCoopersIndex ? "COOPERS" : "NEON", recordNumber, input, inputIndex,
        in00, in04, in08, in0c, in10, in20, in488, in48c, nested, in494, in498, in49c,
        nested, nested14, nested18, nested1c, self, selfCarInfo, carInfo, returnAddress);

    // Logger 2: dump the per-category DBModelParts pointers written at +0x44C.
    // Each non-null entry includes the row key/type fields, so a shared BRAKES
    // fallback can be distinguished from MINI's own body/wheel rows.
    if (input >= 0x10000 && recordNumber <= 4) {
        uint32_t nonzero = 0;
        const uintptr_t slots = static_cast<uintptr_t>(input) + 0x44C;
        for (uint32_t group = 0; group < 0x78; ++group) {
            uint32_t row = 0;
            if (!read_mem(slots + group * 4, &row, sizeof(row)) || row < 0x10000 || row >= 0x80000000) continue;
            ++nonzero;
            uint32_t rowKey = 0, lodHash = 0, flags = 0;
            uint8_t type = 0, variant = 0;
            read_mem(static_cast<uintptr_t>(row) + 4, &rowKey, sizeof(rowKey));
            read_mem(static_cast<uintptr_t>(row) + 8, &lodHash, sizeof(lodHash));
            read_mem(static_cast<uintptr_t>(row) + 0x0C, &flags, sizeof(flags));
            read_mem(static_cast<uintptr_t>(row) + 0x10, &type, sizeof(type));
            read_mem(static_cast<uintptr_t>(row) + 0x11, &variant, sizeof(variant));
            log_line("PART_SLOT_ENTRY[%s:%ld]: input=%08X group=%02X row=%08X key=%08X lod=%08X flags=%08X type=%02X variant=%02X",
                index == kCoopersIndex ? "COOPERS" : "NEON", recordNumber, input, group, row, rowKey, lodHash, flags, type, variant);
        }
        log_line("PART_SLOT_SCAN[%s:%ld]: input=%08X categories=120 nonNull=%u",
            index == kCoopersIndex ? "COOPERS" : "NEON", recordNumber, input, nonzero);
    }
}

extern "C" void __cdecl capture_part_group_request(uint32_t result, uint32_t caller,
    uint32_t carIndex, uint32_t arg1, uint32_t arg2) {
    static volatile LONG requests = 0;
    const LONG n = InterlockedIncrement(&requests);
    if (n > 2400) return;
    uint32_t rowKey = 0, lodHash = 0, flags = 0;
    uint32_t carBase = 0;
    char rawName[32]{};
    char safeName[33]{};
    if (read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) && carBase >= 0x10000 && carIndex < 45) {
        read_mem(static_cast<uintptr_t>(carBase) + carIndex * kCarInfoStride + 0x20, rawName, sizeof(rawName));
        for (size_t i = 0; i < sizeof(rawName); ++i) {
            const unsigned char ch = static_cast<unsigned char>(rawName[i]);
            if (ch == 0) break;
            safeName[i] = (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '.';
        }
    }
    uint8_t type = 0, variant = 0;
    const bool valid = result >= 0x10000 && result < 0x80000000;
    if (valid) {
        read_mem(static_cast<uintptr_t>(result) + 4, &rowKey, sizeof(rowKey));
        read_mem(static_cast<uintptr_t>(result) + 8, &lodHash, sizeof(lodHash));
        read_mem(static_cast<uintptr_t>(result) + 0x0C, &flags, sizeof(flags));
        read_mem(static_cast<uintptr_t>(result) + 0x10, &type, sizeof(type));
        read_mem(static_cast<uintptr_t>(result) + 0x11, &variant, sizeof(variant));
    }
    log_line("PART_REQUEST_RAW[%ld]: carIndex=%u name='%s' category=%02X arg2=%08X caller=%08X result=%08X valid=%u key=%08X lod=%08X flags=%08X type=%02X variant=%02X",
        n, carIndex, safeName, arg1, arg2, caller, result, valid ? 1u : 0u, rowKey, lodHash, flags, type, variant);
}

extern "C" void __cdecl capture_ride_parts_build(uint32_t param, uint32_t caller) {
    static volatile LONG count = 0;
    const LONG n = InterlockedIncrement(&count);
    if (n > 1200 || param < 0x10000 || param >= 0x80000000) return;
    uint32_t carIndex = 0xFFFFFFFF, carBase = 0;
    if (!read_mem(param, &carIndex, sizeof(carIndex))) return;
    if (!read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) || carBase < 0x10000) return;
    if (carIndex >= 45) {
        if (n <= 16) log_line("RIDE_PARTS_BUILD[%ld]: caller=%08X param=%08X carIndex=%08X (non-CarTypeInfo)", n, caller, param, carIndex);
        return;
    }
    char rawName[32]{}, name[33]{};
    read_mem(static_cast<uintptr_t>(carBase) + carIndex * kCarInfoStride + 0x20, rawName, sizeof(rawName));
    for (size_t i = 0; i < sizeof(rawName); ++i) {
        const unsigned char ch = static_cast<unsigned char>(rawName[i]);
        if (!ch) break;
        name[i] = (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '.';
    }
    uint32_t nonNull = 0;
    char groups[512]{};
    size_t used = 0;
    for (uint32_t group = 0; group < 0x78; ++group) {
        uint32_t row = 0;
        if (!read_mem(static_cast<uintptr_t>(param) + 0x44C + group * 4, &row, sizeof(row)) ||
            row < 0x10000 || row >= 0x80000000) continue;
        ++nonNull;
        if (used + 5 < sizeof(groups)) {
            const int wrote = snprintf(groups + used, sizeof(groups) - used, "%s%02X", used ? "," : "", group);
            if (wrote > 0) used += static_cast<size_t>(wrote);
        }
    }
    if (carIndex == kCoopersIndex || carIndex == 3 || n <= 16) {
        log_line("RIDE_PARTS_BUILD[%ld]: caller=%08X param=%08X car=%u/%s groups=%u {%s}",
            n, caller, param, carIndex, name, nonNull, groups);
    }
}

extern "C" __attribute__((naked)) void ride_parts_build_probe_hook() {
    __asm__ __volatile__(
        // Pass the original single cdecl argument and preserve every incoming
        // register by placing the target address beside (not inside) the arg.
        "pushl $0x0057D340\n\t"
        "pushl 0x08(%%esp)\n\t"
        "call *0x04(%%esp)\n\t"
        "addl $8, %%esp\n\t"
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%ebp\n\t"
        // capture_ride_parts_build(param, original callsite return address)
        "pushl 0x24(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "call _capture_ride_parts_build\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "ret\n\t"
        : : : "memory");
}

extern "C" __attribute__((naked)) void part_group_request_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%ebp\n\t"
        // 0x0057D291 called 0x00504630 with two caller-cleaned stack args;
        // EDI carries the CarTypeInfo index. Replay that exact call.
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "movl 0x00(%%ebp), %%edi\n\t"
        "movl $0x00504630, %%eax\n\t"
        "call *%%eax\n\t"
        "addl $8, %%esp\n\t"
        "movl %%eax, 0x1C(%%ebp)\n\t"
        // Capture result, callsite return, saved EDI, and both original args.
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "pushl 0x00(%%ebp)\n\t"
        "pushl 0x24(%%ebp)\n\t"
        "pushl 0x1C(%%ebp)\n\t"
        "call _capture_part_group_request\n\t"
        "addl $0x14, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "ret\n\t"
        : : : "memory");
}

extern "C" void __cdecl capture_texture_lookup(uint32_t result, uint32_t caller,
    uint32_t hash, uint32_t arg2, uint32_t arg3) {
    static volatile LONG count = 0;
    const LONG carIndex = InterlockedCompareExchange(&g_activeTextureCarIndex, -1, -1);
    if (carIndex < 0 || carIndex >= 45) return;
    const LONG n = InterlockedIncrement(&count);
    if (n > 1800) return;
    uint32_t carBase = 0;
    char rawName[32]{}, name[33]{};
    if (read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) && carBase >= 0x10000)
        read_mem(static_cast<uintptr_t>(carBase) + static_cast<uint32_t>(carIndex) * kCarInfoStride + 0x20, rawName, sizeof(rawName));
    for (size_t i = 0; i < sizeof(rawName); ++i) {
        const unsigned char ch = static_cast<unsigned char>(rawName[i]);
        if (!ch) break;
        name[i] = (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '.';
    }
    log_line("TEXTURE_LOOKUP_RAW[%ld]: car=%u/%s caller=%08X hash=%08X args=%08X/%08X result=%08X valid=%u",
        n, static_cast<unsigned>(carIndex), name, caller, hash, arg2, arg3, result,
        result >= 0x10000 && result < 0x80000000 ? 1u : 0u);
}

extern "C" __attribute__((naked)) void texture_lookup_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%ebp\n\t"
        // GetTextureInfo(hash, arg2, arg3) is cdecl in this executable.
        "pushl 0x30(%%ebp)\n\t"
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "movl $0x005461C0, %%esi\n\t"
        "call *%%esi\n\t"
        "addl $0x0C, %%esp\n\t"
        "movl %%eax, 0x1C(%%ebp)\n\t"
        // capture_texture_lookup(result, return-address, hash, arg2, arg3)
        "pushl 0x30(%%ebp)\n\t"
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "pushl 0x24(%%ebp)\n\t"
        "pushl 0x1C(%%ebp)\n\t"
        "call _capture_texture_lookup\n\t"
        "addl $0x14, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "ret\n\t"
        : : : "memory");
}

extern "C" __attribute__((naked)) void vehicle_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "pushl %%ebp\n\t"
        "pushl %%eax\n\t"
        "pushl %%esi\n\t"
        "pushl %%ecx\n\t"
        "call _capture_vehicle_context\n\t"
        "addl $16, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "movl 0x490(%%ecx), %%ecx\n\t"
        "testl %%ecx, %%ecx\n\t"
        "jz 1f\n\t"
        "jmp *%0\n\t"
        "1:\n\t"
        "leal 0x20(%%eax), %%edx\n\t"
        "movl %%edx, -0x28(%%ebp)\n\t"
        "jmp *%1\n\t"
        : : "m" (kVehicleProbeContinue), "m" (kVehicleProbeEmptyList) : "memory");
}

extern "C" void __cdecl capture_dbmodel_lookup(uint32_t result, uint32_t key,
    uint32_t arg2, uint32_t arg3, uint32_t arg4, uint32_t arg5) {
    // The call-site wrapper's argument semantics are not fully confirmed yet.
    // Keep a bounded raw trace so the requested hash/filters can be mapped
    // against DBModelParts and matched to the active car after the game exits.
    static volatile LONG lookupCount = 0;
    const LONG n = InterlockedIncrement(&lookupCount);
    if (n > 1200) return;
    uint32_t entryKey = 0, field8 = 0, fieldC = 0;
    uint8_t field10 = 0, field11 = 0;
    const bool valid = result >= 0x10000 && result < 0x80000000;
    if (valid) {
        read_mem(static_cast<uintptr_t>(result) + 4, &entryKey, sizeof(entryKey));
        read_mem(static_cast<uintptr_t>(result) + 8, &field8, sizeof(field8));
        read_mem(static_cast<uintptr_t>(result) + 0x0C, &fieldC, sizeof(fieldC));
        read_mem(static_cast<uintptr_t>(result) + 0x10, &field10, sizeof(field10));
        read_mem(static_cast<uintptr_t>(result) + 0x11, &field11, sizeof(field11));
    }
    log_line("DBMP_LOOKUP[%ld]: lookupArg1=0x%08X args2..5=%08X/%08X/%08X/%08X result=%08X valid=%u entryKey=%08X fields8/C=%08X/%08X type/flags=%02X/%02X",
        n, key, arg2, arg3, arg4, arg5, result, valid ? 1u : 0u,
        entryKey, field8, fieldC, field10, field11);
}

extern "C" __attribute__((naked)) void dbmodel_lookup_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%ebp\n\t"
        // Replay the original five arguments for FUN_0057CE10.
        "pushl 0x38(%%ebp)\n\t"
        "pushl 0x34(%%ebp)\n\t"
        "pushl 0x30(%%ebp)\n\t"
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "movl 0x1C(%%ebp), %%eax\n\t"
        "movl 0x18(%%ebp), %%ecx\n\t"
        "movl 0x14(%%ebp), %%edx\n\t"
        "movl $0x0057CE10, %%esi\n\t"
        "call *%%esi\n\t"
        "movl %%eax, 0x1C(%%ebp)\n\t"
        // Log result, requested hash, and four remaining lookup arguments.
        "pushl 0x38(%%ebp)\n\t"
        "pushl 0x34(%%ebp)\n\t"
        "pushl 0x30(%%ebp)\n\t"
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "pushl 0x1C(%%ebp)\n\t"
        "call _capture_dbmodel_lookup\n\t"
        "addl $0x18, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "ret $0x14\n\t"
        : : : "memory");
}

extern "C" void __cdecl capture_dbmodel_vehicle_lookup(uint32_t result, uint32_t caller,
    uint32_t manager, uint32_t key, uint32_t arg2, uint32_t arg3, uint32_t arg4, uint32_t arg5,
    uint32_t carIndex, uint32_t partGroup) {
    static volatile LONG rootCount = 0;
    static volatile LONG partCount = 0;
    uint32_t entryKey = 0, field8 = 0, fieldC = 0, selectedKey = 0;
    uint8_t field10 = 0, field11 = 0;
    read_mem(kFEObject, &selectedKey, sizeof(selectedKey));
    const bool valid = result >= 0x10000 && result < 0x80000000;
    if (valid) {
        read_mem(static_cast<uintptr_t>(result) + 4, &entryKey, sizeof(entryKey));
        read_mem(static_cast<uintptr_t>(result) + 8, &field8, sizeof(field8));
        read_mem(static_cast<uintptr_t>(result) + 0x0C, &fieldC, sizeof(fieldC));
        read_mem(static_cast<uintptr_t>(result) + 0x10, &field10, sizeof(field10));
        read_mem(static_cast<uintptr_t>(result) + 0x11, &field11, sizeof(field11));
    }

    char rawName[32]{};
    char safeName[33]{};
    uint32_t carBase = 0;
    const bool nameReadable = carIndex < 45 &&
        read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) && carBase >= 0x10000 &&
        read_mem(static_cast<uintptr_t>(carBase) + carIndex * kCarInfoStride + 0x20, rawName, sizeof(rawName));
    if (nameReadable) for (size_t i = 0; i < sizeof(rawName); ++i) {
        const unsigned char ch = static_cast<unsigned char>(rawName[i]);
        if (ch == 0) break;
        safeName[i] = (ch >= 0x20 && ch <= 0x7E) ? static_cast<char>(ch) : '.';
    }

    // The old owner/car-index filter depended on unverified register meanings and
    // silently dropped every row in the latest run. Keep a bounded raw trace of
    // both resolver call sites so the request fields can be identified empirically.
    const bool rootCall = caller == 0x0050466A;
    const LONG n = InterlockedIncrement(rootCall ? &rootCount : &partCount);
    if (n > (rootCall ? 600 : 2400)) return;
    log_line("DBMP_QUERY_RAW[%s:%ld]: carIndex=%u name='%s' hash=%08X group=%08X selectedKey=%08X caller=%08X manager=%08X args=%08X/%08X/%08X/%08X/%08X result=%08X valid=%u entry=%08X fields=%08X/%02X/%02X",
        rootCall ? "ROOT" : "PART", n, carIndex, safeName, key, partGroup, selectedKey, caller, manager,
        key, arg2, arg3, arg4, arg5, result, valid ? 1u : 0u, entryKey, field8, field10, field11);
}

extern "C" __attribute__((naked)) void dbmodel_vehicle_lookup_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %%esp, %%ebp\n\t"
        // Preserve the manager pointer across the original callee.
        "subl $4, %%esp\n\t"
        "movl 0x1C(%%ebp), %%eax\n\t"
        "movl %%eax, (%%esp)\n\t"
        // Replay the five stack arguments for FUN_0057CE10.
        "pushl 0x38(%%ebp)\n\t"
        "pushl 0x34(%%ebp)\n\t"
        "pushl 0x30(%%ebp)\n\t"
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "movl 0x1C(%%ebp), %%eax\n\t"
        "movl $0x0057CE10, %%esi\n\t"
        "call *%%esi\n\t"
        "movl %%eax, 0x1C(%%ebp)\n\t"
        // Pass the capture function's cdecl arguments in reverse order:
        // result, caller, manager, key, arg2..arg5, carIndex, partGroup.
        // The original caller keeps its car index in EDI and group in EBX.
        "pushl 0x10(%%ebp)\n\t"
        "pushl 0x00(%%ebp)\n\t"
        "pushl 0x38(%%ebp)\n\t"
        "pushl 0x34(%%ebp)\n\t"
        "pushl 0x30(%%ebp)\n\t"
        "pushl 0x2C(%%ebp)\n\t"
        "pushl 0x28(%%ebp)\n\t"
        "pushl -4(%%ebp)\n\t"
        "pushl 0x24(%%ebp)\n\t"
        "pushl 0x1C(%%ebp)\n\t"
        "call _capture_dbmodel_vehicle_lookup\n\t"
        "addl $0x28, %%esp\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "ret $0x14\n\t"
        : : : "memory");
}

extern "C" void __cdecl capture_style_resolver_entry(uint32_t carObject) {
    uint32_t index = 0xFFFFFFFFu;
    const bool readable = read_mem(carObject, &index, sizeof(index));
    const LONG n = InterlockedIncrement(&g_resolverEntryCount);
    if (n <= 120) log_line("STYLE_RESOLVER_ENTRY[%ld]: object=%08X index=%u readable=%u",
        n, carObject, index, readable ? 1u : 0u);
}

extern "C" void __cdecl capture_style_gate(uint32_t flag, uint32_t carObject) {
    uint32_t index = 0xFFFFFFFFu;
    const bool readable = read_mem(carObject, &index, sizeof(index));
    const LONG n = InterlockedIncrement(&g_styleGateCount);
    if (n <= 120) log_line("STYLE_GATE[%ld]: object=%08X index=%u readable=%u flag=%08X",
        n, carObject, index, readable ? 1u : 0u, flag);
}
extern "C" void __cdecl capture_style_select(uint32_t originalEsp, uint32_t ecx, uint32_t edx) {
    uint32_t owner = 0, index = 0xFFFFFFFFu, existing = 0;
    if (originalEsp < 0x10000 ||
        !read_mem(static_cast<uintptr_t>(originalEsp) + 0xBC, &owner, sizeof(owner)) || owner < 0x10000 ||
        !read_mem(owner, &index, sizeof(index)) || (index != kCoopersIndex && index != 3)) return;

    const unsigned slot = index == kCoopersIndex ? 1u : 0u;
    const LONG n = InterlockedIncrement(&g_styleSelectCount[slot]);
    if (n > 24) return;
    read_mem(static_cast<uintptr_t>(owner) + 0x490, &existing, sizeof(existing));
    uint32_t values[10]{};
    unsigned found = 0;
    for (unsigned i = 0; i < 10; ++i) {
        if (read_mem(static_cast<uintptr_t>(originalEsp) + 0x54 + i * 4, &values[i], sizeof(values[i])) && values[i]) ++found;
    }
    log_line("STYLE_SELECT[%s:%ld]: owner=%08X selectedLoop=%08X seed=%08X existing+490=%08X found=%u slots=%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X,%08X",
        index == kCoopersIndex ? "COOPERS" : "NEON", n, owner, ecx, edx, existing, found,
        values[0], values[1], values[2], values[3], values[4], values[5], values[6], values[7], values[8], values[9]);
}
extern "C" void __cdecl capture_style_candidate(const char* text, uint32_t carInfo) {
    uint32_t carBase = 0;
    const bool haveBase = read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) && carBase >= 0x10000;
    const bool aligned = haveBase && carInfo >= carBase && ((carInfo - carBase) % kCarInfoStride) == 0;
    const uint32_t index = aligned ? (carInfo - carBase) / kCarInfoStride : 0xFFFFFFFFu;
    if (aligned && index != kCoopersIndex && index != 3) {
        InterlockedExchange(&g_lastStyleIndex, -1);
        return;
    }

    char token[64]{};
    bool textReadable = text != nullptr;
    for (size_t i = 0; textReadable && i + 1 < sizeof(token); ++i) {
        if (!read_mem(reinterpret_cast<uintptr_t>(text) + i, &token[i], 1)) { textReadable = false; break; }
        if (token[i] == 0) break;
    }
    if (!textReadable || strncmp(token, "_STYLE", 6) != 0) {
        const LONG raw = InterlockedIncrement(&g_styleRawCount);
        if (raw <= 24) log_line("STYLE_CANDIDATE_RAW[%ld]: textPtr=%08X carInfo=%08X base=%08X index=%08X readable=%u token='%s'",
            raw, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(text)), carInfo, carBase, index, textReadable ? 1u : 0u, token);
        InterlockedExchange(&g_lastStyleIndex, -2);
        g_lastStyle[0] = 0;
        return;
    }

    uint32_t hash = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(token); *p; ++p)
        hash = hash * 33u + *p;
    memcpy(g_lastStyle, token, sizeof(g_lastStyle));
    g_lastStyleHash = static_cast<LONG>(hash);
    if (!aligned) {
        const LONG raw = InterlockedIncrement(&g_styleRawCount);
        if (raw <= 24) log_line("STYLE_CANDIDATE_RAW[%ld]: key='%s' hash=0x%08X carInfo=%08X base=%08X index=invalid",
            raw, token, hash, carInfo, carBase);
        InterlockedExchange(&g_lastStyleIndex, -2);
        return;
    }
    g_lastStyleIndex = static_cast<LONG>(index);
    const unsigned slot = index == kCoopersIndex ? 1u : 0u;
    const LONG n = InterlockedIncrement(&g_styleCandidateCount[slot]);
    if (n <= 80) log_line("STYLE_CANDIDATE[%s:%ld]: key='%s' hash=0x%08X carInfo=%08X",
        index == kCoopersIndex ? "COOPERS" : "NEON", n, token, hash, carInfo);
}

extern "C" void __cdecl capture_style_lookup(uint32_t result) {
    const LONG index = InterlockedCompareExchange(&g_lastStyleIndex, -1, -1);
    if (index != static_cast<LONG>(kCoopersIndex) && index != 3 && index != -2) return;
    if (index == -2) {
        const LONG n = InterlockedIncrement(&g_styleRawCount);
        if (n <= 48) log_line("STYLE_LOOKUP_RAW[%ld]: key='%s' hash=0x%08lX result=%08X",
            n, g_lastStyle, static_cast<unsigned long>(InterlockedCompareExchange(&g_lastStyleHash, 0, 0)), result);
        return;
    }
    const unsigned slot = index == static_cast<LONG>(kCoopersIndex) ? 1u : 0u;
    const LONG n = InterlockedIncrement(&g_styleLookupCount[slot]);
    if (n > 80) return;
    uint32_t type = 0, key = 0, subtype = 0;
    if (result >= 0x10000) {
        read_mem(static_cast<uintptr_t>(result) + 4, &type, sizeof(type));
        read_mem(static_cast<uintptr_t>(result) + 8, &key, sizeof(key));
        read_mem(static_cast<uintptr_t>(result) + 0x10, &subtype, sizeof(subtype));
    }
    log_line("STYLE_LOOKUP[%s:%ld]: key='%s' hash=0x%08lX result=%08X type=%08X recordKey=%08X subtype=%08X",
        index == static_cast<LONG>(kCoopersIndex) ? "COOPERS" : "NEON", n, g_lastStyle,
        static_cast<unsigned long>(InterlockedCompareExchange(&g_lastStyleHash, 0, 0)),
        result, type, key, subtype);
}

extern "C" __attribute__((naked)) void style_format_probe_hook() {
    __asm__ __volatile__(
        "movl $0x00565DA0, %%eax\n\t"
        "call *%%eax\n\t"
        "pushal\n\t"
        "movl 0x4C(%%esp), %%edx\n\t"
        "leal 0xAC(%%esp), %%eax\n\t"
        "pushl %%edx\n\t"
        "pushl %%eax\n\t"
        "call _capture_style_candidate\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "ret\n\t"
        : : : "memory");
}

extern "C" __attribute__((naked)) void style_resolver_entry_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl 0x28(%%esp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _capture_style_resolver_entry\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "subl $0xA8, %%esp\n\t"
        "jmp *%0\n\t"
        : : "m" (kStyleResolverContinue) : "memory");
}

extern "C" __attribute__((naked)) void style_gate_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl 0xE0(%%esp), %%eax\n\t"
        "movl 0x38(%%esp), %%edx\n\t"
        "pushl %%eax\n\t"
        "pushl %%edx\n\t"
        "call _capture_style_gate\n\t"
        "addl $8, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "movl 0x14(%%esp), %%eax\n\t"
        "testl %%eax, %%eax\n\t"
        "jmp *%0\n\t"
        : : "m" (kStyleGateContinue) : "memory");
}
extern "C" __attribute__((naked)) void style_select_probe_hook() {
    __asm__ __volatile__(
        "pushfl\n\t"
        "pushal\n\t"
        "leal 0x24(%%esp), %%eax\n\t"
        "movl 0x18(%%esp), %%ecx\n\t"
        "movl 0x14(%%esp), %%edx\n\t"
        "pushl %%edx\n\t"
        "pushl %%ecx\n\t"
        "pushl %%eax\n\t"
        "call _capture_style_select\n\t"
        "addl $12, %%esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "movl 0x54(%%esp,%%edx,4), %%edx\n\t"
        "testl %%edx, %%edx\n\t"
        "jz 1f\n\t"
        "jmp *%0\n\t"
        "1:\n\t"
        "jmp *%1\n\t"
        : : "m" (kStyleSelectContinue), "m" (kStyleSelectEmpty) : "memory");
}
extern "C" __attribute__((naked)) void style_lookup_probe_hook() {
    __asm__ __volatile__(
        "movl $0x0053E400, %%eax\n\t"
        "call *%%eax\n\t"
        "pushal\n\t"
        "movl 0x1C(%%esp), %%eax\n\t"
        "pushl %%eax\n\t"
        "call _capture_style_lookup\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "ret\n\t"
        : : : "memory");
}

extern "C" void __cdecl car_store_init_hook(void* self, void* carTypeInfo) {
    reinterpret_cast<InitFn>(kOriginalInit)(self, carTypeInfo);
    InterlockedExchange(&g_lastSelf, static_cast<LONG>(reinterpret_cast<uintptr_t>(self)));
    InterlockedExchange(&g_lastCarType, static_cast<LONG>(reinterpret_cast<uintptr_t>(carTypeInfo)));
    InterlockedIncrement(&g_initCalls);
    if (self != reinterpret_cast<void*>(kFEObject) || InterlockedCompareExchange(&g_initSeen, 1, 0) != 0) return;
    install_coopers_sidecar();
}

bool target_catalog_ready() {
    uint32_t carBase = 0, reportedSize = 0, storeCount = 0, firstHash = 0;
    if (!read_mem(kCarInfoGlobal, &carBase, sizeof(carBase)) || carBase < 0x10000 ||
        !read_mem(static_cast<uintptr_t>(carBase) - 0x0C, &reportedSize, sizeof(reportedSize)) ||
        !read_mem(kOriginalCarStoreCount, &storeCount, sizeof(storeCount)) ||
        !read_mem(kOriginalCarStore + 0x08, &firstHash, sizeof(firstHash))) return false;
    if (reportedSize < 8 + 36 * kCarInfoStride || storeCount != kOriginalRows || firstHash == 0) return false;
    uint8_t car[0xD4]{};
    if (!read_mem(static_cast<uintptr_t>(carBase) + kCoopersIndex * kCarInfoStride, car, sizeof(car))) return false;
    return memcmp(car, "COOPERS", 7) == 0 &&
        *reinterpret_cast<uint32_t*>(car + 0xD0) == kExpectedCoopersHash;
}

bool install_init_call() {
    uint8_t original[5]{};
    if (!read_mem(kInitCall, original, sizeof(original)) ||
        original[0] != 0xE8 || original[1] != 0xB2 || original[2] != 0xF4 || original[3] != 0x08 || original[4] != 0x00) {
        return false;
    }
    const uintptr_t hook = reinterpret_cast<uintptr_t>(&car_store_init_hook);
    const int32_t rel = static_cast<int32_t>(hook - (kInitCall + 5));
    uint8_t replacement[5]{0xE8};
    memcpy(replacement + 1, &rel, 4);
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(kInitCall), sizeof(replacement), PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
    memcpy(reinterpret_cast<void*>(kInitCall), replacement, sizeof(replacement));
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(kInitCall), sizeof(replacement));
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(kInitCall), sizeof(replacement), oldProtect, &ignored);
    return true;
}

DWORD WINAPI diagnostics_thread(void*) {
    char exePath[MAX_PATH]{};
    char modulePath[MAX_PATH]{};
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    GetModuleFileNameA(g_module, modulePath, MAX_PATH);
    const bool styleInstalled = install_style_probes_early();
    InterlockedExchange(&g_styleProbeStatus, styleInstalled ? 1 : -1);
    uint8_t site[5]{};
    read_mem(kInitCall, site, sizeof(site));
    log_line("DIAG: ASI loaded; module=%s exe=%s imageBase=0x%08lX hookStatus=%ld styleProbeStatus=%ld initCallBytes=%02X %02X %02X %02X %02X",
        modulePath, exePath, static_cast<unsigned long>(reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))),
        g_hookStatus, g_styleProbeStatus, site[0], site[1], site[2], site[3], site[4]);

    LONG lastCalls = -1;
    LONG lastState = -99;
    unsigned readySamples = 0;
    for (unsigned i = 0; i < 1200; ++i) { // Retry safely until the game has initialized its FE catalog.
        const LONG calls = InterlockedCompareExchange(&g_initCalls, 0, 0);
        const LONG state = InterlockedCompareExchange(&g_installState, 0, 0);
        if (calls != lastCalls || state != lastState) {
            log_line("DIAG: initCalls=%ld lastSelf=0x%08lX lastCarTypeInfo=0x%08lX expectedSelf=0x%08lX installState=%ld",
                calls, static_cast<unsigned long>(InterlockedCompareExchange(&g_lastSelf, 0, 0)),
                static_cast<unsigned long>(InterlockedCompareExchange(&g_lastCarType, 0, 0)),
                static_cast<unsigned long>(kFEObject), state);
            lastCalls = calls;
            lastState = state;
        }
        if (state == 0 && target_catalog_ready()) {
            if (++readySamples >= 3) {
                log_line("DIAG: FE catalog is initialized; attempting sidecar install even if the constructor call site already ran.");
                install_coopers_sidecar();
                readySamples = 0;
            }
        } else {
            readySamples = 0;
        }
        if (state == 2 || state == -1) break;
        Sleep(250);
    }
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
        LONG status = -2;
        if (reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) == kImageBase) {
            status = install_init_call() ? 1 : -1;
        }
        InterlockedExchange(&g_hookStatus, status);
        if (status != 1) {
            OutputDebugStringA("CarStoreAddonPrototype: startup call-site signature mismatch; left game code unchanged.\n");
        }
        HANDLE thread = CreateThread(nullptr, 0, diagnostics_thread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
