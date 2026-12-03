#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "advapi32.lib")

namespace {
constexpr uintptr_t kImageBase = 0x00400000;
constexpr uintptr_t kCarInfoGlobal = 0x00734588;
constexpr uintptr_t kCarStore = 0x0075AC60;
constexpr uintptr_t kCarStoreCount = 0x0075EE00;
// FE custom preset placeholder records immediately precede CarStore at 0x758C28+8.
constexpr uintptr_t kPresetSlots = 0x00758C30;
// Used by the second enumeration path in 0x004BC170. This is a separate
// 15-entry, 16-byte table; it must not be treated as continuation of CarStore.
constexpr uintptr_t kSelectorMeta = 0x0075EE04;
constexpr uintptr_t kSelectorMetaCount = 0x0075EEF4;
// The third path in 0x004BC170 adds this one player/current ride record when
// the word flag at 0x76027C is nonzero. It is a CarStore-shaped singleton.
constexpr uintptr_t kPlayerRideRow = 0x0075EEF8;
constexpr uintptr_t kPlayerRidePresent = 0x0076027C;
constexpr uintptr_t kCurrentCarSelection = 0x00758C28;
constexpr uintptr_t kSelectionMode = 0x00777B4C;
// Second FE profile/car-store object: base is 0x758C28 + 0x3E51 DWORDs.
constexpr uintptr_t kProfile1CarStore = 0x0076A5A4;
constexpr uintptr_t kProfile1CarStoreCount = 0x0076E744;
constexpr size_t kCarInfoStride = 0xC90;
constexpr size_t kCarStoreStride = 0x348;
constexpr size_t kCarStoreRows = 20; // Never use the runtime count to enlarge this read.
constexpr size_t kPresetSlotStride = 0x338;
constexpr size_t kPresetSlotRows = 10;
constexpr size_t kSelectorMetaStride = 0x10;
constexpr size_t kSelectorMetaRows = 15; // Fixed span ends immediately before count at 0x75EEF4.
constexpr size_t kMaxCarInfoRows = 127;
constexpr DWORD kExpectedExeSize = 3178496;
constexpr DWORD kExpectedEntryRva = 0x270CB5;
constexpr char kExpectedSha256[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr char kExpectedExePath[] = "C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";

HMODULE g_module = nullptr;
std::string g_logPath;
std::string g_snapshotDir;

void log_line(const char* format, ...) {
    if (g_logPath.empty()) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char body[2048]{};
    va_list args;
    va_start(args, format);
    vsnprintf(body, sizeof(body), format, args);
    va_end(args);
    char line[2300]{};
    snprintf(line, sizeof(line),
        "%04u-%02u-%02u %02u:%02u:%02u.%03u  %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    HANDLE file = CreateFileA(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
        CloseHandle(file);
    }
}

bool read_bytes(uintptr_t address, void* output, size_t size) {
    SIZE_T read = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
        output, size, &read) != FALSE && read == size;
}

uint64_t fnv1a(const uint8_t* data, size_t size, uint64_t hash = 14695981039346656037ull) {
    for (size_t i = 0; i < size; ++i) {
        hash ^= data[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

bool file_sha256(const char* path, char output[65]) {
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
        while (ReadFile(file, buffer, sizeof(buffer), &got, nullptr) && got != 0) {
            if (!CryptHashData(hash, buffer, got, 0)) goto done;
        }
        BYTE digest[32];
        DWORD digestSize = sizeof(digest);
        if (!CryptGetHashParam(hash, HP_HASHVAL, digest, &digestSize, 0) || digestSize != sizeof(digest)) goto done;
        for (DWORD i = 0; i < digestSize; ++i) snprintf(output + i * 2, 3, "%02X", digest[i]);
        output[64] = '\0';
    }
    ok = true;
done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    return ok;
}

bool verify_target_exe() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH)) {
        log_line("REFUSED: cannot read game executable path.");
        return false;
    }
    if (lstrcmpiA(path, kExpectedExePath) != 0) {
        log_line("REFUSED: unexpected executable path: %s", path);
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA attrs{};
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &attrs)) {
        log_line("REFUSED: cannot read executable file metadata.");
        return false;
    }
    const uint64_t fileSize = (static_cast<uint64_t>(attrs.nFileSizeHigh) << 32) | attrs.nFileSizeLow;
    if (fileSize != kExpectedExeSize) {
        log_line("REFUSED: speed.exe size mismatch (%llu).", static_cast<unsigned long long>(fileSize));
        return false;
    }
    char digest[65]{};
    if (!file_sha256(path, digest) || lstrcmpiA(digest, kExpectedSha256) != 0) {
        log_line("REFUSED: speed.exe SHA-256 mismatch or unreadable.");
        return false;
    }
    IMAGE_DOS_HEADER dos{};
    if (!read_bytes(kImageBase, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        log_line("REFUSED: unexpected image base or invalid DOS header.");
        return false;
    }
    IMAGE_NT_HEADERS32 nt{};
    const uintptr_t ntAddress = kImageBase + static_cast<uintptr_t>(dos.e_lfanew);
    if (!read_bytes(ntAddress, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.OptionalHeader.AddressOfEntryPoint != kExpectedEntryRva) {
        log_line("REFUSED: PE entry point/version check failed.");
        return false;
    }
    if (reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) != kImageBase) {
        log_line("REFUSED: game image was not loaded at expected base 0x400000.");
        return false;
    }
    log_line("Target verified: %s; SHA-256 and PE entry point match inspected build.", path);
    return true;
}

