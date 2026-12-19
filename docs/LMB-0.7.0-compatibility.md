# LarpMoreBetter 0.7.0 compatibility

This document describes the two source-level changes in dedRadio that are specific to **LarpMoreBetter 0.7.0-experimental** on Windows x64. They are deliberately narrow: the fork does not disable the runner's performance optimizations, patch its binaries, or replace its files.

## 1. Lock-entry validation with LMB's spin fix enabled

### Observed failure

Spotify Radio initializes before claiming the station. Its validation step compares the game title's stock critical-section/token lock-entry bytes with signatures it knows. LMB 0.7.0-experimental runs with its default spin-lock optimization enabled, which rewrites the title's static-TLS load in that entry. The unmodified v2.0.1 validation therefore rejected the live layout before its trial runtime started. In the captured failure the plugin had loaded, but no hook was armed and WKTT remained unchanged. Turning off TTAS Lock made the old check pass, but that is not an acceptable compatibility fix.

The runner and game title are separate PE modules. The title is mapped at its own base address; code that assumes both images share a base address or compares RVAs across them will reject valid layouts or accept unrelated ones.

### Source-level fix

The fix is implemented in `src/radio-trial/LarpLock.h` and wired into the radio startup validation in `src/radio-trial/RadioTrial.cpp`.

1. **Stock path preserved.** Stock builds continue through the original strict signature comparison. The stock lock entry, MPMC pop entry, tail and other signatures are still checked in their original order.
2. **Only pinned LMB artifacts are candidates.** Adaptive acceptance requires the expected runner/title path relationship and SHA-256 identities for this LMB 0.7.0-experimental release. A renamed copy, a different runner or an updated title hash is not assumed compatible.
3. **Separate-module relationship is validated explicitly.** Runtime checks distinguish the runner module (`bin/larp.exe`) from the separately mapped title image. Relative placement and ownership are verified without requiring equal bases.
4. **Only the exact LMB TLS rewrite is recognized.** The patched lock-entry tail is accepted only when the original `mov rax, gs:[0x58]` TLS load is replaced by the expected near call to an executable thunk and the thunk has the exact expected instruction form and TLS-index encoding. Relays, relative branches, padding, and all unaffected bytes around the rewrite are checked. The thunk address and memory protections are part of the acceptance criteria.
5. **Every other stock signature remains enforced.** MPMC, metadata, UI and audio signatures are not relaxed. Existing `nativeExists` checks and initialization order are retained.
6. **Rejection is safe and diagnostic.** If a layout is unrecognized or any check fails, the plugin does not accept the modified path; startup reports the specific failed validation. It does not fall through to an unguarded hook.

Configuration is in `SpotifyRadio.ini`:

```ini
[Compatibility]
SpinlockCompatibility=Auto
```

`Auto` accepts the stock lock or the fully validated pinned LMB layout. `StockOnly`, and any unrecognized value, require the stock path. The setting is read at startup; restart the runner after changing it. The fork never changes LMB's own configuration or disables TTAS Lock, MPMC Pause, or DIV-free Frameheap.

### Synchronization safety check

The LMB optimization preserves the lock ABI and the pinned TLS slot; it changes how the title addresses that slot at entry. Furthermore, Spotify Radio talks to game state through supported native calls and the VISE/ViceHook host interface rather than embedding or calling the title's internal lock implementation. Recognizing the rewritten entry therefore does not replace, reimplement, or bypass the game's lock. The acceptance tests verify the surrounding entry, the separate modules, the rewrite target and executable properties, and the existing stock/mutant rejection cases.

`tools/verify-larp-lock.cpp` covers the stock and captured LMB layouts plus negative cases. The release build reported **261 checks passed**.

## 2. YT Music title and artist in the native wheel

### Observed failure

With R2b audio working, the helper published current title and artist strings, but the native wheel showed none. Live and source tracing narrowed the loss to the plugin's native layout lookup: the YTMDesktop provider was delivering data through the shared interface, but the legacy metadata lookup had a fixed **512-entry** recovery bound. The captured LMB title metadata registry exposed more entries (the observed layout had 2,219 candidate slots), placing the title and artist fields beyond that bound. Artist resolution returned "not found", so the native field update path returned before writing either field. This was neither missing source metadata nor a Unicode rendering failure.

### Source-level fix

The fix is implemented in `src/radio-trial/MetadataUiPass.h` and its use in `src/radio-trial/RadioTrial.cpp`.

- **Normal path stays fast.** Validated title and artist slot indices are cached. Normal updates and refreshes read those indices directly.
- **Recovery is bounded and on demand.** When a cached slot misses, `recoverField` first scans the legacy 512-slot range, then scans up to 16,384 candidate slots for layouts whose header indicates a larger registry. The scan validates entry shape and uniqueness rather than taking the first textual match. If the scan cannot establish a unique field, it refuses that field.
- **No new polling loop.** The upstream event-driven refresh cadence and manual/automatic track-change triggers are unchanged. Recovery is not run on every update.
- **Oversized-layout misses are negatively cached.** A 1,000 ms per-thread backoff prevents expensive repeated scans when a field is genuinely absent. The cache invalidates on a successful recovery or when ambiguous/multiple matches are encountered.
- **Stale metadata is cleared.** Cached indices or failed recovery cannot leave the previous artist/title latched after a track change. Missing artist or title falls back cleanly, including the existing single-line and partial-metadata behavior.
- **Unicode is passed through unchanged.** The native layout accepts UTF-16 text; regression coverage includes non-ASCII titles/artists. No ASCII-only conversion or lossy normalization was added.

`tools/verify-metadata.cpp` adds large-registry fixtures (2,219 slots), cache reuse, missing-field backoff, Unicode and partial-metadata cases. The release build printed the native metadata PASS line and reported: first recovery reads 2,355; four cached refreshes 276 reads; absent-artist recovery 2,313 reads; throttled retry 44 reads.

## Runtime evidence and scope

The live installation used for diagnosis was LarpMoreBetter 0.7.0-experimental with ViceHook 0.13.0 and YTMDesktop. The user confirmed the working station/audio after the earlier compatibility work and then confirmed native title/artist display after this metadata fix. A real screenshot from that verification, attached to the pre-release, shows the radio wheel with **YT MUSIC RADIO**, **FOREVER YOUNG**, and **ALPHAVILLE**. The screenshot evidences the UI; audio/helper behavior was confirmed separately by the user and observed in runtime logs during diagnosis.

The compatibility acceptance is intentionally limited to the pinned LMB build. Spotify desktop transport, local files, VISE live loading, other game builds and other LMB versions were not re-validated in-game for this fork; see the [verification report](Verification-v2.0.1-dedtype.1.md). If the title or runner changes, the adaptive path rejects by design rather than guessing.

## Rollback

- To return to stock-only signature acceptance on the same install, set `SpinlockCompatibility=StockOnly` under `[Compatibility]` in `SpotifyRadio.ini` and restart. With LMB's spin fix enabled, startup will reject as upstream v2.0.1 did; this is not a workaround for running unmodified upstream.
- To replace the fork with upstream Spotify Radio, use the upstream installer for the same managed installation. Do not manually delete shared dependencies or unrelated mods.
- The fork changes no LMB binaries and does not rewrite the user's LMB configuration.
