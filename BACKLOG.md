# Encore M3Pro — Evolution Backlog

> Current validated hardware release candidate: **`v1.4.0-beta.1`** (`108_M3Pro_encore_beta9.zip`, SHA-256 `81c5f87c74156b1627fef99be51a4a8a33327daffa5735fe4cd377b82c30c4f3`, `fakeroot` + `-c 2048` superblock match, 75/75 OTA signatures verified).

## Remaining Priorities (Not Started Yet)
1. **Duplicate track remover script** — companion CLI script (zero external deps, `--dry-run` default) to scan the microSD music library and/or `song.db` and safely report/remove duplicate audio tracks (matching by audio hash/size + normalized artist/title metadata, preferring higher quality lossless copies when duplicates exist).
2. **Crossfade / Fade between tracks (`#9`)** — fade out the outgoing track and fade in the incoming track with user-selectable fixed presets up to **4s max** (or lower if constrained by the 56 MB RAM budget).
   - *Confirmed specs:* **Shuffle All only**; manual skip (`Next` / `Previous`) switches immediately with no fade.
   - *Technical note:* full audio-engine audit required (dual-decoder overlap vs. single-decoder fade-out/fade-in fallback); confirm auto-bypass for Bit-Perfect EQ / DSD during that audit.
3. **Most Played UI / SQLite play counters (`#14` part 2)** — Offline Scrobbler logs (`.scrobbler.log` + `.encore_listens.jsonl`) and uploader script (`tools/encore_scrobble_sync.py`) are done; an optional on-device "Most Played" view/counter remains.
4. **Bit-Perfect EQ option** — requires a full audio pipeline audit before implementation.

## Cross-Cutting Requirements
- **Full Localization (all 13 firmware languages):** every new menu item, toggle, label, and Settings option must be translated into all 13 native FW 1.1.1 language packs (`cz`, `de`, `en`, `es`, `fr`, `it`, `ja`, `ko`, `po`, `ru`, `th`, `zh_CN`, `zh_TW`) before signing any release.

## Completed Items
- **Lock screen — Album Art + Apple Music–style dynamic background** (`v1.1.2-alpha.2`, Rounds 81–83)
  - Centered idle clock/date/battery and 24h mode AM/PM removal (`v1.1.2-alpha.3`, Round 85).
  - **Low-latency track change refresh** (`v1.2.2-beta.3`, Round 97): song-key + cover-sig poll every 240 ms plus immediate trigger on `fionp_update_title`.
  - **Redesigned `Prev / Play / Pause / Next` buttons** (`v1.2.2-beta.3`, Round 97b): larger, opaque dark-slate disc with crisp white icons (fixes quick-menu Play/Pause bleed-through).
- **#1 Hide `Tool` option in Settings via Android-style 7-tap Dev menu** (`v1.2.1-beta.1`, Round 96j) — 7 taps on About FW toggles `[DEV]` suffix and Settings `Tool` entry (`/data/userfs/encore_dev_tools`, default OFF; keeps `M3Pro20200418.bin` SD fallback).
- **#2 Remove Calculator app** (`v1.1.2-alpha.3`, Round 84).
- **#3 Remove E-book app** (`v1.1.2-alpha.3`, Round 84; slot reused for `Shuffle All`).
- **#4 Remove Photo Gallery app** (`v1.1.2-alpha.3`, Round 84).
- **#5 Direct `Shuffle All` button on Home menu** (`v1.1.2-alpha.3`, Round 84).
- **#6 Ignore leading `"The "` when sorting Artists (iPod behavior)** (`v1.2.0-beta.1`, Round 95).
- **#7 Solid black Home screen background** (`v1.2.0-beta.1`, Round 95).
- **#8 Now Playing horizontal marquee scrolling** (`v1.2.1-beta.1`, Round 96).
- **#10 Shuffle All session track counter (`N/total`)** (`v1.2.1-beta.1`, Round 96e) — centered, persists & decrements on `Previous`.
- **#11 Smart / Genre-Aware Shuffle ("Smooth Transitions")** (`v1.2.1-beta.1`, Round 96) — Play Settings item 9 toggle (`Pure Random` vs. `Smooth Transitions`), 13-language localized.
- **#12 Persistent dev build from microSD** (`v1.2.1-beta.1`, Round 96) — `play.sh` checks `/data/dev_boot_sd` + `/mnt/sd_0/player_dev`.
- **#13 Now Playing dynamic cover color on progress bar** (`v1.2.2-beta.3`, Round 97c) — recolors the stock Now Playing `control_2sec_view` progress bar (`RGB(240, 68, 64)`) to the album cover's dominant accent color. Stock firmware already displays the detailed quality line (`FLAC | 44.1 kHz | 16 bit [SQ]`) below the cover, so the counter stays clean without duplicating it.
- **#15 Hardware screenshot shortcut (`Vol+` + `Power`)** (`v1.2.1-beta.1`, Round 96) — saves 340×800 24-bit BMPs to `/mnt/sd_0/screenshots/encore_XXXX.bmp`.
  - **Volume popup flash fix** (`v1.2.2-beta.3`, Round 97b) — volume popup suppressed on both `Vol+` and `Vol-` (live volume updates cleanly in the topbar).