std::string user_log_root() {
    char profile[MAX_PATH]{};
    DWORD length = GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH);
    if (!length || length >= MAX_PATH) return {};
    return std::string(profile) + "\\Documents\\Codex\\_nfs_research\\CarStoreReadOnlyProbe\\logs";
}

bool write_snapshot(const std::string& path, const std::vector<uint8_t>& bytes) {
    HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) != FALSE && written == bytes.size();
    CloseHandle(file);
    return ok;
}

void dump_snapshot(const char* label, const std::vector<uint8_t>& bytes, char path[MAX_PATH]) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    snprintf(path, MAX_PATH, "%s\\%s_%04u%02u%02u_%02u%02u%02u_%03u.bin",
        g_snapshotDir.c_str(), label, st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (!write_snapshot(path, bytes)) log_line("WARN: snapshot write failed for %s.", label);
}

uint32_t read_u32(const uint8_t* p) {
    uint32_t value = 0;
    memcpy(&value, p, sizeof(value));
    return value;
}

std::string car_name(const uint8_t* row) {
    // The name field is a short ASCII key at the beginning of CarTypeInfo.
    // Bound the read and sanitize it before writing to the text log.
    char name[33]{};
    size_t n = 0;
    while (n < 32 && row[n] != 0) {
        const uint8_t c = row[n];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) break;
        name[n] = static_cast<char>(c);
        ++n;
    }
    return n ? std::string(name, n) : std::string("<no-name>");
}

int find_car_by_hash(const std::vector<uint8_t>& cars, size_t count, uint32_t hash) {
    if (!hash) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* type = cars.data() + i * kCarInfoStride;
        if (read_u32(type + 0xD0) == hash) return static_cast<int>(i);
    }
    return -1;
}

void log_catalog_rows(const std::vector<uint8_t>& cars, size_t count) {
    size_t racerTypes = 0, nonRacerTypes = 0;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* row = cars.data() + i * kCarInfoStride;
        const uint32_t nameHash = read_u32(row + 0xD0);
        const uint32_t selfIndex = read_u32(row + 0xC50);
        const uint8_t racerRaw = row[0xC54];
        const uint32_t filterRaw = read_u32(row + 0xC58);
        const uint32_t catalogKey = read_u32(row + 0xC5C);
        if (racerRaw == 0) ++racerTypes;
        else ++nonRacerTypes;
        log_line("CarTypeInfo[%llu] name=%s hash=0x%08X self+0xC50=%u racerRaw+0xC54=0x%08X filterRaw+0xC58=0x%08X catalogKey+0xC5C=0x%08X recordFNV64=%016llX",
            static_cast<unsigned long long>(i), car_name(row).c_str(), nameHash, selfIndex,
            racerRaw, filterRaw, catalogKey,
            static_cast<unsigned long long>(fnv1a(row, kCarInfoStride)));
    }
    log_line("CarTypeInfo summary: totalRecords=%llu; racerRecords(C54==0)=%llu; nonRacerRecords(C54!=0)=%llu. This is catalog registration, not proof of unlock/accessibility.",
        static_cast<unsigned long long>(count), static_cast<unsigned long long>(racerTypes),
        static_cast<unsigned long long>(nonRacerTypes));
}

