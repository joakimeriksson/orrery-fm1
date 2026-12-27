#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A piece for ARGO's UPLOAD scene: python3 tools/argo_piece.py argo/pieces/silver-sky.json [OUT.argo]
Send it to the unit with ARGO selected, from fm1-dock: uv run --with python-rtmidi tools/dock.py send OUT.argo
The format is argo/upload.h's; what a line's letters mean is at the top of argo/scenes.h. ARGO checks every value again."""
import json, re, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent


def names(path, pattern):
    return re.findall(pattern, (ROOT / path).read_text(), re.M)


def pack(d):
    enum = re.search(r"enum \{ (K_BACK.*?)K_CS = K_KEPT", (ROOT / "argo/argo.c").read_text(), re.S)[1]
    keys = re.findall(r"K_(\w+)", enum)[:-1]            # (the last is KEPT, their number)
    listed = lambda f, m: re.findall(r'"([^"]+)"', re.search(m + r" ((?:.*\\\n)*.*)", (ROOT / f).read_text())[1])
    sounds = listed("instruments/cs80_sounds.h", "CS80_NAME_LIST") + listed("instruments/cs80_own.h", "CS80_OWN_NAME_LIST")
    strings = names("engines/ens_engine.c", r'^\s*\{"([^"]+)", \{')
    pick = lambda x, among: x if isinstance(x, int) else among.index(x)
    name = d["name"].upper().encode("ascii")
    if not 0 < len(name) < 12:
        raise SystemExit("name: 1 to 11 characters")
    v = [0] * len(keys)
    for k, x in d["levels"].items():
        v[keys.index(k.upper())] = x
    v[keys.index("SOUND")], v[keys.index("LOW")] = pick(d["strings"], strings), pick(d["bass"], sounds)
    lines = [d.get(k) or "." * 32 for k in ("low", "drum", "snare")]
    if any(len(x) != 32 for x in lines) or not set(lines[0]) - set(".-"):
        raise SystemExit("low, drum and snare are 32 steps each, and the bass has to play")
    chords = d["chords"]
    if not 1 <= len(chords) <= 8 or any(not 1 <= len(k) <= 4 or list(k) != sorted(k) or not 1 <= b <= 16 for k, b in chords):
        raise SystemExit("chords: one to eight, each of one to four rising notes and 1 to 16 beats")
    body = name.ljust(12, b"\0") + bytes([pick(d["lead"], sounds)]) + bytes(v) + "".join(lines).encode("ascii")
    for k, b in chords + [([], 0)] * (8 - len(chords)):
        body += bytes(list(k) + [0] * (4 - len(k)) + [b])
    crc = 2166136261
    for b in body:
        crc = (crc ^ b) * 16777619 & 0xFFFFFFFF
    return b"ARG1" + struct.pack("<I", crc) + body


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    src = Path(sys.argv[1])
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "build/argo/pieces" / (src.stem + ".argo")
    blob = pack(json.loads(src.read_text()))
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(blob)
    print(f"{out}: {len(blob)} bytes")