- **Offline Scrobbler** (`v1.3.0-beta.1`, Round 98) — logs Last.fm `.scrobbler.log` (Audioscrobbler v1.1) and ListenBrainz `.encore_listens.jsonl` to `/mnt/sd_0/` on a lightweight 2 s background timer (official ≥ 30 s, ≥ 50% or ≥ 240 s rule). Paired with zero-dependency uploader [encore_scrobble_sync.py](tools/encore_scrobble_sync.py) (IPv4-forced, `--tz-offset`, `--archive`, local dedup).
- **Shuffle Prev/Rewind linear cursor fix** (`v1.3.0-beta.2`, Round 98b) — fixes stock `get_random_db_pre` bug that incremented instead of stepping back.
- **Now Playing counter `id=4` double-bottom black square fix** (`v1.3.0-beta.3`, Round 98c) — 1-instruction fix at `0x005937c0` (`move v1, v0`).
- **Idle lock-screen stale cover art fix** (`v1.3.0-beta.4`, Round 98d) — guards `get_cover_using_type()` with `fiolock_is_idle()` in `fiolock_draw_bg`.
- **Now Playing MP3/lossy bitrate (`kbps`) display** (`v1.4.0-beta.1`, Round 99) — hooks `update_play_code_info` (`0x0058b5b8`) to show `kbps` for `MP3`/`OGG`/`AAC` (MPEG1/2/2.5 Layer III frame header bitrate for CBR, `Xing` header average for VBR) while leaving lossless formats untouched.
- **Home Grid `Recent Albums` (last 10 added)** (`v1.4.0-beta.1`, Rounds 105–107) — re-enables Home slot `id=7` (7-icon grid) with custom crimson/white icon (`btu_home_counter.png`), translated across all 13 languages, reusing native `show_album_win_ex(1, 0, 0, 0)` ordered by `MAX(ADD_TIME) DESC, MAX(ID) DESC LIMIT 10` so newest albums appear at the top. Packed with `fakeroot` (`2136/2136`) + `-c 2048` matching stock UBIFS geometry.
- **Incremental / Delta Media Library Scan *(inspired by Sonix OS)*** (`v1.4.0-beta.1`, Rounds 106–108) — snapshots `SELECT ID, PATH FROM SONG` into a compact open-addressing hash table (`16 B/slot`), skips already-indexed `/mnt/sd_0/` paths in `addToFileQ` (`0x004e2abc`), preserves `SONG` rows, and prunes deleted rows safely in a single SQLite transaction (ignores internal `/data/userfs/song/Epic Trailer Theme.flac` in counters and aborts pruning on cancel or 0 SD tracks seen).
- **1%-step AXP192 Battery Percentage Readout** (`v1.4.0-beta.1`, Rounds 107–108) — hooks both `get_current_battery_text()` call sites (`0x0066757c`, `0x0066f85c`) to read `/sys/class/power_supply/battery/voltage_now` (mV) and `/sys/class/power_supply/usb/online` with a 5 s cache, 11-point 1S Li-ion OCV curve (`3400–4180 mV`), `-60 mV` charge compensation, EMA smoothing, and monotonic anti-bounce guard.
- **Safe Boot/Config-Reload Volume Cap (`max 20`)** (`v1.4.0-beta.1`, Round 108) — hooks `init_hardware()` (`0x004244d0`, `0x00424504`) and `load_config_cb()` (`0x00434ab4`, `0x00434ad0`) to clamp startup/reload volume to `20` (prevents `60` blasts after reboot or USB disconnect while keeping normal `Max volume` control during playback).