void log_store_rows(const std::vector<uint8_t>& cars, size_t carCount,
                    const std::vector<uint8_t>& store, uint32_t reportedCount) {
    size_t occupied = 0, matched = 0, unmatched = 0, racerRows = 0;
    size_t duplicateRows = 0, emptyRows = 0;
    bool seen[127]{};
    for (size_t i = 0; i < kCarStoreRows; ++i) {
        const uint8_t* row = store.data() + i * kCarStoreStride;
        const uint32_t hash = read_u32(row + 0x08);
        const uint32_t field338 = read_u32(row + 0x338);
        const uint32_t field340 = read_u32(row + 0x340);
        const uint32_t field344 = read_u32(row + 0x344);
        if (!hash) {
            ++emptyRows;
            log_line("FE_CarStore[%llu] state=EMPTY hash=0x00000000 raw+338=0x%08X raw+340=0x%08X raw+344=0x%08X",
                static_cast<unsigned long long>(i), field338, field340, field344);
            continue;
        }
        ++occupied;
        const int typeIndex = find_car_by_hash(cars, carCount, hash);
        if (typeIndex < 0) {
            ++unmatched;
            log_line("FE_CarStore[%llu] state=UNMATCHED modelHash+0x08=0x%08X raw+338=0x%08X raw+340=0x%08X raw+344=0x%08X rowFNV64=%016llX",
                static_cast<unsigned long long>(i), hash, field338, field340, field344,
                static_cast<unsigned long long>(fnv1a(row, kCarStoreStride)));
            continue;
        }
        ++matched;
        const uint8_t* type = cars.data() + static_cast<size_t>(typeIndex) * kCarInfoStride;
        const uint8_t racerRaw = type[0xC54];
        if (racerRaw == 0) ++racerRows;
        if (seen[typeIndex]) ++duplicateRows;
        seen[typeIndex] = true;
        log_line("FE_CarStore[%llu] state=MATCH model=%s CarTypeInfo[%d] hash=0x%08X racerRaw+0xC54=0x%08X filterRaw+0xC58=0x%08X raw+338=0x%08X raw+340=0x%08X raw+344=0x%08X",
            static_cast<unsigned long long>(i), car_name(type).c_str(), typeIndex,
            hash, racerRaw, read_u32(type + 0xC58), field338, field340, field344);
    }
    size_t uniqueTypes = 0;
    for (size_t i = 0; i < carCount; ++i) if (seen[i]) ++uniqueTypes;
    log_line("FE_CarStore summary: physicalCapacity=%llu; countDWORD@0x75EE00=%u; occupiedHashRows=%llu; emptyRows=%llu; matchedRows=%llu; unmatchedRows=%llu; uniqueMatchedCarTypes=%llu; duplicateRowsAfterFirst=%llu; matchedRacerRows(C54==0)=%llu.",
        static_cast<unsigned long long>(kCarStoreRows), reportedCount,
        static_cast<unsigned long long>(occupied), static_cast<unsigned long long>(emptyRows),
        static_cast<unsigned long long>(matched), static_cast<unsigned long long>(unmatched),
        static_cast<unsigned long long>(uniqueTypes), static_cast<unsigned long long>(duplicateRows),
        static_cast<unsigned long long>(racerRows));
}

