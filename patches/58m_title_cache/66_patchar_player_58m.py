#!/usr/bin/env python3
"""
66_patchar_player_58m.py

Patches a COPY of 57_player_original_para_patch.elf with Candidate 58M
(Strategy D title cache + db_song_data_set_remove invalidation + double-load fix).
NEVER modifies the original ELF.

Strict safety checks:
- Verifies original SHA-256.
- Verifies all 10 original instruction words at the 5 hook sites.
- Verifies RX cave is entirely zero before writing.
- Verifies PT_LOAD RW segment is completely untouched.
- Audits every single changed byte against the exact authorized regions.
"""

import argparse
import hashlib
import struct
import subprocess
import sys

EXPECTED_ORIG_SHA256 = "56bd1ad621e50b6bc441cc6471706f8dd3c1873573ba61317255d8dd2fa5d621"

RX_BASE_VA = 0x00400000
RX_ORIG_SIZE = 0x006C8640
RX_NEW_SIZE = 0x006C9000
BLOB_VA = 0x00AC8640
TRAMP_VA = 0x00AC8E30

# Exact 28-byte epilogue trampoline matching original db_load_data (0x5bdc3c..0x5bdc54)
TRAMPOLINE_WORDS = [
    0x03C0E821,  # move  sp, fp
    0x8FBF0034,  # lw    ra, 0x34(sp)
    0x8FBE0030,  # lw    fp, 0x30(sp)
    0x8FB0002C,  # lw    s0, 0x2c(sp)
    0x27BD0038,  # addiu sp, sp, 0x38
    0x03E00008,  # jr    ra
    0x00000000,  # nop
]

def encode_jal(src_va: int, dst_va: int) -> int:
    if (src_va + 4) >> 28 != dst_va >> 28:
        raise ValueError(f"JAL out of 256MB region: 0x{src_va:08x} -> 0x{dst_va:08x}")
    if dst_va & 3:
        raise ValueError(f"JAL unaligned target: 0x{dst_va:08x}")
    return 0x0C000000 | ((dst_va >> 2) & 0x03FFFFFF)

def encode_j(src_va: int, dst_va: int) -> int:
    if (src_va + 4) >> 28 != dst_va >> 28:
        raise ValueError(f"J out of 256MB region: 0x{src_va:08x} -> 0x{dst_va:08x}")
    if dst_va & 3:
        raise ValueError(f"J unaligned target: 0x{dst_va:08x}")
    return 0x08000000 | ((dst_va >> 2) & 0x03FFFFFF)

def parse_nm_symbols(elf_path: str) -> dict:
    out = subprocess.check_output(["mipsel-linux-gnu-nm", "-n", elf_path], text=True)
    syms = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms[parts[2]] = int(parts[0], 16)
    return syms

