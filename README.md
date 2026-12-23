# Encore M3Pro

**Encore M3Pro** is an open-source custom firmware project, binary patchset, UX/UI overhaul, and reproducible OTA packaging pipeline for the **FiiO M3 Pro** DAP (Ingenic X1000E, MIPS32r2/O32, Linux 3.10.14, MiniGUI 3.2, 56 MB usable RAM).

> **Project Disclosure & Heritage:**
> - **Fork of FiiO's final official release:** Built on top of **FiiO M3 Pro Firmware 1.1.1** (the last official firmware released by FiiO in **2021**).
> - **AI-assisted development:** Reverse engineering, MIPS32 C/assembly patches, QEMU verification harnesses, and OTA signing tooling were developed with **AI assistance** and validated on real FiiO M3 Pro hardware.
> - **Legal notice:** This repository does **not** distribute proprietary FiiO binaries or `M3Pro.zip` firmware packages. To build an OTA image yourself, supply your own official FW 1.1.1 `M3Pro.zip` (`SHA-256: fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932`). Firmware modifications are performed at your own risk — always keep a copy of the original `M3Pro.zip` for official recovery rollback (`Vol+` + `Power`).

---

## Screenshots (`v1.3.0-beta.4`)

All screenshots captured directly on a real **FiiO M3 Pro** using the built-in `Vol+` + `Power` screenshot shortcut.

| Home (3×2 + Shuffle All) | Quick Menu (opaque buttons) | Lock Screen (Playing) | Lock Screen (Idle) |
| :---: | :---: | :---: | :---: |
| ![Home](docs/screenshots/01_home.png) | ![Quick Menu](docs/screenshots/02_quick_menu.png) | ![Lock Screen Playing](docs/screenshots/03_lock_playing.png) | ![Lock Screen Idle](docs/screenshots/04_lock_idle.png) |

| Now Playing (Orange) | Now Playing (Rose) | Now Playing (Marquee + Blue) |
| :---: | :---: | :---: |
| ![Now Playing Orange](docs/screenshots/05_now_playing_1.png) | ![Now Playing Rose](docs/screenshots/06_now_playing_2.png) | ![Now Playing Marquee Blue](docs/screenshots/07_now_playing_marquee_blue.png) |

| Artists (`"The "` sort) | Play Settings (Smooth Shuffle) | About (`v1.3.0-beta.4`) | About (`[DEV]` Mode) |
| :---: | :---: | :---: | :---: |
| ![Artists Sort](docs/screenshots/11_artists_sort.png) | ![Play Settings](docs/screenshots/08_play_settings_smooth.png) | ![About](docs/screenshots/09_about.png) | ![About DEV](docs/screenshots/10_about_dev.png) |

---

## Installation Guide (`v1.3.0-beta.4`)

### Flash a pre-built signed OTA
1. **Prepare rollback:** Keep a copy of FiiO's official FW 1.1.1 `M3Pro.zip` (`fb030a84...`) on your computer (or on a spare microSD card).
2. **Download & rename:** Download `98d_M3Pro_encore_beta4.zip` from the release page and **rename it to `M3Pro.zip`**.
3. **Copy to microSD root:** Place `M3Pro.zip` in the **root directory** of your microSD card (not inside any subfolder).
4. **Flash:**
   - **From the player UI:** Go to **Settings → Firmware update** and confirm.
   - **From Official Recovery:** Power off completely, then hold **`Vol+` + `Power`** until recovery boots and applies `M3Pro.zip`.
5. **Verify:** Open **Settings → About** and confirm **`Encore M3Pro`** / **`FW 1.3.0-beta.4`**.

> **Only `mtd3` (`rootfs`) is updated:** `uboot` (`mtd0`), `kernel` (`mtd1`), `recovery` (`mtd2`), and user data (`mtd4`) remain untouched bit-for-bit.

### Rollback to Stock FW 1.1.1
1. Copy the **original** FiiO `M3Pro.zip` (`SHA-256: fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932`) to the root of your microSD card.
2. Power off the M3 Pro and hold **`Vol+` + `Power`** to enter official recovery.

---

## What's New Since Official FW 1.1.1 (2021)