void log_profile1_rows(const std::vector<uint8_t>& cars, size_t carCount,
                       const std::vector<uint8_t>& store, uint32_t reportedCount) {
    size_t occupied = 0, matched = 0, unmatched = 0;
    for (size_t i = 0; i < kCarStoreRows; ++i) {
        const uint8_t* row = store.data() + i * kCarStoreStride;
        const uint32_t hash = read_u32(row + 0x08);
        const uint32_t key = read_u32(row + 0x344);
        if (!hash) continue;
        ++occupied;
        const int typeIndex = find_car_by_hash(cars, carCount, hash);
        if (typeIndex < 0) {
            ++unmatched;
            log_line("FE_Profile1_CarStore[%llu] UNMATCHED hash=0x%08X key=0x%08X rowFNV64=%016llX",
                static_cast<unsigned long long>(i), hash, key,
                static_cast<unsigned long long>(fnv1a(row, kCarStoreStride)));
            continue;
        }
        ++matched;
        const uint8_t* type = cars.data() + static_cast<size_t>(typeIndex) * kCarInfoStride;
        log_line("FE_Profile1_CarStore[%llu] model=%s CarTypeInfo[%d] hash=0x%08X key=0x%08X raw+338=0x%08X raw+340=0x%08X",
            static_cast<unsigned long long>(i), car_name(type).c_str(), typeIndex,
            hash, key, read_u32(row + 0x338), read_u32(row + 0x340));
    }
    log_line("FE_Profile1_CarStore summary: fixedCapacity=%llu; count@0x76E744=%u; occupied=%llu; matched=%llu; unmatched=%llu.",
        static_cast<unsigned long long>(kCarStoreRows), reportedCount,
        static_cast<unsigned long long>(occupied), static_cast<unsigned long long>(matched),
        static_cast<unsigned long long>(unmatched));
}

void log_preset_slots(const std::vector<uint8_t>& slots) {
    for (size_t i = 0; i < kPresetSlotRows; ++i) {
        const uint8_t* row = slots.data() + i * kPresetSlotStride;
        size_t nonzeroWords = 0;
        for (size_t off = 0; off < kPresetSlotStride; off += sizeof(uint32_t)) {
            if (read_u32(row + off) != 0) ++nonzeroWords;
        }
        log_line("FE_PRESET_SLOT[%llu] key+4=0x%08X nonzeroDWORDs=%llu rowFNV64=%016llX",
            static_cast<unsigned long long>(i), read_u32(row + 4),
            static_cast<unsigned long long>(nonzeroWords),
            static_cast<unsigned long long>(fnv1a(row, kPresetSlotStride)));
    }
}

