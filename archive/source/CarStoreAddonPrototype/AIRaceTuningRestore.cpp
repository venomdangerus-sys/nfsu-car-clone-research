#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
constexpr wchar_t kExe[] = L"C:\\Games\\NFSU Graphics Menu Test\\Speed.exe";
constexpr wchar_t kResource[] = L"C:\\Games\\NFSU Graphics Menu Test\\Global\\GLOBALB.BUN";
constexpr char kExeSha[] = "35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F";
constexpr char kChunkSha[] = "8F21182A127CBA7178610C758EBF1B2B7CE30F1D43756F8CC6AF3AB496BB19C4";
constexpr DWORD kExeSize = 3178496;
constexpr DWORD kChunkOffset = 0x214800;
constexpr size_t kChunkHeaderSize = 8;
constexpr size_t kTableSize = 0x82C;
constexpr size_t kFirstThreshold = 0x38C;
constexpr uintptr_t kTableAddress = 0x00779C78;
constexpr uintptr_t kLoadChunkAddress = 0x00462070;
constexpr uint8_t kLoadChunkCode[] = {
    0x8B,0x44,0x24,0x04,0x81,0x38,0x00,0x4B,0x03,0x00,0x75,0x19,
    0x56,0x57,0x8D,0x70,0x08,0xB9,0x0B,0x02,0x00,0x00,
    0xBF,0x78,0x9C,0x77,0x00,0xF3,0xA5,0x5F,0xB8,0x01,0x00,0x00,0x00,
    0x5E,0xC3,0x33,0xC0,0xC3
};
using Table = std::array<uint8_t, kTableSize>;
using Chunk = std::array<uint8_t, kChunkHeaderSize + kTableSize>;
using LoadChunk = int (__attribute__((cdecl)) *)(const void*);

void log_line(const char* message) {
    wchar_t profile[MAX_PATH]{}, path[MAX_PATH]{};
    const DWORD length = GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
    if (!length || length >= MAX_PATH) return;
    const int n = swprintf(path, MAX_PATH,
        L"%ls\\Documents\\Codex\\_nfs_research\\CarStoreAddonPrototype\\logs\\AIRaceTuningRestore.log",
        profile);
    if (n <= 0 || n >= MAX_PATH) return;
    HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME time{};
    GetLocalTime(&time);
    char line[400]{};
    const int count = snprintf(line, sizeof(line),
        "%04u-%02u-%02u %02u:%02u:%02u.%03u [AIRaceTuningRestore] pid=%lu %s\r\n",
        time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
        time.wMilliseconds, GetCurrentProcessId(), message);
    DWORD written = 0;
    if (count > 0 && count < static_cast<int>(sizeof(line))) WriteFile(file, line, count, &written, nullptr);
    CloseHandle(file);
}

bool verify_sha256(HANDLE file, const void* bytes, DWORD size, const char* expected) {
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return false;
    bool ok = CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash);
    if (ok && bytes) {
        ok = CryptHashData(hash, static_cast<const BYTE*>(bytes), size, 0);
    } else if (ok) {
        BYTE buffer[65536]{};
        DWORD remaining = size;
        while (ok && remaining) {
            const DWORD request = std::min<DWORD>(remaining, sizeof(buffer));
            DWORD got = 0;
            ok = ReadFile(file, buffer, request, &got, nullptr) && got == request &&
                CryptHashData(hash, buffer, got, 0);
            if (ok) remaining -= got;
        }
    }
    BYTE digest[32]{};
    DWORD length = sizeof(digest);
    ok = ok && CryptGetHashParam(hash, HP_HASHVAL, digest, &length, 0) && length == sizeof(digest);
    if (ok) {
        char hex[65]{};
        for (unsigned i = 0; i < sizeof(digest); ++i) snprintf(hex + 2*i, 3, "%02X", digest[i]);
        ok = lstrcmpiA(hex, expected) == 0;
    }
    if (hash) CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    return ok;
}

