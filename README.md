# Encore M3Pro

**Encore M3Pro** is an open-source custom firmware project, binary patchset, UX/UI overhaul, and reproducible OTA packaging pipeline for the **FiiO M3 Pro** DAP (Ingenic X1000E, MIPS32r2/O32, Linux 3.10.14, MiniGUI 3.2, 56 MB usable RAM).

> **Project Disclosure & Heritage:**
> - **Fork of FiiO's final official release:** Encore M3Pro is a community fork/modification built on top of **FiiO M3 Pro Firmware 1.1.1** (the last official firmware released by FiiO in **2021**).
> - **AI-assisted development:** This project's reverse engineering, MIPS32 C/assembly patches, QEMU verification harnesses, and OTA signing tooling were developed with **AI assistance** and validated on real FiiO M3 Pro hardware.
> - **Legal notice:** This repository does **not** distribute proprietary FiiO binaries or `M3Pro.zip` firmware packages. To build an OTA image yourself, you must supply your own official FW 1.1.1 `M3Pro.zip` (`SHA-256: fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932`). Firmware modifications are performed at your own risk — always keep a copy of the original `M3Pro.zip` for official recovery rollback (`Vol+` + `Power`).

---

## Installation Guide (`v1.2.0-beta.1`)

### Option A — Flash a pre-built signed OTA (recommended)
1. **Back up & prepare rollback:** Keep a copy of FiiO's official FW 1.1.1 `M3Pro.zip` (`fb030a84...`) on your computer (or on a spare microSD card) so you can always restore stock firmware if needed.
2. **Download the release package:** Download the signed `M3Pro.zip` (e.g., `95_M3Pro_encore_beta1.zip`) from the release page and **rename it to `M3Pro.zip`**.
3. **Copy to microSD root:** Place `M3Pro.zip` in the **root directory** of your microSD card (not inside any subfolder).
4. **Flash the firmware:**
   - **From the player UI:** Go to **Settings → Firmware update** and confirm.
   - **From Official Recovery:** Power off the M3 Pro completely, then hold **`Vol+` + `Power`** until it boots into recovery and applies `M3Pro.zip`.
5. **Verify installation:** Once the player reboots, open **Settings → About** and confirm it displays **`Encore M3Pro`** / **`FW 1.2.0-beta.1`**.

> **Only `mtd3` (`rootfs`) is updated:** `uboot` (`mtd0`), `kernel` (`mtd1`), `recovery` (`mtd2`), and user data (`mtd4`) remain 100% untouched bit-for-bit.

### Official Rollback to Stock FW 1.1.1
1. Copy the **original** FiiO `M3Pro.zip` (`SHA-256: fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932`) to the root of your microSD card.
2. Power off the M3 Pro and boot while holding **`Vol+` + `Power`** to enter official recovery.

---

## Everything Implemented Since Official FW 1.1.1 (2021)

### 1. Performance & Core Playback (`v1.1.2-alpha.1`)
- **Single-scan SQLite title cache (`58M`):** Replaces per-row database queries with a single `SELECT ID, TITLE, NAME FROM SONG` scan, heapsort, binary search, and contiguous memory pool (`realloc` shrink-to-fit), plus proper cache invalidation on track removal (`0x005c02f4`) and double-load cleanup. (~26.5× faster on `song_real.db`).
- **In-place `O(N)` Fisher-Yates shuffle (`70`):** Rewrites `generate_random_idx` (`0x00463e4c..0x00463fec`), eliminating the stock `O(N²)` array-shift loop (~147× faster in QEMU for `N=4,000`) and using `sqlite3_randomness` + unsigned `divu`.
- **Native `Shuffle All` button in the song-list titlebar (`78`):** Integrated via `create_title_container_win_ex` (`0x0068c360`) in **All Songs** and sub-lists (**Album / Artist / Genre / Playlist**) with `window_block_msg` double-tap protection.

