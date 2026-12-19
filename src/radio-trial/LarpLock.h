#pragma once

// LMB 0.7.0-experimental compatibility for Spotify Radio's lock-entry check.
//
// The game title is a separately mapped PE image; the LMB runner is the host
// executable.  LMB's default spin fix replaces two title entry stubs and
// redirects the title's static-TLS-array load in the critical-lock entry to a
// private thunk.  None of this changes the lock ABI or the PINNED TLS slot.
// Stock titles keep the original byte-for-byte path.  A modified title is
// accepted only when every hook, relay, untouched byte and TLS instruction
// matches the pinned LMB layout.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace larp_lock {

constexpr wchar_t kConfigFile[] = L"SpotifyRadio.ini";
constexpr char kPinnedRunnerSha256[] =
    "ff9f0dda8ef2ca4bd377a8542627eb81cc7b18bf8a96a14ed8edff22237f1d6b";
constexpr char kPinnedTitleSha256[] =
    "baa00534db1a9af4383de53d038dee3986809e3a72c7e2642b565dd57502129b";

// Offline copies of the pinned title's original lock entry and MPMC pop entry.
inline constexpr uint8_t kStockLockEntry[16] = {
    0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
    0x48, 0x83, 0xec, 0x28, 0x8b, 0x69, 0x1c, 0x48,
};
inline constexpr uint8_t kStockQueueEntry[8] = {
    0x8b, 0x41, 0x04, 0x41, 0x89, 0xc0, 0x89, 0xc2,
};

// The 36-byte stock enter-lock tail starting at entry + 12 (RVA 0x4b4c).
inline constexpr uint8_t kStockLockTail[36] = {
    0x8b, 0x69, 0x1c, 0x48, 0x8b, 0x19, 0x65, 0x48, 0x8b,
    0x04, 0x25, 0x58, 0x00, 0x00, 0x00, 0x48, 0x89, 0xce,
    0x48, 0x8b, 0x00, 0x8b, 0xb8, 0x54, 0x14, 0x00, 0x00,
    0x83, 0xff, 0xff, 0x0f, 0x84, 0x83, 0x00, 0x00, 0x00,
};

constexpr size_t kTlsSiteInEntry = 18;       // RVA 0x4b40 + 0x12 = 0x4b52
constexpr size_t kTlsSiteInTail = 6;         // bytes at entry + 18 .. + 26
constexpr size_t kTlsLoadLength = 9;
constexpr size_t kTlsThunkLength = 17;
inline constexpr uint8_t kTlsRewritePadding[4] = {0x0f, 0x1f, 0x40, 0x00};

// The stock bytes displaced by LMB's near TLS call, split around the rewrite.
inline constexpr uint8_t kUnchangedTailBeforeTls[] = {
    0x8b, 0x69, 0x1c, 0x48, 0x8b, 0x19,
};
inline constexpr uint8_t kUnchangedTailAfterTls[] = {
    0x48, 0x89, 0xce, 0x48, 0x8b, 0x00, 0x8b,
    0xb8, 0x54, 0x14, 0x00, 0x00, 0x83, 0xff,
    0xff, 0x0f, 0x84, 0x83, 0x00, 0x00, 0x00,
};
static_assert(sizeof(kUnchangedTailBeforeTls) + kTlsLoadLength +
                  sizeof(kUnchangedTailAfterTls) == sizeof(kStockLockTail),
              "displaced stock tail must account for every byte");

// First 12 bytes of LMB's 16-byte per-TLS-index thunk.  The remaining bytes
// are the title's TLS-index immediate and `ret`:
//   65 48 8b 04 25 58 00 00 00   mov rax, gs:[0x58]
//   48 8d 80 <index*8>           lea rax, [rax + index*8]
//   c3                           ret
inline constexpr uint8_t kTlsThunkPrefix[12] = {
    0x65, 0x48, 0x8b, 0x04, 0x25, 0x58, 0x00, 0x00, 0x00,
    0x48, 0x8d, 0x80,
};

