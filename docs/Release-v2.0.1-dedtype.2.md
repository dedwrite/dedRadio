# dedRadio v2.0.1-dedtype.2 — pre-release

This revision fixes duplicated desktop playback for Spotify and YTMDesktop when the music application is routed to a dedicated non-default Windows output. It is a narrow audio-isolation revision on top of `v2.0.1-dedtype.1`, which remains the last revision verified end-to-end in the running game.

## Release assets

- `dedRadio-Setup-v2.0.1-dedtype.2.exe` — self-contained Windows x64 installer. **Unsigned.** SHA-256: `1192DF4181443C8022592E3A272EB6EE04673E9753089933F4B5C9C0734235FC`.
- `dedRadio-Source-v2.0.1-dedtype.2.zip` — source snapshot of tag `v2.0.1-dedtype.2`; its SHA-256 is in the release's `SHA256SUMS.txt`.
- `SHA256SUMS.txt` — hashes of the final release assets.

The installer embeds the rebuilt mod binaries, `audio-check.exe`, Node.js, licenses and documentation. It is not code-signed. See [Verification-v2.0.1-dedtype.2.md](Verification-v2.0.1-dedtype.2.md) for exact build and test evidence.

## Confirmed cause

With YTMDesktop selected, the spatial helper captured the app's process tree with WASAPI process loopback and rendered the captured stream through XAudio2 to the main Windows output. The app itself was still assigned to the separate GoXLR `Music` endpoint. That endpoint was unmuted, and `[YTMDesktop] ConfirmSilentEndpoint=1` allowed it as a capture source without requiring it to be physically silent. The result was two audible copies: the original desktop playback and the captured in-game spatial playback.

Muting only the dedicated `Music` endpoint in Windows volume mixer removed the duplicate while in-game radio remained audible. An inventory of the live system confirmed that `System (3- TC-HELICON GoXLR)` was the Windows default and game output, while `Music (3- TC-HELICON GoXLR)` was a non-default endpoint carrying the active YTMDesktop session. This matches the helper's architecture and the user-visible behavior.

## What changed

- **Automatic source isolation.** For an active Spotify or YTMDesktop source, the helper can temporarily mute the provider's confirmed, dedicated source endpoint while dedRadio owns that route. It verifies the mute through Windows Core Audio, keeps volume unchanged, and restores the original mute state when the route releases.
- **Safe eligibility checks.** Isolation is refused for Windows default endpoints, the helper's chosen game/output endpoint, endpoints with other active application sessions, unconfirmed or missing routes, incomplete session enumeration, and unsupported source modes. Inactive sessions such as background Steam entries do not make an otherwise dedicated device unusable, but a foreign session that becomes active is detected by the periodic ownership check, which releases isolation and aborts the route rather than muting someone else's audio.
- **Recovery.** An exclusively opened per-endpoint journal records the original state. On normal exit, route change, device loss, or ownership change, the helper restores the endpoint. If the helper is terminated unexpectedly, a small watchdog launched from the helper executable restores the recorded endpoint state; a stale journal is also recovered on the next start, and mutex ownership serializes competing helpers. If a device cannot be restored, the journal is retained and the helper reports the failure.
- **Opt-out.** `[AudioRouting] AutoIsolateSource=1` is the default, including when the key is absent. Set it to `0` to disable automatic isolation and mute only the dedicated source endpoint manually in Windows volume mixer. Blocked or disabled isolation logs the reason and leaves capture running without touching the endpoint. The global Windows default device is never changed.
- **Installer audio check.** The packaged checker now requires verified source-endpoint muting during capture rather than treating captured/played frames alone as proof that the result is audible only through the game. It prints isolation mode, baseline, and applied state; it returns warning status `36` when isolation is blocked or unsupported and `37` when disabled, and `38` if restoration fails. These are checks of Windows mute state and capture success, not a microphone measurement of room audio. Existing warning codes and the `AudioCheck status=...` line remain compatible.
- **Diagnostics and UI guidance.** Exported diagnostics include isolation mode/applied/baseline fields. The installer shows actionable guidance for the new warning codes, and English/Spanish documentation explains dedicated routing, the opt-out, and manual recovery.
- **Identity.** The fork reports `2.0.1-dedtype.2` in the managed binaries, installer metadata, and source tag. Upstream file names that form part of the mod/installer contract are intentionally unchanged.

## Preserved behavior

TTAS Lock, MPMC Pause, and DIV-free Frameheap remain enabled. The LMB 0.7.0 spinlock/TLS compatibility validation, bounded native metadata recovery, Unicode metadata refresh, station replacement, audio capture and spatial rendering, radio controls, and existing safety checks are unchanged. No unrelated mod, save, graphics setting, shader cache, or original game file is part of this change.

## Verification summary

- Final full build from source succeeded with the hash- and signature-verified official Node.js runtime; embedded installer self-test passed, compile logs contained no warnings or errors.
- Existing lock-layout, metadata, personal-radio, input-control, installer-transaction, and VISE verification programs passed. The new isolation policy suite passed all 12 checks.
- The final packaged checker was exercised on the live Windows audio system with YTMDesktop's real dedicated GoXLR `Music` endpoint while the game and previous helpers were closed. It confirmed an unmuted baseline, muted only `Music` for capture, completed with `AudioCheck status=0 hr=00000000 played=149940`, restored `Music` to unmuted at its original volume, left the installed INI byte-for-byte unchanged, and left no journal behind.
- During source verification, an opt-out run returned warning `37` without modifying the endpoint. After forced-termination hardening, a killed checker's dedicated endpoint was observed restored to its original unmuted state by the recovery path.

## Limits and test status

- The production spatial helper containing `.2` changes was built and statically/unit checked, but it was **not installed or loaded into the running game** during this work. The last in-game verification (station, audio, title, artist) belongs to the earlier build. The user's existing installation was deliberately left untouched; replacing or closing the running game/helpers was outside this task's permission.
- The live Windows test used the YTMDesktop/GoXLR configuration that exhibited the problem. Spotify desktop follows the same isolation policy path but was not live-tested here. Other devices, reconnect scenarios, and all Windows audio drivers were not exhaustively exercised.
- The Windows check does not record microphone audio. It verifies the endpoint's hardware mute state and successful capture. The user's manual mixer test established the audible behavior.
- No code-signing certificate was added. The interactive WPF/WinForms installer flow was not clicked through in this revision; the installer engine fixtures and embedded self-test were run. The optional `Verify.ps1` live-fixture run was not performed because it is outside the safe read-only scope used here.

## Upgrade and rollback

Close the runner and any dedRadio helpers before running the installer as an update. The user's existing `.1` installation is not modified by downloading or reading this release; it is updated only if the installer is deliberately run.

For manual control, set `AutoIsolateSource=0` under `[AudioRouting]` while closed. Then mute only the music app's dedicated non-default endpoint in Windows volume mixer. If a crash ever leaves it muted, unmute that dedicated endpoint in the mixer; the next helper start also attempts journal recovery. To return to the previous known-good build, use release `v2.0.1-dedtype.1`. Do not mute the game/output endpoint or a shared/default device.

## Credits and license

dedRadio is an independent compatibility fork maintained under the **dedtype** identity, based on upstream Spotify Radio v2.0.1. Original authors and contributors retain credit; see `CREDITS.md`, `LICENSE`, and the upstream project. The fork and modifications remain GPL-3.0-or-later. Release source corresponds to tag `v2.0.1-dedtype.2`.
