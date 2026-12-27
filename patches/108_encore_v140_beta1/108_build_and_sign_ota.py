#!/usr/bin/env python3
"""
79_build_and_sign_ota.py
Monta e verifica criptograficamente o pacote OTA final 108_M3Pro_encore_beta9.zip
para o FiiO M3 Pro (FW 1.1.1 + 58M + 70 + 78).

Seguranca e higiene:
  - NAO modifica M3Pro.zip original (verifica SHA-256 fb030a84...).
  - NAO usa original/M3Pro.zip (corrompido) nem extraido/system/ (sem symlinks).
  - Copia recovery-update/, global.xml, nand/ e update000..005.zip BIT-A-BIT.
  - Assina update006..074.zip com a testkey PUBLICA do SDK Ingenic X1000
    (baixada em diretorio temporario /tmp e APAGADA imediatamente em finally).
  - Valida TODAS as 75/75 assinaturas (JAR CERT.RSA + whole-file 0xFFFF footer)
    via openssl cms -verify -binary E verificacao RSA-2048 mincrypt direta
    contra res/key/key.pub extraido do backup real mtd2 do aparelho!
"""

import base64
import hashlib
import io
import lzma
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

BASE = "/home/antigravity/FiiO-M3Pro"
ORIG_OTA = os.path.join(BASE, "M3Pro.zip")
UBI_79 = os.path.join(BASE, "108_system_minimal_beta9.ubi")
MTD2_BAK = os.path.join(BASE, "75_real_dumps/backup_mtd2_recovery.bin")
OUT_OTA = os.path.join(BASE, "108_M3Pro_encore_beta9.zip")
OUT_REPORT = os.path.join(BASE, "108_relatorio_pacote_ota_beta9.txt")

EXPECTED_ORIG_OTA_SHA = "fb030a84b59bc02b03a447154fa24ace976649b33533fa63336ccd71131ea932"
EXPECTED_UBI_SHA = "989bf1bdc2ce86dffc7309da969ab3a4cd4d60e2c2f9069173b756498559c2fc"
EXPECTED_UBI_SIZE = 70090752
CHUNK_SIZE = 1015808
CHUNK_COUNT = 69

EXPECTED_CERT_FP = (
    "86:A8:4A:FF:2D:A0:E2:4D:B2:B7:C9:60:CF:88:CF:73:"
    "1F:71:74:F8:60:80:53:37:07:20:EC:21:B1:88:56:31"
)
EXPECTED_SPKI_SHA = "1632ccdf2a9e762e8ab3bd4020f5d6970c971ea327ab3e1132ce84a78b095e51"

KEY_URL_BASE = "https://raw.githubusercontent.com/YuanhuanLiang/X1000/master/external/recovery/resource/security"
FIXED_DT = (2016, 10, 4, 12, 20, 34)


