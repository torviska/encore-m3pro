#!/usr/bin/env python3
"""
72_signapk_wholefile.py

Reproduces the exact Android SignApk format used by all 75/75 nested ZIPs
in FiiO M3 Pro M3Pro.zip (verified against update000.zip):
  1) META-INF/MANIFEST.MF (SHA1-Digest per entry)
  2) META-INF/CERT.SF     (SHA1-Digest-Manifest + SHA1-Digest per entry)
  3) META-INF/CERT.RSA    (CMS/PKCS#7 DER SHA1withRSA detached signature)
  4) META-INF/com/android/otacert (public X.509 certificate PEM)
  5) ZIP EOCD comment: b"signed by SignApk\\x00" + whole-file CMS DER +
     6-byte little-endian footer (sig_start, 0xFFFF, comment_len)

NOTE: To sign an actual M3Pro.zip update candidate, supply the official
public AOSP testkey pair whose certificate SHA-256 fingerprint equals:
  86:A8:4A:FF:2D:A0:E2:4D:B2:B7:C9:60:CF:88:CF:73:1F:71:74:F8:60:80:53:37:07:20:EC:21:B1:88:56:31
"""

import argparse
import base64
import hashlib
import os
import struct
import subprocess
import tempfile
import zipfile

EXPECTED_AOSP_TESTKEY_FP = (
    "86:A8:4A:FF:2D:A0:E2:4D:B2:B7:C9:60:CF:88:CF:73:"
    "1F:71:74:F8:60:80:53:37:07:20:EC:21:B1:88:56:31"
)

def sha1_b64(data: bytes) -> str:
    return base64.b64encode(hashlib.sha1(data).digest()).decode("ascii")

def cert_sha256_fp(cert_pem: str) -> str:
    out = subprocess.check_output(
        ["openssl", "x509", "-in", cert_pem, "-noout", "-fingerprint", "-sha256"],
        text=True,
    ).strip()
    return out.split("=", 1)[1].upper()

def cms_sign_detached(content: bytes, cert_pem: str, key_pem: str) -> bytes:
    with tempfile.TemporaryDirectory() as td:
        in_p = os.path.join(td, "in.bin")
        out_p = os.path.join(td, "sig.der")
        open(in_p, "wb").write(content)
        subprocess.check_call([
            "openssl", "cms", "-sign", "-binary", "-nosmimecap", "-noattr",
            "-md", "sha1", "-signer", cert_pem, "-inkey", key_pem,
            "-in", in_p, "-out", out_p, "-outform", "DER",
        ])
        return open(out_p, "rb").read()

def verify_signed_zip(zip_path: str) -> dict:
    raw = open(zip_path, "rb").read()
    eocd = raw.rfind(b"PK\x05\x06")
    if eocd < 0:
        raise ValueError("EOCD not found")
    comment_len, = struct.unpack_from("<H", raw, eocd + 20)
    comment = raw[eocd + 22:]
    if len(comment) != comment_len or len(comment) < 24:
        raise ValueError("Invalid EOCD comment length")
    sig_start, marker, total_comment = struct.unpack("<HHH", comment[-6:])
    if marker != 0xFFFF or total_comment != comment_len:
        raise ValueError(f"Invalid SignApk footer: marker=0x{marker:04x} total={total_comment} comment_len={comment_len}")
    prefix = comment[: len(comment) - sig_start]
    if prefix != b"signed by SignApk\x00":
        raise ValueError(f"Unexpected SignApk prefix: {prefix!r}")
    sig_der = raw[len(raw) - sig_start : len(raw) - 6]
    signed_data = raw[: len(raw) - comment_len - 2]

    with tempfile.TemporaryDirectory() as td:
        z = zipfile.ZipFile(zip_path, "r")
        cert_p = os.path.join(td, "otacert.pem")
        sf_p = os.path.join(td, "CERT.SF")
        rsa_p = os.path.join(td, "CERT.RSA")
        wf_content_p = os.path.join(td, "wf.bin")
        wf_sig_p = os.path.join(td, "wf.der")

        open(cert_p, "wb").write(z.read("META-INF/com/android/otacert"))
        open(sf_p, "wb").write(z.read("META-INF/CERT.SF"))
        open(rsa_p, "wb").write(z.read("META-INF/CERT.RSA"))
        open(wf_content_p, "wb").write(signed_data)
        open(wf_sig_p, "wb").write(sig_der)

        subprocess.check_call([
            "openssl", "cms", "-verify", "-binary", "-inform", "DER",
            "-in", rsa_p, "-content", sf_p, "-certfile", cert_p,
            "-noverify", "-out", os.devnull,
        ], stderr=subprocess.DEVNULL)
        subprocess.check_call([
            "openssl", "cms", "-verify", "-binary", "-inform", "DER",
            "-in", wf_sig_p, "-content", wf_content_p, "-certfile", cert_p,
            "-noverify", "-out", os.devnull,
        ], stderr=subprocess.DEVNULL)
        return {
            "entries": len(z.namelist()),
            "comment_len": comment_len,
            "sig_bytes": len(sig_der),
            "signed_data_bytes": len(signed_data),
            "fingerprint": cert_sha256_fp(cert_p),
        }

