#pragma once
#include "IsolationPolicy.h"
#include "ModuleDirectory.h"
#include <mutex>
#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cwchar>
#include <string_view>
#include <algorithm>

// Mutes only the dedicated endpoint that the selected desktop provider is
// already using. The original mute bit is journaled before the first change;
// volume is never touched and the Windows default device is never changed.
// A tiny watchdog copy of the helper restores the endpoint if this process is
// terminated before it can run its normal cleanup.
class SourceIsolation {
public:
    enum class LeaseState { Inactive, Applied, AlreadyMuted, Blocked, Unsupported };

    struct Survey {
        bool present = false;
        bool muted = false;
        bool isDefault = false;
        bool providerActive = false;
        bool sessionsComplete = false;
        unsigned foreignActive = 0;
        unsigned ownActive = 0;
    };

    SourceIsolation(const wchar_t* settings, const AudioSource& source, bool allowWatchdog = true,
                    bool logNotices = true)
        : source_(source), allowWatchdog_(allowWatchdog), log_(logNotices) {
        enabled_ = GetPrivateProfileIntW(L"AudioRouting", L"AutoIsolateSource", 1, settings) != 0;
        supported_ = source.mode == AudioSource::Mode::Spotify || source.mode == AudioSource::Mode::YTMusicDesktop;
        std::wstring path(settings ? settings : L"");
        const auto slash = path.find_last_of(L"\\/");
        journal_ = (slash == std::wstring::npos ? std::wstring() : path.substr(0, slash + 1)) +
            L"SpotifyAudioIsolationRecovery.ini";
        wchar_t exe[32768]{};
        const DWORD length = GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
        if (length && length < ARRAYSIZE(exe)) executable_.assign(exe, length);
    }

    SourceIsolation(const SourceIsolation&) = delete;
    SourceIsolation& operator=(const SourceIsolation&) = delete;

