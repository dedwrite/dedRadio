# dedRadio v2.0.1-dedtype.1 — pre-release

This is the first public dedRadio pre-release: a compatibility-focused fork of [Spotify Radio v2.0.1](https://github.com/alexguale0508/LARP-SpotifyRadio/releases/tag/v2.0.1) by Alex Guale Muñoz. It is based on upstream commit `59fe9a92078aae80eda15dc1dcff507d6591b78e` and keeps the upstream mod's station, sources, audio routes, artwork and loader adapters. It is not an official upstream release.

## Downloads

Release assets are attached to [dedRadio v2.0.1-dedtype.1](https://github.com/dedwrite/dedRadio/releases/tag/v2.0.1-dedtype.1):

- `dedRadio-Setup-v2.0.1-dedtype.1.exe` — self-contained Windows x64 installer. **Unsigned**; verify its SHA-256 before running.
- `dedRadio-Source-v2.0.1-dedtype.1.zip` — source snapshot corresponding to tag `v2.0.1-dedtype.1`.
- `dedRadio-in-game-radio-wheel.png` — unmodified real in-game screenshot supplied during verification, showing **YT MUSIC RADIO**, **FOREVER YOUNG**, and **ALPHAVILLE**.
- `SHA256SUMS.txt` — SHA-256 checksums for the three assets above.

The original author and contributors are credited in [CREDITS.md](../CREDITS.md); licensing remains [GPL-3.0-or-later](../LICENSE).

## Highlights

### LarpMoreBetter 0.7.0 compatibility without disabling optimizations

- Recognizes the exact TTAS static-TLS rewrite used by pinned LMB 0.7.0-experimental builds while retaining strict validation of the stock lock path and all unaffected bytes.
- Distinguishes the runner module from the separately mapped game title image and validates their relationship and the LMB thunk's instructions and executable memory properties.
- Continues to enforce MPMC, UI, metadata and audio signatures and native availability checks. MPMC Pause and DIV-free Frameheap are untouched; TTAS Lock remains enabled.
- `[Compatibility] SpinlockCompatibility=Auto` is the default. `StockOnly` limits startup to the stock signature layout. Unrecognized layouts are rejected with diagnostic detail.

See [LMB 0.7.0 compatibility](LMB-0.7.0-compatibility.md) for the mechanism and safety boundaries.

### Native YT Music metadata in the radio wheel

- Recovers the title and artist layout beyond the legacy 512-slot lookup bound when the actual TID registry is larger, using validated, bounded recovery and per-field caching.
- Keeps normal updates cheap and event-driven, with negative caching for absent fields; no new background polling loop is added.
- Clears stale values on track changes and preserves missing-field, single-line, Unicode and partial-metadata behavior.

### Fork identity and reproducible packaging

- Installer branding and the VISE adapter now report `dedRadio` version `2.0.1-dedtype.1`; original mod filenames remain unchanged for update/ABI compatibility.
- Build scripts work with a standard Visual Studio installation even when Windows does not search the current directory for executables, and from paths containing spaces or parentheses.
- Installer and release assets are built from this repository; original upstream contributors and notices are retained.

## Verified on the development installation

- **In-game, LMB 0.7.0-experimental + ViceHook 0.13.0 + YTMDesktop:** LMB's TTAS, MPMC Pause and DIV-free Frameheap optimizations stayed enabled. The YT Music Radio station and audio worked, and after the metadata fix the native wheel showed the real current title and artist. The supplied screenshot records **YT MUSIC RADIO / FOREVER YOUNG / ALPHAVILLE**.
- **Offline lock validation:** 261 checks passed, covering stock and pinned LMB separate-module/TLS layouts and rejection cases.
- **Offline metadata validation:** regression coverage passed for a 2,219-slot registry, cache hits, absent fields and throttled retries, Unicode, partial metadata, locale entries and stale-page cases.
- **Adapters/helpers:** metadata helper self-test passed; VISE identity and unit smoke checks passed; the fork built the ViceHook and VISE adapters and helpers from source.
- **Installer:** engine fixture suite and embedded installer self-test passed. The optional live-fixture `Verify.ps1` could not be completed at publication time because the user's game session and helpers were still running; it was not worked around by closing the game. Details and exact hashes are in the [verification report](Verification-v2.0.1-dedtype.1.md).

## Important limitations

- This is a **pre-release**, with no Windows code signature on the installer. SmartScreen or organizational policy may warn; verify the published SHA-256. Signing is not claimed.
- LMB compatibility is intentionally pinned to the tested runner/title identities. Unknown builds are rejected rather than assumed safe. The verified environment used ViceHook; VISE was built and unit-smoke-tested, not exercised in a live LMB+VISE game session.
- Spotify desktop and local-folder source use is inherited from upstream v2.0.1 and was not live re-tested in this fork. The new recovery/missing-field handling is not a claim that every Spotify or local-music layout on every future game build has been tested.
- Upstream's controls are experimental and may respond late or miss input. Audio routing requirements remain: Spotify/YTMDesktop need an alternate inaudible output separate from the game, WASAPI process loopback, and supported Windows x64. Linux/Proton remains deferred.
- No GitHub Actions workflow results are claimed; tests were run locally with the environment and artifacts recorded in the verification report.

## Install, update and rollback

1. Download the installer and `SHA256SUMS.txt` from the release. Verify in PowerShell:

   ```powershell
   Get-FileHash .\dedRadio-Setup-v2.0.1-dedtype.1.exe -Algorithm SHA256
   # Compare the result with SHA256SUMS.txt before running the unsigned EXE.
   ```

2. Close the runner and dedRadio/Spotify Radio helpers. Run the installer, choose the runner folder and supported game folder if prompted, choose ViceHook or VISE, then **Install** or **Update**. Music source and audio routing are configured with the runner closed.
3. Keep TTAS Lock, MPMC Pause and DIV-free Frameheap enabled. Do not manually edit or replace game/loader files to force compatibility.

To roll back the compatibility choice while staying on the fork, set `SpinlockCompatibility=StockOnly` under `[Compatibility]` in `SpotifyRadio.ini`; with the LMB spin fix enabled this restores the stock-only rejection behavior. To return to upstream, use the upstream installer for the same managed installation. Uninstall the fork through its installer when removing it; do not delete shared ViceHook/VISE dependencies, unrelated mods, saves or game files.

## Checksums

The authoritative final values are in the release asset `SHA256SUMS.txt`; the exact tested values are also recorded in the [verification report](Verification-v2.0.1-dedtype.1.md).