def sign_zip(in_zip: str, out_zip: str, cert_pem: str, key_pem: str, require_aosp_fp: bool) -> None:
    fp = cert_sha256_fp(cert_pem)
    if require_aosp_fp and fp != EXPECTED_AOSP_TESTKEY_FP:
        raise SystemExit(
            f"ERRO: fingerprint divergente!\n  esperado: {EXPECTED_AOSP_TESTKEY_FP}\n  obtido:   {fp}"
        )

    cert_bytes = open(cert_pem, "rb").read()
    entries = []
    with zipfile.ZipFile(in_zip, "r") as zin:
        for info in zin.infolist():
            if info.filename.startswith("META-INF/"):
                continue
            entries.append((info.filename, zin.read(info.filename)))

    mf_lines = ["Manifest-Version: 1.0", "Created-By: 1.0 (Android SignApk)", ""]
    sf_body_lines = []
    for name, data in entries:
        sec = f"Name: {name}\r\nSHA1-Digest: {sha1_b64(data)}\r\n\r\n"
        mf_lines.append(f"Name: {name}")
        mf_lines.append(f"SHA1-Digest: {sha1_b64(data)}")
        mf_lines.append("")
        sf_body_lines.append(f"Name: {name}")
        sf_body_lines.append(f"SHA1-Digest: {sha1_b64(sec.encode('utf-8'))}")
        sf_body_lines.append("")

    manifest_bytes = ("\r\n".join(mf_lines)).encode("utf-8")
    sf_header = [
        "Signature-Version: 1.0",
        f"SHA1-Digest-Manifest: {sha1_b64(manifest_bytes)}",
        "Created-By: 1.0 (Android SignApk)",
        "",
    ]
    sf_bytes = ("\r\n".join(sf_header + sf_body_lines)).encode("utf-8")
    rsa_bytes = cms_sign_detached(sf_bytes, cert_pem, key_pem)

    with tempfile.TemporaryDirectory() as td:
        unsigned_p = os.path.join(td, "unsigned.zip")
        with zipfile.ZipFile(unsigned_p, "w", compression=zipfile.ZIP_DEFLATED) as zout:
            for name, data in entries:
                zout.writestr(name, data)
            zout.writestr("META-INF/MANIFEST.MF", manifest_bytes)
            zout.writestr("META-INF/CERT.SF", sf_bytes)
            zout.writestr("META-INF/CERT.RSA", rsa_bytes)
            zout.writestr("META-INF/com/android/otacert", cert_bytes)

        raw = bytearray(open(unsigned_p, "rb").read())
        eocd = raw.rfind(b"PK\x05\x06")
        if eocd < 0 or raw[eocd + 20 : eocd + 22] != b"\x00\x00":
            raise RuntimeError("Unexpected EOCD comment in temp zip")

        signed_data = bytes(raw[: eocd + 20])
        wf_sig = cms_sign_detached(signed_data, cert_pem, key_pem)
        prefix = b"signed by SignApk\x00"
        sig_start = len(wf_sig) + 6
        comment_len = len(prefix) + sig_start
        footer = struct.pack("<HHH", sig_start, 0xFFFF, comment_len)
        comment = prefix + wf_sig + footer

        raw[eocd + 20 : eocd + 22] = struct.pack("<H", comment_len)
        final_bytes = bytes(raw[: eocd + 22]) + comment
        open(out_zip, "wb").write(final_bytes)

def main() -> int:
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    pv = sub.add_parser("verify")
    pv.add_argument("zip")
    ps = sub.add_parser("sign")
    ps.add_argument("--in-zip", required=True)
    ps.add_argument("--out-zip", required=True)
    ps.add_argument("--cert", required=True)
    ps.add_argument("--key", required=True)
    ps.add_argument("--allow-non-aosp-key", action="store_true")
    args = ap.parse_args()

    if args.cmd == "verify":
        res = verify_signed_zip(args.zip)
        print("SIGNAPK-VERIFY-OK:", res)
    else:
        sign_zip(args.in_zip, args.out_zip, args.cert, args.key, not args.allow_non_aosp_key)
        res = verify_signed_zip(args.out_zip)
        print("SIGNAPK-SIGN-AND-VERIFY-OK:", res)
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
