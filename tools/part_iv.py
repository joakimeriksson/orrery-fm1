# SPDX-License-Identifier: GPL-3.0-only
"""The opening of Jean-Michel Jarre's Oxygène (Part IV) (1976) set up on ORRERY from scene 16, BLANK, on the panel
alone: the steps, each with the line that says it. One list for the film (tools/tutorial_video.py --film oxygene-iv)
and for the check that plays it natively (tests/integration/part_iv_native.py), so what the film shows is what is
measured. The lead is not written in: the player plays it.

What is set, from a published score of the piece (12/8, C minor) and a published outline of its form:

  - 126 dotted quarters a minute: ORRERY's quarter is the 12/8 bar's beat, so a bar of twelve eighth triplets
  - the chords, two bars each: C minor, C minor, G minor over D, F
  - the bass a figure a chord, twelve eighth triplets a bar, long notes held over the next triplet:
        Cm   C C Bb C~ G Bb G   (Bb and G under the C)      Gm/D   D D C D~ D C Bb      F   F F Eb C~ F Eb C
  - Mini Pops Slow Rock (lever B): triplet hats, light tambourine and quijada, with its cowbell muted
  - a dark wind, then a quiet pulse in eighth triplets that enters with the bass and follows the chords
  - the form: two bars of air (INTRO), six of bass and drums on C minor (MAIN), then the chords go round
    with the phased strings (LIFT): sections that hold the first chord, and an order of chords' lengths

The tune, for the player (the lead's keys after OCT-: F3 is key 0), each note's length in eighth triplets, over the
LIFT's eight bars: C minor twice, G minor, F twice.

TUNE = (C5, 5) (G4, 1) (Eb4, 2) (G4, 3) (C4, 13), the same again, (Bb4, 5) (A4, 1) (G4, 2) (A4, 3) (D4, 13),
       (A4, 2) (G4, 1) (F4, 2) (C4, 7) twice

A step: (line, actions). An action:
    ("press", button)                 ("turn", encoder, clicks)
    ("turn", encoder, clicks, modifier)    hold a button while turning
    ("chord", [keys])                 the keys held together, then let go
    ("note", key, held)               a key written on the bass's page, ARP pressed `held` times while it is down
    ("both", key1, key2)              key1 held, key2 pressed with it, both let go (two rhythms at once)
Keys count from the left, F is 0 (the panel's 27: F to G)."""

OCT_DOWN, OCT_UP, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = range(14)
SELECT, ALGORITHM, KNOB1, KNOB2, KNOB3, KNOB4, PRESETS = range(7)
F, Fs, G, Gs, A, As, B, C, Cs, D, Ds, E = range(12)
Bb, Eb = As, Ds

TEMPO = 126
BAR_MS = 4 * 60000 / TEMPO                       # a 12/8 bar: four beats of 476 ms
FILM_PACE, FILM_GAP, FILM_READ_MS = 0.7, 180, 3350

# the chords' keys (any octave reads the same) and the bass's figures, each step a triplet
CHORDS = [("C minor", [C, Eb, G + 12]), ("C minor", [C, Eb, G + 12]), ("G minor", [G, Bb, D]), ("F", [F, A, C])]
LINES = {
    # on C minor, its C the first C key from the left (k7): the B flat and the G to its left are under it
    "A": [(C, 1), (C, 0), (Bb, 1), (C, 2), (G, 0), (Bb, 1), (G, 0)],
    # on G minor, its G the first G (k2): D a fifth over it, C a fourth, B flat its third
    "B": [(D, 1), (D, 0), (C, 1), (D, 2), (D, 0), (C, 1), (Bb, 0)],
    # on F, its F the first key (k0): the F an octave over it, E flat, C its fifth
    "C": [(F + 12, 1), (F + 12, 0), (Eb, 1), (C, 2), (F + 12, 0), (Eb, 1), (C, 0)],
}

CM = [(19, 5), (14, 1), (10, 2), (14, 3), (7, 13)]
GM = [(17, 5), (16, 1), (14, 2), (16, 3), (9, 13)]
FM = [(16, 2), (14, 1), (12, 2), (7, 7)]
TUNE = CM + CM + GM + FM + FM                    # (key, eighth triplets): 96, the eight bars

