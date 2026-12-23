#!/usr/bin/env python3
"""
encore_scrobble_sync.py — Upload Encore M3Pro offline scrobble logs to
ListenBrainz and/or Last.fm using only the Python 3 standard library.

Reads from the root of the M3 Pro microSD card (auto-detected under /Volumes
on macOS, or passed explicitly via --sd):
  - .encore_listens.jsonl  (ListenBrainz JSONL)
  - .scrobbler.log         (Last.fm Audioscrobbler v1.1 TSV)

Examples:
  # Preview detected listens without uploading
  python3 encore_scrobble_sync.py --dry-run

  # Upload to ListenBrainz
  export LISTENBRAINZ_TOKEN="your-token"
  python3 encore_scrobble_sync.py --archive

  # One-time Last.fm session key helper
  export LASTFM_API_KEY="your-key"
  export LASTFM_API_SECRET="your-secret"
  python3 encore_scrobble_sync.py --lastfm-auth

  # Upload to Last.fm (and adjust M3 Pro local RTC UTC+1 -> UTC)
  export LASTFM_SESSION_KEY="your-session-key"
  python3 encore_scrobble_sync.py --tz-offset -3600 --archive
"""

import argparse
import datetime
import glob
import hashlib
import json
import os
import shutil
import socket
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

STATE_PATH = Path.home() / ".encore_scrobble_state.json"
BATCH_SIZE = 50

_orig_getaddrinfo = socket.getaddrinfo


def _ipv4_getaddrinfo(host, port, family=0, type=0, proto=0, flags=0):
    return _orig_getaddrinfo(host, port, socket.AF_INET, type, proto, flags)


socket.getaddrinfo = _ipv4_getaddrinfo


def find_sd_root(explicit: str | None) -> Path:
    if explicit:
        p = Path(explicit).expanduser().resolve()
        if not p.exists():
            sys.exit(f"Error: path not found: {p}")
        return p
    for pattern in ("/Volumes/*", "/media/*/*", "/run/media/*/*", "/mnt/*"):
        for cand in sorted(glob.glob(pattern)):
            cp = Path(cand)
            if (cp / ".encore_listens.jsonl").exists() or (cp / ".scrobbler.log").exists():
                return cp
    sys.exit(
        "Error: could not auto-detect an M3 Pro microSD with .encore_listens.jsonl "
        "or .scrobbler.log. Pass --sd /path/to/sd_card."
    )


def load_state() -> set[str]:
    if not STATE_PATH.exists():
        return set()
    try:
        data = json.loads(STATE_PATH.read_text(encoding="utf-8"))
        return set(data.get("uploaded", []))
    except Exception:
        return set()


def save_state(uploaded: set[str]) -> None:
    STATE_PATH.write_text(
        json.dumps({"uploaded": sorted(uploaded)[-20000:]}, indent=2),
        encoding="utf-8",
    )


def listen_key(service: str, ts: int, artist: str, title: str) -> str:
    return f"{service}:{ts}:{artist.lower()}:{title.lower()}"


def parse_jsonl(path: Path, tz_offset: int) -> list[dict]:
    items = []
    if not path.exists():
        return items
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line:
            continue
        obj = json.loads(line)
        obj["listened_at"] = int(obj["listened_at"]) + tz_offset
        items.append(obj)
    return items


def parse_scrobbler_log(path: Path, tz_offset: int) -> list[dict]:
    items = []
    if not path.exists():
        return items
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line or line.startswith("#"):
            continue
        cols = line.split("\t")
        if len(cols) < 7:
            continue
        artist, album, title, tracknum, dur_s, rating, ts = cols[:7]
        if rating != "L":
            continue
        items.append(
            {
                "artist": artist.strip(),
                "album": album.strip(),
                "title": title.strip(),
                "duration": int(dur_s) if dur_s.isdigit() else 0,
                "timestamp": int(ts) + tz_offset,
            }
        )
    return items


