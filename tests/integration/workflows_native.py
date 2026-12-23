#!/usr/bin/env python3
"""STUDIO's workflows (M4-05) on the module itself, natively: tools/render_setups.c runs module/orrery.c with
the panel's events in a script, and ORRERY_DUMP prints what plays and STUDIO's project at given times.

Every scenario is made with the panel's controls only, as work/evidence/workflows.md lists them (and MANUAL.md's
STUDIO section maps them): a bass line entered step by step, a chord pattern, a drum pattern, a pattern copied
and changed, a lead recorded while the band plays and the pass undone and redone, the master filter swept with
FX held, mutes, solo and a launch with SEL held, and a song of three sections arranged, played, launched and
ended. The harness's button numbers: OCT- 0, OCT+ 1, FX 2, SEL 3, ENV 4, LFO 5, EDIT 6, GLO 7, HOME 8, SAVE 9,
ARP 10, SEQ 11, PLAY 12, REC 13; encoders SELECT 0, ALGORITHM 1, KNOB1..4 2..5, PRESETS 6; keys 0..26 (in
STUDIO at octave 3 key k is MIDI note 53 + k).

    python3 tests/integration/workflows_native.py
"""
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).parent))
import backing_native  # noqa: E402

BIN = ROOT / "build" / "listen" / "render_setups"
BLANK = 15                                       # the setups: BLANK, every pattern empty
B = dict(OCT_DOWN=0, OCT_UP=1, FX=2, SEL=3, ENV=4, LFO=5, EDIT=6, GLO=7, HOME=8, SAVE=9, ARP=10, SEQ=11, PLAY=12, REC=13)
E = dict(SELECT=0, ALGO=1, K1=2, K2=3, K3=4, K4=5, PRESETS=6)
check = backing_native.check


class Panel:
    """the player's hands: each action at the time it is given, the next one a little after"""
    def __init__(self, start=100):
        self.t, self.ev = start, []

    def at(self, ms):
        self.t = max(self.t, ms)
        return self

    def wait(self, ms):
        self.t += ms
        return self

    def press(self, name, n=1):
        for _ in range(n):
            self.ev += [f"{self.t}:b{B[name]}", f"{self.t + 30}:b{B[name]}^"]
            self.t += 60
        return self

    def down(self, name):
        self.ev.append(f"{self.t}:b{B[name]}"); self.t += 30
        return self

    def up(self, name):
        self.ev.append(f"{self.t}:b{B[name]}^"); self.t += 30
        return self

    def turn(self, name, clicks):
        self.ev.append(f"{self.t}:e{E[name]}:{clicks}"); self.t += 40
        return self

    def key(self, k, hold=40):
        self.ev += [f"{self.t}:k{k}", f"{self.t + hold}:k{k}^"]
        self.t += hold + 30
        return self

    def chord(self, keys, hold=60):
        for i, k in enumerate(keys): self.ev.append(f"{self.t + 5 * i}:k{k}")
        for i, k in enumerate(keys): self.ev.append(f"{self.t + hold + 5 * i}:k{k}^")
        self.t += hold + 5 * len(keys) + 40
        return self

    def script(self):
        return ",".join(sorted(self.ev, key=lambda e: int(e.split(":")[0])))


def run(panel, seconds, at):
    """the module played for `seconds` with the panel's script: the dumps at those times, and the screen's texts"""
    s = panel.script()
    assert s.count(",") < 1023, "the harness takes 1024 events"
    r = subprocess.run([str(BIN), str(BLANK), str(seconds), "/dev/null", "-1", s, "-vv"], capture_output=True, text=True,
                       env={**os.environ, "ORRERY_DUMP": ",".join(str(ms) for ms in at)})
    if r.returncode: raise SystemExit(f"render_setups failed: {r.stderr[-400:]}")
    dumps = [d.split("END")[0] for d in r.stdout.split("DUMP ")[1:]]
    texts = [(int(ms), s) for ms, s in re.findall(r"^\s*(\d+) text\s+\d+,\s*\d+ (.*)$", r.stderr, re.M)]
    return [parse(d) for d in dumps], texts