constexpr size_t kDetourRelayLength = 14;
inline constexpr uint8_t kDetourRelayPrefix[6] = {
    0xff, 0x25, 0x00, 0x00, 0x00, 0x00,
};

// Every non-stock title must also use the same runner image.  The runner hash
// is checked in rejection(); layoutError() is kept separately testable.
inline bool pinnedRunner(const wchar_t* path) {
    constexpr wchar_t kExpected[] =
        L"LarpMoreBetter-0.7.0-experimental\\bin\\larp.exe";
    const std::wstring value(path ? path : L"");
    return value.size() >= (sizeof(kExpected) / sizeof(kExpected[0])) - 1 &&
           _wcsicmp(value.c_str() + value.size() -
                        ((sizeof(kExpected) / sizeof(kExpected[0])) - 1),
                    kExpected) == 0 &&
           value.find(L"\\mods\\") == std::wstring::npos &&
           value.find(L"\\cache-v07\\") == std::wstring::npos;
}

inline bool pinnedTitle(const wchar_t* path) {
    constexpr wchar_t kExpected[] =
        L"\\cache-v07\\images\\larp-image-b99f876b74d4a77f.dll";
    const std::wstring value(path ? path : L"");
    return value.size() >= (sizeof(kExpected) / sizeof(kExpected[0])) - 1 &&
           _wcsicmp(value.c_str() + value.size() -
                        ((sizeof(kExpected) / sizeof(kExpected[0])) - 1),
                    kExpected) == 0;
}

inline bool allowReplacement(const wchar_t* iniPath) {
    if (!iniPath || !*iniPath) return false;
    FILE* file = nullptr;
    if (_wfopen_s(&file, iniPath, L"rb") != 0 || !file) return false;
    std::vector<unsigned char> raw;
    unsigned char buffer[4096];
    size_t count = 0;
    while ((count = std::fread(buffer, 1, sizeof(buffer), file)) != 0) {
        if (raw.size() + count > 1024 * 1024) {
            std::fclose(file);
            return false;
        }
        raw.insert(raw.end(), buffer, buffer + count);
    }
    const bool readError = std::ferror(file) != 0;
    std::fclose(file);
    if (readError || raw.empty()) return false;

    // SpotifyRadio.ini is UTF-16LE with a BOM and CRLF line endings.  Accept
    // BOM-less/UTF-8 files for small fixtures too, but never reinterpret the
    // UTF-16 bytes as single-byte text.
    std::wstring text;
    size_t offset = 0;
    if (raw.size() >= 2 && raw[0] == 0xFF && raw[1] == 0xFE) {
        if ((raw.size() & 1u) != 0) return false;
        offset = 2;
        text.reserve((raw.size() - offset) / 2);
        for (size_t i = offset; i < raw.size(); i += 2) {
            const unsigned code = static_cast<unsigned>(raw[i]) |
                                  (static_cast<unsigned>(raw[i + 1]) << 8);
            if (code == 0) return false;
            text.push_back(static_cast<wchar_t>(code));
        }
    } else {
        if (raw.size() >= 3 && raw[0] == 0xEF && raw[1] == 0xBB &&
            raw[2] == 0xBF) {
            offset = 3;
        }
        text.reserve(raw.size() - offset);
        for (size_t i = offset; i < raw.size(); ++i) {
            if (raw[i] == 0) return false;
            text.push_back(static_cast<wchar_t>(raw[i]));
        }
    }

    auto trim = [](std::wstring value) {
        size_t first = 0;
        while (first < value.size() &&
               (value[first] == L' ' || value[first] == L'\t')) {
            ++first;
        }
        size_t last = value.size();
        while (last > first &&
               (value[last - 1] == L' ' || value[last - 1] == L'\t')) {
            --last;
        }
        return value.substr(first, last - first);
    };

    bool inCompatibility = false;
    bool found = false;
    std::wstring policy;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = pos;
        while (end < text.size() && text[end] != L'\r' && text[end] != L'\n') {
            ++end;
        }
        std::wstring line = trim(text.substr(pos, end - pos));
        pos = end;
        while (pos < text.size() &&
               (text[pos] == L'\r' || text[pos] == L'\n')) {
            ++pos;
        }
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        if (line.front() == L'[') {
            const size_t close = line.find(L']');
            inCompatibility =
                close != std::wstring::npos &&
                _wcsicmp(trim(line.substr(1, close - 1)).c_str(),
                         L"Compatibility") == 0;
            continue;
        }
        if (!inCompatibility) continue;
        const size_t equals = line.find(L'=');
        if (equals == std::wstring::npos) continue;
        if (_wcsicmp(trim(line.substr(0, equals)).c_str(),
                     L"SpinlockCompatibility") != 0) {
            continue;
        }
        std::wstring value = trim(line.substr(equals + 1));
        if (value.size() >= 2 && value.front() == L'"' &&
            value.back() == L'"') {
            value = trim(value.substr(1, value.size() - 2));
        }
        if (found && _wcsicmp(policy.c_str(), value.c_str()) != 0) return false;
        found = true;
        policy = value;
    }

    // This is an explicit opt-in for the pinned LMB layout.  Preserve stock
    // behavior for missing values, other modes, and unrecognized values.
    return found && _wcsicmp(policy.c_str(), L"Auto") == 0;
}

