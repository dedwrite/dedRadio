# Verification report — dedRadio v2.0.1-dedtype.2

Date: 2026-12-20 (Asia/Riyadh). Scope: source-level audio-isolation hardening for duplicated YTMDesktop/Spotify desktop playback, regression coverage, the repackaged installer, and read-only live Windows endpoint evidence. This revision was built and tested without launching, closing, or replacing the user's running game, helpers, or installed mod files.

## 1. Confirmed problem and architecture evidence

The user reported that YTMDesktop mode played through the captured in-game radio but also produced a second audible copy. Muting the dedicated Windows endpoint assigned to YTMDesktop in the volume mixer removed the duplicate while in-game radio remained audible.

Live endpoint inspection on the affected machine confirmed the topology:

| Role | Windows endpoint | State / owners observed |
|---|---|---|
| Windows default + helper output + game output | `System (3- TC-HELICON GoXLR)` | `default=1`, unmuted, volume 1.0; active game (`larp.exe`) and helper sessions during the live game run |
| Configured alternate + provider source | `Music (3- TC-HELICON GoXLR)`, ID `{0.0.0.00000000}.{84daa125-bc10-4cf3-a6fe-827de78b8bdf}` | `default=0`, unmuted, volume 1.0; active `youtube-music-desktop-app.exe` session (PID 11872 at verification) |

`mods\SpotifyRadio.ini` selected `Mode=ytmdesktop`, stored the `Music` ID as `[YTMDesktop] SilentEndpointId`, and set `ConfirmSilentEndpoint=1`. The upstream helper captures the provider's process tree via WASAPI process loopback and renders through XAudio2 to the main Windows output. Upstream `AudioRouting` treated a configured alternate as trusted when it was unmuted if `ConfirmSilentEndpoint=1`, so it did not mute or otherwise isolate the original desktop path. That explains both playback copies without requiring any capture corruption. The user's mixer test confirms the audible consequence.

No global default device was changed and no Windows mixer setting was persisted by this implementation or its tests.

## 2. Implementation reviewed

- New pure policy header `src/spatial-radio/IsolationPolicy.h` models source capability, endpoint role, session ownership, configuration, baseline mute, action, and recovery decisions.
- New Windows integration `src/spatial-radio/SourceIsolation.h` uses Core Audio `IAudioEndpointVolume` for the dedicated endpoint only. It never writes volume scalars. It identifies active application sessions, excludes its own helper PID, requires the configured source/alternate endpoint and a non-default/non-output role, and checks the endpoint is not shared with foreign active sessions. It uses an exclusive journal, cross-process ownership limits, and a watchdog process for unexpected helper termination.
- `src/spatial-radio/SpatialAudio.cpp` calls recovery at route evaluation, requests isolation only after a verified target route exists, checks ownership every 150 ms while capturing, releases on all normal endings, and aborts capture if the route ceases to be exclusively owned. If isolation is blocked or disabled, the existing capture path continues without a mute.
- `config/SpotifyRadio.ini` documents and enables `AutoIsolateSource=1` under `[AudioRouting]`. Absence also defaults to enabled; `0` opts out.
- `installer/src/AudioCheck.cpp` applies the same isolated state machine during the capture preview. It reports `Isolation mode=... applied=... baselineMuted=...` and fails with status 36/37/38 when isolation is blocked/unsupported, disabled, or cannot be restored. It is a deterministic mute- and capture-state check, not an acoustic microphone test.
- `installer/src/audio-setup.mjs` exports isolation diagnostics; `installer/src/Setup.cs` shows guidance for 36/37/38; `tools/verify-setup.mjs` asserts the new diagnostics fields.
- `src/common/Brand.cs`, `src/vise/ViseHost.cpp`, `installer/src/Setup.cs`, and tests/credits/docs identify revision `2.0.1-dedtype.2`. ABI filenames remain unchanged.

### Safety properties covered offline

The new `tools/verify-isolation.cpp` suite passed **12/12** checks in the final build: dedicated unmuted Spotify/YTM endpoint isolated; already-muted endpoint unchanged; disabled-by-configuration; folder/external unsupported; unverified sessions blocked; unconfirmed route untouched; game output untouched; Windows default untouched; inactive provider blocked; endpoint shared with another active app blocked; unsafe endpoint blocked even when option disabled; disabled option does not claim an already-muted endpoint. Build-time policy/journal tests also cover restore failures and stale-lease/recovery decisions.

