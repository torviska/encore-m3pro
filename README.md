# Encore M3Pro

Custom firmware, surgical performance patches, UX/UI enhancements, security audits, and reproducible OTA tooling to give new life to the **FiiO M3 Pro** (based on official FW 1.1.1 — Ingenic X1000E, MIPS32r2/O32, Linux 3.10.14, MiniGUI 3.2, 56 MB usable RAM).

> **Legal notice:** This repository does **not** distribute proprietary FiiO binaries or `M3Pro.zip` firmware packages. You must provide your own official FW 1.1.1 `M3Pro.zip` (`SHA-256: fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932`). Firmware modifications are performed at your own risk — always keep the original `M3Pro.zip` ready for official recovery rollback (`Vol+ + Power`).

---

## What `v1.1.2-alpha.1` delivers

Only **2,146 bytes** modified in `/usr/project/bin/player` (out of `8,140,506` bytes), leaving `uboot` (`mtd0`), `kernel` (`mtd1`), `recovery` (`mtd2`), and user data (`mtd4`) untouched:

1. **Single-scan SQLite title cache (`58M`)** — `patches/58m_title_cache/`
   - Replaces per-item database queries with a single `SELECT ID, TITLE, NAME FROM SONG` scan + heapsort + binary search + contiguous pool with `realloc` shrink-to-fit.
   - Fixes cache invalidation on the `remove` hook (`0x005c02f4`) and cleanup on double load.
   - ~26.5× faster on host against `song_real.db` (`2,744` tracks, `53.7 KB` RAM; ~`391 KB` projected for `20,000` tracks).
2. **In-place `O(N)` Fisher-Yates shuffle (`70`)** — `patches/70_shuffle_oN/`
   - Rewrites `generate_random_idx` (`0x00463e4c..0x00463fec`) eliminating the original `O(N²)` array-shift loop.
   - ~147× faster in QEMU (`N=4,000`, `1×16 KB` vs `2×16 KB`).
3. **Native `Shuffle All` button in the titlebar (`78`)** — `patches/78_shuffle_all_btn/`
   - Clean integration via `create_title_container_win_ex` (`0x0068c360`) using the official `35×35` icon (`/topbar/btn_playview_meuns_random_{n,p}.png`), `14 px` right margin, and automatic `unload_bmp`.
   - Avoids the `*(toolbar + 0xd8)` aliasing bug by setting `_p` through `image_view_set_press_path`.
   - Uses `sqlite3_randomness` + unsigned `divu` and `window_block_msg` against double-tap races.
   - Works in **All Songs** and sub-lists (**Album / Artist / Genre / Playlist**).

---

## Validation status (`v1.1.2-alpha.1`)

- **Off-device:**
  - Byte-by-byte audit: `0` unauthorized bytes, `0` overlap between `58M`, `70`, and `78`, identical `PT_LOAD` and `DYNAMIC` headers.
  - `qemu-mipsel`: `58M` (`21/21`, `0 leaks`), `70` (`O(N)`), `78` (`12/12`).
  - Host `libsqlite3` + ASan/UBSan: `67-58M-REAL-SQLITE-ASAN-ALL-OK`.
  - UBIFS: `70,090,752 B` (`552.0` LEBs, `+0 B` diff), canonical manifest shows exactly **`1 / 2,135`** modified entry (`usr/project/bin/player`, `0775`, `1010:1010`).
  - OTA signing: **75/75** `update*.zip` verified (`openssl cms -verify -binary` + PKCS#1 v1.5 RSA-2048 against real `res/key/key.pub` extracted from `mtd2`).
- **Real hardware (FiiO M3 Pro):**
  - Tested via `mount --bind` (Rounds 76 & 78) and **permanently flashed to NAND (`mtd3`) via official recovery**.
  - Confirmed: clean boot, snappier song list, fast shuffle, aligned and functional `Shuffle All` button, **USB DAC** working.
- **Pending for Beta / Stable:**
  - Live test of the `remove` hook (add + delete 1 throwaway track).
  - Test inside sub-lists, long track titles, and large libraries (5k–20k tracks).
  - Multi-day daily usage (sleep/wake, battery, A–Z search).

---

## Repository layout

```text
patches/
  58m_title_cache/       # MIPS32 C helper + linker script + Python patcher + hashes
  70_shuffle_oN/         # Fisher-Yates O(N) in MIPS32 C + linker script
  78_shuffle_all_btn/    # Shuffle All button in MIPS32 asm + linker script + patcher + hashes
tools/
  72_signapk_wholefile.py            # SignApk whole-file verifier/signer (0xFFFF footer)
  79_build_and_sign_ota.py           # OTA packager + 75/75 verification vs mtd2 key.pub
  67_gerar_songdb_sintetico_de_pasta.py
tests/
  58m_qemu/              # QEMU suite (21 scenarios)
  58m_sqlite/            # Host libsqlite3 + ASan/UBSan suite
  70_shuffle_qemu/       # QEMU Fisher-Yates O(N) benchmark/validation
  78_shuffle_btn_qemu/   # QEMU Shuffle All button suite (12 scenarios)
docs/                    # Technical reports from Rounds 65–80 (historical logs)
```

---

## Hash reference (`v1.1.2-alpha.1`)

| Artifact | SHA-256 |
| --- | --- |
| Original `M3Pro.zip` (FW 1.1.1) | `fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932` |
| Original `player` (FW 1.1.1) | `56bd1ad621e50b6bc441cc6471706f8dd3c1873573ba61317255d8dd2fa5d621` |
| Patched `player` (`58M+70+78`) | `eb7f80cadecfde0d6b816dbfee1c368b34b202e11ea2dc2734c04eb2428dc102` |
| Minimal `system.ubi` (`58M+70+78`) | `605e6301e6f5d3c4ef4fa05ff94e85e037e91d60892897b396aa72afa832ab7e` |
| Signed OTA (`79_M3Pro_mod_58m_70_78.zip`) | `839bc9c0769aff4355d821d0733d930c6f0504bea34d97efaf32d39f2d312480` |

> **Note on script paths:** some Python scripts (`66_`, `78_`, `79_`) reference the local development workspace path (`/home/antigravity/FiiO-M3Pro`). Adjust the `BASE` constant if running from a different directory.

---

## Safety & rollback

- **NEVER** run `/etc/init.d/S90adb` on the M3 Pro (that script executes `ubiformat /dev/mtd4 -y`).
- **Official rollback:** copy the original `M3Pro.zip` (`fb030a84…`) to the root of your microSD card, power off the device, and boot while holding **`Vol+` + `Power`**.
- See [docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt](docs/74_relatorio_desbloqueio_adb_e_chave_ingenic.txt) for details on native ADB mode (`M3Pro20200418.bin`) and the public Ingenic X1000 SDK `testkey`.

## Roadmap (beyond Shuffle)

`v1.1.2-alpha.1` is just the first milestone of **Encore M3Pro**:
- **Stability & scale testing:** live `remove` hook test, sub-lists, long titles, and 10k–20k track libraries.
- **Identity & UI polish:** display `Encore M3Pro` / `FW 1.1.2` in *About*, lock screen album art with Apple Music–style dynamic backgrounds, cleaner home menu.
- **New features & UX:** offline scrobbler (Last.fm / ListenBrainz), Bit-Perfect EQ audit & mode, and everyday usability upgrades that respect the X1000E's battery and memory limits.

## License

Original patches, tools, tests, and documentation are licensed under the [MIT License](LICENSE). FiiO and Ingenic firmware images, assets, and trademarks belong to their respective owners.