STEPS = [
    ("The chords: SEQ, then REC. Hold C, E flat and G: C minor",
     [("press", SEQ), ("press", REC), ("chord", CHORDS[0][1])]),
    ("SELECT one click: C minor again", [("turn", SELECT, 1), ("chord", CHORDS[1][1])]),
    ("SELECT: G minor (the bass will sit on its D)", [("turn", SELECT, 1), ("chord", CHORDS[2][1])]),
    ("SELECT: F. REC again: the four are in, two bars each", [("turn", SELECT, 1), ("chord", CHORDS[3][1]), ("press", REC)]),
    ("KNOB3: the strings an octave up", [("turn", KNOB3, 1)]),
    ("KNOB4 is the bass pattern this chord plays. F plays C", [("turn", KNOB4, 2)]),
    ("SELECT back to G minor: it plays B", [("turn", SELECT, -1), ("turn", KNOB4, 1)]),
    ("SEQ again: the bass. KNOB4 to 12: a bar of eighth triplets, 12/8",
     [("press", SEQ), ("turn", KNOB4, -1)]),
    ("C, C, B flat, C, G, B flat, G. A key held and ARP: held on. Left of the C is under it",
     [("note", k, h) for k, h in LINES["A"]]),
    ("KNOB3: the notes' length", [("turn", KNOB3, 5)]),
    ("ALGORITHM to pattern B, 12 steps. On G minor: D, D, C, D, D, C, B flat",
     [("turn", ALGORITHM, 1), ("turn", KNOB4, -1)] + [("note", k, h) for k, h in LINES["B"]]),
    ("Pattern C, on F: F, F, E flat, C, F, E flat, C",
     [("turn", ALGORITHM, 1), ("turn", KNOB4, -1)] + [("note", k, h) for k, h in LINES["C"]]),
    ("LFO: OCT+ for lever B, then D for SLOW ROCK. Turn HIGH off to mute its cowbell",
     [("press", LFO), ("press", OCT_UP), ("chord", [D]), ("chord", [Bb + 12])]),
    ("F sharp adds tambourine, B flat adds quijada. BALANCE 60, EXTRAS 30, tempo 126",
     [("chord", [Fs, Bb]), ("turn", KNOB3, 2), ("turn", KNOB4, -3),
      ("turn", KNOB1, 13), ("turn", KNOB2, 6)]),
    ("ENV: the bass's sound. ALGORITHM to TWIN SAWS, KNOB1 its filter a little open",
     [("press", ENV), ("turn", ALGORITHM, 2), ("turn", KNOB1, 6)]),
    ("EDIT: the strings. KNOB4 the phaser well up, KNOB1 to 91 for a slower attack",
     [("press", EDIT), ("turn", KNOB4, 9), ("turn", KNOB1, 8)]),
    ("FX to MIX. Turn KNOB1 to 55 so the strings sit under the lead",
     [("press", FX), ("turn", KNOB1, -4)]),
    ("FX to PARTS. Set WIND 20, COLOUR 35 and FX BOX 40",
     [("press", FX), ("turn", KNOB1, 4), ("turn", KNOB2, -2), ("turn", KNOB3, 8)]),
    ("Hold FX and turn KNOB4 to set the FX BOX phaser to 2",
     [("turn", KNOB4, 2, FX)]),
    ("FX to FX SEQ. Select TRIPLETS for the octave-accented pulse that enters with the bass",
     [("press", FX), ("turn", ALGORITHM, 20)]),
    ("SEQ three times to SECTIONS. In INTRO take the strings out and set HOLD",
     [("press", SEQ), ("press", SEQ), ("press", SEQ), ("chord", [F]), ("chord", [D])]),
    ("MAIN: the strings out, HOLD: bass and drums on C minor",
     [("turn", SELECT, 1), ("chord", [F]), ("chord", [D])]),
    ("LIFT: the chords go round. Leave the drums as set and turn ENERGY to 0",
     [("turn", SELECT, 1), ("chord", [E]), ("turn", KNOB1, -5)]),
    ("The order: INTRO one chord's length, MAIN three, then LIFT. ALGORITHM: ORDER ON",
     [("turn", KNOB3, 1), ("turn", KNOB2, 1), ("turn", KNOB3, 2), ("turn", KNOB4, 2),
      ("turn", KNOB2, 1), ("turn", KNOB3, 3), ("turn", KNOB4, 15), ("turn", ALGORITHM, 1)]),
    ("GLO. Turn ALGORITHM one click left from SOFT LEAD to SWELL LEAD",
     [("press", GLO), ("turn", ALGORITHM, -1)]),
    ("OCT- puts the keys where the tune is. SAVE keeps the scene",
     [("press", OCT_DOWN), ("press", SAVE)]),
]


