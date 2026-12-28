#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A piece for GLIMT's UPLOAD scene, or a song for its SONG scene (one with "sections"):
    python3 tools/glimt_piece.py glimt/pieces/silver-sky.json [OUT.glimt]
Send it to the unit with GLIMT selected, from fm1-dock: uv run --with python-rtmidi tools/dock.py send OUT.glimt
A piece's format is glimt/upload.h's; what a line's letters mean is at the top of glimt/scenes.h. A song's is glimt/song.h's,
and glimt/pieces/slow-harbour.json shows every table of it. GLIMT checks every value again."""
import difflib, json, math, re, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent


def names(path, pattern):
    return re.findall(pattern, (ROOT / path).read_text(), re.M)


MIX = ["SEQ", "TICK", "ROLLS", "BELLS", "REEDS", "BACKING"]                   # glimt/mixer.h's MIX_ order
SHAPE = ["strings_open", "bass_open", "bass_gain", "held_gain"]
TRACKS = ["bass", "held", "snare", "tick"]
SONG_KEYS = ["comment", "name", "lead", "bass", "held", "strings", "levels", "mix", "shape", "steps", "anchor", "entry", "sections", "patterns",
             "tracks", "chords", "drums", "bells", "slides", "sweeps", "reeds", "cues", "patches"]
PIECE_KEYS = ["comment", "name", "lead", "bass", "strings", "levels", "low", "drum", "snare", "chords", "patches"]
WAVE_BASS = 120                                          # glimt/patch.h
SONG_MAX = 5400


def known(where, d, names):
    """A name that means nothing would be left out without a word."""
    for k in d:
        if k not in names:
            raise SystemExit(f"{where}: there is no {k}; there are {', '.join(names)}")


def text(s, n):
    if not 0 < len(s) <= n:
        raise SystemExit(f"{s!r}: 1 to {n} characters")
    return s.upper().encode("ascii").ljust(n, b"\0")


def values(d):
    """The levels of the pages in the order GLIMT keeps them, the sounds' numbers in place; and how to find a sound."""
    enum = re.search(r"enum \{ (K_BACK.*?)K_CS = K_KEPT", (ROOT / "glimt/glimt.c").read_text(), re.S)[1]
    keys = re.findall(r"K_(\w+)", enum)[:-1]            # (the last is KEPT, their number)
    listed = lambda f, m: re.findall(r'"([^"]+)"', re.search(m + r" ((?:.*\\\n)*.*)", (ROOT / f).read_text())[1])
    sounds = listed("instruments/cs80_sounds.h", "CS80_NAME_LIST") + listed("instruments/cs80_own.h", "CS80_OWN_NAME_LIST")
    strings = names("engines/ens_engine.c", r'^\s*\{"([^"]+)", \{')

    def pick(what, x, among):
        if x in among:
            return among.index(x)
        if type(x) is int and 0 <= x < len(among):
            return x
        near = difflib.get_close_matches(str(x).upper(), among, 4, .4)
        raise SystemExit(f"{what}: there is no sound {x!r}" + (f"; {', '.join(near)}?" if near else ""))
    v = [0] * len(keys)
    known("levels", d["levels"], [k.lower() for k in keys if k not in ("SOUND", "LOW")])
    for k, x in d["levels"].items():
        v[keys.index(k.upper())] = x
    v[keys.index("SOUND")], v[keys.index("LOW")] = pick("strings", d["strings"], strings), WAVE_BASS if d["bass"] == "WAVE BASS" else pick("bass", d["bass"], sounds)
    return v, lambda what, x: pick(what, x, sounds)


