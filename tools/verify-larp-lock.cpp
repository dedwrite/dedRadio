// Offline verification for LarpLock revision 2.
//
// This program never starts or attaches to the game.  For the layout tests it
// maps the pinned cached title image as a separate, non-executing data module
// (DONT_RESOLVE_DLL_REFERENCES), patches only that private process mapping,
// allocates real private RW->RX pages near it, and runs the production
// validator against the actual separate title/LMB-runner relationship.

#include "../src/radio-trial/LarpLock.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>

static int failures = 0;
static int checks = 0;

#define CHECK(value) do { \
    ++checks; \
    if (!(value)) { \
        std::printf("FAIL line %d: %s\n", __LINE__, #value); \
        ++failures; \
    } \
} while (0)

static volatile int sink = 0;
__declspec(noinline) static void runnerTargetA() { sink = 0x1111; }
__declspec(noinline) static void runnerTargetB() {
    sink ^= 0x2222;
    sink += 0x51;
}

static bool setProtect(void* address, SIZE_T size, DWORD protection, DWORD* old) {
    DWORD ignored = 0;
    return VirtualProtect(address, size, protection, old ? old : &ignored) != 0;
}

static uint8_t* allocateNear(uintptr_t titleBase, unsigned slot) {
    const uintptr_t floor = 0x100000000ull;
    const uintptr_t top = titleBase & ~static_cast<uintptr_t>(0xffff);
    for (unsigned k = slot; k < slot + 768; ++k) {
        const uintptr_t distance = static_cast<uintptr_t>(k) * 0x10000ull;
        if (top <= floor || distance >= top - floor) break;
        void* page = VirtualAlloc(reinterpret_cast<LPVOID>(top - distance), 0x1000,
                                  MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (page) return static_cast<uint8_t*>(page);
    }
    return nullptr;
}

static bool directRelative(uint8_t* site, const uint8_t* destination,
                           int32_t& displacement) {
    const int64_t delta = reinterpret_cast<intptr_t>(destination) -
                          static_cast<int64_t>(reinterpret_cast<uintptr_t>(site) + 5);
    if (delta < INT32_MIN || delta > INT32_MAX) return false;
    displacement = static_cast<int32_t>(delta);
    return true;
}

static bool writeNearJump(uint8_t* site, size_t length, uint8_t* destination) {
    int32_t relative = 0;
    if (!directRelative(site, destination, relative)) return false;
    std::memset(site, 0xCC, length);
    site[0] = 0xE9;
    std::memcpy(site + 1, &relative, sizeof(relative));
    return true;
}

static bool writeNearCall(uint8_t* site, uint8_t* destination) {
    int32_t relative = 0;
    if (!directRelative(site, destination, relative)) return false;
    site[0] = 0xE8;
    std::memcpy(site + 1, &relative, sizeof(relative));
    std::memcpy(site + 5, larp_lock::kTlsRewritePadding,
                sizeof(larp_lock::kTlsRewritePadding));
    return true;
}

static void writeRelayBytes(uint8_t* relay, uintptr_t destination) {
    std::memset(relay, 0, larp_lock::kDetourRelayLength);
    std::memcpy(relay, larp_lock::kDetourRelayPrefix,
                sizeof(larp_lock::kDetourRelayPrefix));
    const uint64_t value = static_cast<uint64_t>(destination);
    std::memcpy(relay + sizeof(larp_lock::kDetourRelayPrefix), &value,
                sizeof(value));
}

static void buildThunk(uint8_t* destination, uint32_t tlsIndex) {
    std::memset(destination, 0x90, larp_lock::kTlsThunkLength);
    std::memcpy(destination, larp_lock::kTlsThunkPrefix,
                sizeof(larp_lock::kTlsThunkPrefix));
    const uint32_t displacement = tlsIndex * 8u;
    std::memcpy(destination + sizeof(larp_lock::kTlsThunkPrefix),
                &displacement, sizeof(displacement));
    destination[larp_lock::kTlsThunkLength - 1] = 0xC3;
}

static bool writeRxPage(void* page, const void* bytes, size_t length,
                        size_t offset = 0) {
    DWORD old = 0;
    if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READWRITE, &old)) return false;
    std::memcpy(static_cast<uint8_t*>(page) + offset, bytes, length);
    const bool restored = VirtualProtect(page, 0x1000, old, &old) != 0;
    return restored;
}