void log_selection_change(const std::vector<uint8_t>& cars, size_t carCount,
                          const std::vector<uint8_t>& store,
                          const std::vector<uint8_t>& selectorMeta, uint32_t selectorMetaCount,
                          const std::vector<uint8_t>& playerRide, uint16_t playerRidePresent,
                          bool& havePrevious,
                          uint32_t& previousSelection, uint32_t& previousMode) {
    uint32_t selectionKey = 0, modeRaw = 0;
    if (!read_bytes(kCurrentCarSelection, &selectionKey, sizeof(selectionKey)) ||
        !read_bytes(kSelectionMode, &modeRaw, sizeof(modeRaw))) return;
    if (havePrevious && selectionKey == previousSelection && modeRaw == previousMode) return;

    const uint32_t playerRideKey = read_u32(playerRide.data() + 0x344);
    if (playerRidePresent != 0 && playerRideKey == selectionKey) {
        const uint32_t modelHash = read_u32(playerRide.data() + 0x08);
        const int typeIndex = find_car_by_hash(cars, carCount, modelHash);
        if (typeIndex >= 0) {
            const uint8_t* type = cars.data() + static_cast<size_t>(typeIndex) * kCarInfoStride;
            log_line("UI_SELECTION_PLAYER_RIDE_MATCH key=0x%08X singleton=0x75EEF8 model=%s CarTypeInfo[%d] modelHash=0x%08X row+344=0x%08X presentFlag@0x76027C=0x%04X",
                selectionKey, car_name(type).c_str(), typeIndex, modelHash, playerRideKey, playerRidePresent);
        } else {
            log_line("UI_SELECTION_PLAYER_RIDE_MATCH key=0x%08X singleton=0x75EEF8 modelHash=0x%08X has no CarTypeInfo match; row+344=0x%08X presentFlag@0x76027C=0x%04X",
                selectionKey, modelHash, playerRideKey, playerRidePresent);
        }
    }

    bool matchedMeta = false;
    const size_t metaRowsToCheck = selectorMetaCount <= kSelectorMetaRows ? selectorMetaCount : kSelectorMetaRows;
    for (size_t i = 0; i < metaRowsToCheck; ++i) {
        const uint8_t* row = selectorMeta.data() + i * kSelectorMetaStride;
        const uint32_t rowKey = read_u32(row);
        if (rowKey != selectionKey) continue;
        log_line("UI_SELECTION_META_MATCH key=0x%08X selectorMeta[%llu] fields={key:0x%08X, lookup:0x%08X, mask:0x%08X, variant:0x%08X}; count=%u",
            selectionKey, static_cast<unsigned long long>(i), rowKey, read_u32(row + 4),
            read_u32(row + 8), read_u32(row + 12), selectorMetaCount);
        matchedMeta = true;
    }

    bool matched = false;
    for (size_t i = 0; i < kCarStoreRows; ++i) {
        const uint8_t* row = store.data() + i * kCarStoreStride;
        const uint32_t key = read_u32(row + 0x344);
        if (key != selectionKey) continue;
        const uint32_t modelHash = read_u32(row + 0x08);
        const int typeIndex = find_car_by_hash(cars, carCount, modelHash);
        if (typeIndex >= 0) {
            const uint8_t* type = cars.data() + static_cast<size_t>(typeIndex) * kCarInfoStride;
            log_line("UI_SELECTION %s key+0x758C28=0x%08X modeRaw@0x777B4C=0x%08X -> FE_CarStore[%llu] model=%s CarTypeInfo[%d] modelHash=0x%08X filterRaw+0xC58=0x%08X",
                havePrevious ? "changed" : "initial", selectionKey, modeRaw,
                static_cast<unsigned long long>(i), car_name(type).c_str(), typeIndex,
                modelHash, read_u32(type + 0xC58));
            matched = true;
        }
        break;
    }
    if (!matched) {
        log_line("UI_SELECTION %s key+0x758C28=0x%08X modeRaw@0x777B4C=0x%08X -> no FE_CarStore row; selectorMetaMatch=%s",
            havePrevious ? "changed" : "initial", selectionKey, modeRaw, matchedMeta ? "yes" : "no");
    }
    havePrevious = true;
    previousSelection = selectionKey;
    previousMode = modeRaw;
}

