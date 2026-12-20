#!/usr/bin/env python3
"""
67_gerar_songdb_sintetico_de_pasta.py

Gera um banco SQLite SINTETICO com o schema exato da tabela SONG do
FiiO M3 Pro FW 1.1.1 (sem tocar no aparelho nem em /data/userfs/song.db).

Funciona em macOS e Linux usando apenas a biblioteca padrao do Python 3.

Modos de uso:
  1) Gerar 20.000 faixas sinteticas (default):
     python3 67_gerar_songdb_sintetico_de_pasta.py --out song_sintetico_20k.db --count 20000

  2) Escanear uma pasta local de musicas (ou cartao microSD) SOMENTE LEITURA:
     python3 67_gerar_songdb_sintetico_de_pasta.py --scan-dir "/Volumes/M3Pro" --out song_scan_sintetico.db

AVISO: este script NAO substitui o song.db real do aparelho. E uma ferramenta
auxiliar para benchmarking e validacao off-device.
"""

import argparse
import os
import sqlite3
import time

AUDIO_EXTS = {
    ".mp3", ".flac", ".wav", ".ape", ".ogg", ".m4a", ".aac",
    ".wma", ".dsf", ".dff", ".alac", ".opus", ".aiff", ".aif",
}

SONG_DDL = """
CREATE TABLE SONG (
    ID INTEGER PRIMARY KEY autoincrement,
    PATH TEXT,
    NAME VARCHAR(256),
    TITLE VARCHAR(256),
    ALBUM VARCHAR(256),
    ARTIST VARCHAR(256),
    GENRE VARCHAR(256),
    LIKE INT,
    DISC INT,
    TRACK INT,
    IS_CUE INT,
    IS_ISO INT,
    OFFSET BIGINT,
    DURATION BIGINT,
    NAME_CODE INT,
    TITLE_CODE INT,
    ALBUM_CODE INT,
    ARTIST_CODE INT,
    GENRE_CODE INT,
    ADD_TIME INT8,
    LIKE_TIME INT8
)
"""

def sort_code(text: str) -> int:
    if not text:
        return 0
    ch = text[0].upper()
    if "A" <= ch <= "Z":
        return ord(ch)
    return 0x7FFF

def scan_audio_folder(root_dir: str):
    rows = []
    now = int(time.time())
    song_id = 1
    for dirpath, dirnames, filenames in os.walk(root_dir):
        dirnames.sort()
        for fname in sorted(filenames):
            ext = os.path.splitext(fname)[1].lower()
            if ext not in AUDIO_EXTS:
                continue
            rel = os.path.relpath(os.path.join(dirpath, fname), root_dir)
            parts = rel.split(os.sep)
            artist = parts[-3] if len(parts) >= 3 else "Unknown"
            album = parts[-2] if len(parts) >= 2 else "Unknown"
            stem = os.path.splitext(fname)[0]
            # Simula fallback real do firmware: ~15% com TITLE vazio/NULL
            title = None if (song_id % 11 == 0) else ("" if (song_id % 13 == 0) else stem)
            sd_path = "/mnt/sd_0/" + rel.replace(os.sep, "/")
            rows.append((
                song_id, sd_path, fname, title, album, artist, "Unknown",
                0, 1, 1, 0, 0, 0, 240000,
                sort_code(fname), sort_code(title or fname),
                sort_code(album), sort_code(artist), sort_code("Unknown"),
                now + song_id, 0,
            ))
            song_id += 1
    return rows

def generate_synthetic(count: int):
    rows = []
    now = int(time.time())
    for i in range(count):
        song_id = 100003 + i * 3  # IDs nao contiguos
        name = f"Faixa {i:05d} - Artista {i % 250:03d}"
        if i == 17:
            name = "O'Connor — 東京 🎧"
            title = None
        elif i % 11 == 0:
            title = None
        elif i % 13 == 0:
            title = ""
        elif i % 29 == 0:
            title = (
                f"Sinfonia No. {(i % 9) + 1} em Ré Menor, Op. {(i % 120) + 10} "
                f"— Allegro ma non troppo (2024 Remaster Live in Tokyo) [{i:05d}]"
            )
        else:
            title = f"Título {i:05d} — Álbum {i % 500:03d}"
        album = f"Álbum {i % 500:03d}"
        artist = f"Artista {i % 250:03d}"
        genre = "Rock" if i % 2 == 0 else "Jazz"
        path = f"/mnt/sd_0/Music/Artist{i % 250:03d}/Album{i % 500:03d}/track{i:05d}.flac"
        rows.append((
            song_id, path, name, title, album, artist, genre,
            0, 1, (i % 20) + 1, 0, 0, 0, 240000,
            sort_code(name), sort_code(title or name),
            sort_code(album), sort_code(artist), sort_code(genre),
            now + i, 0,
        ))
    return rows

def main() -> int:
    ap = argparse.ArgumentParser(description="Gera song.db sintetico (schema FW 1.1.1).")
    ap.add_argument("--out", default="song_sintetico.db", help="Arquivo SQLite de saida.")
    ap.add_argument("--count", type=int, default=20000, help="Qtd de faixas sinteticas.")
    ap.add_argument("--scan-dir", help="Opcional: pasta local/SD para scan READ-ONLY.")
    args = ap.parse_args()

    if args.scan_dir:
        if not os.path.isdir(args.scan_dir):
            raise SystemExit(f"ERRO: pasta nao encontrada: {args.scan_dir}")
        print(f"Escaneando (read-only): {args.scan_dir}")
        rows = scan_audio_folder(args.scan_dir)
    else:
        print(f"Gerando {args.count:,} faixas sinteticas...")
        rows = generate_synthetic(args.count)

    if os.path.exists(args.out):
        os.remove(args.out)

    db = sqlite3.connect(args.out)
    db.execute(SONG_DDL)
    db.executemany(
        "INSERT INTO SONG VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
        rows,
    )
    db.commit()
    db.close()

    size = os.path.getsize(args.out)
    print(f"OK: {args.out} gerado ({len(rows):,} faixas, {size:,} bytes).")
    print("NOTA: banco SINTETICO para testes off-device (nao e /data/userfs/song.db do aparelho).")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