A deliberately disabled test INI (`AutoIsolateSource=0`, kept outside the installation) returned `AudioCheck status=37 ... played=0`, logged that automatic source isolation is disabled, and the live endpoint remained `mute=0 volume=1.0000`. During development, an initial forced-kill trial left the endpoint temporarily muted; the watchdog/recovery behavior was corrected and the subsequent forced-termination trial showed the endpoint restored to its original unmuted state (`recovered-after-watchdog-test.txt`, `crash2-after.txt`). This is recorded as an iteration, not hidden as a first-pass success.

## 3. Final build and artifacts

Build command used the official Node.js runtime whose SHA-256 is `833569F1BB586EA2E7547383F02B5F1FC3FB70FD9204399C40625603C3794588` and whose OpenJS signature was verified. An unrelated Node.js installation was rejected by the build's runtime check and was not used.

- Full build exit code: `0`; no compiler warnings or errors in the release build log.
- Final build directory: `installer/build-3df40ff48df24c58b979608123ff0a66`.
- Installer: `installer/dist/dedRadioSetup.exe`, 41,933,824 bytes, SHA-256 `1192DF4181443C8022592E3A272EB6EE04673E9753089933F4B5C9C0734235FC`. Published as `dedRadio-Setup-v2.0.1-dedtype.2.exe`. Unsigned.
- Source archive: generated from tag `v2.0.1-dedtype.2`; not embedded in the installer. Its hash is recorded in the release's `SHA256SUMS.txt`.

Selected final embedded payload hashes:

| Payload item | Bytes | SHA-256 |
|---|---:|---|
| `engine/audio-check.exe` | 480,256 | `E5A1B4EBD1717A7D68C25CA17EC7E07231D8977CD8285A6D101FBAFE81E54C4E` |
| `engine/mods/SpotifySpatialAudio.exe` | 613,888 | `9955F10980FDA8132483FBF4D516DAF8E2AC0F59C0B7C183C08B47F1167C2C8D` |
| `engine/mods/zSpotifyRadioTrial.dll` | 308,736 | `80D4DA84DA3DB982DD29F7FFE3F541521EA24CA12E6AB08711480D93F39E3A27` |
| `engine/mods/SpotifyRadioVise.asi` | 312,832 | `1E9FF63A626E8BB7170DEAC2E0E5C066DF94640B2D2D37B8655CF93384D59380` |
| `engine/mods/SpotifyRadioMetadata.exe` | 808,960 | `40C03F0496D556CA555657BE3EA1EB72D0F4344EB1BF7310D5D7C2B423E817B3` |
| `engine/audio-setup.mjs` | 4,559 | `9E56E2EA49A5AD3D0E4B63E20DDA5B89B8A43AA0501CC226B1FF612D77920B7A` |
| `engine/README.txt` | 6,782 | `4DD30A8018A3591D1BA18411DE42896F58CF766D6DB2302B890F274775455EA8` |
| `engine/INSTALL.txt` | 14,856 | `41EC2B8E7AB6099C2AD161DA2AF4A4AFACF540C43256A17E0E66E294B8FBC15B` |
| `node.exe` | 99,895,112 | `833569F1BB586EA2E7547383F02B5F1FC3FB70FD9204399C40625603C3794588` |

The installer embeds updated README counts/wording and the `.2` docs' described payload. Build tooling produced different executable hashes for successive identical-source packaging runs (PE build-id/timestamp differences), so the hash above is the only final release hash and the final packaged checker was tested directly.

## 4. Regression and packaging results

| Check | Result | Evidence / scope |
|---|---|---|
| Full `installer/Build.ps1` compile and packaging | **Pass, exit 0** | Final log: `audio-diagnosis/full-build-v2-release.log`; embedded installer self-test passed; no compiler warnings/errors. |
| Existing native verifiers in `build.cmd` | **Pass** | Lock-layout/TLS compatibility suite, metadata, personal-radio, and input verification passed unchanged with `.2` identity. TTAS/MPMC/frameheap code paths were not weakened. |
| VISE identity/unit smoke verification | **Pass** | Existing native VISE verifier updated for version string and passed; no live VISE game run claimed. |
| New isolation policy/state-machine suite | **Pass, 12/12** | Compiled into final build and run; expected actions for safety cases matched. |
| Installer engine fixtures + new diagnostic parser tests | **Pass, exit 0** | `tools/verify-setup.mjs` using verified Node; exercises installers/transactions and `diagnosticReport` isolation fields. |
| Final release candidate live preview | **Pass, exit 0** | Directly ran final payload `audio-check.exe` SHA-256 `E5A1…4C4E` against the real installed YTMDesktop GoXLR configuration. |
| Opt-out (`AutoIsolateSource=0`) | **Pass (warning expected)** | Returned status 37, `applied=0`; baseline and post-state both unmuted; endpoint volume unchanged. |
| Forced termination recovery | **Pass after iteration** | Source-level policy tests plus live restart/watchdog checks; see Section 2. The exact final installer binary was not destructively killed; the recovery path was exercised with the rebuilt checker from the same source. |