    ~SourceIsolation() {
        if (!leased_ && !journalPresent()) return;
        std::lock_guard<std::mutex> guard(mutex_);
        if (!leased_ && !journalPresent()) return;
        Microsoft::WRL::ComPtr<IMMDeviceEnumerator> devices;
        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&devices)))) {
            if (!leased_) recoverLocked(*devices.Get());
            else releaseLocked("helper exiting", *devices.Get());
        }
    }

    bool enabled() const { return enabled_; }
    bool watchdogStarted() const { return watchdog_ != nullptr; }
    const spotify_radio::IsolationDecision& decision() const { return decision_; }
    bool releaseSucceeded() const { return !leased_ && !journalPresent(); }
    const wchar_t* journalPath() const { return journal_.c_str(); }

    bool recover(IMMDeviceEnumerator& devices) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (leased_) return true;
        return recoverLocked(devices);
    }

    LeaseState ensure(IMMDeviceEnumerator& devices, const AudioRouting::Endpoints& route) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (!leased_) {
            // Never overwrite an unresolved journal: it may describe a mute we
            // still own on another (possibly temporarily disconnected) endpoint.
            if (!recoverLocked(devices) || journalPresent()) {
                decision_ = {spotify_radio::IsolationAction::Blocked, "previous_recovery_pending", "warning"};
                return LeaseState::Blocked;
            }
        }
        if (!supported_) {
            decision_ = {spotify_radio::IsolationAction::NotApplicable, "unsupported_source", "not-applicable"};
            return LeaseState::Unsupported;
        }
        if (leased_) {
            // If the route is still the same, keep the existing lease. A route
            // change is handled by audit()/release() in the capture loop.
            if (endpoint_ == route.sink) return applied_ ? LeaseState::Applied : LeaseState::AlreadyMuted;
            releaseLocked("route changed", devices);
        }
        Survey survey = surveyEndpoint(devices, route.sink, route.output);
        spotify_radio::IsolationFacts facts;
        facts.enabled = enabled_;
        facts.supportedSource = true;
        facts.sessionsComplete = route.sessionsComplete && survey.sessionsComplete;
        facts.configuredRoute = !route.sink.empty() && route.sink == route.observedAlternative &&
            route.targetProcess != 0 && route.otherProcess == 0;
        facts.isGameOutput = !route.sink.empty() && route.sink == route.output;
        facts.isDefault = survey.isDefault;
        facts.alreadyMuted = survey.muted;
        facts.providerActive = survey.providerActive;
        facts.foreignActive = survey.foreignActive != 0;
        decision_ = spotify_radio::decideIsolation(facts);
        switch (decision_.action) {
        case spotify_radio::IsolationAction::NotApplicable:
            return LeaseState::Unsupported;
        case spotify_radio::IsolationAction::Blocked:
        case spotify_radio::IsolationAction::Disabled:
            noticeLocked(std::string(decision_.mode) + ":" + decision_.reason + ":" + asciiOf(route.sink),
                decision_.action == spotify_radio::IsolationAction::Disabled
                    ? "[isolation] Automatic source isolation is disabled (AutoIsolateSource=0); captured playback may also be audible from the original output.\n"
                    : "[isolation] Warning: automatic source isolation skipped (%s); captured playback may also be audible from the original output. To avoid echo, keep the source endpoint unmuted only if you accept that warning, or mute that dedicated endpoint manually in Windows volume mixer (never the game output).\n",
                decision_.reason);
            return LeaseState::Blocked;
        case spotify_radio::IsolationAction::AlreadyMuted:
            leased_ = true;
            applied_ = false;
            endpoint_ = route.sink;
            originalMuted_ = true;
            if (log_) noticeLocked("already-muted:" + asciiOf(endpoint_),
                "[isolation] Source endpoint is already muted; no change was made.\n");
            return LeaseState::AlreadyMuted;
        case spotify_radio::IsolationAction::Apply:
            break;
        }

        // Persist first: a crash after this point leaves enough information for
        // the watchdog or the next helper start to unmute what we changed.
        if (!writeJournal(journal_, asciiOf(route.sink), GetCurrentProcessId())) {
            noticeLocked("journal-failed:" + asciiOf(route.sink),
                "[isolation] Warning: could not save the endpoint restore journal; the source endpoint was not muted.\n");
            decision_ = {spotify_radio::IsolationAction::Blocked, "journal_write_failed", "warning"};
            return LeaseState::Blocked;
        }
        if (!setEndpointMute(devices, route.sink, true)) {
            DeleteFileW(journal_.c_str());
            noticeLocked("mute-failed:" + asciiOf(route.sink),
                "[isolation] Warning: Windows did not allow muting the dedicated source endpoint; captured playback may also be audible.\n");
            decision_ = {spotify_radio::IsolationAction::Blocked, "endpoint_mute_failed", "warning"};
            return LeaseState::Blocked;
        }
        leased_ = true;
        applied_ = true;
        endpoint_ = route.sink;
        originalMuted_ = false;
        notice_.clear();
        if (!spawnWatchdogLocked()) {
            // Muting is allowed only with a crash-restore watchdog armed. If
            // it cannot start, undo our own change immediately and leave the
            // capture running without isolation.
            const bool undone = setEndpointMute(devices, route.sink, false);
            if (undone) DeleteFileW(journal_.c_str());
            leased_ = false;
            applied_ = false;
            endpoint_.clear();
            originalMuted_ = false;
            decision_ = {spotify_radio::IsolationAction::Blocked, "restore_watchdog_failed", "warning"};
            noticeLocked("watchdog-failed:" + asciiOf(route.sink), undone
                ? "[isolation] Warning: the crash-restore watchdog could not start; the temporary mute was undone and capture continues without isolation.\n"
                : "[isolation] Warning: the crash-restore watchdog could not start and the temporary mute could not be undone; keep the helper running or unmute the dedicated source endpoint manually.\n");
            return LeaseState::Blocked;
        }
        if (log_) std::printf("[isolation] Isolated the dedicated %ls endpoint (mute=1; volume unchanged; originalMute=0).\n",
            source_.mode == AudioSource::Mode::YTMusicDesktop ? L"YTMDesktop" : L"Spotify");
        return LeaseState::Applied;
    }

    // Called by the capture route checker. Returns false after restoring the
    // endpoint if ownership or exclusivity was lost.
    bool audit(IMMDeviceEnumerator& devices, const AudioRouting::Endpoints& current) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (!leased_) return true;
        if (current.sink != endpoint_ || current.output.empty() || !current.targetProcess || current.otherProcess) {
            releaseLocked("route changed", devices);
            return false;
        }
        const Survey survey = surveyEndpoint(devices, endpoint_, current.output);
        if (!survey.sessionsComplete || !survey.present) {
            releaseLocked("source endpoint disconnected", devices);
            return false;
        }
        if (!survey.providerActive || survey.foreignActive || survey.isDefault || endpoint_ == current.output) {
            releaseLocked("endpoint ownership changed", devices);
            return false;
        }
        if (!survey.muted) {
            // The user or another app changed the mute bit during our lease.
            // Only re-apply while all exclusivity checks above still pass.
            if (!setEndpointMute(devices, endpoint_, true)) {
                releaseLocked("could not keep endpoint muted", devices);
                return false;
            }
            if (log_) std::printf("[isolation] The dedicated source endpoint was unmuted externally; re-applied mute.\n");
        }
        return true;
    }

    bool release(const char* reason, IMMDeviceEnumerator* devices = nullptr) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (leased_) {
            if (!devices) {
                Microsoft::WRL::ComPtr<IMMDeviceEnumerator> created;
                if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                               IID_PPV_ARGS(&created)))) {
                    return releaseLocked(reason, *created.Get());
                }
                return false;
            }
            return releaseLocked(reason, *devices);
        }
        return devices ? recoverLocked(*devices) : !journalPresent();
    }

    // Invoked early in main() before stdout is redirected to the exclusive log.
    static int watchdogMain(int argc, char** argv) {
        if ((argc != 4 && argc != 5) || std::string_view(argv[1]) != "--restore-isolated-on-exit") return 2;
        const std::wstring parentText = asciiToWide(argv[2]);
        const std::wstring endpoint = asciiToWide(argv[3]);
        const std::wstring journalText = argc == 5 ? acpToWide(argv[4]) : std::wstring();
        wchar_t* wide[] = {nullptr, const_cast<wchar_t*>(L"--restore-isolated-on-exit"),
                           const_cast<wchar_t*>(parentText.c_str()), const_cast<wchar_t*>(endpoint.c_str()),
                           const_cast<wchar_t*>(journalText.c_str())};
        return watchdogMainWide(argc, wide);
    }

    // Used by the Unicode-entry installer audio checker.
    static int watchdogMainWide(int argc, wchar_t** argv) {
        if ((argc != 4 && argc != 5) || std::wstring_view(argv[1]) != L"--restore-isolated-on-exit") return 2;
        const DWORD parent = static_cast<DWORD>(std::wcstoul(argv[2], nullptr, 10));
        const std::wstring endpoint(argv[3]);
        if (!parent || endpoint.empty()) return 2;
        const HANDLE owner = OpenProcess(SYNCHRONIZE, FALSE, parent);
        if (owner) {
            WaitForSingleObject(owner, INFINITE);
            CloseHandle(owner);
        } else if (GetLastError() == ERROR_ACCESS_DENIED) {
            // The owner is still alive but cannot be waited on. Leave the
            // journal for normal release or the next-start recovery pass.
            return 1;
        }
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        int result = 0;
        {
            ComPtr<IMMDeviceEnumerator> devices;
            Journal journal;
            // The installer checker and the game helper can keep their config
            // outside the executable directory, so the owner passes the exact
            // journal path. Old four-argument launches fall back to the module.
            const std::wstring path = argc == 5 ? std::wstring(argv[4]) : journalPathNearExecutable();
            if (!readJournal(path, journal) || journal.ownerPid != parent || journal.endpoint != endpoint) result = 0;
            else if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                             IID_PPV_ARGS(&devices)))) result = 1;
            else if (!setEndpointMute(*devices.Get(), endpoint, journal.originalMuted != 0)) result = 1;
            else DeleteFileW(path.c_str());
        }
        if (SUCCEEDED(com)) CoUninitialize();
        return result;
    }

    static std::wstring asciiToWide(const char* text) {
        std::wstring result;
        if (!text) return result;
        while (*text) result.push_back(static_cast<unsigned char>(*text++));
        return result;
    }

    static std::wstring acpToWide(const char* text) {
        if (!text || !*text) return {};
        const int size = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
        if (size <= 1) return {};
        std::wstring result(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_ACP, 0, text, -1, result.data(), size);
        result.pop_back();
        return result;
    }