inline bool stock(uintptr_t entry) {
    return entry &&
           std::memcmp(reinterpret_cast<const void*>(entry), kStockLockEntry,
                       sizeof(kStockLockEntry)) == 0;
}

inline bool fileDigestMatches(const wchar_t* path, const char* expectedHex) {
    if (!path || !*path || !expectedHex || std::strlen(expectedHex) != 64) {
        return false;
    }
    HANDLE file = CreateFileW(
        path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<UCHAR> object;
    bool ok = false;
    do {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM,
                                        nullptr, 0) < 0) {
            break;
        }
        DWORD objectSize = 0;
        DWORD hashSize = 0;
        DWORD resultSize = 0;
        if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
                             reinterpret_cast<PUCHAR>(&objectSize),
                             sizeof(objectSize), &resultSize, 0) < 0 ||
            BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH,
                              reinterpret_cast<PUCHAR>(&hashSize),
                              sizeof(hashSize), &resultSize, 0) < 0 ||
            hashSize == 0 || hashSize > 64) {
            break;
        }
        object.resize(objectSize);
        if (BCryptCreateHash(algorithm, &hash, object.data(), objectSize,
                             nullptr, 0, 0) < 0) {
            break;
        }
        UCHAR buffer[64 * 1024];
        bool readOk = true;
        for (;;) {
            DWORD got = 0;
            if (!ReadFile(file, buffer, sizeof(buffer), &got, nullptr)) {
                readOk = false;
                break;
            }
            if (got == 0) break;
            if (BCryptHashData(hash, buffer, got, 0) < 0) {
                readOk = false;
                break;
            }
        }
        UCHAR digest[64] = {};
        if (!readOk ||
            BCryptFinishHash(hash, digest, hashSize, 0) < 0) {
            break;
        }
        char hex[129] = {};
        static constexpr char kDigits[] = "0123456789abcdef";
        for (DWORD i = 0; i < hashSize; ++i) {
            hex[i * 2] = kDigits[(digest[i] >> 4) & 0xf];
            hex[i * 2 + 1] = kDigits[digest[i] & 0xf];
        }
        ok = hashSize == 32 && _stricmp(hex, expectedHex) == 0;
    } while (false);

    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    CloseHandle(file);
    return ok;
}

template <typename T>
inline bool readValue(uintptr_t address, T& value) {
    if (!address) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(),
                             reinterpret_cast<LPCVOID>(address), &value,
                             sizeof(value), &got) &&
           got == sizeof(value);
}

