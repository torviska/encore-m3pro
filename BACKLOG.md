# Encore M3Pro — Future Evolution Backlog

> Items recorded for future versions. **Do not start** until the current evolutions (Apple Music–style lock screen / Offline Scrobbler / Bit-Perfect EQ) are completed.

## Active / Next Priorities
- **Lock screen — Album Art + Apple Music–style dynamic background** (`v1.1.2-alpha.2`, Rounds 81–83 — verified on real hardware in `81d`, `Encore M3Pro` / `FW 1.1.2-alpha.2` branding added in About, signed OTA `83_M3Pro_encore_alpha2.zip` flashed to NAND)
  - *Future lock screen refinements (deferred):*
    - Improve sync/latency when updating track title and album art after a new track starts playing (~1.5–6 s observed in `IMG_0037.MOV`).
    - Redesign the style/background of the `Prev / Play / Pause / Next` buttons on the lock screen.
- **Offline Scrobbler** (Last.fm `.scrobbler.log` + ListenBrainz JSONL/uploader) — requires setting the device RTC clock first (currently default `01-03 Fri AM`).
- **Bit-Perfect EQ option** (full audio pipeline audit required before implementation).

## Cross-Cutting Requirements
- **Full Localization (all 13 firmware languages):** every new menu item, toggle, label, and Settings option must be translated into all 13 native FW 1.1.1 language packs (`cz`, `de`, `en`, `es`, `fr`, `it`, `ja`, `ko`, `po`, `ru`, `th`, `zh_CN`, `zh_TW`) before signing any release.

## Future Backlog (do not start yet)
1. **Hide `Tool` option in Settings** — already gated by `/mnt/sd_0/M3Pro20200418.bin`; removing the trigger file hides it automatically while keeping safe ADB access available.
2. **Remove Calculator app** — implemented in Round 84 (`v1.1.2-alpha.3`).
3. **Remove E-book app** — implemented in Round 84 (`v1.1.2-alpha.3`, slot reused for `Shuffle All`).
4. **Remove Photo Gallery app** — implemented in Round 84 (`v1.1.2-alpha.3`).
5. **Direct `Shuffle All` button on the home menu** — implemented in Round 84 (`v1.1.2-alpha.3`).
6. **Ignore leading `"The "` when sorting Artists (iPod behavior)** — implemented in Round 95 (`v1.2.0-beta.1` candidate, QEMU 22/22 passed, awaiting hardware validation).
7. **Solid black Home screen background** — implemented in Round 95 (`v1.2.0-beta.1` candidate, QEMU 22/22 passed, awaiting hardware validation).
8. **Now Playing screen horizontal marquee scrolling** — port smooth horizontal marquee scrolling to the Now Playing title/album labels (`start_scroll_text` is stubbed out in the stock firmware).
9. **Configurable Crossfade / Fade between tracks** — fade out the outgoing track and fade in the incoming track with user-selectable fixed presets up to **4s max** (or lower if constrained by the 56 MB RAM budget). *Confirmed specs:* **Shuffle All only**; manual skip (`Next` / `Previous`) switches immediately with no fade. *Technical note:* full audio-engine audit required (dual-decoder overlap vs. single-decoder fade-out/fade-in fallback); confirm auto-bypass for Bit-Perfect EQ / DSD during that audit.
10. **Shuffle All session track counter (`1 / N`)** — display the sequential position within the current Shuffle All session (`1` up to total library size). *Confirmed specs:* **keep both** counters (session counter alongside the existing library `index / total` counter in Now Playing); **`Previous` decrements** the counter (tracks position in the shuffle session); **persist across pause/reboot** when resuming the same Shuffle All session, and **reset to `1`** whenever a new Shuffle All session is triggered from any Shuffle All button.
11. **Smart / Genre-Aware Shuffle ("Smooth Transitions")** — avoid jarring genre/energy jumps (e.g., slow Reggae directly into fast Punk) when building a Shuffle All queue, using minimal RAM (~1 byte/track, e.g., ~2.7 KB for 2,744 tracks or ~10 KB for 10,000 tracks, < 2 ms runtime right after Fisher-Yates). *Confirmed specs:* **user-selectable toggle in Settings** (`Pure Random` vs. `Smooth Transitions`); **100% on-device and library-agnostic** — dynamically reads and normalizes `GENRE` and `ARTIST` directly from whichever `song.db` is installed on any user's M3 Pro (never hardcoded to a single demo library). *Real `song_real.db` baseline:* `GENRE` is 90.7% populated (2,490/2,744), `ARTIST`/`ALBUM` 100%, no `BPM` column, `DURATION` only 2/2,744. *Strategy:* normalize `GENRE` (trim + lowercase) into a broad, generic energy/affinity taxonomy (e.g., ambient/acoustic/jazz/classical/reggae/dub → soul/r&b/blues/folk/latin/ska → indie/pop/rock/alternative → punk/electronic/dance → metal/hardcore, with exact-genre match preferred and unknown genres treated as wildcards), perform bounded-window re-ordering with artist anti-repeat spacing, and optionally support a companion PC/Mac BPM sidecar file for tempo-aware transitions later.
12. **Persistent dev build from microSD** *(inspired by Sonix OS)* — gate a safe boot-time override behind a flag file in `/data` (e.g., `/data/dev_boot_sd`). When enabled and a test binary exists on the microSD card (e.g., `/mnt/sd_0/player_dev`), launch it across reboots without reflashing NAND; deleting the flag or binary immediately reverts to stock/installed `/usr/project/bin/player`.
13. **Now Playing dynamic cover color + audio quality badge** *(inspired by Sonix OS)* — port the existing lock-screen dominant cover-art color palette to Now Playing controls/progress bar, and display a lightweight quality badge (`Lossy` / `CD` / `Hi-Res` / `DSD`) derived from file format/sample-rate metadata.
14. **Most Played & play history (paired with Offline Scrobbler)** *(inspired by Sonix OS)* — track incremental play counts and recent play history in SQLite (or a lightweight sidecar log) alongside the offline Last.fm `.scrobbler.log` / ListenBrainz JSONL export.
15. **Hardware screenshot shortcut (`Vol+` + `Power`)** *(inspired by Sonix OS)* — optional toggle (default off) to capture `/dev/fb0` and save a timestamped image to the microSD card for easier visual bug reporting during beta testing.
