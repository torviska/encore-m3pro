# Changelog — Encore M3Pro

All notable changes to **Encore M3Pro** (forked from FiiO M3 Pro official FW 1.1.1, released in 2021) are documented in this file.

## [1.2.0-beta.1] - 2026-12-21

First public beta release, verified in QEMU (22/22) and permanently flashed/tested on real FiiO M3 Pro hardware (`mtd3`).

### Added
- **Solid black Home screen background (`95_img_home_bg_black.png`):** Replaces the 280 KB starry wallpaper with a 2.1 KB `#000000` background, freeing ~278 KB in UBIFS.
- **iPod-style Artist sorting (`fioartist_sort_ignore_the`):** Sorts artists starting with `"The "` (case-insensitive) under their second word (e.g., `"The Beatles"` under `B`), preserves `"Unknown"` at index `0`, and recomputes 3-byte `ARTIST_CODE` in memory so the A–Z quick-search sidebar works with **zero `song.db` rescan**.
- **22-scenario QEMU test suite (`tests/95_beta1_qemu/`)** and signed OTA pipeline (`tools/95_build_and_sign_ota.py`).

### Changed
- Updated **Settings → About** firmware version to `FW 1.2.0-beta.1`.

---

## [1.1.2-alpha.3] - 2026-12-21

### Added
- **Direct `Shuffle All` icon on the 3×2 Home menu** (ruby-red icon reusing the removed E-book slot).
- **Smooth `120 ms` lock screen marquee scrolling** for long track titles and artists (`create_timer_service` + `start_new_job`, `+4 px / 120 ms`, 6-tick pause) with `ADDR_CARD_BG_VALID` race guard preventing button flicker.
- **Idle lock screen vertical centering** for clock, date, and battery (`y = 292 / 376 / 412`).
- **24-hour clock cleanup:** omits trailing `AM/PM` when `get_time_mode() != 1`.
- **Translucent frosted glass controls card** (`70/30` dark tint + 1 px rim light + `+26 px` bottom padding).

### Changed
- Renamed `Category` to `Music` across all **13 firmware languages** (`cz`, `de`, `en`, `es`, `fr`, `it`, `ja`, `ko`, `po`, `ru`, `th`, `zh_CN`, `zh_TW`).
- Cleaned up swipe-down quick menu (Recorder centered at `x=134`; Calculator & E-book removed).

### Removed
- Globally disabled Calculator, E-book, and Photo Gallery app entrypoints.

---

## [1.1.2-alpha.2] - 2026-12-20

### Added
- **Lock screen Album Art & Apple Music–style dynamic background:** `252×252` rounded cover art placed above playback controls over a 4-corner dominant-color gradient (no black square when idle).
- **Custom About branding:** `Encore M3Pro` model string in **Settings → About**.

---

## [1.1.2-alpha.1] - 2026-12-20

First functional release permanently installed on NAND (`mtd3`) via official recovery, based on the official FiiO M3 Pro FW 1.1.1.

### Added
- **`78` Native `Shuffle All` button in the titlebar** (`RelativeLayout` `340×66 px`, official `35×35` `btn_playview_meuns_random_{n,p}.png` icon, `14 px` right margin, automatic `unload_bmp`).
- **`79` OTA packaging and signing pipeline** with 75/75 signature verification against the real `mtd2` `res/key/key.pub` and a canonical `1/2,135` rootfs manifest diff.
- Automated test suites under `qemu-mipsel` (`58M`, `70`, `78`) and host `libsqlite3` (ASan/UBSan).

### Improved
- **`58M` SQLite title cache (Strategy D):** single `SELECT ID, TITLE, NAME FROM SONG` scan + heapsort + binary search + contiguous pool with `realloc` shrink-to-fit.
- **`70` In-place `O(N)` Fisher-Yates shuffle** replacing the original `O(N²)` implementation in `generate_random_idx`.

### Fixed
- Cache invalidation in the `db_song_data_set_remove` hook (`0x005c02f4`) and cleanup on double load.
- Aliasing/UAF prevention on the shared `*(toolbar + 0xd8)` buffer used by `get_toolbar_random_mode_{n,p}`.
- Random index generation using `sqlite3_randomness` + unsigned `divu` (no `srand`, no negative index).

### Security
- `mtd0` (`uboot`), `mtd1` (`kernel`), `mtd2` (`recovery`), and `mtd4` (`data`) remain bit-for-bit identical (original `update000..005.zip`).