def patches(d, sound):
    """A song's own sounds, as glimt/patch.h keeps them: {"lead": {"I": {"LP": 90}, "II": {..}, "BRILL": 10}, "seq": {..},
    "held": {"from": "SOUND", ..}, "strings": {"from": "SOUND", ..}}. The names and the values are the PATCH page's."""
    head = (ROOT / "glimt/patch.h").read_text()
    fields = {n: (int(i), int(hi), show) for n, i, hi, show in re.findall(r'FIELD\("([^"]+)", (\d+), (\d+), SH_(\w+)\)', head)}
    ui = (ROOT / "glimt/patch_ui.h").read_text()
    shown = {show: re.findall(r'"([^"]+)"', re.search(rf"\*const {n}\[\] = \{{(.*?)\}}", ui)[1]) for show, n in
             (("FEET", "FEET"), ("WAVE", "WAVES"), ("LFO", "LFOS"), ("CHORUS", "CHORUSES"))}
    shown["SWITCH"] = ["OFF", "ON"]
    known("patches", d.get("patches", {}), ["lead", "seq", "held", "strings"])
    out = []

    def value(where, name, x, on_top):
        i, hi, show = fields[name]
        if show in shown:
            if x not in shown[show]:
                raise SystemExit(f"{where} {name}: {x!r}; there are {', '.join(shown[show])}")
            return i + on_top, shown[show].index(x)
        n = x + 64 if show == "MID" else x
        if type(x) is not int or not 0 <= n <= hi:
            low = 64 if show == "MID" else 0
            raise SystemExit(f"{where} {name}: {x}; it goes from {-low} to {hi - low}")
        return i + on_top, n

    layer = [n for n, f in fields.items() if f[0] < 26]
    for part, where in enumerate(("lead", "seq", "held", "strings")):
        if where not in d.get("patches", {}):
            continue
        p, pick = dict(d["patches"][where]), 0
        if part < 2:
            if "from" in p:
                raise SystemExit(f"{where}: its sound is the song's own ({'lead' if part == 0 else 'bass'}); no from here")
            base = WAVE_BASS if part and d["bass"] == "WAVE BASS" else sound(*(("bass", d["bass"]) if part else ("lead", d["lead"])))
        elif "from" in p:
            base = sound(f"{where} from", p.pop("from"))
            pick = base + 1
        elif part == 2 and "held" in d:
            base = sound("held", d["held"])
            pick = 0 if base else 1                      # (a song's held sound 0 is "none" to GLIMT: it has to be picked)
        else:
            raise SystemExit(f"{where}: from which sound? Say \"from\"")
        pairs = []
        both = [n for n, f in fields.items() if (f[0] >= 110 if base == WAVE_BASS else 52 <= f[0] < 110)]
        known(where, p, both + ([] if base == WAVE_BASS else ["I", "II"]))
        for k, x in p.items():
            if k in ("I", "II"):
                known(f"{where} {k}", x, layer)
                pairs += [value(f"{where} {k}", n, y, 26 * (k == "II")) for n, y in x.items()]
            else:
                pairs.append(value(where, k, x, 0))
        out.append(bytes([part, pick, base, len(pairs)]) + b"".join(map(bytes, sorted(pairs))))
    return bytes([len(out)]) + b"".join(out) if out else b""


def summed(magic, body):
    s = 2166136261
    for b in body:
        s = (s ^ b) * 16777619 & 0xFFFFFFFF
    return magic + struct.pack("<I", s) + body


def loud(x):
    """0 to 1 as a byte: 1/24 octave a step under 255."""
    if not 0 <= x <= 1:
        raise SystemExit(f"{x}: a loudness is 0 to 1, a decay 0 to 4096")
    return 0 if x <= 0 else max(1, min(255, round(255 + 24 * math.log2(x))))


def pitch(k):
    return round(k * 256)


def when(at):
    """A time in sixteenths as its number and 1/256ths."""
    n = round(at * 256)
    return n >> 8, n & 255