### 2. Lock Screen Overhaul (`v1.1.2-alpha.2` & `v1.1.2-alpha.3`)
- **Album Art & Apple Music–style dynamic background:** Displays `252×252` rounded cover art above the playback controls over a smooth 4-corner dominant-color gradient extracted from the track's cover art (zero black placeholder box when idle).
- **Translucent frosted glass controls card:** 70/30 dark tint with a 1 px rim light and `+26 px` bottom padding so playback buttons sit cleanly inside the card.
- **Idle vertical centering:** When nothing is playing, the clock, date, and battery icon automatically center vertically (`y = 292 / 376 / 412`) and return cleanly to `42 / 126 / 162` on playback.
- **24-hour clock cleanup:** Automatically strips the trailing `AM/PM` indicator when the system clock is set to 24-hour mode.
- **Smooth `120 ms` horizontal marquee scrolling:** Long track titles and artist names scroll smoothly across the lock screen using native `create_timer_service` + `start_new_job` (`+4 px / 120 ms`, 6-tick pause), with a race-condition guard (`ADDR_CARD_BG_VALID`) that preserves `Prev / Play / Next` buttons with zero flicker.

### 3. Home Menu, Navigation & Localization (`v1.1.2-alpha.3` & `v1.2.0-beta.1`)
- **Clean 3×2 Home Menu + Direct `Shuffle All`:** Removed Calculator, E-book, and Photo Gallery apps globally (including their swipe-down quick-menu shortcuts, leaving Recorder centered at `x=134`) and added a ruby-red **`Shuffle All`** shortcut directly on the Home screen.
- **Renamed `Category` → `Music` across all 13 firmware languages:** Localized in `cz`, `de`, `en`, `es`, `fr`, `it`, `ja`, `ko`, `po`, `ru`, `th`, `zh_CN`, and `zh_TW`.
- **Solid `#000000` Home screen background (`v1.2.0-beta.1`):** Replaces the stock 280 KB starry wallpaper with a clean 2.1 KB pure-black OLED-friendly background.
- **iPod-style Artist sorting (`v1.2.0-beta.1`):** Ignores leading `"The "` (case-insensitive) when sorting the Artists list (e.g., `"The Beatles"` under `B`, `"The Abruptors"` under `A`) and recomputes the 3-byte `ARTIST_CODE` in memory so the **A–Z quick-search sidebar** matches — with **zero `song.db` rescan required** and `"Unknown"` preserved at index `0`.
- **Custom About branding:** Displays `Encore M3Pro` / `FW 1.2.0-beta.1` in **Settings → About**.

---

## Validation Status (`v1.2.0-beta.1`)