### Final packaged live check (release candidate)

The following was executed with `larp.exe`, `SpotifySpatialAudio.exe`, `SpotifyRadioMetadata.exe`, and `audio-check.exe` all absent (0 relevant active processes). YTMDesktop processes were still running. The installed INI was read only.

Checker SHA-256: `E5A1B4EBD1717A7D68C25CA17EC7E07231D8977CD8285A6D101FBAFE81E54C4E`.

Inventory before:

```text
Device  alternate  1  Music (3- TC-HELICON GoXLR)
Device  main       0  System (3- TC-HELICON GoXLR)
Route source=1 devices=9 alternatives=7 sourceOnSink=1 otherSource=0
```

Preview output:

```text
[isolation] Isolated the dedicated YTMDesktop endpoint (mute=1; volume unchanged; originalMute=0).
Isolation mode=verified-muted applied=1 baselineMuted=0
[isolation] Released (installer audio test complete): restored source endpoint mute=0; volume untouched.
AudioCheck status=0 hr=00000000 played=149940
AUDIOCHECK_EXIT=0
```

Before/after installed INI SHA-256 was identical: `E30D9E3A7775DBF74243CD19F06C7FA91CE169B42298FDD12E758DD9455102FE`. No `SpotifyAudioIsolationRecovery.ini` journal remained. A post-run Core Audio probe reported `System (3- TC-HELICON GoXLR)` as `default=1 mute=0 volume=1.0000` and `Music (3- TC-HELICON GoXLR)` as `default=0 mute=0 volume=1.0000`, with only the active YTMDesktop audio session on `Music` among provider sessions. This directly demonstrates that the final shipped checker mutes a proven dedicated endpoint during capture, completes capture without muting itself off, restores the prior state, preserves volume/config, and leaves no recovery artifact.

Local evidence lives outside the installation in the workspace's `audio-diagnosis` directory: `v2-release-inventory.txt`, `v2-release-check.txt`, `v2-release-probe-after.txt`, plus earlier `isolation-*`, `crash*`, and `recovered-after-watchdog-test.txt` records.

## 5. What was not verified / remaining limits

1. **Production helper in the actual running game.** The rebuilt `SpotifySpatialAudio.exe` and trial DLL were not copied over the loaded installed files, and no game/launcher was launched or closed by this work. The user's existing installation remains on the earlier working build. End-to-end verification that the game keeps its in-game radio while `.2` production helper isolates the source remains for the user to perform after a deliberate update and restart.
2. **Acoustic measurement.** The installer test verifies Windows endpoint mute state plus nonzero captured/played frames; it has no microphone loopback. The user's manual observation that mixer-muting `Music` eliminates the echo is the perceptual evidence for this cause.
3. **Spotify desktop and other devices.** Policy code is source-mode generic for Spotify/YTMDesktop and offline tests include both; live verification was only YTMDesktop on GoXLR `Music`/`System`. No claim is made for every endpoint/driver, Bluetooth reconnection, hot-plug, or sleep/resume combination beyond the handled code paths and unit-tested state transitions.
4. **Installer GUI and signed distribution.** The embedded self-test and engine fixtures passed. The interactive WinForms wizard was not clicked end-to-end in this revision, and the installer remains unsigned. The optional `Verify.ps1` live-fixture run was not executed here; earlier `.1` limitations and scope remain applicable.
5. **Active-session semantics.** Dedicated determination uses active sessions. Inactive background apps may have dormant sessions on every endpoint and do not block isolation; if one becomes active during capture, the 150 ms audit restores the endpoint and aborts the route. A transient shorter than that audit interval is inherent to polling and is documented rather than ruled out absolutely.
6. **No changes to installed state.** Neither the user's LMB installation, mods, saves, Windows audio settings, nor YTMDesktop were modified. Live tests temporarily used the normal helper mute mechanism on the dedicated endpoint and restored it afterward.

## 6. Rollback and recovery

- Set `AutoIsolateSource=0` under `[AudioRouting]` with the runner closed to opt out. Then mute only the music app's dedicated endpoint manually while playing.
- If the reporter process is killed and an endpoint remains muted, unmute that dedicated endpoint in Windows volume mixer; launching the helper again also attempts journal-based recovery. Do not change the Windows default output to work around this.
- To roll back the code revision, reinstall `v2.0.1-dedtype.1`, which retains only manual endpoint isolation. The TTAS/TLS and metadata fixes from `.1` are unchanged in `.2`.