inline bool executableImage(uintptr_t address, HMODULE runner) {
    if (!runner || !address) return false;
    MEMORY_BASIC_INFORMATION info = {};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(address), &info,
                     sizeof(info)) != sizeof(info)) {
        return false;
    }
    if (info.State != MEM_COMMIT || info.Type != MEM_IMAGE ||
        info.AllocationBase != runner) {
        return false;
    }
    const DWORD protection = info.Protect & 0xff;
    const bool readableCode = protection == PAGE_EXECUTE_READ ||
                              protection == PAGE_EXECUTE_WRITECOPY;
    return readableCode &&
           (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
}

// LMB's TLS thunks and detour relays are written into private pages and then
// switched from RW to RX.  A thunk must sit at the start of its own allocation;
// a relay may sit at an aligned interior slot of its allocation.
inline bool privateExecutableRange(uintptr_t address, size_t length,
                                   bool requireAllocationStart) {
    if (!address || !length) return false;
    MEMORY_BASIC_INFORMATION info = {};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(address), &info,
                     sizeof(info)) != sizeof(info)) {
        return false;
    }
    if (info.State != MEM_COMMIT || info.Type != MEM_PRIVATE ||
        (info.Protect & 0xff) != PAGE_EXECUTE_READ ||
        (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0) {
        return false;
    }
    const uintptr_t region = reinterpret_cast<uintptr_t>(info.BaseAddress);
    const uintptr_t allocation =
        reinterpret_cast<uintptr_t>(info.AllocationBase);
    if (address < region) return false;
    const uintptr_t delta = address - region;
    if (delta > info.RegionSize || length > info.RegionSize - delta) {
        return false;
    }
    if (requireAllocationStart && (address != allocation || address != region)) {
        return false;
    }
    return true;
}

enum class DetourIssue {
    None,
    Unreadable,
    MissingJump,
    BadPadding,
    RelayPage,
    RelayBody,
    FinalTarget,
};

struct DetourResult {
    uintptr_t finalTarget = 0;
    DetourIssue issue = DetourIssue::None;
};

template <size_t N>
inline DetourResult resolveDetour(uintptr_t site, HMODULE runner) {
    static_assert(N >= 8, "detour needs a near jump plus CC padding");
    uint8_t entry[N] = {};
    if (!readValue(site, entry)) return {0, DetourIssue::Unreadable};
    if (entry[0] != 0xE9) return {0, DetourIssue::MissingJump};
    for (size_t i = 5; i < N; ++i) {
        if (entry[i] != 0xCC) return {0, DetourIssue::BadPadding};
    }
    int32_t relative = 0;
    std::memcpy(&relative, entry + 1, sizeof(relative));
    const int64_t targetSigned =
        static_cast<int64_t>(site + 5) + static_cast<int64_t>(relative);
    if (targetSigned <= 0) return {0, DetourIssue::RelayPage};
    const uintptr_t target = static_cast<uintptr_t>(targetSigned);
    if (executableImage(target, runner)) return {target, DetourIssue::None};

    if (!privateExecutableRange(target, kDetourRelayLength, false)) {
        return {0, DetourIssue::RelayPage};
    }
    uint8_t relay[kDetourRelayLength] = {};
    if (!readValue(target, relay) ||
        std::memcmp(relay, kDetourRelayPrefix, sizeof(kDetourRelayPrefix)) != 0) {
        return {0, DetourIssue::RelayBody};
    }
    uint64_t destination = 0;
    std::memcpy(&destination, relay + sizeof(kDetourRelayPrefix),
                sizeof(destination));
    const uintptr_t finalTarget = static_cast<uintptr_t>(destination);
    if (!executableImage(finalTarget, runner)) {
        return {0, DetourIssue::FinalTarget};
    }
    return {finalTarget, DetourIssue::None};
}