def submit_listenbrainz(items: list[dict], token: str) -> int:
    url = "https://api.listenbrainz.org/1/submit-listens"
    sent = 0
    for i in range(0, len(items), BATCH_SIZE):
        batch = items[i : i + BATCH_SIZE]
        payload = json.dumps({"listen_type": "import", "payload": batch}).encode("utf-8")
        req = urllib.request.Request(
            url,
            data=payload,
            headers={
                "Authorization": f"Token {token}",
                "Content-Type": "application/json",
                "User-Agent": "EncoreM3Pro-Sync/1.0",
            },
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=20) as resp:
                if resp.status not in (200, 201):
                    raise RuntimeError(f"HTTP {resp.status}: {resp.read().decode('utf-8', 'replace')}")
        except urllib.error.HTTPError as e:
            body = e.read().decode("utf-8", "replace")
            raise RuntimeError(f"ListenBrainz HTTP {e.code}: {body}") from e
        sent += len(batch)
    return sent


def lastfm_sig(params: dict[str, str], secret: str) -> str:
    base = "".join(f"{k}{params[k]}" for k in sorted(params) if k != "format") + secret
    return hashlib.md5(base.encode("utf-8")).hexdigest()


def lastfm_call(params: dict[str, str], secret: str, post: bool = True) -> dict:
    signed = dict(params)
    signed["api_sig"] = lastfm_sig(signed, secret)
    signed["format"] = "json"
    encoded = urllib.parse.urlencode(signed)
    url = "https://ws.audioscrobbler.com/2.0/"
    if post:
        req = urllib.request.Request(
            url,
            data=encoded.encode("utf-8"),
            headers={
                "Content-Type": "application/x-www-form-urlencoded",
                "User-Agent": "EncoreM3Pro-Sync/1.0",
            },
            method="POST",
        )
    else:
        req = urllib.request.Request(f"{url}?{encoded}", headers={"User-Agent": "EncoreM3Pro-Sync/1.0"})
    try:
        with urllib.request.urlopen(req, timeout=20) as resp:
            data = json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        raise RuntimeError(f"Last.fm HTTP {e.code}: {e.read().decode('utf-8', 'replace')}") from e
    if "error" in data:
        raise RuntimeError(f"Last.fm error {data['error']}: {data.get('message', '')}")
    return data


def lastfm_auth(api_key: str, api_secret: str) -> None:
    tok_resp = lastfm_call({"method": "auth.getToken", "api_key": api_key}, api_secret, post=False)
    token = tok_resp["token"]
    print("Open this URL in your browser and authorize the app:")
    print(f"  https://www.last.fm/api/auth/?api_key={api_key}&token={token}")
    input("Press Enter after authorizing...")
    sess = lastfm_call(
        {"method": "auth.getSession", "api_key": api_key, "token": token},
        api_secret,
        post=False,
    )
    key = sess["session"]["key"]
    user = sess["session"]["name"]
    print(f"\nAuthorized as: {user}")
    print(f'export LASTFM_SESSION_KEY="{key}"')


def submit_lastfm(items: list[dict], api_key: str, api_secret: str, session_key: str) -> int:
    sent = 0
    for i in range(0, len(items), BATCH_SIZE):
        batch = items[i : i + BATCH_SIZE]
        params: dict[str, str] = {
            "method": "track.scrobble",
            "api_key": api_key,
            "sk": session_key,
        }
        for idx, it in enumerate(batch):
            params[f"artist[{idx}]"] = it["artist"]
            params[f"track[{idx}]"] = it["title"]
            params[f"timestamp[{idx}]"] = str(it["timestamp"])
            if it["album"]:
                params[f"album[{idx}]"] = it["album"]
            if it["duration"] > 0:
                params[f"duration[{idx}]"] = str(it["duration"])
        lastfm_call(params, api_secret, post=True)
        sent += len(batch)
    return sent


def archive_file(path: Path) -> None:
    if not path.exists():
        return
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    arch_dir = path.parent / "scrobble_archive"
    arch_dir.mkdir(exist_ok=True)
    shutil.copy2(path, arch_dir / f"{stamp}_{path.name.lstrip('.')}")
    path.unlink()


def fmt_ts(ts: int) -> str:
    return datetime.datetime.fromtimestamp(ts, datetime.timezone.utc).strftime("%Y-%m-%d %H:%M:%S UTC")