static void expectRejected(const char* what, const char* reason,
                           const char* contains = nullptr) {
    ++checks;
    if (!reason) {
        std::printf("FAIL %s: unexpectedly accepted\n", what);
        ++failures;
        return;
    }
    if (contains && std::strstr(reason, contains) == nullptr) {
        std::printf("FAIL %s: reason '%s' did not contain '%s'\n", what,
                    reason, contains);
        ++failures;
    }
}

static void expectAccepted(const char* what, const char* reason) {
    ++checks;
    if (reason) {
        std::printf("FAIL %s: rejected with '%s'\n", what, reason);
        ++failures;
    }
}

static bool writeConfig(const wchar_t* path, const char* text) {
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"wb") != 0 || !file) return false;
    const bool wrote = std::fputs(text, file) >= 0;
    std::fclose(file);
    return wrote;
}

static bool writeConfigUtf16(const wchar_t* path, const char* text) {
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"wb") != 0 || !file) return false;
    const unsigned char bom[2] = {0xFF, 0xFE};
    bool wrote = std::fwrite(bom, 1, sizeof(bom), file) == sizeof(bom);
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
         wrote && *p; ++p) {
        const unsigned char unit[2] = {*p, 0};
        wrote = std::fwrite(unit, 1, sizeof(unit), file) == sizeof(unit);
    }
    const bool closed = std::fclose(file) == 0;
    return wrote && closed;
}

static std::wstring defaultTitlePath() {
    wchar_t local[32768] = {};
    const DWORD length = GetEnvironmentVariableW(
        L"LOCALAPPDATA", local, static_cast<DWORD>(std::size(local)));
    if (!length || length >= std::size(local)) return {};
    return std::wstring(local, length) +
           L"\\larp-more-better\\cache-v07\\images\\larp-image-b99f876b74d4a77f.dll";
}