inline const char* titleTlsIndex(uintptr_t titleBase, uint32_t& index) {
    IMAGE_DOS_HEADER dos = {};
    if (!readValue(titleBase, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < 0 || dos.e_lfanew > 0x10000) {
        return "[RadioTTAS] Non-stock lock rejected: title PE DOS header is unreadable or invalid.";
    }
    IMAGE_NT_HEADERS64 nt = {};
    if (!readValue(titleBase + static_cast<uint32_t>(dos.e_lfanew), nt) ||
        nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        return "[RadioTTAS] Non-stock lock rejected: title PE64 headers are unreadable or invalid.";
    }
    const IMAGE_DATA_DIRECTORY& directory =
        nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS];
    const DWORD imageSize = nt.OptionalHeader.SizeOfImage;
    if (directory.VirtualAddress == 0 ||
        directory.Size < sizeof(IMAGE_TLS_DIRECTORY64) ||
        directory.VirtualAddress > imageSize ||
        sizeof(IMAGE_TLS_DIRECTORY64) >
            imageSize - directory.VirtualAddress) {
        return "[RadioTTAS] Non-stock lock rejected: title image has no valid TLS data directory.";
    }
    IMAGE_TLS_DIRECTORY64 tls = {};
    if (!readValue(titleBase + directory.VirtualAddress, tls) ||
        tls.AddressOfIndex < titleBase) {
        return "[RadioTTAS] Non-stock lock rejected: title TLS directory is unreadable or has no TLS index.";
    }
    const uint64_t indexRva = tls.AddressOfIndex - titleBase;
    if (indexRva > imageSize || sizeof(uint32_t) > imageSize - indexRva) {
        return "[RadioTTAS] Non-stock lock rejected: title TLS index lies outside the pinned image.";
    }
    if (!readValue(static_cast<uintptr_t>(tls.AddressOfIndex), index) ||
        index == 0) {
        return "[RadioTTAS] Non-stock lock rejected: title TLS index is uninitialised.";
    }
    return nullptr;
}

inline const char* lockDetourMessage(DetourIssue issue) {
    switch (issue) {
        case DetourIssue::Unreadable:
            return "[RadioTTAS] Non-stock lock rejected: TTAS lock entry is unreadable.";
        case DetourIssue::MissingJump:
            return "[RadioTTAS] Non-stock lock rejected: TTAS lock entry does not start with an E9 jump.";
        case DetourIssue::BadPadding:
            return "[RadioTTAS] Non-stock lock rejected: TTAS lock detour is not CC-padded.";
        case DetourIssue::RelayPage:
            return "[RadioTTAS] Non-stock lock rejected: TTAS lock detour target is neither runner code nor a private executable relay page.";
        case DetourIssue::RelayBody:
            return "[RadioTTAS] Non-stock lock rejected: TTAS lock relay is unreadable or lacks the pinned indirect-jump form.";
        case DetourIssue::FinalTarget:
            return "[RadioTTAS] Non-stock lock rejected: TTAS lock relay does not end in executable runner code.";
        default:
            return "[RadioTTAS] Non-stock lock rejected: unknown TTAS lock detour failure.";
    }
}

inline const char* queueDetourMessage(DetourIssue issue) {
    switch (issue) {
        case DetourIssue::Unreadable:
            return "[RadioTTAS] Non-stock lock rejected: MPMC pause entry is unreadable.";
        case DetourIssue::MissingJump:
            return "[RadioTTAS] Non-stock lock rejected: MPMC pause entry does not start with an E9 jump.";
        case DetourIssue::BadPadding:
            return "[RadioTTAS] Non-stock lock rejected: MPMC pause detour is not CC-padded.";
        case DetourIssue::RelayPage:
            return "[RadioTTAS] Non-stock lock rejected: MPMC pause detour target is neither runner code nor a private executable relay page.";
        case DetourIssue::RelayBody:
            return "[RadioTTAS] Non-stock lock rejected: MPMC pause relay is unreadable or lacks the pinned indirect-jump form.";
        case DetourIssue::FinalTarget:
            return "[RadioTTAS] Non-stock lock rejected: MPMC pause relay does not end in executable runner code.";
        default:
            return "[RadioTTAS] Non-stock lock rejected: unknown MPMC pause detour failure.";
    }
}