private:
    struct Journal {
        std::wstring endpoint;
        DWORD ownerPid = 0;
        unsigned originalMuted = 0;
        bool valid = false;
    };

    static std::string asciiOf(const std::wstring& value) {
        std::string result;
        result.reserve(value.size());
        for (wchar_t ch : value)
            if (ch >= 32 && ch <= 126) result.push_back(static_cast<char>(ch));
        return result;
    }

    static std::wstring journalPathNearExecutable() {
        if (!moduleDirectory().empty()) return moduleDirectory() + L"SpotifyAudioIsolationRecovery.ini";
        return {};
    }

    bool journalPresent() const {
        return !journal_.empty() && GetFileAttributesW(journal_.c_str()) != INVALID_FILE_ATTRIBUTES;
    }

    static bool writeJournal(const std::wstring& path, const std::string& endpoint, DWORD owner) {
        const std::string text = "version=1\r\nownerPid=" + std::to_string(owner) +
            "\r\noriginalMuted=0\r\nendpoint=" + endpoint + "\r\n";
        const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const bool ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) &&
            written == text.size() && FlushFileBuffers(file);
        CloseHandle(file);
        return ok;
    }

    static bool readJournal(const std::wstring& path, Journal& journal) {
        journal = {};
        if (path.empty()) return false;
        const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        char buffer[1024]{};
        DWORD read = 0;
        const bool ok = ReadFile(file, buffer, sizeof(buffer) - 1, &read, nullptr) && read != 0 && read < sizeof(buffer);
        CloseHandle(file);
        if (!ok) return false;
        bool version = false, endpoint = false, muted = false, owner = false;
        const std::string text(buffer, read);
        size_t start = 0;
        while (start < text.size()) {
            const size_t end = text.find('\n', start);
            std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("version=1", 0) == 0) version = true;
            else if (line.rfind("endpoint=", 0) == 0) {
                const auto value = line.substr(9);
                journal.endpoint = asciiToWide(value.c_str());
                endpoint = value.size() > 4 && value.front() == '{' && value.back() == '}';
            } else if (line.rfind("ownerPid=", 0) == 0) {
                journal.ownerPid = static_cast<DWORD>(std::strtoul(line.c_str() + 9, nullptr, 10));
                owner = journal.ownerPid != 0;
            } else if (line.rfind("originalMuted=", 0) == 0) {
                journal.originalMuted = static_cast<unsigned>(std::strtoul(line.c_str() + 14, nullptr, 10));
                muted = journal.originalMuted <= 1;
            }
            if (end == std::string::npos) break;
            start = end + 1;
        }
        journal.valid = version && endpoint && muted && owner;
        return journal.valid;
    }

    static bool setEndpointMute(IMMDeviceEnumerator& devices, const std::wstring& id, bool target) {
        ComPtr<IMMDevice> endpoint;
        ComPtr<IAudioEndpointVolume> volume;
        if (id.empty() || FAILED(devices.GetDevice(id.c_str(), &endpoint)) ||
            FAILED(endpoint->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                                      reinterpret_cast<void**>(volume.GetAddressOf())))) return false;
        if (FAILED(volume->SetMute(target ? TRUE : FALSE, nullptr))) return false;
        BOOL actual = FALSE;
        return SUCCEEDED(volume->GetMute(&actual)) && (actual != FALSE) == target;
    }

    Survey surveyEndpoint(IMMDeviceEnumerator& devices, const std::wstring& id, const std::wstring& output) const {
        Survey result;
        ComPtr<IMMDevice> endpoint;
        if (id.empty() || FAILED(devices.GetDevice(id.c_str(), &endpoint))) return result;
        DWORD state = 0;
        if (FAILED(endpoint->GetState(&state)) || state != DEVICE_STATE_ACTIVE) return result;
        result.present = true;
        ComPtr<IAudioEndpointVolume> volume;
        BOOL mute = FALSE;
        if (FAILED(endpoint->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr,
                                      reinterpret_cast<void**>(volume.GetAddressOf()))) ||
            FAILED(volume->GetMute(&mute))) return result;
        result.muted = mute != FALSE;
        result.isDefault = id == output;
        for (int role = eConsole; role < ERole_enum_count; ++role) {
            ComPtr<IMMDevice> device;
            LPWSTR value = nullptr;
            if (SUCCEEDED(devices.GetDefaultAudioEndpoint(eRender, static_cast<ERole>(role), &device)) &&
                SUCCEEDED(device->GetId(&value)) && value) {
                if (id == value) result.isDefault = true;
                CoTaskMemFree(value);
            }
        }
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> sessions;
        if (FAILED(endpoint->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr,
                                      reinterpret_cast<void**>(manager.GetAddressOf()))) ||
            FAILED(manager->GetSessionEnumerator(&sessions))) return result;
        int count = 0;
        if (FAILED(sessions->GetCount(&count))) return result;
        const DWORD self = GetCurrentProcessId();
        for (int index = 0; index < count; ++index) {
            ComPtr<IAudioSessionControl> control;
            ComPtr<IAudioSessionControl2> process;
            AudioSessionState sessionState{};
            DWORD pid = 0;
            if (FAILED(sessions->GetSession(index, &control)) || FAILED(control->GetState(&sessionState)) ||
                sessionState != AudioSessionStateActive) continue;
            if (FAILED(control.As(&process)) || FAILED(process->GetProcessId(&pid)) || pid == 0) {
                ++result.foreignActive;
                continue;
            }
            if (pid == self) {
                ++result.ownActive;
                continue;
            }
            const HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            wchar_t image[MAX_PATH]{};
            DWORD size = ARRAYSIZE(image);
            const BOOL found = handle && QueryFullProcessImageNameW(handle, 0, image, &size);
            if (handle) CloseHandle(handle);
            // Unknown processes are never assumed to be our provider.
            if (found && source_.matches(image)) result.providerActive = true;
            else ++result.foreignActive;
        }
        result.sessionsComplete = true;
        return result;
    }

    bool recoverLocked(IMMDeviceEnumerator& devices) {
        if (!journalPresent()) return true;
        Journal journal;
        if (!readJournal(journal_, journal)) {
            noticeLocked("journal-invalid", "[isolation] Warning: source isolation journal is invalid; endpoint mute state was not changed automatically.\n");
            return false;
        }
        if (!setEndpointMute(devices, journal.endpoint, journal.originalMuted != 0)) {
            noticeLocked("recovery-pending:" + asciiOf(journal.endpoint),
                "[isolation] Warning: the previous helper's source endpoint mute state could not be restored yet; it will be retried when the endpoint is available.\n");
            return false;
        }
        DeleteFileW(journal_.c_str());
        if (log_ && notice_ != "recovered") {
            notice_ = "recovered";
            std::printf("[isolation] Restored the source endpoint state recorded by a previous helper run.\n");
        }
        return true;
    }

    bool releaseLocked(const char* reason, IMMDeviceEnumerator& devices) {
        if (!leased_) return recoverLocked(devices);
        const bool targetMuted = originalMuted_;
        const bool restored = setEndpointMute(devices, endpoint_, targetMuted);
        bool cleaned = restored;
        if (restored && !originalMuted_ && !DeleteFileW(journal_.c_str())) cleaned = false;
        if (cleaned) {
            if (log_) std::printf("[isolation] Released (%s): restored source endpoint mute=%d; volume untouched.\n",
                reason, targetMuted ? 1 : 0);
        } else {
            if (restored) {
                if (log_) std::printf("[isolation] Warning: endpoint mute was restored but the isolation journal could not be cleared; a background restore remains armed.\n");
            } else if (log_) {
                // Keep the journal so the watchdog or next start can finish the
                // restore when the endpoint returns. Do not terminate the watchdog.
                std::printf("[isolation] Warning: could not restore the source endpoint yet (%s); a background restore remains armed and will be retried.\n", reason);
            }
        }
        leased_ = false;
        applied_ = false;
        endpoint_.clear();
        if (cleaned) stopWatchdogLocked();
        return cleaned && restored;
    }

    void noticeLocked(const std::string& key, const char* format, const char* detail = nullptr) {
        if (!log_ || notice_ == key) return;
        notice_ = key;
        if (detail) std::printf(format, detail);
        else std::fputs(format, stdout);
    }

    bool spawnWatchdogLocked() {
        if (!allowWatchdog_ || executable_.empty()) return false;
        const std::wstring command = L"\"" + executable_ + L"\" --restore-isolated-on-exit " +
            std::to_wstring(GetCurrentProcessId()) + L" " + asciiToWide(asciiOf(endpoint_).c_str()) +
            L" \"" + journal_ + L"\"";
        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION process{};
        std::vector<wchar_t> buffer(command.begin(), command.end());
        buffer.push_back(L'\0');
        if (CreateProcessW(executable_.c_str(), buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                           nullptr, nullptr, &startup, &process)) {
            CloseHandle(process.hThread);
            watchdog_ = process.hProcess;
            return true;
        } else if (log_) {
            std::printf("[isolation] Warning: restore watchdog could not start (%lu); normal cleanup and next-start recovery remain active.\n", GetLastError());
        }
        return false;
    }

    void stopWatchdogLocked() {
        if (!watchdog_) return;
        DWORD state = 0;
        if (GetExitCodeProcess(watchdog_, &state) && state == STILL_ACTIVE) {
            TerminateProcess(watchdog_, 0);
            WaitForSingleObject(watchdog_, 1000);
        }
        CloseHandle(watchdog_);
        watchdog_ = nullptr;
    }

    AudioSource source_;
    std::wstring journal_;
    std::wstring executable_;
    mutable std::mutex mutex_;
    std::wstring endpoint_;
    std::string notice_;
    spotify_radio::IsolationDecision decision_;
    HANDLE watchdog_ = nullptr;
    bool enabled_ = true;
    bool supported_ = false;
    bool allowWatchdog_ = true;
    bool log_ = true;
    bool leased_ = false;
    bool applied_ = false;
    bool originalMuted_ = false;
};