- **Off-device (`qemu-mipsel` & static audits):**
  - `95_harness_qemu.elf`: **22/22 scenarios passed** (`95-BETA1-QEMU-ALL-OK, max_lock_depth=1`), covering lock screen rendering, 24h mode, idle centering, `120 ms` marquee + race guard, Home Shuffle All, About branding, and `"The "`-ignoring Artist sort + A–Z code recomputation.
  - Real `song_real.db` sanity check (`139` distinct artists, `15` starting with `"The "`): verified exact iPod ordering and `ARTIST_CODE` mapping.
  - Regression audit: `2,146 / 2,146` bytes from `58M + 70 + 78` intact; only `3` additional base-text bytes (`0x5b5d18..0x5b5d1a`) changed vs `v1.1.2-alpha.3`.
  - UBIFS: `70,090,752 B` (`550` active LEBs + `2` erased `0xFF` LEBs, `min_io=2048`, `LZO`, `flags=0`), canonical manifest shows **exactly `16 / 2,135`** modified entries.
  - OTA signing: **75/75** `update*.zip` verified (`openssl cms -verify -binary` + PKCS#1 v1.5 RSA-2048 against real `res/key/key.pub` extracted from `mtd2`).
- **Real hardware (FiiO M3 Pro):**
  - Tested live via `mount --bind` and **permanently flashed to NAND (`mtd3`) via signed OTA** — confirmed working: solid black Home screen, iPod-style `"The "` Artist sorting + A–Z sidebar, lock screen album art/marquee, Shuffle All, and `FW 1.2.0-beta.1` in About.

---

## Repository Layout

```text
patches/
  58m_title_cache/       # MIPS32 C helper + linker script + Python patcher + hashes
  70_shuffle_oN/         # Fisher-Yates O(N) in MIPS32 C + linker script
  78_shuffle_all_btn/    # Shuffle All titlebar button in MIPS32 asm + linker script + patcher
  95_encore_beta1/       # Encore M3Pro v1.2.0-beta.1 unified C module, linker script, patcher, icons & 13-lang strings
tools/
  72_signapk_wholefile.py            # SignApk whole-file verifier/signer (0xFFFF footer)
  79_build_and_sign_ota.py           # v1.1.2-alpha.1 OTA packager
  95_build_and_sign_ota.py           # v1.2.0-beta.1 OTA packager + 75/75 verification vs mtd2 key.pub
  67_gerar_songdb_sintetico_de_pasta.py
tests/
  58m_qemu/              # QEMU suite (21 scenarios)
  58m_sqlite/            # Host libsqlite3 + ASan/UBSan suite
  70_shuffle_qemu/       # QEMU Fisher-Yates O(N) benchmark/validation
  78_shuffle_btn_qemu/   # QEMU Shuffle All button suite (12 scenarios)
  95_beta1_qemu/         # QEMU v1.2.0-beta.1 unified suite (22 scenarios)
docs/                    # Technical reports and SHA-256 manifests
BACKLOG.md               # Future roadmap and confirmed feature specs
```

---

## Hash Reference (`v1.2.0-beta.1`)

| Artifact | SHA-256 |
| --- | --- |
| Original `M3Pro.zip` (FW 1.1.1) | `fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932` |
| Original `player` (FW 1.1.1) | `56bd1ad621e50b6bc441cc6471706f8dd3c1873573ba61317255d8dd2fa5d621` |
| Patched `player` (`v1.2.0-beta.1`) | `724fa3928d5164b19b3b32a5d26484d605d634e35814aec43084199d2f33b2fa` |
| Solid black Home BG (`95_img_home_bg_black.png`) | `3283abc4345cd44691769f42f98dbe1cb5f2e907dde15d14703c9282dac3cb74` |
| Minimal `system.ubi` (`v1.2.0-beta.1`) | `9011c8e4737be18b20d06f482c3a767f5af457174c1073ca5697552bf35e5e84` |
| Signed OTA (`95_M3Pro_encore_beta1.zip`) | `ca6552880350febee43c5239a23c33d2339a1e299d4c5cecf9ebad48bfe04127` |

> **Note on script paths:** Python build scripts reference the local development workspace path (`/home/antigravity/FiiO-M3Pro`). Adjust the `BASE` constant if running from another directory.

---

## Safety Rules

- **NEVER** run `/etc/init.d/S90adb` on the M3 Pro (that script executes `ubiformat /dev/mtd4 -y`).
- See [docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt](docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt) for details on native ADB mode (`M3Pro20200418.bin`) and the public Ingenic X1000 SDK `testkey`.

## Roadmap

See [BACKLOG.md](BACKLOG.md) for upcoming work, including:
- Now Playing horizontal marquee scrolling & dynamic cover color / quality badge
- Offline Scrobbler (Last.fm `.scrobbler.log` + ListenBrainz)
- Bit-Perfect EQ audit & mode
- Configurable Crossfade (`<= 4s`, Shuffle All only), Smart / Genre-Aware Shuffle, and Shuffle session counter (`1 / N`)
- Persistent microSD dev build boot & hardware screenshot shortcut

## License

Original patches, tools, tests, and documentation are licensed under the [MIT License](LICENSE). FiiO and Ingenic firmware images, assets, and trademarks belong to their respective owners.
