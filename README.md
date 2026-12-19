# dedRadio v2.0.1-dedtype.1 pre-release

![dedRadio station artwork](assets/SpotifyRadio.png)

**dedRadio** is a compatibility-focused fork of [Spotify Radio](https://github.com/alexguale0508/LARP-SpotifyRadio), maintained under the **dedtype** identity. It keeps the original mod's purpose: bring Spotify desktop, YouTube Music through YTMDesktop, and local files to the game's WKTT radio slot. This pre-release integrates and packages the LMB 0.7.0 compatibility and native-metadata fixes that were developed and verified against a live installation.

The fork is based on upstream v2.0.1 at commit [`59fe9a92078aae80eda15dc1dcff507d6591b78e`](https://github.com/alexguale0508/LARP-SpotifyRadio/commit/59fe9a92078aae80eda15dc1dcff507d6591b78e). It is an independent fork and is not an official upstream release.

> **Release status:** v2.0.1-dedtype.1 is a **pre-release**. The in-game verification below is specific to LarpMoreBetter 0.7.0-experimental with ViceHook and YTMDesktop. It is not a claim that every source, loader, game build or audio device was re-tested.

## What this fork changes

- **Keeps LMB's performance optimizations enabled.** The radio no longer requires disabling TTAS Lock to start on LMB 0.7.0-experimental. The fork recognizes the pinned LMB static-TLS rewrite at the title's lock entry while retaining byte-for-byte validation of the stock path and every unaffected byte. MPMC Pause and DIV-free Frameheap were not disabled. See [LMB 0.7.0 compatibility](docs/LMB-0.7.0-compatibility.md).
- **Restores YT Music metadata in the native radio wheel.** On the captured LMB layout, the legacy provider did not recover the artist slot because the metadata registry had more entries than its original 512-slot recovery bound. The fork caches validated title and artist indices and performs a bounded recovery scan only when an index misses. It keeps partial-metadata and single-line fallbacks, Unicode text handling, and the existing refresh triggers; it does not add a polling loop.
- **Separates fork identity from upstream.** The installer and repo now use the dedRadio name and version `2.0.1-dedtype.1`; original filenames that are part of the mod ABI and installer contract remain unchanged for compatibility.
- **Builds reproducibly on a normal Visual Studio installation.** Batch entry points now locate Visual Studio and run local verification binaries correctly even when Windows does not search the current directory for executables.

## Compatibility and verification status

| Area | Status for this fork |
| --- | --- |
| LarpMoreBetter 0.7.0-experimental + ViceHook 0.13.0 + YTMDesktop | **Verified in-game during development.** LMB's TTAS, MPMC Pause and DIV-free Frameheap optimizations remained enabled. The station name/logo and YouTube Music audio worked, and the native wheel displayed the current title and artist. |
| Native title/artist refresh | **Verified in-game by the user during development**, with a real screenshot captured from the running game; regression coverage also exercises automatic and manual changes, Unicode, partial metadata, and stale-index recovery. |
| Stock Spotify Radio lock path | **Offline validation passed** byte-for-byte. |
| Pinned LMB separate-module + TLS-rewrite layout | **Offline validation passed**, including exact thunk and memory-property checks. |
| VISE adapter | **Built and unit-smoke-tested only in this fork.** Its identity metadata and existing installer fixtures passed; no live LMB+VISE game session was run for this release. |
| Spotify desktop and local-folder sources | **Upstream functionality retained, not live re-tested in this fork.** Upstream validated these sources in VODKA with ViceHook and VISE. |
| Installer | Engine regression fixtures and embedded self-test passed. GUI flow and code-signing are separate limitations listed in the [verification report](docs/Verification-v2.0.1-dedtype.1.md). |

The full commands, hashes and limitations are recorded in [docs/Verification-v2.0.1-dedtype.1.md](docs/Verification-v2.0.1-dedtype.1.md). The release screenshot is attached to the [v2.0.1-dedtype.1 pre-release](https://github.com/dedwrite/dedRadio/releases/tag/v2.0.1-dedtype.1) and shows the native wheel with **YT MUSIC RADIO**, **FOREVER YOUNG**, and **ALPHAVILLE** during the live test.

## Requirements and sources

Use Windows x64, supported original game resources, and a runner with ViceHook or VISE already installed. Spotify desktop and YTMDesktop need WASAPI process loopback, available from Windows build 20348. The native wheel uses build-specific checks; a different executable or loader version may behave differently. The installer includes its own Node.js runtime, so users do not need Node.js, Git or Visual Studio. Linux and Proton support is deferred.

| Source | Requirements |
| --- | --- |
| **Spotify desktop** (default) | Play on **This computer**. Assign only Spotify to a separate playback output that is physically inaudible. Keep the game on its normal output. Use **Set up audio** and **Confirm and test** with the runner closed. |
| **YTMDesktop** | Install and open the supported desktop app. Assign its playback manually to an alternate, inaudible output and leave the app unmuted. Its desktop integration and controls depend on the available media session. Browser tabs are unsupported. |
| **Local music** | Select a folder and optionally enable shuffle and subfolders. MP3, FLAC, WAV, M4A, AAC and WMA are supported when Windows Media Foundation can decode the file. No Internet, Spotify or alternate audio output is required. |

## Install, update or remove

1. Open the [v2.0.1-dedtype.1 pre-release](https://github.com/dedwrite/dedRadio/releases/tag/v2.0.1-dedtype.1), download the installer (and optionally the source archive), and verify both against `SHA256SUMS.txt`. The installer executable is not code-signed; see the verification report.
2. Close the runner and any dedRadio/Spotify Radio helpers. Run `dedRadioSetup.exe` (distributed in the release as `dedRadio-Setup-v2.0.1-dedtype.1.exe`).
3. Select the runner folder and, if requested, the game folder. Choose ViceHook or VISE, then choose **Install** or **Update**. Configure the music source with the runner closed.
4. Start the runner and tune to the station name associated with your source: Spotify Radio, YT Music Radio, or Local Music Radio. To remove the mod later, close the runner and use **Uninstall**. The installer restores verified original resources when the last registered runner stops using them.

The Spanish/English [installation guide](INSTALL.txt) covers routing, updates, controls and restoration. `SpinlockCompatibility=Auto` is the default; `StockOnly` restricts acceptance to the original lock path. Changing the INI requires a restart.

## Experimental controls and troubleshooting

With the game focused and the custom station selected and highlighted in the open radio selector, use **J** or **Square / Xbox X** for the previous track and **L** or **Circle / Xbox B** for the next track. Play/pause defaults to **Ctrl+Alt+K**. Bindings can be changed or disabled under `[Controls]` in `SpotifyRadio.ini`. The controls can respond late or miss an input, and desktop transport depends on the selected app's media session.

Audio may briefly cut out or fail to start on some combinations of game build, loader, source and device. If Spotify or YTMDesktop is silent, check its alternate output with the runner closed. When reporting a reproducible fork issue, include the mod version, LMB version, loader and version, source, and steps. Remove personal paths or media contents from public logs. Report dedRadio-specific issues at [dedwrite/dedRadio issues](https://github.com/dedwrite/dedRadio/issues); upstream issues belong at [alexguale0508/LARP-SpotifyRadio](https://github.com/alexguale0508/LARP-SpotifyRadio/issues).

## Building and testing

From a Developer PowerShell with Visual Studio 2022 C++ x64 build tools, the Windows SDK and .NET Framework installed:

```powershell
.\build.cmd
# Use the official Node.js binary that matches installer/third-party/Node-runtime.txt.
.\installer\Build.ps1 -Node C:\path\to\node.exe
<verified-node> .\tools\verify-setup.mjs
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\installer\Verify.ps1 -GameFolder 'H:\path\to\supported\game'
```

`build.cmd` compiles the ViceHook and VISE adapters, spatial helper, metadata helper, and native verification programs. `installer/Build.ps1` checks the pinned Node.js hash and signature, builds an embedded installer, and runs its self-test. The default output is `installer/dist/dedRadioSetup.exe`. `Verify.ps1` works only on temporary copies, but it refuses to run while a supported runner or helper process is active. `-VerifyAudio` is an optional additional audio check.

## Documentation

- [LMB 0.7.0 compatibility design](docs/LMB-0.7.0-compatibility.md)
- [Release notes](docs/Release-v2.0.1-dedtype.1.md)
- [Verification report](docs/Verification-v2.0.1-dedtype.1.md)
- [Changelog](CHANGELOG.md)
- [Installer build and verification](installer/README.md)
- [Credits and licenses](CREDITS.md)

Upstream technical references are retained, including [native metadata and YTMDesktop integration](docs/PR5-sardinecat-integration.md), [audio pipeline and loader parity](docs/Audio-ViceHook-VISE.md), [personal device behavior](docs/Personal-radio.md), and [historical validation notes](docs/Community-rc1.md).

## Contributors

### Upstream Spotify Radio

| | Contributor | Contribution |
| :---: | --- | --- |
| <img src="https://avatars.githubusercontent.com/u/327019359?v=4" width="36" height="36" alt=""> | [**Alex Guale Muñoz**](https://github.com/alexguale0508) | Created Spotify Radio, maintained the project, and led the upstream v2.0.0/v2.0.1 validation and releases. |
| <img src="https://avatars.githubusercontent.com/u/107724618?v=4" width="36" height="36" alt=""> | [**SardineCat**](https://github.com/SardineCat) | Contributed native title and artist refresh and YTMDesktop integration. The release draws on the fork's headphone and portable-radio work and uses adapted artwork based on SardineCat's original YT Music Radio design. |
| <img src="https://avatars.githubusercontent.com/u/102364239?v=4" width="36" height="36" alt=""> | [**Yannam-Builds**](https://github.com/Yannam-Builds) | Contributed the VISE adapter, local playback, and the shared-resource installation approach. |
| <img src="https://avatars.githubusercontent.com/u/272240671?v=4" width="36" height="36" alt=""> | [**Yuykkk**](https://github.com/Yuykkk) | Contributed the opt-in notification settings. |
| <img src="https://avatars.githubusercontent.com/u/280785812?v=4" width="36" height="36" alt=""> | [**letilav0**](https://github.com/letilav0) | Maintains VISE, which provides the SDK used by the VISE adapter. |
| <img src="https://avatars.githubusercontent.com/u/267193182?v=4" width="36" height="36" alt=""> | [**Codex**](https://github.com/codex) | Contributed implementation and integration work, regression testing, and release preparation for upstream. |
| — | **Nipeno** | Provided a technical reference for radio-wheel controls and investigations into native audio and metadata. |

### dedRadio fork

| Contributor | Contribution |
| --- | --- |
| **dedtype** ([dedwrite](https://github.com/dedwrite)) | Fork maintenance; adaptive LMB 0.7.0 lock-signature validation; YT Music metadata slot recovery, caching and regression tests; fork packaging, documentation and release verification. |

Keep the original author when integrating an existing commit. Use a `Co-authored-by` trailer for work authored jointly, with each co-author's confirmed GitHub email. Upstream Spotify Radio was created by **Alex Guale Muñoz**; dedRadio and its modifications are licensed under [GPL-3.0-or-later](LICENSE). See [Credits and licenses](CREDITS.md) for upstream contributions, technical references and dependency sources. The installer contains no original game resources, runner, or third-party mod loader.