DWORD WINAPI logger_thread(void*) {
    const std::string logRoot = user_log_root();
    if (logRoot.empty()) return 0;
    g_logPath = logRoot + "\\CatalogReadOnly.log";
    CreateDirectoryA((std::string(getenv("USERPROFILE") ? getenv("USERPROFILE") : "") + "\\Documents\\Codex").c_str(), nullptr);
    CreateDirectoryA((std::string(getenv("USERPROFILE") ? getenv("USERPROFILE") : "") + "\\Documents\\Codex\\_nfs_research").c_str(), nullptr);
    CreateDirectoryA((std::string(getenv("USERPROFILE") ? getenv("USERPROFILE") : "") + "\\Documents\\Codex\\_nfs_research\\CarStoreReadOnlyProbe").c_str(), nullptr);
    CreateDirectoryA(logRoot.c_str(), nullptr);
    g_snapshotDir = logRoot + "\\snapshots";
    CreateDirectoryA(g_snapshotDir.c_str(), nullptr);

    log_line("Separate passive catalog logger loaded; no hooks, patches, writes to game memory, or menu changes.");
    log_line("Scope: bounded CarTypeInfo, fixed 20-row FE CarStore for both profile objects, separate fixed 15-row selector metadata table, and one fixed player/current-ride FE row; shaders/textures/general heaps are not scanned.");
    log_line("Interpretation: model hash at FE row+0x08 maps to CarTypeInfo hash+0xD0; byte +0xC54 is racer flag (0=racer). +0xC58 and FE row +0x338/+0x340/+0x344 are raw fields, not assigned guessed meanings.");
    log_line("Selection monitor: polls key at 0x758C28 and mode at 0x777B4C; maps against FE_CarStore row+0x344, selector metadata row+0x00, and the current-ride row+0x344. Metadata fields are logged raw, without guessed meanings. Read-only; no hooks or patches.");
    log_line("This logger does not identify owned custom builds. Handling/performance stat offsets and save-profile ride slots are not yet verified.");
    if (!verify_target_exe()) return 0;

    uint64_t previousSignature = 0;
    uint64_t pendingSignature = 0;
    unsigned pendingSamples = 0;
    bool waitingLogged = false;
    bool havePreviousSelection = false;
    uint32_t previousSelection = 0, previousMode = 0;
    for (;;) {
        uint32_t carPointer32 = 0;
        std::vector<uint8_t> cars, presetSlots(kPresetSlotStride * kPresetSlotRows),
            store(kCarStoreStride * kCarStoreRows),
            profile1Store(kCarStoreStride * kCarStoreRows),
            selectorMeta(kSelectorMetaStride * kSelectorMetaRows),
            playerRide(kCarStoreStride);
        uint32_t storeCount = 0, profile1StoreCount = 0, selectorMetaCount = 0;
        uint16_t playerRidePresent = 0;
        bool valid = read_bytes(kCarInfoGlobal, &carPointer32, sizeof(carPointer32)) && carPointer32 > 0x10000;
        size_t carCount = 0;
        if (valid) {
            uint32_t reportedSize = 0;
            valid = read_bytes(static_cast<uintptr_t>(carPointer32) - 0x0C, &reportedSize, sizeof(reportedSize));
            if (valid) {
                reportedSize = reportedSize >= 8 ? reportedSize - 8 : 0;
                valid = reportedSize >= kCarInfoStride && reportedSize <= kMaxCarInfoRows * kCarInfoStride && reportedSize % kCarInfoStride == 0;
                if (valid) {
                    carCount = reportedSize / kCarInfoStride;
                    cars.resize(reportedSize);
                    valid = read_bytes(carPointer32, cars.data(), cars.size());
                }
            }
        }
        valid = valid && read_bytes(kPresetSlots, presetSlots.data(), presetSlots.size()) &&
            read_bytes(kCarStore, store.data(), store.size()) &&
            read_bytes(kCarStoreCount, &storeCount, sizeof(storeCount)) &&
            read_bytes(kProfile1CarStore, profile1Store.data(), profile1Store.size()) &&
            read_bytes(kProfile1CarStoreCount, &profile1StoreCount, sizeof(profile1StoreCount)) &&
            read_bytes(kSelectorMeta, selectorMeta.data(), selectorMeta.size()) &&
            read_bytes(kSelectorMetaCount, &selectorMetaCount, sizeof(selectorMetaCount)) &&
            read_bytes(kPlayerRideRow, playerRide.data(), playerRide.size()) &&
            read_bytes(kPlayerRidePresent, &playerRidePresent, sizeof(playerRidePresent));
        // Count is read-only telemetry and never controls memory-read size.
        if (selectorMetaCount > kSelectorMetaRows) selectorMetaCount = static_cast<uint32_t>(kSelectorMetaRows);
        if (!valid) {
            if (!waitingLogged) { log_line("Waiting for valid catalog structures; retrying without pausing the game."); waitingLogged = true; }
            Sleep(500);
            continue;
        }
        waitingLogged = false;
        log_selection_change(cars, carCount, store, selectorMeta, selectorMetaCount,
            playerRide, playerRidePresent,
            havePreviousSelection, previousSelection, previousMode);
        uint64_t signature = fnv1a(cars.data(), cars.size());
        signature = fnv1a(presetSlots.data(), presetSlots.size(), signature);
        signature = fnv1a(store.data(), store.size(), signature);
        signature = fnv1a(profile1Store.data(), profile1Store.size(), signature);
        signature = fnv1a(selectorMeta.data(), selectorMeta.size(), signature);
        signature = fnv1a(playerRide.data(), playerRide.size(), signature);
        signature = fnv1a(reinterpret_cast<const uint8_t*>(&storeCount), sizeof(storeCount), signature);
        signature = fnv1a(reinterpret_cast<const uint8_t*>(&profile1StoreCount), sizeof(profile1StoreCount), signature);
        signature = fnv1a(reinterpret_cast<const uint8_t*>(&selectorMetaCount), sizeof(selectorMetaCount), signature);
        signature = fnv1a(reinterpret_cast<const uint8_t*>(&playerRidePresent), sizeof(playerRidePresent), signature);
        signature = fnv1a(reinterpret_cast<const uint8_t*>(&carCount), sizeof(carCount), signature);
        if (signature == previousSignature) {
            pendingSamples = 0;
        } else if (signature == pendingSignature) {
            ++pendingSamples;
        } else {
            pendingSignature = signature;
            pendingSamples = 1;
        }
        if (signature != previousSignature && pendingSamples >= 2) {
            char carPath[MAX_PATH]{}, presetPath[MAX_PATH]{}, storePath[MAX_PATH]{}, profile1Path[MAX_PATH]{}, metaPath[MAX_PATH]{}, ridePath[MAX_PATH]{};
            dump_snapshot("CarTypeInfo", cars, carPath);
            dump_snapshot("FEPresetSlots10", presetSlots, presetPath);
            dump_snapshot("FE_CarStore20", store, storePath);
            dump_snapshot("FE_Profile1_CarStore20", profile1Store, profile1Path);
            dump_snapshot("SelectorMeta15", selectorMeta, metaPath);
            dump_snapshot("PlayerRideSingleton", playerRide, ridePath);
            const uint32_t playerHash = read_u32(playerRide.data() + 0x08);
            const uint32_t playerKey = read_u32(playerRide.data() + 0x344);
            const int playerTypeIndex = find_car_by_hash(cars, carCount, playerHash);
            const std::string playerModelName = playerTypeIndex >= 0
                ? car_name(cars.data() + static_cast<size_t>(playerTypeIndex) * kCarInfoStride)
                : "<unmatched>";
            log_line("Catalog snapshot changed: CarTypeInfo count=%llu stride=0x%llX; FE count DWORD=%u; selector metadata count DWORD@0x75EEF4=%u (read capped at 15); playerRide presentFlag@0x76027C=0x%04X modelHash+8=0x%08X model=%s selectionKey+344=0x%08X; FNV64=%016llX.",
                static_cast<unsigned long long>(carCount), static_cast<unsigned long long>(kCarInfoStride), storeCount,
                selectorMetaCount,
                playerRidePresent, playerHash, playerModelName.c_str(), playerKey,
                static_cast<unsigned long long>(signature));
            log_line("Raw snapshots: %s | %s | %s | %s | %s | %s", carPath, presetPath, storePath, profile1Path, metaPath, ridePath);
            for (size_t i = 0; i < kSelectorMetaRows; ++i) {
                const uint8_t* row = selectorMeta.data() + i * kSelectorMetaStride;
                log_line("SelectorMeta[%llu] fields={key:0x%08X, lookup:0x%08X, mask:0x%08X, variant:0x%08X}%s",
                    static_cast<unsigned long long>(i), read_u32(row), read_u32(row + 4),
                    read_u32(row + 8), read_u32(row + 12),
                    i < selectorMetaCount ? " active-by-count" : " outside-count");
            }
            log_catalog_rows(cars, carCount);
            log_preset_slots(presetSlots);
            log_store_rows(cars, carCount, store, storeCount);
            log_profile1_rows(cars, carCount, profile1Store, profile1StoreCount);
            previousSignature = signature;
            pendingSamples = 0;
        }
        // Poll at 10 Hz so distinct carousel selections are less likely to be missed.
        Sleep(100);
    }
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, logger_thread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