def song(d):
    """Lists in any order; every part of a song but its sections, levels and sounds may be left out. A time: sixteenths from the start."""
    v, sound = values(d)
    known("the song", d, SONG_KEYS)
    known("mix", d.get("mix", {}), MIX)
    known("shape", d.get("shape", {}), SHAPE)
    known("tracks", d.get("tracks", {}), TRACKS)
    steps, anchor, by_time = d["steps"], d.get("anchor", 0), lambda x: sorted(x, key=lambda e: e[0])
    bars = ((steps + 15 - anchor) >> 4) + 1
    pats, tables = [], b""
    for track in TRACKS:     # a list of bars: a pattern's name, or 0
        row = d.get("tracks", {}).get(track, [])
        if len(row) > bars:
            raise SystemExit(f"{track}: {len(row)} bars in a song of {bars}")
        for name in row + [0] * (bars - len(row)):
            if not name:
                tables += b"\xff"
                continue
            p = bytes(d["patterns"][name])
            if len(p) != 16:
                raise SystemExit(f"pattern {name}: {len(p)} steps, not 16")
            if p not in pats:
                pats.append(p)
            tables += bytes([pats.index(p)])
    chords, drums, bells, slides, sweeps, reeds, cues = (by_time(d.get(k, [])) for k in ("chords", "drums", "bells", "slides", "sweeps", "reeds", "cues"))
    for what, rows in zip(("chords", "drums", "bells", "slides", "sweeps", "reeds", "cues"), (chords, drums, bells, slides, sweeps, reeds, cues)):
        if rows and not 0 <= rows[0][0] <= rows[-1][0] < steps:
            raise SystemExit(f"{what}: one is outside the song's {steps} sixteenths")
    tables = b"".join(pats) + tables
    for at, keys, *lead in chords:                      # the third: the keys that carry it
        if len(keys) > 5:
            raise SystemExit(f"chord at {at}: {len(keys)} keys, five at most")
        keys = [k + 128 * (k in (lead[0] if lead else [])) for k in keys]
        tables += struct.pack("<H5B", at, *keys, *[0] * (5 - len(keys)))
    for at, key, hard, *roll in drums:
        tables += struct.pack("<HBB", at + 32768 * bool(roll and roll[0]), key, hard)
    for at, parts, *roll in bells:                      # a partial: key, left, right (0 to 1), decay (1/65536 each 32 frames)
        a, f = when(at)
        tables += struct.pack("<HBB", a + 32768 * bool(roll and roll[0]), f, len(parts))
        for key, left, right, decay in parts:
            tables += struct.pack("<HBBB", pitch(key), loud(left), loud(right), loud(decay / 4096))
    for at, hz, fall, seconds, amp, pan in slides:
        tables += struct.pack("<HHBBBB", at, hz, fall, seconds, loud(amp), round(pan * 255))
    for at, gap, points in sweeps:                      # gap: sixteenths from a point to the next; a point: key, 0 to 1
        a, f = when(at)
        tables += struct.pack("<HBBH", a, f, len(points), round(gap * 65536)) + b"".join(struct.pack("<HB", pitch(k), loud(x)) for k, x in points)
    for at, key in reeds:
        tables += struct.pack("<HB", at, key)
    for at, s in cues:
        tables += struct.pack("<H", at) + text(s, 8)
    tables += patches(d, sound)
    sections = b"".join(struct.pack("<H", at) + text(s, 8) for s, at in d["sections"])
    mix, shape = d.get("mix", {}), d.get("shape", {})
    head = text(d["name"], 11) + b"\0" + bytes([sound("lead", d["lead"]), sound("held", d["held"])]) + bytes(v) + bytes(mix.get(k, 100 if k == "BACKING" else 0) for k in MIX)
    head += bytes(shape.get(k, 64) for k in SHAPE) + struct.pack("<HBH", steps, anchor, d.get("entry", 0))
    head += struct.pack("<BBHHHBBBB", len(d["sections"]), len(pats), len(chords), len(drums), len(bells), len(slides), len(sweeps), len(reeds), len(cues))
    size = 12 + len(head) + len(sections) + len(tables)
    if size > SONG_MAX:
        raise SystemExit(f"the song is {size} bytes, {size - SONG_MAX} more than GLIMT can keep: nothing written")
    return summed(b"ARG2", struct.pack("<HBB", size, 1, 0) + head + sections + tables)


def pack(d):
    known("the piece", d, PIECE_KEYS)
    v, sound = values(d)
    name = d["name"].upper().encode("ascii")
    if not 0 < len(name) < 12:
        raise SystemExit("name: 1 to 11 characters")
    lines = [d.get(k) or "." * 32 for k in ("low", "drum", "snare")]
    if any(len(x) != 32 for x in lines) or not set(lines[0]) - set(".-"):
        raise SystemExit("low, drum and snare are 32 steps each, and the bass has to play")
    chords = d["chords"]
    if not 1 <= len(chords) <= 8 or any(not 1 <= len(k) <= 4 or list(k) != sorted(k) or not 1 <= b <= 16 for k, b in chords):
        raise SystemExit("chords: one to eight, each of one to four rising notes and 1 to 16 beats")
    body = name.ljust(12, b"\0") + bytes([sound("lead", d["lead"])]) + bytes(v) + "".join(lines).encode("ascii")
    for k, b in chords + [([], 0)] * (8 - len(chords)):
        body += bytes(list(k) + [0] * (4 - len(k)) + [b])
    return summed(b"ARG1", body + patches(d, sound))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    src = Path(sys.argv[1])
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "build/glimt/pieces" / (src.stem + ".glimt")
    d = json.loads(src.read_text())
    blob = song(d) if "sections" in d else pack(d)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(blob)
    print(f"{out}: {len(blob)} bytes")
