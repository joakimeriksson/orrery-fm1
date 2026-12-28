# SPDX-License-Identifier: GPL-3.0-only
"""Songs for glimt_song.h's odd cases, made from HARBOUR, and what tools/glimt_piece.py has to refuse. Used by glimt_native.py."""
import copy
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import glimt_piece  # noqa: E402

BARE = ("name", "lead", "bass", "held", "strings", "levels", "mix", "shape")


def make(out):
    out.mkdir(parents=True, exist_ok=True)
    harbour = json.loads((ROOT / "glimt/pieces/slow-harbour.json").read_text())
    # it starts three sixteenths before a beat; the bass holds a note a whole bar, and a section begins inside one
    d = copy.deepcopy(harbour)
    d["anchor"] = 3
    d["patterns"].update(a=[38] + [1] * 15, b=[41] + [1] * 15)
    d["tracks"]["bass"] = [0, 0, 0] + ["a", "b"] * 8
    d["sections"] = [["START", 0], ["INSIDE", 43], ["AFTER", 75]]
    (out / "offbeat.glimt").write_bytes(glimt_piece.song(d))
    bare = {k: harbour[k] for k in BARE}
    # the longest there can be, with no held bass at all
    d = dict(bare, steps=6000, sections=[["A", 0], ["END", 5984]], patterns={"d": harbour["patterns"]["d"]}, tracks={"bass": [0] + ["d"] * 375})
    (out / "long.glimt").write_bytes(glimt_piece.song(d))
    # one as long as a piece is
    sizes = ((s, c, r) for s in range(8) for c in range(8) for r in range(20))
    for s, c, r in sizes:
        d = dict(bare, steps=64, sections=[[f"S{i}", i] for i in range(s)], cues=[[i, "X"] for i in range(c)], reeds=[[i, 60] for i in range(r)])
        blob = glimt_piece.song(d)
        if len(blob) == len(glimt_piece.pack(json.loads((ROOT / "glimt/pieces/silver-sky.json").read_text()))):
            (out / "piece-sized.glimt").write_bytes(blob)
            break
    else:
        raise AssertionError("no song of a piece's size")

    # sounds of its own, for each part; the same for a piece; and a song that leaves no room for the player's
    own = {"lead": {"I": {"FEET": "4'", "LP": 90}, "II": {"WAVE": "PULSE"}, "PITCH": 12, "DETUNE": 6, "BRILL": -8}, "seq": {"BRIGHT": 10, "PUNCH": 90},
           "held": {"I": {"NOISE": 9}, "CHORUS": "FLANGE", "GLISS": "ON"}, "strings": {"from": "CS STRING 1", "II": {"ATTACK": 80}, "AIR": 3}}
    (out / "patched.glimt").write_bytes(glimt_piece.song(dict(harbour, bass="WAVE BASS", patches=own)))
    sky = json.loads((ROOT / "glimt/pieces/silver-sky.json").read_text())
    (out / "patched-piece.glimt").write_bytes(glimt_piece.pack(dict(sky, patches={"seq": {"II": {"HP": 30}}, "strings": own["strings"]})))
    room = glimt_piece.SONG_MAX - len(glimt_piece.song(harbour))
    (out / "full.glimt").write_bytes(glimt_piece.song(dict(harbour, drums=harbour.get("drums", []) + [[170 + i % 100, 36, 40] for i in range((room - 1) // 4)])))


def refusals():
    """Nothing that is written in a song may be left out without a word."""
    harbour = json.loads((ROOT / "glimt/pieces/slow-harbour.json").read_text())

    def put(*path, value):
        d = copy.deepcopy(harbour)
        at = d
        for k in path[:-1]:
            at = at[k]
        at[path[-1]] = value
        return d
    wrong = {"a long name": put("name", value="A NAME TOO LONG"), "a long hint": put("cues", value=[[100, "LEAN IN SLOWLY"]]),
             "a long section": put("sections", value=[["OPENINGS!", 0]]), "a mixer part's name": put("mix", "BELL", value=80),
             "a track's name": put("tracks", "drums", value=["back"]), "a shape's name": put("shape", "bass", value=1),
             "a table's name": put("chrods", value=[]), "a level's name": put("levels", "strings", value=1),
             "a loudness over 1": put("bells", value=[[4, [[74, 1.5, .1, 70]]]]), "six keys": put("chords", value=[[4, [40, 45, 50, 55, 60, 65]]]),
             "a sound's name": put("held", value="WAVE BASS"), "a lead's name": put("lead", value="BLADE LED"), "the strings' name": put("strings", value="STRINGS"),
             "a sound's number": put("held", value=200), "true for a sound": put("held", value=True),
             **{f"patches {i}": put("patches", value=p) for i, p in enumerate((
                 {"bass": {}}, {"lead": {"LPF": 3}}, {"lead": {"LP": 3}}, {"lead": {"I": {"BRILL": 3}}}, {"lead": {"I": {"LP": 128}}}, {"lead": {"DETUNE": 64}},
                 {"lead": {"I": {"WAVE": 1}}}, {"lead": {"from": "BRASS 1"}}, {"strings": {"I": {"LP": 4}}}, {"seq": {"BRIGHT": 3}}, {"strings": {"from": "CS STRNG"}}, {"lead": {"BRILL": True}}))}}
    # a held sound that is number 0, which GLIMT reads as none: its patch has to pick it
    first = glimt_piece.song(dict(harbour, held="BLADE BRASS", patches={"held": {"I": {"LP": 33}}}))
    assert first.endswith(bytes([1, 2, 1, 0, 1, 11, 33])), first[-8:]
    missed = []
    for what, d in wrong.items():
        try:
            glimt_piece.song(d)
            missed.append(what)
        except SystemExit:
            pass
        except Exception as e:
            missed.append(f"{what} ({type(e).__name__})")
    assert not missed, "glimt_piece.py took without a word: " + ", ".join(missed)
    assert glimt_piece.song(dict(harbour, comment="to himself")) == glimt_piece.song(harbour)


if __name__ == "__main__":
    make(Path(sys.argv[1]))
    refusals()
