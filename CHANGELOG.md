# Changelog — Encore M3Pro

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
