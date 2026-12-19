# Changelog

## 2.0.1-dedtype.2 pre-release

- Fixed duplicated desktop audio for Spotify and YTMDesktop when the music app is routed to a dedicated non-default output. The spatial helper can now automatically mute that source endpoint while dedRadio owns the route, verify that capture continues with the endpoint muted, and restore the original mute state when the route releases.
- Added conservative endpoint ownership checks: only the confirmed source sink for the active Spotify/YTMDesktop provider is eligible; Windows defaults, the game/output endpoint, shared endpoints with other active application sessions, and unsupported sources are rejected. Volume levels and the Windows default device are never changed. `[AudioRouting] AutoIsolateSource=1` enables the behavior (also the default when the key is absent); `0` opts out for manual isolation. Blocked or disabled isolation logs a warning and keeps capture running without muting.
- Added crash recovery using a per-endpoint journal, exclusive cross-process endpoint leasing, and a small watchdog spawned from the helper executable. Device loss, route changes, foreign active sessions, and unexpected helper termination trigger restoration or leave a recoverable journal for the next launch.
- Improved the installer audio check to require verified source-endpoint muting while capture succeeds, report isolation mode/baseline/applied state, and fail with actionable diagnostics when isolation is disabled or blocked rather than treating capture alone as proof against audible leakage.
- Added source-level isolation policy and recovery tests covering safe mute, already-muted endpoints, disabled operation, foreign sessions, non-dedicated/default endpoints, unsupported sources, restore failures, journal validation, crash recovery, and stale lease handling. Kept TTAS Lock, MPMC Pause, DIV-free Frameheap, metadata refresh, station replacement, and radio controls unchanged.
- Verified the new isolation path against the live YTMDesktop GoXLR `Music` endpoint with the rebuilt checker: baseline unmuted, capture with the endpoint muted (`status=0` with approximately 150,000 captured frames), then restored; forced checker termination was repaired by the watchdog; opt-out returned warning 37 without touching the endpoint. In-game validation with this revision's production helper is still pending. Updated fork identity to `2.0.1-dedtype.2`.

## 2.0.1-dedtype.1 pre-release

- Added source-level LarpMoreBetter 0.7.0-experimental compatibility while keeping TTAS Lock, MPMC Pause and DIV-free Frameheap enabled. The fork validates the exact pinned LMB TLS rewrite in the title's separate module, keeps stock byte-for-byte acceptance, preserves native and remaining signature checks, and adds diagnostic rejection detail.
- Added bounded large-registry recovery for native YT Music title and artist slots, validated index caching, missing-field throttling and stale-metadata clearing. Existing refresh triggers, Unicode text, partial metadata and single-line fallback are retained without adding a polling loop.
- Updated installer and VISE identity to `dedRadio` version `2.0.1-dedtype.1`; kept original managed filenames and upstream credits/licensing.
- Hardened build and installer verification scripts for standard Visual Studio paths and environments with `NoDefaultCurrentDirectoryInExePath` enabled.
- Verified in game on LMB 0.7.0-experimental with ViceHook and YTMDesktop, with optimizations enabled, station/audio replacement and native title/artist display. Added 261 lock-layout checks and expanded metadata/installer regression coverage. VISE live session, Spotify/local re-test and code-signing remain outside the verified scope of this pre-release.
- Fork maintained by **dedtype**, based on upstream Spotify Radio v2.0.1 commit `59fe9a92078aae80eda15dc1dcff507d6591b78e`.

## 2.0.1

- Apply the source’s artwork with the runner closed and show Spotify Radio, YT Music Radio, or Local Music Radio in the native selector. Preserve shared artwork and verified original-resource backups.
- Keep YTMDesktop title and artist current with GSMTC events, bounded retry polling while tuned in, and a window-caption fallback. Spotify and local music retain their existing native metadata paths.
- Preserve playback when switching active receivers. Pause on confirmed power-off and resume only playback paused by the mod. Tuning away on headphones silences the mod without pausing the source.
- Require an open native selector, the custom station selected and highlighted, and game focus for direct X/B and J/L track changes.
- Apply portable radio Low, Medium, and Loud levels to spatial gain without restarting playback. Preserve the 35-meter exterior vehicle range.
- Remember validated runner and game folders, preserve preferences during loader migration, and remove the previous adapter’s own logs. Strengthen transaction recovery and update the bundled Node.js runtime.
- Validated Spotify, YTMDesktop, and Local Music in VODKA with both ViceHook and VISE.

## 2.0.0

### Added

- Spotify desktop, YTMDesktop and local-folder sources in one installer and radio station. Local playback uses Media Foundation, with shuffle, optional subfolders, tags and cover art where available.
- ViceHook and VISE adapters for the shared core, plus explicit loader selection and migration while preserving preferences.
- Native real-time title and artist refresh with the wheel open. The layout path accepts Spotify, local and YTMDesktop metadata.
- In-game headphones and AirPods, portable radios and compatible speakers with stereo or positional playback as appropriate. Portable radios support power control and three volume levels.
- Optional media card, independently configurable notifications and experimental playback shortcuts. Direct track navigation uses J/L or Square/X and Circle/B in the Spotify Radio wheel.
- New station artwork, installer palette, application icons and media-card artwork.

### Changed

- Unified gain, normalization, spatial attenuation and audio state handling across both loaders. The exterior default remains 35 m.
- Used event-driven WASAPI capture, MMCSS, adaptive buffering and a separate Windows media-session worker to reduce avoidable waits and dropouts.
- Improved runner detection, including the official renamed VODKA 0.5.2 executable, and transactional install, update and uninstall with shared resource ownership, verified backups and recovery.
- Kept the English/Spanish installer self-contained and added integrated audio routing, source controls and diagnostics.

### Known limitations

- In-game playback controls remain experimental. Inputs can be delayed or missed, and desktop control depends on the selected app reporting a compatible media session.
- Audio can briefly drop out or fail to start on some setups. YTMDesktop requires the desktop app and a separate inaudible output. Local format support depends on the installed Windows codecs.
- Native layouts are build-sensitive. Linux and Proton are outside the scope of this release.

## 1.1.3 pre-release

- Added the standalone English/Spanish graphical installer for install, update, audio setup, diagnostics and uninstall.
- Bundled a private Node.js runtime so the graphical installer could run without a separate Node.js installation.
- Preserved the original WKTT-based Spotify station, vehicle audio and spatial playback. [Tagged documentation](https://github.com/alexguale0508/LARP-SpotifyRadio/tree/v1.1.3-pre-release).

## 1.1.2 pre-release

- Recognized ViceHook in `mods` and `bin/mods`, including discovery by the metadata helper.
- Allowed audio setup and removal with ViceHook absent, and reported which runner or helper needed to close before making changes. [Tagged documentation](https://github.com/alexguale0508/LARP-SpotifyRadio/tree/v1.1.2-pre-release).

## 1.1.1 pre-release

- Verified station labels in Spanish, English, Italian and French.
- Improved Spotify dropout handling, ViceHook load order and Windows error 126 diagnostics.
- Refined GSMTC session selection and added a periodic metadata fallback. [Tagged documentation](https://github.com/alexguale0508/LARP-SpotifyRadio/tree/v1.1.1-pre-release).

## 1.1.0 pre-release

- Introduced the Spotify Radio station in the WKTT slot, with Spotify desktop capture, in-cabin stereo, exterior positioning, and a configurable installation. [Tagged documentation](https://github.com/alexguale0508/LARP-SpotifyRadio/tree/v1.1.0-pre-release).