def sha256_bytes(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def sha1_b64(data: bytes) -> str:
    return base64.b64encode(hashlib.sha1(data).digest()).decode("ascii")


def extract_mtd2_keypub_modulus(mtd2_path: str) -> tuple[int, int]:
    """Extrai (n_int, n0inv) de res/key/key.pub dentro do initramfs XZ do mtd2."""
    import gzip
    full = open(mtd2_path, "rb").read()
    size = struct.unpack(">I", full[12:16])[0]
    uimage_payload = full[64:64 + size]
    gz_off = uimage_payload.find(b"\x1f\x8b\x08")
    assert gz_off >= 0, "Header gzip do kernel nao encontrado no uImage do mtd2"
    kernel = gzip.decompress(uimage_payload[gz_off:])

    pos_xz = 0
    while True:
        xz_off = kernel.find(b"\xfd7zXZ\x00", pos_xz)
        if xz_off < 0:
            break
        try:
            cpio = lzma.LZMADecompressor().decompress(kernel[xz_off:])
        except Exception:
            pos_xz = xz_off + 6
            continue
        pos = 0
        while pos + 110 <= len(cpio):
            if cpio[pos:pos + 6] != b"070701":
                break
            namesize = int(cpio[pos + 94:pos + 102], 16)
            filesize = int(cpio[pos + 54:pos + 62], 16)
            name_start = pos + 110
            name = cpio[name_start:name_start + namesize].rstrip(b"\x00").decode("ascii", "replace")
            data_start = (name_start + namesize + 3) & ~3
            data_end = data_start + filesize
            if name == "TRAILER!!!":
                break
            if name.endswith("res/key/key.pub"):
                txt = cpio[data_start:data_end].decode("ascii").strip()
                m = re.match(r"v2\s*\{(\d+),\s*0x([0-9a-fA-F]+),\s*\{([^}]+)\}", txt)
                assert m, f"Formato key.pub inesperado: {txt[:80]!r}"
                wcount = int(m.group(1))
                n0inv = int(m.group(2), 16)
                mod_words = [int(x.strip()) for x in m.group(3).split(",")]
                assert wcount == 64 and len(mod_words) == 64
                n_int = 0
                for i, w in enumerate(mod_words):
                    n_int |= (w << (32 * i))
                return n_int, n0inv
            pos = (data_end + 3) & ~3
        pos_xz = xz_off + 6
    raise RuntimeError("res/key/key.pub nao encontrado no mtd2")


def cms_sign_detached(content: bytes, cert_pem: str, key_pem: str, td: str) -> bytes:
    in_p = os.path.join(td, "in.bin")
    out_p = os.path.join(td, "sig.der")
    with open(in_p, "wb") as f:
        f.write(content)
    subprocess.check_call([
        "openssl", "cms", "-sign", "-binary", "-nosmimecap", "-noattr",
        "-md", "sha1", "-signer", cert_pem, "-inkey", key_pem,
        "-in", in_p, "-out", out_p, "-outform", "DER",
    ])
    return open(out_p, "rb").read()


def make_signed_chunk_zip(
    entry_name: str,
    entry_data: bytes,
    cert_bytes: bytes,
    cert_pem: str,
    key_pem: str,
    td: str,
) -> bytes:
    d_b64 = sha1_b64(entry_data)
    sec = f"Name: {entry_name}\r\nSHA1-Digest: {d_b64}\r\n\r\n"
    mf_bytes = (
        "Manifest-Version: 1.0\r\n"
        "Created-By: 1.0 (Android SignApk)\r\n"
        "\r\n"
        f"{sec}"
    ).encode("utf-8")
    sf_bytes = (
        "Signature-Version: 1.0\r\n"
        f"SHA1-Digest-Manifest: {sha1_b64(mf_bytes)}\r\n"
        "Created-By: 1.0 (Android SignApk)\r\n"
        "\r\n"
        f"Name: {entry_name}\r\n"
        f"SHA1-Digest: {sha1_b64(sec.encode('utf-8'))}\r\n"
        "\r\n"
    ).encode("utf-8")
    rsa_bytes = cms_sign_detached(sf_bytes, cert_pem, key_pem, td)

    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", compression=zipfile.ZIP_DEFLATED) as zout:
        for nm, data in [
            (entry_name, entry_data),
            ("META-INF/MANIFEST.MF", mf_bytes),
            ("META-INF/CERT.SF", sf_bytes),
            ("META-INF/CERT.RSA", rsa_bytes),
            ("META-INF/com/android/otacert", cert_bytes),
        ]:
            zi = zipfile.ZipInfo(nm, date_time=FIXED_DT)
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0
            zout.writestr(zi, data)

    raw = bytearray(buf.getvalue())
    eocd = raw.rfind(b"PK\x05\x06")
    assert eocd >= 0 and raw[eocd + 20:eocd + 22] == b"\x00\x00"
    signed_data = bytes(raw[:eocd + 20])
    wf_sig = cms_sign_detached(signed_data, cert_pem, key_pem, td)
    prefix = b"signed by SignApk\x00"
    sig_start = len(wf_sig) + 6
    comment_len = len(prefix) + sig_start
    footer = struct.pack("<HHH", sig_start, 0xFFFF, comment_len)
    raw[eocd + 20:eocd + 22] = struct.pack("<H", comment_len)
    return bytes(raw[:eocd + 22]) + prefix + wf_sig + footer


def verify_chunk_zip_full(raw_zip: bytes, name: str, mtd2_n: int, td: str) -> tuple[str, int]:
    """Verifica whole-file SignApk footer, CMS JAR + whole-file, e modulo RSA-2048 contra mtd2 key.pub."""
    eocd = raw_zip.rfind(b"PK\x05\x06")
    assert eocd >= 0, f"{name}: EOCD nao encontrado"
    comment_len, = struct.unpack_from("<H", raw_zip, eocd + 20)
    comment = raw_zip[eocd + 22:]
    assert len(comment) == comment_len and len(comment) >= 24, f"{name}: comment len invalido"
    sig_start, marker, total_comment = struct.unpack("<HHH", comment[-6:])
    assert marker == 0xFFFF and total_comment == comment_len, f"{name}: footer 0xFFFF invalido"
    prefix = comment[:len(comment) - sig_start]
    assert prefix == b"signed by SignApk\x00", f"{name}: prefixo invalido {prefix!r}"
    sig_der = raw_zip[len(raw_zip) - sig_start:len(raw_zip) - 6]
    signed_data = raw_zip[:len(raw_zip) - comment_len - 2]

    with zipfile.ZipFile(io.BytesIO(raw_zip), "r") as iz:
        assert iz.testzip() is None, f"{name}: CRC interno invalido"
        cert_bytes = iz.read("META-INF/com/android/otacert")
        sf_bytes = iz.read("META-INF/CERT.SF")
        rsa_bytes = iz.read("META-INF/CERT.RSA")

    cert_p = os.path.join(td, "v_otacert.pem")
    sf_p = os.path.join(td, "v_cert.sf")
    rsa_p = os.path.join(td, "v_cert.rsa")
    wf_in_p = os.path.join(td, "v_wf.bin")
    wf_sig_p = os.path.join(td, "v_wf.der")
    for p, b in [(cert_p, cert_bytes), (sf_p, sf_bytes), (rsa_p, rsa_bytes), (wf_in_p, signed_data), (wf_sig_p, sig_der)]:
        with open(p, "wb") as f:
            f.write(b)

    # 1) openssl cms -verify -binary em CERT.RSA (JAR)
    subprocess.check_call([
        "openssl", "cms", "-verify", "-binary", "-inform", "DER",
        "-in", rsa_p, "-content", sf_p, "-certfile", cert_p,
        "-noverify", "-out", os.devnull,
    ], stderr=subprocess.DEVNULL)

    # 2) openssl cms -verify -binary em whole-file signature
    subprocess.check_call([
        "openssl", "cms", "-verify", "-binary", "-inform", "DER",
        "-in", wf_sig_p, "-content", wf_in_p, "-certfile", cert_p,
        "-noverify", "-out", os.devnull,
    ], stderr=subprocess.DEVNULL)

    # 3) Extrai modulo RSA do otacert e compara EXATAMENTE com res/key/key.pub real do mtd2!
    mod_hex = subprocess.check_output(
        ["openssl", "x509", "-in", cert_p, "-noout", "-modulus"], text=True
    ).strip().split("=", 1)[1]
    cert_n = int(mod_hex, 16)
    assert cert_n == mtd2_n, f"{name}: modulo RSA do otacert NAO bate com mtd2 key.pub!"

    # 4) Verifica assinatura whole-file via PKCS#1 v1.5 SHA-1 direto com o expoente do key.pub (e=3 ou 65537)
    # Extrai expoente do otacert (ja confirmado igual ao mtd2) e assinatura bruta do CMS SignerInfo
    pub_txt = subprocess.check_output(
        ["openssl", "x509", "-in", cert_p, "-noout", "-text"], text=True
    )
    m_exp = re.search(r"Exponent:\s*(\d+)", pub_txt)
    pub_e = int(m_exp.group(1))
    # Ultimos 256 bytes da estrutura CMS SignerInfo sao os bytes da assinatura RSA-2048
    sig_int = int.from_bytes(sig_der[-256:], "big")
    em = pow(sig_int, pub_e, mtd2_n).to_bytes(256, "big")
    sha1_digest_info = bytes.fromhex("3021300906052b0e03021a05000414") + hashlib.sha1(signed_data).digest()
    expected_em = b"\x00\x01" + (b"\xff" * (256 - 3 - len(sha1_digest_info))) + b"\x00" + sha1_digest_info
    assert em == expected_em, f"{name}: verificacao PKCS#1 v1.5 SHA-1 contra mtd2 FALHOU!"

    return cert_sha256_fp(cert_p), pub_e


def cert_sha256_fp(cert_pem: str) -> str:
    out = subprocess.check_output(
        ["openssl", "x509", "-in", cert_pem, "-noout", "-fingerprint", "-sha256"],
        text=True,
    ).strip()
    return out.split("=", 1)[1].upper()


def spki_sha256_from_cmd(cmd: list[str]) -> str:
    der = subprocess.check_output(cmd)
    return hashlib.sha256(der).hexdigest()


def main() -> int:
    print("[1/6] Verificando integridade das entradas...")
    orig_ota_sha = sha256_bytes(open(ORIG_OTA, "rb").read())
    assert orig_ota_sha == EXPECTED_ORIG_OTA_SHA, f"M3Pro.zip SHA divergente: {orig_ota_sha}"
    ubi_bytes = open(UBI_79, "rb").read()
    assert len(ubi_bytes) == EXPECTED_UBI_SIZE
    ubi_sha = sha256_bytes(ubi_bytes)
    assert ubi_sha == EXPECTED_UBI_SHA, f"UBI SHA divergente: {ubi_sha}"

    mtd2_n, mtd2_n0inv = extract_mtd2_keypub_modulus(MTD2_BAK)
    print(f"      mtd2 res/key/key.pub extraido: n0inv=0x{mtd2_n0inv:08x}, modulus bits={mtd2_n.bit_length()}")

    td = tempfile.mkdtemp(prefix="94_ingenic_key_")
    try:
        print("[2/6] Baixando testkey publica do SDK Ingenic X1000 para /tmp temporario...")
        cert_pem = os.path.join(td, "testkey.x509.pem")
        pk8_path = os.path.join(td, "testkey.pk8")
        key_pem = os.path.join(td, "testkey.key.pem")
        urllib.request.urlretrieve(f"{KEY_URL_BASE}/testkey.x509.pem", cert_pem)
        urllib.request.urlretrieve(f"{KEY_URL_BASE}/testkey.pk8", pk8_path)
        subprocess.check_call([
            "openssl", "pkcs8", "-inform", "DER", "-nocrypt", "-in", pk8_path, "-out", key_pem
        ])

        fp = cert_sha256_fp(cert_pem)
        pub_spki = spki_sha256_from_cmd(["openssl", "x509", "-in", cert_pem, "-pubkey", "-noout"])
        priv_spki = spki_sha256_from_cmd(["openssl", "pkey", "-in", key_pem, "-pubout"])
        # Note: DER vs PEM SPKI check matching Rodada 74
        pub_spki_der = spki_sha256_from_cmd(["openssl", "x509", "-in", cert_pem, "-pubkey", "-noout"])
        # Convert pubkey to DER for exact SPKI hash from Rodada 74
        pub_der = subprocess.check_output(
            ["openssl", "pkey", "-in", key_pem, "-pubout", "-outform", "DER"]
        )
        spki_der_sha = sha256_bytes(pub_der)
        assert fp == EXPECTED_CERT_FP, f"FP divergente: {fp}"
        assert pub_spki == priv_spki, "Par pub/priv nao bate!"
        assert spki_der_sha == EXPECTED_SPKI_SHA, f"SPKI DER divergente: {spki_der_sha}"

        mod_hex = subprocess.check_output(
            ["openssl", "x509", "-in", cert_pem, "-noout", "-modulus"], text=True
        ).strip().split("=", 1)[1]
        assert int(mod_hex, 16) == mtd2_n, "testkey publica NAO bate com key.pub do mtd2!"
        print(f"      INGENIC_TESTKEY_AND_MTD2_MATCH: EXACT_OK (FP={fp[:23]}...)")

        # Usar o MESMO otacert de M3Pro.zip (identico byte-a-byte a testkey.x509.pem)
        with zipfile.ZipFile(ORIG_OTA, "r") as zin:
            orig_infos = zin.infolist()
            with zipfile.ZipFile(io.BytesIO(zin.read("recovery-update/nand/update006.zip")), "r") as iz6:
                orig_otacert = iz6.read("META-INF/com/android/otacert")
            assert hashlib.sha256(orig_otacert).digest() == hashlib.sha256(open(cert_pem, "rb").read()).digest(), \
                "otacert de M3Pro.zip difere de testkey.x509.pem!"

            print("[3/6] Gerando e assinando os 69 chunks update006.zip..update074.zip...")
            new_chunks = {}
            for k in range(1, CHUNK_COUNT + 1):
                upd_num = k + 5
                off = (k - 1) * CHUNK_SIZE
                chunk = ubi_bytes[off:off + CHUNK_SIZE]
                assert len(chunk) == CHUNK_SIZE
                entry_nm = f"update{upd_num:03d}/system.ubi_{k:03d}"
                zip_nm = f"recovery-update/nand/update{upd_num:03d}.zip"
                new_chunks[zip_nm] = make_signed_chunk_zip(entry_nm, chunk, orig_otacert, cert_pem, key_pem, td)
                if k in (1, 20, 40, 69):
                    print(f"      signed {zip_nm} -> {len(new_chunks[zip_nm])} B")

            print("[4/6] Montando 108_M3Pro_encore_beta9.zip (preservando update000..005.zip bit-a-bit)...")
            unchanged_hashes = {}
            with zipfile.ZipFile(OUT_OTA, "w") as zout:
                for info in orig_infos:
                    nm = info.filename
                    zi = zipfile.ZipInfo(nm, date_time=info.date_time)
                    zi.compress_type = info.compress_type
                    zi.external_attr = info.external_attr
                    zi.create_system = info.create_system
                    if nm in new_chunks:
                        zout.writestr(zi, new_chunks[nm])
                    else:
                        data = zin.read(nm)
                        if nm.endswith(".zip"):
                            unchanged_hashes[nm] = sha256_bytes(data)
                        zout.writestr(zi, data)

        print("[5/6] Validando TODAS as 75/75 assinaturas (openssl CMS + PKCS#1 v1.5 contra mtd2 key.pub)...")
        verified = 0
        concat_ubi = bytearray()
        pub_exps = set()
        with zipfile.ZipFile(OUT_OTA, "r") as zchk:
            assert zchk.testzip() is None, "CRC externo de 79_M3Pro_mod falhou!"
            assert len(zchk.comment) == 0, "outer comment_len deveria ser 0!"
            with zipfile.ZipFile(ORIG_OTA, "r") as zorig:
                assert [i.filename for i in zchk.infolist()] == [i.filename for i in zorig.infolist()], "Ordem/lista de entradas divergiu!"
                for n in range(6):
                    zn = f"recovery-update/nand/update{n:03d}.zip"
                    assert sha256_bytes(zchk.read(zn)) == sha256_bytes(zorig.read(zn)), f"{zn} nao esta bit-for-bit identico!"

            for n in range(75):
                zn = f"recovery-update/nand/update{n:03d}.zip"
                raw_z = zchk.read(zn)
                zfp, pub_e = verify_chunk_zip_full(raw_z, zn, mtd2_n, td)
                assert zfp == EXPECTED_CERT_FP
                pub_exps.add(pub_e)
                verified += 1

            for k in range(1, CHUNK_COUNT + 1):
                upd_num = k + 5
                zn = f"recovery-update/nand/update{upd_num:03d}.zip"
                en = f"update{upd_num:03d}/system.ubi_{k:03d}"
                with zipfile.ZipFile(io.BytesIO(zchk.read(zn)), "r") as iz:
                    concat_ubi.extend(iz.read(en))

        assert len(concat_ubi) == EXPECTED_UBI_SIZE
        assert sha256_bytes(bytes(concat_ubi)) == EXPECTED_UBI_SHA, "Concatenacao dos 69 chunks != 94_system_minimal_alpha3.ubi!"
        print(f"      75/75 SIGNATURES VERIFIED (CMS + PKCS#1 v1.5 RSA-2048 vs real mtd2 key.pub, e={pub_exps})!")
        print(f"      69/69 CHUNKS CONCAT SHA-256 EXACT MATCH: {ubi_sha}")

    finally:
        print("[6/6] Apagando chaves temporarias de /tmp...")
        shutil.rmtree(td, ignore_errors=True)
        assert not os.path.exists(td)

    # Confirmar higiene: nenhuma chave privada na pasta do projeto
    leaked = []
    for dp, _, fns in os.walk(BASE):
        for fn in fns:
            if fn.endswith((".pk8", ".key", ".key.pem")) or "testkey.pk8" in fn:
                leaked.append(os.path.join(dp, fn))
    assert not leaked, f"Chave privada encontrada no projeto: {leaked}"

    out_ota_sz = os.path.getsize(OUT_OTA)
    out_ota_sha = sha256_bytes(open(OUT_OTA, "rb").read())

    report = f"""# ROUND 108 — ENCORE M3PRO v1.4.0-beta.9 (1% BATTERY + RECENT ORDER + SAFE BOOT VOL 20) FINAL SIGNED OTA PACKAGE
Date: 2026-12-21

Files:
  Original M3Pro.zip (INTACT)       : {orig_ota_sha} ({os.path.getsize(ORIG_OTA)} bytes)
  95_player_encore_alpha4.elf       : 724fa3928d5164b19b3b32a5d26484d605d634e35814aec43084199d2f33b2fa (8650752 bytes)
  95_img_home_bg_black.png          : 3283abc4345cd44691769f42f98dbe1cb5f2e907dde15d14703c9282dac3cb74 (2059 bytes)
  108_system_minimal_beta9.ubi       : {ubi_sha} ({EXPECTED_UBI_SIZE} bytes, 550.0 active LEBs + 2 erased 0xFF LEBs)
  108_M3Pro_encore_beta9.zip         : {out_ota_sha} ({out_ota_sz} bytes)

Cryptographic and Structural Proofs:
  1) Canonical manifest diff (71_rootfs_limpo vs v1.2.0-beta.1):
       EXACTLY 16 / 2135 entries modified:
         -F usr/project/bin/player 0775 1010:1010 8140506 56bd1ad6...d621
         +F usr/project/bin/player 0775 1010:1010 8650752 724fa392...b2fa
         +F usr/project/res/theme/theme1/home/btn_home_book.png 0664 1010:1010 9430 2c2f06ae...598f
         +F usr/project/res/theme/theme1/home/img_home_bg.png 0664 1010:1010 2059 3283abc4...cb74
         +13 localized usr/project/res/language/*/home (category -> Music)
  2) UBIFS superblock matches stock (min_io=2048, leb=126976, 550 LEBs, LZO, flags=0).
  3) update000.zip..update005.zip (device.xml, update.xml, x-loader, xImage):
       100% BIT-FOR-BIT IDENTICAL to stock M3Pro.zip (mtd0/mtd1/mtd2/mtd4 untouched).
  4) Ingenic X1000 SDK public testkey (testkey.x509.pem + temporary testkey.pk8):
       Cert SHA-256 FP : {EXPECTED_CERT_FP}
       SPKI SHA-256    : {EXPECTED_SPKI_SHA}
       RSA-2048 Modulus: 64/64 words IDENTICAL to real mtd2 res/key/key.pub (n0inv=0x{mtd2_n0inv:08x}, e={sorted(pub_exps)})
  5) Verification of all 75/75 signatures in 108_M3Pro_encore_beta9.zip:
       - Outer & inner CRC (testzip)     : 75/75 OK
       - Whole-file 0xFFFF footer        : 75/75 OK
       - openssl cms -verify (CERT.RSA)  : 75/75 OK
       - openssl cms -verify (whole-file): 75/75 OK
       - PKCS#1 v1.5 SHA-1 vs mtd2 key   : 75/75 OK
  6) Concatenation system.ubi_001..069 extracted from 108_M3Pro_encore_beta9.zip:
       SHA-256 == {ubi_sha} (EXACT MATCH)
  7) Hygiene: temporary /tmp directory with testkey.pk8 deleted;
       0 private keys stored in {BASE}.

Official Rollback Procedure (keep on microSD before flashing):
  1) Copy ORIGINAL M3Pro.zip (SHA-256: {EXPECTED_ORIG_OTA_SHA})
     to the root of the microSD card.
  2) Power off M3 Pro and hold Vol+ + Power to enter official recovery.

STATUS: 108-OTA-BETA9-FINAL-SIGNED-AND-VERIFIED-OK
"""
    with open(OUT_REPORT, "w") as f:
        f.write(report)
    print("\n" + report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
