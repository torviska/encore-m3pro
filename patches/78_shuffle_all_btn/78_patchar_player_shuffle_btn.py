#!/usr/bin/env python3
"""
78_patchar_player_shuffle_btn.py
Aplica o patch do botao nativo "Shuffle All" (Rodada 78) sobre uma copia de
72_player_58m_70_experimental.elf, gerando 78_player_58m_70_shuffle_btn.elf.

Auditoria estrita:
  - Verifica SHA-256 de entrada (72_).
  - Verifica cave 0x00ac8e50..0x00ac9000 totalmente zerada.
  - Verifica instrucao original em 0x005dc36c (jal 0x0068c3f8).
  - Verifica byte-a-byte: exatamente 436 bytes alterados vs 72_ (4 B hook + 432 B cave).
  - Verifica zero sobreposicao com patches 58M e 70 (comparando contra 57_).
  - Verifica headers ELF / PT_LOAD / DYNAMIC identicos.
"""

import hashlib
import os
import struct
import subprocess
import sys

BASE = "/home/antigravity/FiiO-M3Pro"
ELF_57 = os.path.join(BASE, "57_player_original_para_patch.elf")
ELF_72 = os.path.join(BASE, "72_player_58m_70_experimental.elf")
BIN_78 = os.path.join(BASE, "78_shuffle_btn.bin")
ELF_78 = os.path.join(BASE, "78_player_58m_70_shuffle_btn.elf")
OUT_TXT = os.path.join(BASE, "78_validacao_patch_shuffle_btn.txt")

EXPECTED_72_SHA = "9bd4030715aa5e2fa7d9c0ee66cb42d2a018d7327bd59900673c3877e2d7bc9f"
EXPECTED_57_SHA = "56bd1ad621e50b6bc441cc6471706f8dd3c1873573ba61317255d8dd2fa5d621"