// Validates the pinned LMB spin-fix layout.  A non-null result is a diagnostic
// for the first failed safety check.  This function never writes memory.
inline const char* layoutError(uintptr_t titleBase, uintptr_t entry,
                               uintptr_t queueEntry, HMODULE runner) {
    if (!titleBase) {
        return "[RadioTTAS] Non-stock lock rejected: title image base is unavailable.";
    }
    if (!runner) {
        return "[RadioTTAS] Non-stock lock rejected: LMB runner module is unavailable.";
    }
    if (reinterpret_cast<uintptr_t>(runner) == titleBase) {
        return "[RadioTTAS] Non-stock lock rejected: runner and title image are not separate modules.";
    }
    if (entry != titleBase + 0x4b40 || queueEntry != titleBase + 0x4d9da60) {
        return "[RadioTTAS] Non-stock lock rejected: patch sites are not at the pinned LMB title RVAs.";
    }

    const DetourResult lockDetour = resolveDetour<12>(entry, runner);
    if (lockDetour.issue != DetourIssue::None) {
        return lockDetourMessage(lockDetour.issue);
    }
    const DetourResult queueDetour = resolveDetour<8>(queueEntry, runner);
    if (queueDetour.issue != DetourIssue::None) {
        return queueDetourMessage(queueDetour.issue);
    }
    if (lockDetour.finalTarget == queueDetour.finalTarget) {
        return "[RadioTTAS] Non-stock lock rejected: TTAS lock and MPMC pause detours resolve to the same destination.";
    }

    uint8_t tail[sizeof(kStockLockTail)] = {};
    if (!readValue(entry + 12, tail)) {
        return "[RadioTTAS] Non-stock lock rejected: displaced enter-lock tail is unreadable.";
    }
    if (std::memcmp(tail, kStockLockTail, sizeof(tail)) == 0) {
        return "[RadioTTAS] Non-stock lock rejected: LMB detours are present but the pinned TLS rewrite is missing.";
    }
    if (std::memcmp(tail, kUnchangedTailBeforeTls,
                    sizeof(kUnchangedTailBeforeTls)) != 0 ||
        std::memcmp(tail + kTlsSiteInTail + kTlsLoadLength,
                    kUnchangedTailAfterTls,
                    sizeof(kUnchangedTailAfterTls)) != 0) {
        return "[RadioTTAS] Non-stock lock rejected: original enter-lock bytes outside the pinned TLS instruction differ.";
    }

    const uint8_t* site = tail + kTlsSiteInTail;
    if (site[0] != 0xE8) {
        return "[RadioTTAS] Non-stock lock rejected: rewritten TLS site is not an E8 near call.";
    }
    if (std::memcmp(site + 5, kTlsRewritePadding,
                    sizeof(kTlsRewritePadding)) != 0) {
        return "[RadioTTAS] Non-stock lock rejected: rewritten TLS call padding is not 0F 1F 40 00.";
    }
    int32_t tlsRelative = 0;
    std::memcpy(&tlsRelative, site + 1, sizeof(tlsRelative));
    const int64_t thunkSigned =
        static_cast<int64_t>(entry + kTlsSiteInEntry + 5) +
        static_cast<int64_t>(tlsRelative);
    if (thunkSigned <= 0) {
        return "[RadioTTAS] Non-stock lock rejected: TLS thunk target is outside the user address space.";
    }
    const uintptr_t thunk = static_cast<uintptr_t>(thunkSigned);
    if (!privateExecutableRange(thunk, kTlsThunkLength, true)) {
        return "[RadioTTAS] Non-stock lock rejected: TLS thunk target is not the start of a private PAGE_EXECUTE_READ allocation.";
    }

    uint8_t code[kTlsThunkLength] = {};
    if (!readValue(thunk, code) ||
        std::memcmp(code, kTlsThunkPrefix, sizeof(kTlsThunkPrefix)) != 0 ||
        code[kTlsThunkLength - 1] != 0xC3) {
        return "[RadioTTAS] Non-stock lock rejected: TLS thunk code differs from the pinned LMB thunk.";
    }
    uint32_t tlsSlotOffset = 0;
    std::memcpy(&tlsSlotOffset, code + sizeof(kTlsThunkPrefix),
                sizeof(tlsSlotOffset));
    uint32_t titleIndex = 0;
    if (const char* problem = titleTlsIndex(titleBase, titleIndex)) {
        return problem;
    }
    if (static_cast<uint64_t>(titleIndex) * 8 != tlsSlotOffset) {
        return "[RadioTTAS] Non-stock lock rejected: TLS thunk offset does not match the title image's live TLS index.";
    }
    return nullptr;
}