### Offline Scrobbler & Playback Fixes (`v1.3.0-beta.1` – `v1.3.0-beta.4`)
- **Offline Scrobbler:** Lightweight 2 s background timer (works with screen on, locked, or off) writing directly to your microSD card when a track meets the official Last.fm rule (duration ≥ 30 s, played ≥ 50% or ≥ 240 s):
  - `/mnt/sd_0/.scrobbler.log` — standard **Audioscrobbler v1.1** TSV (Last.fm / Rockbox / Pano Scrobbler compatible).
  - `/mnt/sd_0/.encore_listens.jsonl` — **ListenBrainz JSONL** format with safe JSON escaping.
- **Zero-dependency uploader script:** [`tools/encore_scrobble_sync.py`](tools/encore_scrobble_sync.py) auto-detects the microSD on macOS/Linux, forces IPv4 (avoiding broken IPv6 timeouts on `api.listenbrainz.org`), supports `--tz-offset`, `--dry-run`, `--archive`, and local deduplication.
- **True Shuffle `Prev / Rewind` history:** Fixes a stock FW 1.1.1 bug in `get_random_db_pre` (`0x004646fc`) where pressing Previous incremented instead of stepping back. `Prev` and `Next` now move linearly backward and forward through the shuffled queue and update the session counter accurately.
- **Now Playing counter black-box fix:** Fixes a stock bug in `title_view_on_layout` (`0x005937c0`) where the total count label (`id=4`) added its old bottom offset twice and briefly overlapped the album cover.
- **Idle lock-screen cover art fix:** Guards `get_cover_using_type()` with `fiolock_is_idle()` in `fiolock_draw_bg()` so stopping playback or disconnecting from USB leaves only the centered clock, date, and battery on the clean dark gradient.

### Now Playing, Controls & Developer Tools (`v1.2.1-beta.1` – `v1.2.2-beta.3`)
- **Dynamic cover-colored progress bar:** Recolors the Now Playing progress bar (`control_2sec_view`) to match each album cover's dominant accent color while keeping the white thumb, unfilled track, and stock audio-format badge (`FLAC | 44.1 kHz | 16 bit [SQ]`) intact.
- **Now Playing horizontal marquee scrolling:** Long track titles and artist/album names scroll smoothly instead of truncating statically.
- **Smart / Genre-Aware Shuffle (`Smooth shuffle`):** Play Settings item 9 toggle (`ON`/`OFF`, localized in all 13 firmware languages) that dynamically reads `GENRE` and `ARTIST` from `song.db` to avoid jarring jumps while reducing artist repeats.
- **Shuffle All session counter (`N/total`):** Centered, persists across tracks, and decrements on `Previous`.
- **Hardware screenshot shortcut (`Vol+` + `Power`):** Saves `340×800` 24-bit BMPs to `/mnt/sd_0/screenshots/encore_XXXX.bmp`. Volume popup suppressed on both `Vol+` and `Vol-` (live volume updates cleanly in the topbar).
- **Android-style 7-tap Developer menu:** Tapping **FW** 7 times in **Settings → About** toggles **`[DEV]`** and the **`Tool`** (ADB) entry in Settings (default OFF, persisted in `/data/userfs/encore_dev_tools`; retains `M3Pro20200418.bin` SD fallback).
- **Persistent microSD dev boot:** `play.sh` supports `/data/dev_boot_sd` + `/mnt/sd_0/player_dev` for testing builds without reflashing NAND.
- **Low-latency lock screen refresh & redesigned buttons:** Song-key + cover-signature poll every 240 ms plus instant trigger on track change. Larger, opaque dark-slate `Prev / Play / Pause / Next` buttons prevent Play/Pause bleed-through in the swipe-down quick menu.

### Performance, Lock Screen & Home Menu (`v1.1.2-alpha.1` – `v1.2.0-beta.1`)
- **Single-scan SQLite title cache (`58M`):** ~26.5× faster on `song_real.db`.
- **In-place `O(N)` Fisher-Yates shuffle (`70`):** ~147× faster in QEMU for `N=4,000`, using `sqlite3_randomness`.
- **Native `Shuffle All` button:** Added to song-list titlebars and directly on the clean **3×2 Home menu**.
- **Apple Music–style lock screen:** `252×252` rounded cover art, 4-corner dynamic gradient, frosted glass controls card, idle vertical centering, 24-hour AM/PM removal, and `120 ms` horizontal marquee scrolling.
- **Clean Home & 13-language localization:** Removed Calculator, E-book, and Photo Gallery globally; solid `#000000` OLED-friendly Home background; renamed `Category` → `Music` in all 13 firmware languages.
- **iPod-style Artist sorting:** Ignores leading `"The "` (case-insensitive) and recomputes `ARTIST_CODE` in memory for the A–Z sidebar without rescanning `song.db`.

