#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""STUDIO's saved project on a computer (M5-03, decision 014).

The project lives in ORRERY's primary bank (bank 0). fm1-dock (v1.0.0 and later) copies banks to and from a computer
with its own checked transfer: `tools/dock.py bank-get ORRERY -o backup.hbk` and `tools/dock.py bank-put FILE.hbk
ORRERY` (in fm1-dock). This tool works on those files:

  tools/project.py info FILE [--deep]          what a backup (.hbk) or a project image (.bin) holds, and whether
                                               ORRERY takes it (--deep: decoded as the module decodes it)
  tools/project.py extract BACKUP.hbk -o PROJECT.bin   the project out of a backup
  tools/project.py pack PROJECT.bin -o OUT.hbk [--with BACKUP.hbk]
                                               a backup that holds this project (and, --with, the scenes' banks of
                                               that backup), checked first, for dock.py bank-put

Restoring writes the bank: the dock stops ORRERY and starts it again, so what is in STUDIO and not saved is gone.
On the unit, STUDIO's SEL + SAVE then loads it. Nothing here talks to a unit.
"""
import argparse
import struct
import subprocess
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MODULE = "ORRERY"
PROJECT_BYTES = 8096
HEADER_BYTES = 64
SCHEMA = 1
MAGIC = b"MDP1"
H_SCHEMA, H_HEADER, H_TOTAL, H_CRC, H_NAME, H_BPM, H_TRACKS = 4, 6, 8, 12, 16, 40, 52
TRACKS = 5
HBK_MAGIC = b"HBKF"
HBK_FORMAT = 1
BANK_MAX = 8176                                  # the dock's HB_BANK_MAX
CHECK_SOURCES = ("core/project_codec.c core/project.c core/instrument.c core/effect.c core/mixer.c core/transport.c module/seq.c "
                 "instruments/arp.c instruments/electronic_fx.c instruments/eminent.c instruments/ensemble.c "
                 "instruments/harmonic.c instruments/minipops.c instruments/synthex.c instruments/synthex_synth.c "
                 "instruments/synthex_voice.c engines/arp_engine.c engines/em_engine.c engines/mp_engine.c "
                 "engines/ens_engine.c effects/echo.c effects/filter.c effects/phaser.c effects/reverb.c "
                 "effects/registry.c").split()


class Refused(Exception):
    pass


# ---- .hbk: fm1-dock's bank file (tools/hbdeploy.py hbk_pack / hbk_unpack, format 1) ----
def name24(s):
    b = s.encode("latin-1")[:23]
    return b + bytes(24 - len(b))


def hbk_pack(entries):
    out = bytearray(HBK_MAGIC + struct.pack("<HH8x", HBK_FORMAT, len(entries)))
    for e in entries:
        out += name24(e["name"]) + struct.pack("<HHIII", e["idx"], 0, e.get("version", 0), len(e["data"]),
                                               zlib.crc32(e["data"])) + e["data"]
    return bytes(out)


def hbk_unpack(blob):
    if len(blob) < 16 or blob[:4] != HBK_MAGIC:
        raise Refused("not a bank file of fm1-dock (.hbk)")
    fmt, n = struct.unpack_from("<HH", blob, 4)
    if fmt != HBK_FORMAT:
        raise Refused(f"a .hbk of format {fmt}: this tool reads format {HBK_FORMAT}")
    out, at = [], 16
    for _ in range(n):
        if at + 40 > len(blob):
            raise Refused("the .hbk is cut short")
        idx, _, version, size, crc = struct.unpack_from("<HHIII", blob, at + 24)
        data = blob[at + 40:at + 40 + size]
        if not 0 < size <= BANK_MAX or len(data) != size or zlib.crc32(data) != crc:
            raise Refused("the .hbk is damaged (a bank's length or CRC)")
        out.append(dict(name=blob[at:at + 24].split(b"\0")[0].decode("latin-1"), idx=idx, version=version, data=data))
        at += 40 + size
    if at != len(blob):
        raise Refused("the .hbk has bytes after its last bank")
    keys = [(e["name"].lower(), e["idx"]) for e in out]
    if len(set(keys)) != len(keys):
        raise Refused("the .hbk holds the same bank twice")
    return out


def project_of(entries):
    mine = [e for e in entries if e["name"].lower() == MODULE.lower() and e["idx"] == 0]
    if not mine:
        raise Refused(f"no {MODULE} project in it (its bank 0): save one in STUDIO before the backup")
    return mine[0]


# ---- the project image (decision 003's header) ----
def frame(img):
    """the header's checks, as the module's decoder makes them first; returns (name, bpm)"""
    if len(img) != PROJECT_BYTES:
        raise Refused(f"{len(img)} bytes, not {PROJECT_BYTES}")
    if img[:4] != MAGIC:
        raise Refused("not an ORRERY project (its magic)")
    schema, header = struct.unpack_from("<HH", img, H_SCHEMA)
    if schema != SCHEMA:
        raise Refused(f"schema {schema}: this ORRERY reads {SCHEMA}")
    total, crc = struct.unpack_from("<II", img, H_TOTAL)
    if header != HEADER_BYTES or total != PROJECT_BYTES:
        raise Refused("damaged: its header's lengths")
    if img[H_TRACKS] != TRACKS:
        raise Refused(f"damaged: {img[H_TRACKS]} tracks, not {TRACKS}")
    if zlib.crc32(img[:H_CRC] + bytes(4) + img[H_CRC + 4:]) != crc:
        raise Refused("damaged: its CRC")
    name = img[H_NAME:H_BPM].split(b"\0")[0].decode("utf-8", "replace")
    bpm = struct.unpack_from("<H", img, H_BPM)[0] / 256
    return name, bpm


def checker():
    exe = ROOT / "build" / "tools" / "project_check"
    srcs = [ROOT / "tools" / "project_check.c"] + [ROOT / s for s in CHECK_SOURCES]
    if not exe.exists() or any(s.stat().st_mtime > exe.stat().st_mtime for s in srcs):
        exe.parent.mkdir(parents=True, exist_ok=True)
        r = subprocess.run(["cc", "-std=c11", "-O1", "-I", str(ROOT), *map(str, srcs), "-o", str(exe)],
                           capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"building the deep check failed:\n{r.stderr}")
    return exe


def deep(img):
    import tempfile
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
        f.write(img)
    try:
        r = subprocess.run([str(checker()), f.name], capture_output=True, text=True)
    finally:
        Path(f.name).unlink()
    if r.returncode:
        raise Refused(r.stdout.strip().removeprefix("refused: ") or r.stderr.strip())
    return r.stdout.rstrip()


def load_image(path):
    blob = Path(path).read_bytes()
    if blob[:4] == HBK_MAGIC:
        return project_of(hbk_unpack(blob))["data"]
    return blob


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    i = sub.add_parser("info")
    i.add_argument("file")
    i.add_argument("--deep", action="store_true")
    x = sub.add_parser("extract")
    x.add_argument("backup")
    x.add_argument("-o", "--out", required=True)
    p = sub.add_parser("pack")
    p.add_argument("project")
    p.add_argument("-o", "--out", required=True)
    p.add_argument("--with", dest="with_", metavar="BACKUP")
    a = ap.parse_args(argv)
    try:
        if a.cmd == "info":
            img = load_image(a.file)
            name, bpm = frame(img)
            print(f"{a.file}: ORRERY project \"{name}\", {bpm:g} BPM, schema {SCHEMA}, CRC ok")
            if a.deep:
                print(deep(img))
        elif a.cmd == "extract":
            img = project_of(hbk_unpack(Path(a.backup).read_bytes()))["data"]
            frame(img)
            Path(a.out).write_bytes(img)
            print(f"{a.out}: {len(img)} bytes")
        elif a.cmd == "pack":
            img = Path(a.project).read_bytes()
            frame(img)
            deep(img)
            entries, version = [], 0
            if a.with_:
                for e in hbk_unpack(Path(a.with_).read_bytes()):
                    if e["name"].lower() == MODULE.lower() and e["idx"] == 0:
                        version = e["version"]
                    elif e["name"].lower() == MODULE.lower():
                        entries.append(e)
                        version = version or e["version"]
            entries.insert(0, dict(name=MODULE, idx=0, version=version, data=img))
            Path(a.out).write_bytes(hbk_pack(entries))
            print(f"{a.out}: the project and {len(entries) - 1} more {MODULE} banks; "
                  f"restore with fm1-dock's tools/dock.py bank-put {a.out} {MODULE}, then SEL + SAVE in STUDIO")
    except Refused as e:
        print(f"refused: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