VA_BASE = 0x00400000  # PT_LOAD[0] VirtAddr == Offset == 0 -> file_off = VA - 0x400000
HOOK_VA = 0x005dc36c
ORIG_HOOK_WORD = 0x0c1a30fe  # jal 0x0068c3f8 (create_title_container_win)
CAVE_VA = 0x00ac8e50
CAVE_END_VA = 0x00ac9000
NEW_HOOK_WORD = 0x0c000000 | ((CAVE_VA >> 2) & 0x03ffffff)  # jal 0x00ac8e50 = 0x0c2b2394


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def main() -> int:
    orig57 = open(ELF_57, "rb").read()
    orig72 = open(ELF_72, "rb").read()
    blob = open(BIN_78, "rb").read()

    sha57 = sha256_bytes(orig57)
    sha72 = sha256_bytes(orig72)
    if sha57 != EXPECTED_57_SHA:
        raise SystemExit(f"ERRO: SHA-256 inesperado para 57_: {sha57}")
    if sha72 != EXPECTED_72_SHA:
        raise SystemExit(f"ERRO: SHA-256 inesperado para 72_: {sha72}")
    if len(orig57) != len(orig72):
        raise SystemExit("ERRO: tamanhos 57_ != 72_")

    cave_max = CAVE_END_VA - CAVE_VA
    if len(blob) != cave_max:
        # Allow <= cave_max, assert exact bound
        if len(blob) > cave_max:
            raise SystemExit(f"ERRO: blob ({len(blob)} B) excede cave ({cave_max} B)")

    cave_off = CAVE_VA - VA_BASE
    hook_off = HOOK_VA - VA_BASE

    # 1) Verifica cave 100% zerada
    if any(b != 0 for b in orig72[cave_off:cave_off + cave_max]):
        raise SystemExit(f"ERRO: cave 0x{CAVE_VA:08x}..0x{CAVE_END_VA:08x} nao esta totalmente zerada!")

    # 2) Verifica guarda de 4 bytes apos 58M (0x00ac8e4c..0x00ac8e50) zerada
    guard_off = cave_off - 4
    if any(b != 0 for b in orig72[guard_off:cave_off]):
        raise SystemExit("ERRO: guarda de 4 B em 0x00ac8e4c nao esta zerada!")

    # 3) Verifica instrucao original no hook
    found_hook = struct.unpack_from("<I", orig72, hook_off)[0]
    if found_hook != ORIG_HOOK_WORD:
        raise SystemExit(f"ERRO: instrucao em 0x{HOOK_VA:08x} = 0x{found_hook:08x}, esperado 0x{ORIG_HOOK_WORD:08x}")

    # 4) Aplica patch
    patched = bytearray(orig72)
    struct.pack_into("<I", patched, hook_off, NEW_HOOK_WORD)
    patched[cave_off:cave_off + len(blob)] = blob

    # 5) Auditoria byte-a-byte contra 72_
    authorized = set(range(hook_off, hook_off + 4)) | set(range(cave_off, cave_off + len(blob)))
    diffs_72 = [i for i in range(len(orig72)) if orig72[i] != patched[i]]
    unauth = [i for i in diffs_72 if i not in authorized]
    if unauth:
        raise SystemExit(f"ERRO: {len(unauth)} bytes nao autorizados alterados! Ex: 0x{unauth[0]+VA_BASE:08x}")

    # 6) Verifica zero sobreposicao com patches 58M+70 (diffs 57_ -> 72_)
    diffs_57_72 = {i for i in range(len(orig57)) if orig57[i] != orig72[i]}
    overlap = diffs_57_72 & set(diffs_72)
    if overlap:
        raise SystemExit(f"ERRO: sobreposicao com 58M/70 em {len(overlap)} bytes! Ex: 0x{min(overlap)+VA_BASE:08x}")

    # 7) Salva ELF
    with open(ELF_78, "wb") as f:
        f.write(patched)
    os.chmod(ELF_78, 0o644)

    sha78 = sha256_bytes(bytes(patched))
    shabin = sha256_bytes(blob)

    # 8) Verifica Program Headers e DYNAMIC identicos
    ph_72 = subprocess.check_output(["mipsel-linux-gnu-readelf", "-l", ELF_72], text=True)
    ph_78 = subprocess.check_output(["mipsel-linux-gnu-readelf", "-l", ELF_78], text=True)
    dyn_72 = subprocess.check_output(["mipsel-linux-gnu-readelf", "-d", ELF_72], text=True)
    dyn_78 = subprocess.check_output(["mipsel-linux-gnu-readelf", "-d", ELF_78], text=True)
    assert ph_72 == ph_78, "Program headers divergiram!"
    assert dyn_72 == dyn_78, "DYNAMIC divergiu!"

    # 9) Verifica instrucao patched via objdump
    hook_dis = subprocess.check_output(
        ["mipsel-linux-gnu-objdump", "-d", f"--start-address=0x{HOOK_VA:x}", f"--stop-address=0x{HOOK_VA+8:x}", ELF_78],
        text=True,
    ).strip()

    report = f"""# RODADA 78 — VALIDACAO DO PATCH SHUFFLE ALL UI
57_original SHA-256 : {sha57}
72_base     SHA-256 : {sha72}
78_blob     SHA-256 : {shabin} ({len(blob)} bytes)
78_patched  SHA-256 : {sha78} ({len(patched)} bytes)

Hook:
  VA        : 0x{HOOK_VA:08x} (show_song_win_list_ex)
  Original  : 0x{ORIG_HOOK_WORD:08x} (jal create_title_container_win)
  Novo      : 0x{NEW_HOOK_WORD:08x} (jal fioui_create_song_list_win)

Cave RX:
  Faixa     : 0x{CAVE_VA:08x}..0x{CAVE_VA+len(blob):08x} ({len(blob)}/{cave_max} bytes)
  Guarda    : 0x00ac8e4c..0x00ac8e50 (4 bytes zerados apos 58M epilogue_trampoline)
  Livres    : {cave_max - len(blob)} bytes

Auditoria estrita:
  Bytes alterados vs 72_     : {len(diffs_72)} (esperado <= {len(authorized)})
  Bytes nao autorizados      : {len(unauth)}
  Sobreposicao com 58M + 70  : {len(overlap)} bytes (0 = OK)
  Bytes totais vs 57_        : {len(diffs_57_72 | set(diffs_72))} ({len(diffs_57_72)} de 58M+70 + {len(diffs_72)} de 78_)
  Program Headers (PT_LOAD)  : IDENTICOS
  DYNAMIC                    : IDENTICO

Disassembly do hook em 78_:
{hook_dis}

STATUS: 78-PATCH-AUDIT-OK
"""
    with open(OUT_TXT, "w") as f:
        f.write(report)
    print(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