---

## Syncing Offline Scrobbles (macOS / Linux)

```zsh
python3 tools/encore_scrobble_sync.py --tz-offset -3600 --dry-run
export LISTENBRAINZ_TOKEN="YOUR_TOKEN"
python3 tools/encore_scrobble_sync.py --tz-offset -3600 --archive
```

- Use `--tz-offset -3600` for UTC+1 (CET) or `-7200` for UTC+2 (CEST); omit if your RTC is already UTC.
- On macOS with Python.org installers, run `"/Applications/Python 3.14/Install Certificates.command"` once if you see an SSL verification error.

---

## Validation Status (`v1.3.0-beta.4`)

- **QEMU (`98d_harness_qemu.elf`):** **35/35 scenarios passed** (`max_lock_depth=1`), covering lock screen rendering, 24h mode, idle centering, marquee + race guard, Home Shuffle All, `"The "` Artist sort, screenshot shortcut, Vol+ popup deferral, Now Playing dynamic seek bar (`bar_h=7`), Smart Shuffle, 7-tap Dev menu, Offline Scrobbler (`<30s` skip, 50% rule, 240 s cap, no double-scrobble), and linear Shuffle Prev/Next wrap-around.
- **Patch audit:** `313` modified bytes inside the `78_` span (`0` unauthorized), `DYNAMIC` section identical to base, `PT_LOAD filesz == memsz` aligned to `0x00b40000`.
- **OTA signing:** **75/75** `update*.zip` verified (`openssl cms -verify` + PKCS#1 v1.5 RSA-2048 against real `mtd2` `res/key/key.pub`).
- **Real hardware (FiiO M3 Pro):** Flashed to NAND (`mtd3`) via signed OTA and validated across all screens shown above.

---

## Hash Reference (`v1.3.0-beta.4`)

| Artifact | SHA-256 |
| --- | --- |
| Original `M3Pro.zip` (FW 1.1.1) | `fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932` |
| Original `player` (FW 1.1.1) | `56bd1ad621e50b6bc441cc6471706f8dd3c1873573ba61317255d8dd2fa5d621` |
| Patched `player` (`98d_player_encore_beta4.elf`) | `806b18b4785b4dfa5cdf116f1dbd883caa33a24ed634292ff493b5b4573bc4cd` |
| Minimal `system.ubi` (`98d_system_minimal_beta4.ubi`) | `f2b266daba99a5632d90b734be5fcb034b72d6e111da1b7bdbf5e1f83422fa63` |
| Signed OTA (`98d_M3Pro_encore_beta4.zip`) | `8c1b8ad11f18dbbebec84c0c552f5ea54819a5d2795ce307bccb62470e172c8a` |

---

## Repository Layout

```text
patches/
  58m_title_cache/       # Single-scan SQLite title cache
  70_shuffle_oN/         # Fisher-Yates O(N) shuffle
  78_shuffle_all_btn/    # Titlebar Shuffle All button
  95_encore_beta1/       # v1.2.0-beta.1 unified patchset
  98_encore_beta4/       # v1.3.0-beta.4 unified C module, linker script, patcher, play.sh, 13-lang strings & lock icons
tools/
  encore_scrobble_sync.py            # Offline Scrobbler uploader (ListenBrainz + Last.fm, IPv4-forced)
  98d_build_and_sign_ota.py          # v1.3.0-beta.4 OTA packager + 75/75 signature verifier
  72_signapk_wholefile.py            # SignApk whole-file verifier/signer
tests/
  98_beta4_qemu/         # Unified 35-scenario QEMU verification harness
docs/
  screenshots/           # Real hardware screenshots (Vol+ + Power)
BACKLOG.md               # Roadmap and completed milestones
```

---

## Safety Rules

- **NEVER** run `/etc/init.d/S90adb` on the M3 Pro (that script executes `ubiformat /dev/mtd4 -y`).
- See [docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt](docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt) for native ADB access details.

## Roadmap

See [BACKLOG.md](BACKLOG.md) for remaining work:
- Configurable Crossfade (`<= 4s`, Shuffle All only)
- Optional on-device **Most Played** view
- **Bit-Perfect EQ** pipeline audit & mode