def parse(d):
    """a dump: what plays (play), STUDIO's own line (studio), the song, sections and patterns' steps"""
    out = {"sections": [], "patterns": {}, "base": {}, "mix": {}}
    for line in d.splitlines():
        w = line.split()
        if not w: continue
        if w[0] == "play":
            kv = dict(zip(w[1::2], w[2::2]))
            out["play"] = {k: int(v) for k, v in kv.items() if v.isdigit()}
            out["play"]["patterns"] = [int(x) for x in line.split("patterns")[1].split("mutes")[0].split()]
            out["play"]["mutes"] = int(line.split("mutes")[1].split()[0])
            out["play"]["solos"] = int(line.split("solos")[1].split()[0])
        elif w[0] == "studio": out["studio"] = {k: int(v) for k, v in zip(w[1::2], w[2::2])}
        elif w[0] == "song": out["song"], out["loop"] = int(w[1]), int(w[3])
        elif w[0] == "section":
            n = [int(x) for x in re.findall(r"-?\d+", line)]
            out["sections"].append({"pattern": n[1:5], "bars": n[5], "transpose": n[6], "mutes": n[7]})
        elif w[0] == "pattern":
            t, p = int(w[1]), int(w[2].rstrip(":"))
            meta = dict(zip(w[3:13:2], (int(x) for x in w[4:14:2])))
            steps = {}
            for s in line.split("|", 1)[1].split():
                i, rest = s.split(":")
                pay, gate, flags = (int(x) for x in rest.split("/"))
                steps[int(i)] = (pay, gate, flags)
            out["patterns"][t, p] = {**meta, "steps": steps}
        elif w[0] == "base": out["base"][int(w[1].rstrip(":"))] = [int(x) for x in w[2:]]
        elif w[0] == "mix": out["mix"][int(w[1].rstrip(":"))] = [int(x) for x in line.split(":")[1].split("|")[0].split()]
    return out


def shown(texts, what, t0=0, t1=1 << 30):
    return any(what in s for ms, s in texts if t0 <= ms < t1)


def compose(p):
    """stopped: the bass line by step entry, the strings' chords, a drum pattern, the bass's A copied to B"""
    p.at(100).press("HOME").wait(600)                            # a short HOME: STUDIO (on LIVE)
    p.press("SEQ").press("REC")                                  # the bass's steps; REC: step entry
    line = [7, None, 7, None, 10, None, 12, None, 5, None, 5, None, 3, None, 2, None]
    for k in line:
        if k is None: p.press("ARP")                             # a rest
        else: p.key(k)
    p.press("REC")                                               # step entry off
    p.press("SEQ", 2)                                            # the strings (a chord pattern in BLANK)
    p.press("SEL", 4)                                            # NOTE CHORD FLAGS LOCK PATTERN
    p.turn("K1", -4)                                             # four steps (of a bar each)
    p.press("REC")
    for c in ([4, 7, 11], [0, 4, 7], [7, 11, 14], [2, 6, 9]):  # A minor, F, C, G
        p.chord(c)
    p.press("REC")
    p.press("SEQ")                                               # the drums (the PATTERN row kept)
    p.press("SEL", 3)                                            # PATTERN > EDIT > RECORD > NOTE
    for k in (0, 4, 8, 12): p.key(k)                             # the first sound on the beats
    p.turn("K1", 1)
    for k in (4, 12): p.key(k)                                   # the second on two and four
    p.turn("K1", 1)
    for k in range(0, 16, 2): p.key(k)                           # the third on the eighths
    p.press("SEQ", 2)                                            # the box, then the bass again
    p.press("SEL", 4)                                            # NOTE FLAGS LOCK PATTERN EDIT (mono: no CHORD)
    p.press("REC")                                               # COPY
    p.turn("PRESETS", 1).turn("K1", 1).press("REC")              # to B, PASTE
    p.press("SEL", 5)                                            # RECORD NOTE FLAGS LOCK PATTERN
    p.turn("K3", 5)                                              # B up a fourth
    return p


