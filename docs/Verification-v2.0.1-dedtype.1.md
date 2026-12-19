# Verification report — dedRadio v2.0.1-dedtype.1

Verification date: 2026-12-20 (Asia/Riyadh). Repository: [dedwrite/dedRadio](https://github.com/dedwrite/dedRadio), base upstream commit `59fe9a92078aae80eda15dc1dcff507d6591b78e` (Spotify Radio v2.0.1). This was a local source build and test run; no cloud CI result is claimed.

## Verified live behavior

| Check | Result | Evidence and boundary |
| --- | --- | --- |
| LMB 0.7.0-experimental + ViceHook 0.13.0 + YTMDesktop | **Passed by in-game use** | The user confirmed the YT Music station/audio worked with TTAS Lock, MPMC Pause and DIV-free Frameheap enabled, then confirmed title and artist appeared after the metadata fix. This fork did not launch or close the game. |
| Native UI metadata | **Passed, observed** | Real screenshot at `C:\Users\dedwrite\Pictures\Screenshots\Screenshot 2026-12-20 014523.png` (1,289 × 549; 926,639 bytes; SHA-256 `5E6D7DC92D29A481530291B619D65442D45F53189246A465165F50EA6E51080C`). It shows the selected station artwork, **YT MUSIC RADIO**, **FOREVER YOUNG**, **ALPHAVILLE**. It is published unmodified as the release screenshot. |
| Helper/IPC trace | Observed during diagnosis | The helper had current title/artist data; native metadata was not applied until the artist-slot recovery was fixed. No new capture was recorded after the fix; the user's in-game observation and the real screenshot are the live evidence. |

The screenshot is evidence of the user's real running game. No synthetic render or mock-up is presented as game capture.

## Local build and automated checks

The release build was produced from the clean committed source using `installer/Build.ps1` with the pinned official Node.js v26.15.0 binary (identity `v26.15.0 833569f1bb586ea2e7547383f02b5f1fc3fb70fd9204399c40625603c3794588`, verified by the build script). The compiler emitted the adapters/helpers, the installer was rebuilt after the final embedded documentation text update, and its embedded self-test ran and returned success as part of `Build.ps1`.

| Test | Result | Details from the final build/run |
| --- | --- | --- |
| `build.cmd` | **Passed** | Built `zSpotifyRadioTrial.dll`, `SpotifyRadioVise.asi`, `SpotifySpatialAudio.exe`, `SpotifyRadioMetadata.exe`, the config and native verification programs with Visual Studio x64 tools. |
| `verify-vise.exe` | **Passed (exit 0)** | Final VISE identity checks passed for `dedRadio` / `2.0.1-dedtype.1` / `dedtype / Alex Guale`. Unit smoke test only; no live VISE game session. |
| `verify-larp-lock.exe` | **Passed: 261 checks** | Stock and exact pinned LMB separate-module/TLS layout positives, byte-level negatives, wrong module/protection/thunk cases. The final log includes `PASS: all 261 checks passed`. |
| `verify-metadata.exe` | **Passed** | Native metadata checks: 13 locale entries, three names from installer INI, automatic and manual changes, widget rebuilds, station isolation, ordered Text/RawText, 2,219-slot recovery/caching, Unicode, partial metadata, single-line fallback and oversized-registry refusal. |
| Metadata recovery metrics | **Passed** | First recovery reads = 2,355; four cached refreshes = 276 reads total; absent-artist recovery scan = 2,313 reads; throttled retry = 44 reads. The fixture asserts bounded scan and caching behavior. |
| `verify-personal-radio.exe` | **Passed** | Headgear retune/power-off, portable tuning/volume, distance, inactive prompts and vehicle handoff. |
| `verify-controls.exe` | **Passed** | Direct J/L and X/B, custom/disabled bindings, holds, focus, station, selector and legacy playback controls. |
| `SpotifyRadioMetadata.exe --self-test` | **Passed** | Run by `build.cmd`; nonzero exit would have failed the build. |
| `tools/verify-setup.mjs` with pinned Node | **Passed (exit 0)** | Recovery security fixtures (authority, allowlisted pairs, original hashes, cleanup, junction, replay); source artwork/shared ownership/update/interrupted recovery/exact restoration; installer fixtures for shared install, update, uninstall, original hashes, foreign edits, Unicode/source/YTM settings, legacy guard, two-way INI backup and interrupted migration. |
| Embedded installer `--self-test` | **Passed** | `Build.ps1` executes the built EXE with `--self-test` and throws on failure; final build completed successfully. |

### Optional live-fixture test not completed

`installer/Verify.ps1 -GameFolder 'H:\Compressed\gtavi\game'` was attempted and refused before making changes because real user processes were active (`larp`, `larp-launcher`, `SpotifyRadioMetadata`, `SpotifySpatialAudio`). The user's running session remained active at the end of publication and was left untouched. Therefore **Verify.ps1's temporary-copy install/update/uninstall matrix is not claimed as rerun in this final pass**. The equivalent engine fixture coverage in `verify-setup.mjs` and the EXE's embedded self-test did pass. A future maintainer can rerun `Verify.ps1` after closing the game normally; do not kill the user's session.

## Final tested artifacts

Built 2026-12-20; installer version metadata `FileDescription=dedRadio Installer`, `FileVersion=2.0.1.1`, `ProductVersion=2.0.1-dedtype.1`, `OriginalFilename=dedRadioSetup.exe`. The installer is **NotSigned** (Authenticode status). The published copies and final `SHA256SUMS.txt` are the authority for release hashes.

| Artifact | Size (bytes) | SHA-256 |
| --- | ---: | --- |
| `dedRadioSetup.exe` → published as `dedRadio-Setup-v2.0.1-dedtype.1.exe` | 41,892,864 | `30BAA64E03AFC95C5FCEB720815F76B28E9AE46648586F1951A021F4ECB6EECB` |
| `build/mods/zSpotifyRadioTrial.dll` | 308,736 | `551188E5E580BA74CBDE62D2C387FF6D02EDEDF1D00811AEF3E446B3B5F47C51` |
| `build/mods/SpotifyRadioVise.asi` | 312,832 | `305A59C010CA1093FD30BDC95E87EF7878C24AC36A35D4B2B8110CC3A23C44FA` |
| `build/mods/SpotifyRadioMetadata.exe` | 808,960 | `69C39BDA89013C80EFF6789256C71A0E886518A288B296052D541674DF33796B` |
| `build/mods/SpotifySpatialAudio.exe` | 579,072 | `2121FC0522FE3A99A423073E86D7EC87DCD83FD8CA6DB2B35FFC9B7A1002CA08` |
| `config/SpotifyRadio.ini` (staged copy) | 3,376 | `C9C8B5F6D836B35590832A7770C8014A81DE139753E4FB34C41CC8E022642163` |
| `Screenshot 2026-12-20 014523.png` → `dedRadio-in-game-radio-wheel.png` | 926,639 | `5E6D7DC92D29A481530291B619D65442D45F53189246A465165F50EA6E51080C` |

The source archive is generated from the pushed tag `v2.0.1-dedtype.1` with `git archive`; its checksum is recorded in the release assets and is not embedded in itself.

## Limitations and non-claims

- **Pre-release**, fresh fork under dedwrite. Not upstream-endorsed and not a stable release.
- **Unsigned EXE.** No certificate/timestamp, no reputation, no SmartScreen whitelist. Users must verify SHA-256.
- **LMB compatibility pinned.** Live pass is for LMB 0.7.0-experimental + ViceHook 0.13.0 + YTMDesktop. Other runner/title identities or loaders are not claimed; unknown layouts reject. VISE was compiled/unit-smoked, not live-tested on LMB. Upstream VISE/VODKA tests are inherited evidence, not a new fork test.
- **Spotify desktop and local music** were not re-tested live here. Upstream v2.0.1 reports VODKA testing with ViceHook/VISE; dedRadio retains those paths.
- **No hardware/audio-lab measurements or long-duration soak** were performed in this publication pass. No claim of zero performance regression is made beyond the bounded recovery/cache metrics and unchanged refresh triggers.
- **No cloud CI / GitHub Actions run.** All tests above are local; logs were retained in the working evidence directory during preparation, not attached as release assets.

## Reproduce

Use a normal user PowerShell, with the pinned official Node.js binary and Visual Studio 2022 C++ x64 build tools + Windows SDK + .NET Framework:

```powershell
.\build.cmd
.\installer\Build.ps1 -Node C:\path\to\official\node.exe
<official-node> .\tools\verify-setup.mjs
# Only when no supported runner/helpers are running:
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\installer\Verify.ps1 -GameFolder 'H:\path\to\supported\game'
```

The fork modifies no installed runner, game resources, saves or user audio configuration as part of building/testing. No game or launcher was launched or closed by this publication work.