int wmain(int argc, wchar_t** argv) {
    using namespace larp_lock;
    std::printf("LarpLock revision 2 offline verification\n");

    std::wstring runnerPath;
    std::wstring titlePath = defaultTitlePath();
    std::wstring externalConfig;
    std::vector<std::wstring> rejectedPaths;
    for (int i = 1; i < argc; ++i) {
        if (std::wcscmp(argv[i], L"--runner") == 0 && i + 1 < argc) {
            runnerPath = argv[++i];
        } else if (std::wcscmp(argv[i], L"--title-image") == 0 && i + 1 < argc) {
            titlePath = argv[++i];
        } else if (std::wcscmp(argv[i], L"--compat-config") == 0 &&
                   i + 1 < argc) {
            externalConfig = argv[++i];
        } else if ((std::wcscmp(argv[i], L"--reject") == 0 ||
                    std::wcscmp(argv[i], L"--reject-next") == 0) && i + 1 < argc) {
            rejectedPaths.emplace_back(argv[++i]);
        } else {
            std::printf("FAIL unknown argument: %ls\n", argv[i]);
            ++failures;
        }
    }

    // Configuration policy and path pin checks.
    const wchar_t* configDir = L"lock-test-config";
    CreateDirectoryW(configDir, nullptr);
    const std::wstring config = std::wstring(configDir) + L"\\SpotifyRadio.ini";
    // Production INI shape: UTF-16LE BOM, CRLF, unrelated Mode= settings, and
    // the explicit opt-in under [Compatibility].  Source selection must never
    // be confused with the compatibility policy.
    CHECK(writeConfigUtf16(
        config.c_str(),
        "[SpotifyRadio]\r\nMode=ytmdesktop\r\n[Playback]\r\nMode=Auto\r\n"
        "[Compatibility]\r\nMetadataBackend=LayoutRefresh\r\n"
        "SpinlockCompatibility=Auto\r\n[Controls]\r\nMode=StockOnly\r\n"));
    CHECK(allowReplacement(config.c_str()));
    CHECK(writeConfigUtf16(
        config.c_str(),
        "[General]\r\nMode=Auto\r\n[Compatibility]\r\n"
        "SpinlockCompatibility = \"auto\"\r\n"));
    CHECK(allowReplacement(config.c_str()));
    CHECK(writeConfigUtf16(
        config.c_str(), "[Compatibility]\nspinlockcompatibility=auto\n"));
    CHECK(allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(), "[Lock]\r\nMode=Auto\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(), "Mode=Auto\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(),
                      "[Compatibility]\r\nMode=Auto\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(),
                      "[Other]\r\nSpinlockCompatibility=Auto\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(),
                      "[Compatibility]\r\nSpinlockCompatibility=StockOnly\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(),
                      "[Compatibility]\r\nSpinlockCompatibility=Unknown\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(),
                      "[Compatibility]\r\nSpinlockCompatibility=\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(writeConfig(config.c_str(), "[Compatibility]\r\n"));
    CHECK(!allowReplacement(config.c_str()));
    CHECK(!allowReplacement(nullptr));
    CHECK(!allowReplacement(L""));
    CHECK(!allowReplacement(L"missing-directory\\SpotifyRadio.ini"));
    if (!externalConfig.empty()) {
        CHECK(allowReplacement(externalConfig.c_str()));
    }

    wchar_t self[32768] = {};
    CHECK(GetModuleFileNameW(nullptr, self, static_cast<DWORD>(std::size(self))) > 0);
    CHECK(!pinnedRunner(self));
    CHECK(!pinnedTitle(self));
    CHECK(!pinnedRunner(L"C:\\temp\\mods\\larp.exe"));
    CHECK(!pinnedRunner(L"C:\\temp\\LarpMoreBetter-0.7.0-experimental\\cache-v07\\larp.exe"));
    int pinnedRunnerCount = 0;
    if (!runnerPath.empty()) {
        CHECK(pinnedRunner(runnerPath.c_str()));
        CHECK(fileDigestMatches(runnerPath.c_str(), kPinnedRunnerSha256));
        ++pinnedRunnerCount;
    }
    for (const auto& path : rejectedPaths) {
        CHECK(!pinnedRunner(path.c_str()));
        CHECK(!fileDigestMatches(path.c_str(), kPinnedRunnerSha256));
    }
    CHECK(!fileDigestMatches(runnerPath.empty() ? self : runnerPath.c_str(),
                             "0000000000000000000000000000000000000000000000000000000000000000"));
    CHECK(!fileDigestMatches(L"missing-runner.exe", kPinnedRunnerSha256));
    std::printf("runner path positives=%d, negative paths=%d\n",
                pinnedRunnerCount, static_cast<int>(rejectedPaths.size()));

    CHECK(GetFileAttributesW(titlePath.c_str()) != INVALID_FILE_ATTRIBUTES);
    CHECK(fileDigestMatches(titlePath.c_str(), kPinnedTitleSha256));
    CHECK(pinnedTitle(titlePath.c_str()));

    CHECK(writeConfig(
        config.c_str(),
        "[SpotifyRadio]\r\nMode=ytmdesktop\r\n[Compatibility]\r\n"
        "SpinlockCompatibility=StockOnly\r\n"));
    expectRejected("rejection must honor StockOnly before host checks",
                   rejection(0x1000, 0x1000, 0x2000, config.c_str()),
                   "SpinlockCompatibility");
    CHECK(writeConfigUtf16(
        config.c_str(),
        "[SpotifyRadio]\r\nMode=ytmdesktop\r\n[Compatibility]\r\n"
        "MetadataBackend=LayoutRefresh\r\nSpinlockCompatibility=Auto\r\n"));

    // Runner/title separation and executable-memory primitives.
    HMODULE host = GetModuleHandleW(nullptr);
    CHECK(host != nullptr);
    const uintptr_t hostBase = reinterpret_cast<uintptr_t>(host);
    const uintptr_t targetA = reinterpret_cast<uintptr_t>(&runnerTargetA);
    const uintptr_t targetB = reinterpret_cast<uintptr_t>(&runnerTargetB);
    CHECK(targetA != targetB);
    CHECK(executableImage(targetA, host));
    CHECK(executableImage(targetB, host));
    CHECK(!executableImage(reinterpret_cast<uintptr_t>(&failures), host));
    CHECK(!executableImage(0, host));
    CHECK(!executableImage(targetA, nullptr));

    // Map the real cached title as a data-only DLL in this verifier process.
    HMODULE title = LoadLibraryExW(titlePath.c_str(), nullptr,
                                   DONT_RESOLVE_DLL_REFERENCES);
    CHECK(title != nullptr);
    if (!title) {
        std::printf("FATAL: could not map title image as offline fixture: Win32=%lu\n",
                    GetLastError());
        return 2;
    }
    const uintptr_t titleBase = reinterpret_cast<uintptr_t>(title);
    CHECK(titleBase != hostBase);
    wchar_t mappedTitlePath[32768] = {};
    CHECK(GetModuleFileNameW(title, mappedTitlePath,
                             static_cast<DWORD>(std::size(mappedTitlePath))) > 0);
    CHECK(pinnedTitle(mappedTitlePath));

    uint8_t* const lockBytes = reinterpret_cast<uint8_t*>(titleBase + 0x4b40);
    uint8_t* const queueBytes = reinterpret_cast<uint8_t*>(titleBase + 0x4d9da60);
    const uintptr_t entry = reinterpret_cast<uintptr_t>(lockBytes);
    const uintptr_t queueEntry = reinterpret_cast<uintptr_t>(queueBytes);
    CHECK(executableImage(entry, title));
    CHECK(executableImage(queueEntry, title));
    CHECK(!executableImage(entry, host));
    CHECK(!executableImage(targetA, title));

    CHECK(std::memcmp(lockBytes, kStockLockEntry, sizeof(kStockLockEntry)) == 0);
    CHECK(std::memcmp(queueBytes, kStockQueueEntry, sizeof(kStockQueueEntry)) == 0);
    CHECK(std::memcmp(lockBytes + 12, kStockLockTail, sizeof(kStockLockTail)) == 0);

    DWORD entryOld = 0;
    DWORD queueOld = 0;
    CHECK(setProtect(lockBytes, 64, PAGE_EXECUTE_READWRITE, &entryOld));
    CHECK(setProtect(queueBytes, sizeof(kStockQueueEntry), PAGE_EXECUTE_READWRITE, &queueOld));

    // The stock arm needs only the original 16-byte entry, and every byte is
    // significant.  The real title supplies that entry.
    CHECK(stock(entry));
    for (size_t i = 0; i < sizeof(kStockLockEntry); ++i) {
        lockBytes[i] ^= 0x01;
        CHECK(!stock(entry));
        lockBytes[i] ^= 0x01;
    }
    CHECK(stock(entry));

    // LMB TLS runtime state: real PE headers/TLS directory, a private RX thunk
    // allocation at its start, and a live TLS index stored in title .data.
    uint32_t* const liveTlsIndex =
        reinterpret_cast<uint32_t*>(titleBase + 0x6e08b2c);
    const uint32_t originalIndex = *liveTlsIndex;
    DWORD indexOld = 0;
    CHECK(setProtect(liveTlsIndex, sizeof(*liveTlsIndex), PAGE_READWRITE, &indexOld));
    constexpr uint32_t kTestIndex = 17;
    *liveTlsIndex = kTestIndex;
    uint32_t observedIndex = 0;
    CHECK(titleTlsIndex(titleBase, observedIndex) == nullptr && observedIndex == kTestIndex);

    uint8_t* const thunkPage = allocateNear(titleBase, 1);
    uint8_t* const relayPage = allocateNear(titleBase, 2);
    CHECK(thunkPage != nullptr);
    CHECK(relayPage != nullptr);
    if (!thunkPage || !relayPage) return 2;
    CHECK(thunkPage != relayPage);
    CHECK((reinterpret_cast<uintptr_t>(thunkPage) & 0xffff) != 0 ||
          thunkPage != nullptr);
    CHECK(reinterpret_cast<uintptr_t>(thunkPage) < titleBase);
    CHECK(reinterpret_cast<uintptr_t>(relayPage) < titleBase);

    uint8_t thunkCode[kTlsThunkLength] = {};
    buildThunk(thunkCode, kTestIndex);
    std::memcpy(thunkPage, thunkCode, sizeof(thunkCode));
    constexpr size_t kRelaySlot = 0x660;
    uint8_t* const lockRelay = relayPage + kRelaySlot;
    uint8_t* const queueRelay = relayPage + 0x690;
    writeRelayBytes(lockRelay, targetA);
    writeRelayBytes(queueRelay, targetB);
    CHECK(setProtect(thunkPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    CHECK(privateExecutableRange(reinterpret_cast<uintptr_t>(thunkPage),
                                 kTlsThunkLength, true));
    CHECK(!privateExecutableRange(reinterpret_cast<uintptr_t>(lockRelay),
                                  kDetourRelayLength, true));
    CHECK(privateExecutableRange(reinterpret_cast<uintptr_t>(lockRelay),
                                 kDetourRelayLength, false));

    // First prove the actual LMB detours without TLS are rejected, then add
    // the exact TLS call rewrite and accept the real separate-module layout.
    CHECK(writeNearJump(lockBytes, 12, lockRelay));
    CHECK(writeNearJump(queueBytes, 8, queueRelay));
    CHECK(!stock(entry));
    expectRejected("LMB detours without TLS rewrite",
                   layoutError(titleBase, entry, queueEntry, host), "TLS rewrite is missing");
    CHECK(writeNearCall(lockBytes + kTlsSiteInEntry, thunkPage));
    expectAccepted("actual separate title + runner layout with RX relays and TLS thunk",
                   layoutError(titleBase, entry, queueEntry, host));
    CHECK(layout(titleBase, entry, queueEntry, host));

    // The non-stock path must require the runner to be separate.  The real
    // title is not the process host, and the verifier executable is not the
    // pinned LMB runner, so rejection() must fail closed here.
    expectRejected("runner must be a different module than title",
                   layoutError(titleBase, entry, queueEntry, title), "not separate modules");
    expectRejected("null runner",
                   layoutError(titleBase, entry, queueEntry, nullptr), "runner module");
    expectRejected("entry RVA must be pinned",
                   layoutError(titleBase, entry + 1, queueEntry, host), "pinned LMB title RVAs");
    expectRejected("queue RVA must be pinned",
                   layoutError(titleBase, entry, queueEntry + 1, host), "pinned LMB title RVAs");
    expectRejected("rejection in non-pinned verifier",
                   rejection(titleBase, entry, queueEntry, config.c_str()),
                   "runner image path or SHA-256");

    // Unaffected lock-tail bytes remain enforced (6 before and 21 after the
    // nine-byte TLS instruction).
    for (size_t i = 0; i < sizeof(kStockLockTail); ++i) {
        const bool rewritten = i >= kTlsSiteInTail &&
                               i < kTlsSiteInTail + kTlsLoadLength;
        if (rewritten) continue;
        lockBytes[12 + i] ^= 0x01;
        expectRejected("unaffected enter-lock tail byte",
                       layoutError(titleBase, entry, queueEntry, host),
                       "outside the pinned TLS instruction differ");
        lockBytes[12 + i] ^= 0x01;
    }
    expectAccepted("tail restored", layoutError(titleBase, entry, queueEntry, host));

    // Every byte of the nine-byte TLS rewrite matters: opcode, rel32, padding.
    uint8_t tlsSiteCopy[kTlsLoadLength] = {};
    std::memcpy(tlsSiteCopy, lockBytes + kTlsSiteInEntry, sizeof(tlsSiteCopy));
    for (size_t i = 0; i < sizeof(tlsSiteCopy); ++i) {
        lockBytes[kTlsSiteInEntry + i] ^= 0x01;
        expectRejected("any corrupted TLS rewrite byte",
                       layoutError(titleBase, entry, queueEntry, host));
        lockBytes[kTlsSiteInEntry + i] ^= 0x01;
    }
    expectAccepted("TLS rewrite restored", layoutError(titleBase, entry, queueEntry, host));

    // Private executable memory properties for the TLS thunk.
    DWORD memoryOld = 0;
    CHECK(setProtect(thunkPage, 0x1000, PAGE_READWRITE, &memoryOld));
    expectRejected("TLS thunk in RW non-executable page",
                   layoutError(titleBase, entry, queueEntry, host),
                   "PAGE_EXECUTE_READ allocation");
    CHECK(setProtect(thunkPage, 0x1000, PAGE_EXECUTE_READWRITE, &memoryOld));
    expectRejected("TLS thunk in RWX page",
                   layoutError(titleBase, entry, queueEntry, host),
                   "PAGE_EXECUTE_READ allocation");
    CHECK(setProtect(thunkPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectAccepted("TLS thunk RX restored", layoutError(titleBase, entry, queueEntry, host));

    // A TLS thunk must start at its allocation, not merely be RX somewhere.
    CHECK(writeRxPage(thunkPage, thunkCode, sizeof(thunkCode), 0x20));
    CHECK(writeNearCall(lockBytes + kTlsSiteInEntry, thunkPage + 0x20));
    expectRejected("TLS thunk at interior of RX allocation",
                   layoutError(titleBase, entry, queueEntry, host),
                   "start of a private PAGE_EXECUTE_READ allocation");
    CHECK(writeNearCall(lockBytes + kTlsSiteInEntry, thunkPage));
    expectAccepted("TLS thunk at allocation start restored",
                   layoutError(titleBase, entry, queueEntry, host));

    // Every thunk byte is significant, and its immediate must match the live
    // OS-assigned TLS index read from the title image.
    for (size_t i = 0; i < sizeof(thunkCode); ++i) {
        uint8_t mutated[kTlsThunkLength] = {};
        std::memcpy(mutated, thunkCode, sizeof(mutated));
        mutated[i] ^= 0x01;
        CHECK(writeRxPage(thunkPage, mutated, sizeof(mutated)));
        expectRejected("any corrupted TLS thunk byte",
                       layoutError(titleBase, entry, queueEntry, host));
        CHECK(writeRxPage(thunkPage, thunkCode, sizeof(thunkCode)));
    }
    expectAccepted("TLS thunk restored", layoutError(titleBase, entry, queueEntry, host));

    *liveTlsIndex = kTestIndex + 1;
    expectRejected("title TLS index mismatch",
                   layoutError(titleBase, entry, queueEntry, host),
                   "does not match the title image's live TLS index");
    *liveTlsIndex = 0;
    expectRejected("zero title TLS index",
                   layoutError(titleBase, entry, queueEntry, host),
                   "uninitialised");
    *liveTlsIndex = kTestIndex;
    expectAccepted("title TLS index restored",
                   layoutError(titleBase, entry, queueEntry, host));

    // Detour opcode and padding at both sites.
    lockBytes[0] = 0x90;
    expectRejected("lock detour missing E9",
                   layoutError(titleBase, entry, queueEntry, host), "does not start with an E9");
    lockBytes[0] = 0xE9;
    for (size_t i = 5; i < 12; ++i) {
        lockBytes[i] ^= 0x01;
        expectRejected("lock detour non-CC padding",
                       layoutError(titleBase, entry, queueEntry, host), "not CC-padded");
        lockBytes[i] ^= 0x01;
    }
    queueBytes[0] = 0x90;
    expectRejected("queue detour missing E9",
                   layoutError(titleBase, entry, queueEntry, host), "does not start with an E9");
    queueBytes[0] = 0xE9;
    for (size_t i = 5; i < 8; ++i) {
        queueBytes[i] ^= 0x01;
        expectRejected("queue detour non-CC padding",
                       layoutError(titleBase, entry, queueEntry, host), "not CC-padded");
        queueBytes[i] ^= 0x01;
    }
    expectAccepted("detour padding restored", layoutError(titleBase, entry, queueEntry, host));

    // Detour relays must be private RX, contain the exact indirect-jump form,
    // and ultimately land in executable code of the separate runner module.
    CHECK(writeNearJump(lockBytes, 12, thunkPage));
    expectRejected("lock detour to non-relay RX helper page",
                   layoutError(titleBase, entry, queueEntry, host),
                   "lacks the pinned indirect-jump form");
    CHECK(writeNearJump(lockBytes, 12, lockBytes));
    expectRejected("lock detour into title image",
                   layoutError(titleBase, entry, queueEntry, host),
                   "neither runner code nor a private executable relay page");
    CHECK(writeNearJump(lockBytes, 12, lockRelay));
    CHECK(writeNearJump(queueBytes, 8, queueRelay));
    expectAccepted("lock detour restored", layoutError(titleBase, entry, queueEntry, host));

    CHECK(setProtect(relayPage, 0x1000, PAGE_READWRITE, &memoryOld));
    expectRejected("relay page must be RX",
                   layoutError(titleBase, entry, queueEntry, host),
                   "neither runner code nor a private executable relay page");
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectAccepted("relay RX restored", layoutError(titleBase, entry, queueEntry, host));

    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READWRITE, &memoryOld));
    lockRelay[0] = 0x90;
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectRejected("broken lock relay opcode",
                   layoutError(titleBase, entry, queueEntry, host),
                   "lacks the pinned indirect-jump form");
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READWRITE, &memoryOld));
    writeRelayBytes(lockRelay, static_cast<uintptr_t>(reinterpret_cast<uintptr_t>(&failures)));
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectRejected("lock relay to non-executable host data",
                   layoutError(titleBase, entry, queueEntry, host),
                   "does not end in executable runner code");
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READWRITE, &memoryOld));
    writeRelayBytes(lockRelay, targetA);
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectAccepted("lock relay restored", layoutError(titleBase, entry, queueEntry, host));

    // Both detours must resolve to distinct runner hooks.
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READWRITE, &memoryOld));
    writeRelayBytes(queueRelay, targetA);
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectRejected("two relays resolve to one runner hook",
                   layoutError(titleBase, entry, queueEntry, host),
                   "same destination");
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READWRITE, &memoryOld));
    writeRelayBytes(queueRelay, targetB);
    CHECK(setProtect(relayPage, 0x1000, PAGE_EXECUTE_READ, nullptr));
    expectAccepted("distinct relay destinations restored",
                   layoutError(titleBase, entry, queueEntry, host));

    // Direct E9 destinations are supported when the runner function is within
    // rel32 range.  With the real title mapped at its live address the separate
    // verifier executable is normally farther than 2 GiB away, so exercise the
    // direct form only when that address relationship exists; never fake it by
    // allocating a page and calling it the runner.  Actual LMB uses relays and
    // both relay destinations are covered above.
    int32_t directA = 0;
    int32_t directB = 0;
    if (directRelative(lockBytes, reinterpret_cast<uint8_t*>(targetA), directA) &&
        directRelative(queueBytes, reinterpret_cast<uint8_t*>(targetB), directB)) {
        CHECK(writeNearJump(lockBytes, 12, reinterpret_cast<uint8_t*>(targetA)));
        CHECK(writeNearJump(queueBytes, 8, reinterpret_cast<uint8_t*>(targetB)));
        expectAccepted("direct jumps into distinct runner functions",
                       layoutError(titleBase, entry, queueEntry, host));
        CHECK(writeNearJump(queueBytes, 8, reinterpret_cast<uint8_t*>(targetA)));
        expectRejected("shared direct runner destination",
                       layoutError(titleBase, entry, queueEntry, host), "same destination");
        CHECK(writeNearJump(lockBytes, 12, lockRelay));
        CHECK(writeNearJump(queueBytes, 8, queueRelay));
        expectAccepted("real relay layout restored",
                       layoutError(titleBase, entry, queueEntry, host));
    } else {
        std::printf("NOTE direct E9 branch skipped: runner test functions are outside rel32 range of this title mapping; actual relay layout remains covered.\n");
    }

    // The verifier never writes the title cache on disk: all patches above
    // were private copy-on-write pages.  Rehash after restoring protections.
    *liveTlsIndex = originalIndex;
    CHECK(setProtect(liveTlsIndex, sizeof(*liveTlsIndex), indexOld, nullptr));
    CHECK(setProtect(lockBytes, 64, entryOld, nullptr));
    CHECK(setProtect(queueBytes, sizeof(kStockQueueEntry), queueOld, nullptr));
    CHECK(setProtect(thunkPage, 0x1000, PAGE_READWRITE, nullptr));
    CHECK(setProtect(relayPage, 0x1000, PAGE_READWRITE, nullptr));
    CHECK(VirtualFree(thunkPage, 0, MEM_RELEASE) != 0);
    CHECK(VirtualFree(relayPage, 0, MEM_RELEASE) != 0);
    CHECK(FreeLibrary(title) != 0);
    CHECK(fileDigestMatches(titlePath.c_str(), kPinnedTitleSha256));

    DeleteFileW(config.c_str());
    RemoveDirectoryW(configDir);

    if (failures) {
        std::printf("LarpLock revision 2 verification FAILED: %d failure(s) in %d checks.\n",
                    failures, checks);
        return 1;
    }
    std::printf("PASS: all %d checks passed (stock + exact LMB separate-module/TLS layout).\n",
                checks);
    return 0;
}