bool exact_exe() {
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH || lstrcmpiW(path, kExe) ||
        reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) != 0x00400000) return false;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    const bool ok = GetFileSizeEx(file, &size) && size.QuadPart == kExeSize &&
        verify_sha256(file, nullptr, kExeSize, kExeSha);
    CloseHandle(file);
    return ok;
}

bool read_stock_chunk(Chunk& chunk) {
    HANDLE file = CreateFileW(kResource, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER position{};
    position.QuadPart = kChunkOffset;
    DWORD got = 0;
    const bool read = SetFilePointerEx(file, position, nullptr, FILE_BEGIN) &&
        ReadFile(file, chunk.data(), chunk.size(), &got, nullptr) && got == chunk.size();
    CloseHandle(file);
    return read && verify_sha256(INVALID_HANDLE_VALUE, chunk.data(), chunk.size(), kChunkSha);
}

bool read_memory(uintptr_t address, void* buffer, size_t size) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
        buffer, size, &got) && got == size;
}

bool table_writable() {
    for (uintptr_t address = kTableAddress; address < kTableAddress + kTableSize;) {
        MEMORY_BASIC_INFORMATION page{};
        if (!VirtualQuery(reinterpret_cast<const void*>(address), &page, sizeof(page)) ||
            page.State != MEM_COMMIT || page.Type != MEM_IMAGE ||
            (page.Protect != PAGE_READWRITE && page.Protect != PAGE_WRITECOPY) ||
            reinterpret_cast<uintptr_t>(page.AllocationBase) != 0x00400000) return false;
        const auto end = reinterpret_cast<uintptr_t>(page.BaseAddress) + page.RegionSize;
        if (end <= address) return false;
        address = end;
    }
    return true;
}

DWORD WINAPI initialize(void*) {
    if (!exact_exe()) { log_line("REFUSED executable path/base/size/SHA256 mismatch"); return 0; }
    uint8_t loader[sizeof(kLoadChunkCode)]{};
    if (!read_memory(kLoadChunkAddress, loader, sizeof(loader)) ||
        memcmp(loader, kLoadChunkCode, sizeof(loader)) != 0) {
        log_line("REFUSED native chunk handler signature mismatch at 00462070");
        return 0;
    }
    Chunk stock{};
    if (!read_stock_chunk(stock)) { log_line("REFUSED GLOBALB.BUN chunk 00034B00 SHA256 mismatch or read error"); return 0; }
    Table live{};
    if (!table_writable() || !read_memory(kTableAddress, live.data(), live.size())) {
        log_line("REFUSED live AI tuning table inaccessible at 00779C78");
        return 0;
    }
    const uint8_t* payload = stock.data() + kChunkHeaderSize;
    if (memcmp(live.data(), payload, live.size()) == 0) {
        log_line("ALREADY_LOADED stock chunk 00034B00 threshold0=3F800000");
        return 0;
    }
    if (!std::all_of(live.begin(), live.end(), [](uint8_t byte) { return byte == 0; })) {
        uint32_t threshold = 0;
        memcpy(&threshold, live.data() + kFirstThreshold, sizeof(threshold));
        char message[160]{};
        snprintf(message, sizeof(message), "SKIPPED table already has data threshold0=%08lX", (unsigned long)threshold);
        log_line(message);
        return 0;
    }
    const int handled = reinterpret_cast<LoadChunk>(kLoadChunkAddress)(stock.data());
    if (handled != 1 || !read_memory(kTableAddress, live.data(), live.size()) ||
        memcmp(live.data(), payload, live.size()) != 0) {
        log_line("VERIFY_FAILED native handler did not leave a byte-identical table");
        return 0;
    }
    log_line("RESTORED chunk=00034B00 source=GLOBALB.BUN:00214800 bytes=0000082C table=00779C78 threshold0=3F800000");
    return 0;
}
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE thread = CreateThread(nullptr, 0, initialize, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