def schedule(at, pace=1.0, gap=0, read_ms=0):
    """-> (events [(ms, what)], lines [(start s, end s, line)], the ms after the last step). what: "N" a button or key
    down (the emulator's numbers: keys are 14 + k), "N^" up, "eN:c" an encoder. pace stretches the actions; each step
    lasts at least read_ms (the time to read its line), then gap."""
    ev, lines = [], []
    def btn(ms, n, hold=160): ev.extend(((ms, f"{n}"), (ms + hold, f"{n}^")))
    for line, actions in STEPS:
        start = at
        for act in actions:
            kind = act[0]
            if kind == "press":
                btn(at, act[1]); at += int(500 * pace)
            elif kind == "turn":
                every = int((130 if abs(act[2]) > 4 else 260) * pace)
                modifier = act[3] if len(act) == 4 else None
                if modifier is not None:
                    ev.append((at, f"{modifier}"))
                    at += 100
                for n in range(abs(act[2])): ev.append((at + n * every, f"e{act[1]}:{1 if act[2] > 0 else -1}"))
                at += abs(act[2]) * every
                if modifier is not None:
                    ev.append((at, f"{modifier}^"))
                at += int(300 * pace)
            elif kind == "chord":
                for n, k in enumerate(act[1]): ev.append((at + 40 * n, f"{14 + k}"))
                hold = int(700 * pace)
                for n, k in enumerate(act[1]): ev.append((at + hold + 20 * n, f"{14 + k}^"))
                at += hold + int(300 * pace)
            elif kind == "note":
                ev.append((at, f"{14 + act[1]}"))
                t = at + int(160 * pace)
                for _ in range(act[2]): btn(t, ARP, 80); t += int(200 * pace)
                ev.append((t, f"{14 + act[1]}^"))
                at = t + int(220 * pace)
            elif kind == "both":
                ev.extend(((at, f"{14 + act[1]}"), (at + int(500 * pace), f"{14 + act[2]}"),
                           (at + int(800 * pace), f"{14 + act[2]}^"), (at + int(1000 * pace), f"{14 + act[1]}^")))
                at += int(1300 * pace)
        at = max(at, start + read_ms)
        lines.append((start / 1000, at / 1000, line))
        at += gap
    return ev, lines, at


def native(ev):
    """the emulator's script as tools/render_setups.c takes it: bN a button, kN a key, eN:c an encoder"""
    out = []
    for ms, what in ev:
        if what.startswith("e"): out.append(f"{ms}:{what}")
        else:
            up, n = what.endswith("^"), int(what.rstrip("^"))
            out.append(f"{ms}:{'k' + str(n - 14) if n >= 14 else 'b' + str(n)}{'^' if up else ''}")
    return ",".join(out)


def export_scene(renderer, destination):
    """Capture the setup from the panel recipe and wrap it as one ORS1 scene."""
    import os
    import struct
    import subprocess
    import tempfile
    from pathlib import Path

    events, _, end = schedule(400, pace=FILM_PACE)
    with tempfile.TemporaryDirectory() as directory:
        record = Path(directory) / "record"
        audio = Path(directory) / "setup.wav"
        subprocess.run(
            [str(renderer.resolve()), "15", str(end // 1000 + 1), str(audio), "-1", native(events)],
            env={**os.environ, "ORRERY_RECORD_OUT": str(record)},
            check=True,
        )
        payload = record.read_bytes()
    if len(payload) != 240 or payload[:4] != b"RR02":
        raise ValueError("the renderer did not save a 240-byte RR02 scene")
    checksum = 2166136261
    for byte in payload:
        checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(b"ORS1" + struct.pack("<I", checksum) + payload)
    print(destination)


if __name__ == "__main__":
    import argparse
    from pathlib import Path

    parser = argparse.ArgumentParser(description="Export the Part IV setup as an ORRERY scene.")
    parser.add_argument("--renderer", type=Path, default=Path(__file__).resolve().parents[1] / "build/listen/render_setups")
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    export_scene(args.renderer, args.destination)