// Kept as a boolean convenience for callers that already hold validated
// modules; the plugin uses rejection(), which also checks the host policy.
inline bool layout(uintptr_t titleBase, uintptr_t entry, uintptr_t queueEntry,
                   HMODULE runner) {
    return layoutError(titleBase, entry, queueEntry, runner) == nullptr;
}

// Returns nullptr for the stock layout or exactly one verified LMB layout.
// Any non-stock layout fails closed with a specific reason, which the plugin
// writes to ViceHook.log before declining to arm.
inline const char* rejection(uintptr_t titleBase, uintptr_t entry,
                              uintptr_t queueEntry, const wchar_t* iniPath) {
    if (!allowReplacement(iniPath)) {
        return "[RadioTTAS] Non-stock lock rejected: SpinlockCompatibility is not Auto or the configuration is unavailable.";
    }
    if (!titleBase) {
        return "[RadioTTAS] Non-stock lock rejected: title image base is unavailable.";
    }
    if (entry != titleBase + 0x4b40 || queueEntry != titleBase + 0x4d9da60) {
        return "[RadioTTAS] Non-stock lock rejected: patch sites are not at the pinned LMB title RVAs.";
    }

    HMODULE runner = GetModuleHandleW(nullptr);
    if (!runner) {
        return "[RadioTTAS] Non-stock lock rejected: LMB runner module is unavailable.";
    }
    if (reinterpret_cast<uintptr_t>(runner) == titleBase) {
        return "[RadioTTAS] Non-stock lock rejected: runner and title image are not separate modules.";
    }

    wchar_t modulePath[32768] = {};
    DWORD length = GetModuleFileNameW(nullptr, modulePath,
                                      static_cast<DWORD>(std::size(modulePath)));
    if (!length || length >= std::size(modulePath)) {
        return "[RadioTTAS] Non-stock lock rejected: LMB runner path is unavailable.";
    }
    if (!pinnedRunner(modulePath) ||
        !fileDigestMatches(modulePath, kPinnedRunnerSha256)) {
        return "[RadioTTAS] Non-stock lock rejected: runner image path or SHA-256 does not match the pinned LMB 0.7.0-experimental x86-64-v3 runner.";
    }

    HMODULE titleModule = nullptr;
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if (!GetModuleHandleExW(flags, reinterpret_cast<LPCWSTR>(titleBase),
                            &titleModule) ||
        titleModule == nullptr ||
        reinterpret_cast<uintptr_t>(titleModule) != titleBase) {
        return "[RadioTTAS] Non-stock lock rejected: title address is not the base of a separately loaded module.";
    }
    length = GetModuleFileNameW(titleModule, modulePath,
                                static_cast<DWORD>(std::size(modulePath)));
    if (!length || length >= std::size(modulePath)) {
        return "[RadioTTAS] Non-stock lock rejected: title image path is unavailable.";
    }
    if (!pinnedTitle(modulePath) ||
        !fileDigestMatches(modulePath, kPinnedTitleSha256)) {
        return "[RadioTTAS] Non-stock lock rejected: title image path or SHA-256 does not match the pinned cached LMB title.";
    }

    return layoutError(titleBase, entry, queueEntry, runner);
}

}  // namespace larp_lock