def main() -> int:
    ap = argparse.ArgumentParser(description="Upload Encore M3Pro offline scrobble logs.")
    ap.add_argument("--sd", help="Path to M3 Pro microSD root (auto-detected if omitted)")
    ap.add_argument("--tz-offset", type=int, default=0, help="Seconds to add to timestamps (e.g. -3600 for UTC+1)")
    ap.add_argument("--dry-run", action="store_true", help="Print listens without uploading or archiving")
    ap.add_argument("--archive", action="store_true", help="Archive and remove SD log files after successful upload")
    ap.add_argument("--lb-token", default=os.environ.get("LISTENBRAINZ_TOKEN", ""))
    ap.add_argument("--lfm-key", default=os.environ.get("LASTFM_API_KEY", ""))
    ap.add_argument("--lfm-secret", default=os.environ.get("LASTFM_API_SECRET", ""))
    ap.add_argument("--lfm-sk", default=os.environ.get("LASTFM_SESSION_KEY", ""))
    ap.add_argument("--lastfm-auth", action="store_true", help="Obtain a Last.fm session key interactively")
    args = ap.parse_args()

    if args.lastfm_auth:
        if not (args.lfm_key and args.lfm_secret):
            sys.exit("Error: set LASTFM_API_KEY and LASTFM_API_SECRET first.")
        lastfm_auth(args.lfm_key, args.lfm_secret)
        return 0

    sd = find_sd_root(args.sd)
    jsonl_path = sd / ".encore_listens.jsonl"
    tsv_path = sd / ".scrobbler.log"

    lb_all = parse_jsonl(jsonl_path, args.tz_offset)
    lfm_all = parse_scrobbler_log(tsv_path, args.tz_offset)

    uploaded = load_state()
    lb_new = [
        it
        for it in lb_all
        if listen_key("lb", it["listened_at"], it["track_metadata"]["artist_name"], it["track_metadata"]["track_name"])
        not in uploaded
    ]
    lfm_new = [
        it
        for it in lfm_all
        if listen_key("lfm", it["timestamp"], it["artist"], it["title"]) not in uploaded
    ]

    print(f"SD root: {sd}")
    print(f"Found {len(lb_new)} new ListenBrainz listen(s) ({len(lb_all)} total) and {len(lfm_new)} new Last.fm scrobble(s) ({len(lfm_all)} total).")

    if args.dry_run:
        for it in lb_new:
            tm = it["track_metadata"]
            print(f"  [LB ] {fmt_ts(it['listened_at'])} | {tm['artist_name']} - {tm['track_name']} ({tm.get('release_name', '')})")
        for it in lfm_new:
            print(f"  [LFM] {fmt_ts(it['timestamp'])} | {it['artist']} - {it['title']} ({it['album']})")
        return 0

    lb_ok = False
    lfm_ok = False
    any_target = False

    if args.lb_token:
        any_target = True
        if lb_new:
            n = submit_listenbrainz(lb_new, args.lb_token)
            for it in lb_new:
                tm = it["track_metadata"]
                uploaded.add(listen_key("lb", it["listened_at"], tm["artist_name"], tm["track_name"]))
            save_state(uploaded)
            print(f"ListenBrainz: uploaded {n} listen(s).")
        else:
            print("ListenBrainz: nothing new to upload.")
        lb_ok = True

    if args.lfm_key and args.lfm_secret and args.lfm_sk:
        any_target = True
        if lfm_new:
            n = submit_lastfm(lfm_new, args.lfm_key, args.lfm_secret, args.lfm_sk)
            for it in lfm_new:
                uploaded.add(listen_key("lfm", it["timestamp"], it["artist"], it["title"]))
            save_state(uploaded)
            print(f"Last.fm: uploaded {n} scrobble(s).")
        else:
            print("Last.fm: nothing new to upload.")
        lfm_ok = True

    if not any_target:
        print(
            "No credentials configured. Set LISTENBRAINZ_TOKEN and/or "
            "LASTFM_API_KEY + LASTFM_API_SECRET + LASTFM_SESSION_KEY, "
            "or run with --dry-run to preview."
        )
        return 1

    if args.archive:
        if lb_ok and jsonl_path.exists():
            archive_file(jsonl_path)
            print(f"Archived {jsonl_path.name} -> scrobble_archive/")
        if lfm_ok and tsv_path.exists():
            archive_file(tsv_path)
            print(f"Archived {tsv_path.name} -> scrobble_archive/")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