def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--original", required=True)
    ap.add_argument("--blob-elf", required=True)
    ap.add_argument("--blob-bin", required=True)
    ap.add_argument("--output", required=True)
    args = ap.parse_args()

    orig = open(args.original, "rb").read()
    orig_sha = sha256_bytes(orig)
    if orig_sha != EXPECTED_ORIG_SHA256:
        raise SystemExit(f"ERRO: SHA-256 original divergente: {orig_sha}")

    blob = open(args.blob_bin, "rb").read()
    blob_sha = sha256_bytes(blob)
    syms = parse_nm_symbols(args.blob_elf)

    required_syms = [
        "fiocache_build",
        "fiocache_get_title",
        "fiocache_release_ids_and_cache",
        "fiocache_destroy_dataset",
        "fiocache_finalize_and_invalidate",
    ]
    for s in required_syms:
        if s not in syms:
            raise SystemExit(f"ERRO: simbolo ausente no blob ELF: {s}")

    blob_end_va = BLOB_VA + len(blob)
    if blob_end_va > TRAMP_VA:
        raise SystemExit(f"ERRO: blob ({len(blob)}B) colide com trampoline em 0x{TRAMP_VA:08x}")
    if TRAMP_VA + len(TRAMPOLINE_WORDS) * 4 > RX_BASE_VA + RX_NEW_SIZE:
        raise SystemExit("ERRO: trampoline excede limite RX 0x00ac9000")

    # Verify original ELF program headers (ELF32 LSB MIPS)
    e_phoff, = struct.unpack_from("<I", orig, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", orig, 42)
    rx_ph_off = None
    for i in range(e_phnum):
        ph = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<8I", orig, ph)
        if p_type == 1 and p_vaddr == RX_BASE_VA:
            if p_filesz != RX_ORIG_SIZE or p_memsz != RX_ORIG_SIZE:
                raise SystemExit(f"ERRO: PT_LOAD RX inesperado: filesz=0x{p_filesz:x} memsz=0x{p_memsz:x}")
            rx_ph_off = ph
        if p_type == 1 and p_vaddr == 0x00AD9000:
            if p_offset != RX_NEW_SIZE:
                raise SystemExit(f"ERRO: PT_LOAD RW offset inesperado: 0x{p_offset:x}")
    if rx_ph_off is None:
        raise SystemExit("ERRO: PT_LOAD RX nao encontrado")

    # Verify cave is entirely zero
    cave_start = BLOB_VA - RX_BASE_VA
    cave_end = RX_NEW_SIZE
    if any(b != 0 for b in orig[cave_start:cave_end]):
        raise SystemExit("ERRO: cave RX nao esta inteiramente zerada")

    # Define all 5 hooks with exact verified original words
    hooks = [
        # (name, va, expected_orig_words, new_words)
        (
            "db_load_data (build + trampoline)",
            0x005BDC38,
            [0x00001021, 0x03C0E821, 0x8FBF0034, 0x8FBE0030],
            [
                encode_jal(0x005BDC38, syms["fiocache_build"]),
                0x8FC40020,  # lw a0, 0x20(s8)  (dataset)
                encode_j(0x005BDC40, TRAMP_VA),
                0x00000000,  # nop
            ],
        ),
        (
            "db_unload_data (release ids + cache)",
            0x005BDC84,
            [0x0C14E930, 0x00000000],
            [
                encode_jal(0x005BDC84, syms["fiocache_release_ids_and_cache"]),
                0x00000000,  # nop
            ],
        ),
        (
            "db_data_set_destroy (destroy cache + dataset)",
            0x005BDDF0,
            [0x0C14E930, 0x00000000],
            [
                encode_jal(0x005BDDF0, syms["fiocache_destroy_dataset"]),
                0x00000000,  # nop
            ],
        ),
        (
            "db_song_item_get_title (cache lookup + fallback)",
            0x005BE040,
            [0x0C16F831, 0x00000000],
            [
                encode_jal(0x005BE040, syms["fiocache_get_title"]),
                0x8FC60028,  # lw a2, 0x28(s8)  (row)
            ],
        ),
        (
            "db_song_data_set_remove (finalize + invalidate on count change)",
            0x005C02F4,
            [0x0C1F4B4F, 0x00000000],
            [
                encode_jal(0x005C02F4, syms["fiocache_finalize_and_invalidate"]),
                0x8FC50060,  # lw a1, 0x60(s8)  (dataset)
            ],
        ),
    ]

    data = bytearray(orig)
    authorized = set()

    # Expand PT_LOAD RX filesz & memsz (offsets +16 and +20 in Elf32_Phdr)
    struct.pack_into("<II", data, rx_ph_off + 16, RX_NEW_SIZE, RX_NEW_SIZE)
    authorized.update(range(rx_ph_off + 16, rx_ph_off + 24))

    # Write blob
    data[cave_start:cave_start + len(blob)] = blob
    authorized.update(range(cave_start, cave_start + len(blob)))

    # Write trampoline
    tramp_off = TRAMP_VA - RX_BASE_VA
    tramp_bytes = struct.pack(f"<{len(TRAMPOLINE_WORDS)}I", *TRAMPOLINE_WORDS)
    data[tramp_off:tramp_off + len(tramp_bytes)] = tramp_bytes
    authorized.update(range(tramp_off, tramp_off + len(tramp_bytes)))

    # Verify and apply hooks
    for name, va, expected, new_words in hooks:
        off = va - RX_BASE_VA
        actual = list(struct.unpack_from(f"<{len(expected)}I", orig, off))
        if actual != expected:
            raise SystemExit(
                f"ERRO words originais divergentes em {name} (0x{va:08x}): "
                f"esperado {[hex(x) for x in expected]}, obtido {[hex(x) for x in actual]}"
            )
        patched = struct.pack(f"<{len(new_words)}I", *new_words)
        data[off:off + len(patched)] = patched
        authorized.update(range(off, off + len(patched)))

    # Strict byte-by-byte audit
    changed = [i for i in range(len(orig)) if orig[i] != data[i]]
    unauthorized = [i for i in changed if i not in authorized]
    if unauthorized:
        raise SystemExit(f"ERRO: {len(unauthorized)} bytes alterados fora das regioes autorizadas!")

    with open(args.output, "wb") as f:
        f.write(data)

    out_sha = sha256_bytes(bytes(data))
    print("=== RODADA 66 — PATCH CANDIDATO 58M CONCLUIDO ===")
    print(f"Original SHA-256:    {orig_sha}")
    print(f"Blob 58M SHA-256:    {blob_sha} ({len(blob)} bytes)")
    print(f"Output:              {args.output}")
    print(f"Output SHA-256:      {out_sha}")
    print(f"Tamanho preservado:  {len(data)} bytes")
    print(f"Bytes alterados:     {len(changed)} (fora das regioes autorizadas: 0)")
    print(f"Cave livre restante: {(RX_BASE_VA + RX_NEW_SIZE) - (TRAMP_VA + len(tramp_bytes))} bytes")
    print("Simbolos linkados:")
    for s in required_syms:
        print(f"  {s:34s} @ 0x{syms[s]:08x}")
    print(f"  epilogue_trampoline                @ 0x{TRAMP_VA:08x} ({len(tramp_bytes)} bytes)")
    print("58M-PATCH-AUDIT-OK")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