def main():
    backing_native.build()

    # ---- composing, stopped
    p = compose(Panel())
    end = p.t + 300
    (d,), texts = run(p, end // 1000 + 2, [end])
    pat = d["patterns"]
    bass = pat[0, 0]["steps"]
    notes = [bass[i][0] for i in sorted(bass)]
    check(sorted(bass) == list(range(0, 16, 2)) and [n - notes[0] for n in notes] == [0, 0, 3, 5, -2, -2, -4, -5],
          f"a bass line entered step by step, rests between: {notes} on {sorted(bass)}")
    check(shown(texts, "STEP ENTRY: PLAY THE KEYS") and shown(texts, "STEP ENTRY OFF"), "REC: step entry on and off")
    strings = pat[2, 0]
    want = [57 | 1 << 8, 53, 60, 55]                             # A minor, F, C, G (major is quality 0)
    check(strings["mode"] == 1 and strings["length"] == 4 and [strings["steps"][i][0] for i in range(4)] == want,
          f"the strings' four chords entered as chords: {[strings['steps'].get(i) for i in range(4)]}")
    drums = pat[3, 0]["steps"]
    check({i: drums[i][0] for i in drums} == {0: 5, 2: 4, 4: 7, 6: 4, 8: 5, 10: 4, 12: 7, 14: 4},
          f"a drum pattern of three sounds toggled on the keys: {{{', '.join(f'{i}:{drums[i][0]}' for i in sorted(drums))}}}")
    b = pat[0, 1]
    check(b["steps"] == pat[0, 0]["steps"] and b["transpose"] == 5 and pat[0, 0]["transpose"] == 0,
          "the bass's A copied to B (EDIT row: COPY, PRESETS, PASTE), B transposed up a fourth")
    check(shown(texts, "COPIED") and shown(texts, "PASTED"), "the EDIT row says what it did")
    check(d["play"]["running"] == 0 and d["studio"]["page"] == 1, "all of it stopped, on the STEPS page")

    # ---- a lead recorded while the band plays: count-in, one pass, undone, redone
    bpm = d["play"]["bpm"]
    bar = 4 * 60000 // bpm
    p = compose(Panel())
    p.press("SEQ")                                               # the lead (bass > lead)
    p.press("SEL", 2)                                            # PATTERN > EDIT > RECORD
    p.turn("K2", 1)                                              # a count-in of a bar
    p.wait(200)
    go = p.t
    p.press("PLAY").wait(bar // 4)
    p.press("REC")                                               # armed: the count-in from the next bar line
    line_at = go + 2 * bar                                       # (PLAY's block; the next line; the count-in's bar)
    six = bar // 16
    lead = [(0, 7), (4, 9), (8, 11), (12, 12)]                   # C D E F on the beats
    for step, k in lead:
        p.at(line_at + step * six + 6).key(k, hold=six * 3 // 4)
    after = line_at + bar + bar // 2
    p.at(after)
    p.press("SEL", 5)                                            # RECORD > NOTE FLAGS LOCK PATTERN EDIT
    p.turn("K1", 5)                                              # UNDO
    undo_at = p.t
    p.press("REC")
    undone = p.t + 100
    p.wait(300)
    p.press("REC")                                               # undo again: redo
    redone = p.t + 100
    (rec, gone, back), texts = run(p, redone // 1000 + 2, [after - 50, undone, redone])
    got = rec["patterns"][1, 0]["steps"]
    check({i: got[i][0] for i in got} == {0: 60, 4: 62, 8: 64, 12: 65},
          f"the lead recorded in one pass after a bar's count-in, each note on its step: "
          f"{ {i: got[i][0] for i in got} }")
    check(all(45 <= got[i][1] <= 100 for i in got), f"their gates from how long they were held: {[got[i][1] for i in got]}")
    check(shown(texts, "COUNT-IN: PLAY AFTER IT", go, line_at) and shown(texts, "PASS WRITTEN", line_at, after),
          "the count-in and the pass's end are shown")
    check(not gone["patterns"][1, 0]["steps"] and back["patterns"][1, 0]["steps"] == got and shown(texts, "UNDONE", undo_at),
          "the pass undone in one step on the EDIT row, and again: redone")
    check(rec["play"]["running"] == 1, "the band played on through it")

    # ---- performing: the master swept with FX held, MIX, SEL held for mutes, solo, launches
    p = compose(Panel())
    p.press("PLAY").wait(bar)
    swept0 = p.t - 20
    p.down("FX").turn("K1", -12).turn("K2", 6).up("FX")
    swept = p.t + 50
    p.wait(200)
    p.press("FX")                                                # MIX, the bass
    p.turn("K3", 20)                                             # its echo send
    p.press("SEQ")                                               # STEPS again (the bass)
    p.down("SEL")
    p.key(0)                                                     # the bass muted
    p.key(7)                                                     # the strings soloed (keys 5..9)
    p.key(11)                                                    # the bass's B queued (keys 10..25: 4 a track)
    p.up("SEL")
    held = p.t + 50
    p.wait(2 * bar)
    landed = p.t
    p.down("SEL").key(0).key(7).up("SEL")
    freed = p.t + 50
    (d0, d1, d2, d3, d4), texts = run(p, freed // 1000 + 2, [swept0, swept, held, landed, freed])
    m0, m1 = d0["base"][17], d1["base"][17]
    check(m1[1] < m0[1] and m1[2] > m0[2], f"FX held: KNOB1 the master's cutoff down ({m0[1]} -> {m1[1]}), KNOB2 its "
                                          f"resonance up ({m0[2]} -> {m1[2]})")
    check(d1["studio"]["page"] == 1, "and the page stays (FX's own page change is not made)")
    check(d2["mix"][0][2] > d1["mix"][0][2], f"MIX: the bass's echo send up ({d1['mix'][0][2]} -> {d2['mix'][0][2]})")
    check(d2["play"]["mutes"] & 1 and d2["play"]["solos"] & 4, "SEL held: key 1 mutes the bass, key 8 solos the strings")
    check(d2["play"]["patterns"][0] == 0 and d3["play"]["patterns"][0] == 1, "SEL held, key 12: the bass's B from the next bar")
    check(not d4["play"]["mutes"] & 1 and not d4["play"]["solos"] & 4, "and again: the mute and the solo off")
    check(not shown(texts, "STUDIO LIVE", held - 200, freed), "SEL held for the keys does not open LIVE")

    # ---- a song: three sections arranged on SONG, played from the first, a launch, the end
    p = compose(Panel())
    p.press("ARP")                                               # SONG
    p.press("REC")                                               # the first section: A A A A, 4 bars
    p.turn("ALGO", -2)                                           # 2 bars
    p.press("REC")                                               # a copy after it
    p.turn("K1", 1)                                              # the bass's B
    p.press("REC")                                               # a third, a copy of the second
    p.turn("K3", 5)                                              # the strings rest
    p.turn("ALGO", -1)                                           # 1 bar
    p.press("SEL")                                               # MUTES
    p.turn("ALGO", -1)                                           # the song ends (does not loop)
    p.turn("SELECT", -2)                                         # the first section
    arranged = p.t + 50
    p.press("PLAY")                                              # the song from the section edited
    start = p.t
    first, second, third = start + bar, start + 2 * bar + bar // 2, start + 4 * bar + bar // 2
    ended = start + 6 * bar
    p.at(ended + 300)
    p.press("PLAY")                                              # again, and a launch: the third after the first's bar
    again = p.t
    p.at(again + bar // 2).key(2)                                # key 3: the third, from the next bar line
    jumped = again + bar + bar // 2
    (arr, s1, s2, s3, end, jump), texts = run(p, jumped // 1000 + 2, [arranged, first, second, third, ended, jumped])
    secs = arr["sections"]
    check([s["pattern"] for s in secs] == [[0, 0, 0, 0], [1, 0, 0, 0], [1, 0, 255, 0]] and [s["bars"] for s in secs] == [2, 2, 1],
          f"SONG: three sections made on the panel {[(s['pattern'], s['bars']) for s in secs]}")
    check(arr["loop"] == 0, "MUTES row, ALGORITHM: the song ends")
    check(s1["play"]["song"] == 1 and s1["play"]["current"] == 0 and s1["play"]["patterns"][0] == 0,
          "PLAY on SONG: the song from the first section, the bass's A")
    check(s2["play"]["current"] == 1 and s2["play"]["patterns"][0] == 1, "the second section at its bar line: the bass's B")
    check(s3["play"]["current"] == 2 and s3["play"]["next"] == 255, "the third, the last")
    check(end["play"]["running"] == 0 and end["play"]["ends"] >= 1, "at its end the song stops the band")
    check(jump["play"]["current"] == 2, "a key on SONG while it plays: that section from the next bar line")
    check(shown(texts, "SECTION 1 BAR", start) and shown(texts, "NEXT"), "the header shows the section, its bar and the next")

    sys.exit(1 if backing_native.failed else 0)


if __name__ == "__main__":
    main()
