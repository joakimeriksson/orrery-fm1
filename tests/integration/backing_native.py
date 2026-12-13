#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The backings, the sections and what is kept, checked on the module itself played natively (tools/render_setups.c:
no Docker, no emulator, no numpy):

    python3 tests/integration/backing_native.py

  1  every backing (setups 6..10 and 15) plays by itself: sound within two seconds of PLAY, no clipping
  2  a section lands on the bar line: bass and drums stop with INTRO and come back with MAIN on the line's 10 ms
  3  the key, asked for while it plays, is the screen's and the record's from the next bar on
  4  STOP leaves a held lead key sounding; ARP (all notes off) ends it
  5  what is kept: the macros in the settings record and back; a bank of fewer setups read
     with its edits, the setups after it the factory's; a bank of the twenty-six setups' time (another magic) not used; a record of another layout refused; a record that
     says BACKING on a setup that is none put right
  6  the bass line (SEQ twice on a backing): written with the keys and ARP, named on the chord that plays, kept in the
     record and by SAVE in the sequences' bank, back after a restart; a record or bank from before it could be
     written gets the factory's line; steps that are none are rests. Written while it plays: the bass leaves and
     comes back on its step, the drums go on, nothing hangs
  8  the rhythm machine's five parts switched out and back on the DRUMS page, kept in the record
  7  an SMK-37 (the host says so): the module tells it its first key's note; < and > and the top row's pads ask for
     sections, two pads move the key; KNOB BANK is the PLAY page and back; FADER BANK puts the PLAY page's knobs on
     the faders; the pitch wheel bends the lead; the outer keys write the bass line's steps (on an FM-1 they play)
"""
import array, os, struct, subprocess, sys, tempfile, wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BIN = ROOT / "build" / "listen" / "render_setups"
SET, SEQ = 152, 88                       # sizeof set_t, seq_t (orrery.c's static asserts)
TEMPO, CHORD, SCENE, SETUP = 24, 42, 58, 65   # offsets in set_t (checked below against a saved record)
failed = 0


def check(ok, what):
    global failed
    print(("  ok    " if ok else "  FAIL  ") + what)
    failed += not ok


def build():
    import platform
    cc = ["arch", "-arm64", "cc"] if sys.platform == "darwin" and platform.machine() != "arm64" else ["cc"]
    harbor = Path(os.environ.get("HARBOR", ROOT.parent / "fm1-harbor-proc"))
    # (tools/listen.py's list: read from it, so there is one)
    listen = (ROOT / "tools" / "listen.py").read_text()
    names = listen.split('SOURCES = """', 1)[1].split('"""', 1)[0].split()
    src = [ROOT / "tools" / "render_setups.c"] + [ROOT / n for n in names]
    BIN.parent.mkdir(parents=True, exist_ok=True)
    cmd = cc + ["-std=gnu11", "-O2", "-DMD_SINGLE_CORE", "-w", "-I", str(ROOT), "-I", str(ROOT / "engines"), "-I",
                str(harbor / "firmware" / "dock")] + [str(s) for s in src] + ["-lm", "-o", str(BIN)]
    if subprocess.run(cmd, cwd=ROOT).returncode:
        raise SystemExit("render_setups did not build")


def play(setup, seconds, part=-1, script="", env=None, verbose=False):
    """-> (the 10 ms windows' RMS, the screen's text lines [(ms, x, y, text)], stdout)"""
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "a.wav"
        cmd = [str(BIN), str(setup), str(seconds), str(out), str(part)] + ([script] if script else []) + (["-vv"] if verbose else [])
        r = subprocess.run(cmd, capture_output=True, text=True, env={**os.environ, **(env or {})})
        if r.returncode:
            raise SystemExit(f"render_setups failed: {r.stderr[-400:]}")
        w = wave.open(str(out))
        pcm = array.array("h", w.readframes(w.getnframes()))
    rms = []
    for i in range(0, len(pcm) - 881, 882):                      # 441 frames, both channels
        chunk = pcm[i:i + 882]
        rms.append((sum(v * v for v in chunk) / 882.0) ** 0.5)
    text = []
    for line in r.stderr.splitlines():
        parts = line.split(None, 3)
        if len(parts) >= 3 and parts[1] == "text":
            rest = line.split("text", 1)[1]
            xy, _, s = rest.strip().partition(" ")
            if "," not in xy:
                continue
            x, y = xy.split(",")
            if not y.strip():                                    # "4, 78 TEXT": the y is the next word
                y, _, s = s.strip().partition(" ")
            text.append((int(parts[0]), int(x), int(y), s.strip()))
    return rms, text, r.stdout


def sounding(rms, floor, gap=40):
    """the stretches (ms) where the level is over the floor, pauses shorter than gap windows joined"""
    runs, start, quiet = [], None, 0
    for i, v in enumerate(rms):
        if v > floor:
            if start is None:
                start = i
            quiet = 0
        elif start is not None:
            quiet += 1
            if quiet > gap:
                runs.append((start * 10, (i - quiet + 1) * 10))
                start, quiet = None, 0
    if start is not None:
        runs.append((start * 10, len(rms) * 10))
    return runs


def last_text(text, x, y, before=10 ** 9):
    hits = [s for ms, tx, ty, s in text if tx == x and ty == y and ms <= before]
    return hits[-1] if hits else ""


def boxes(text, before=10 ** 9):
    """the sixteen step boxes of the STEPS page as they last were"""
    return [last_text(text, 6 + 29 * (k % 8), 134 + 20 * (k // 8), before) for k in range(16)]


def bass_line():
    SEQ_KEY, ARP_KEY, SAVE = "b11", "b10", "b9"
    ON, GATE = SET + 84, SET + 64                                # seq_t.on, seq_t.song[0]
    factory = "A1 E2 G2 E2 A1 E2 A2 E2 A1 E2 G2 E2 C2 E2 G2 E2".split()
    print("the bass line (setup 6, stopped: its notes named on A MIN9)")
    to_page = f"400:{SEQ_KEY},450:{SEQ_KEY}"                     # (a setup's banner covers the page for its first two seconds)
    _, text, _ = play(5, 3, -1, to_page, verbose=True)
    check(last_text(text, 4, 24) == "BASS A" and boxes(text) == factory and last_text(text, 4, 174) == "STEP 1: ROOT OF A MIN9",
          f"SEQ twice: the factory's line {' '.join(boxes(text))}")
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        rec, bank, seqs = d / "rec", d / "bank", d / "seqs"
        out = {"ORRERY_RECORD_OUT": str(rec), "ORRERY_BANK_OUT": str(bank), "ORRERY_SEQS_OUT": str(seqs)}
        # the keys: the first A (the root), B (no tone of the chord), the E over it, ARP (a rest), the A an octave up;
        # then back to step 2: MARK three clicks (tied and accented); the gate up two clicks; SAVE
        write = (to_page + ",600:k4,650:k4^,700:k6,750:k6^,800:k11,850:k11^," + f"900:{ARP_KEY},1000:k16,1050:k16^,"
                 "1200:e0:-4,1300:e3:3,1500:e4:2," + f"1800:{SAVE}")
        _, text, _ = play(5, 5, -1, write, out, verbose=True)
        mine = "A1 B1 E2 - A2 E2 A2 E2 A1 E2 G2 E2 C2 E2 G2 E2".split()
        check(boxes(text) == mine and last_text(text, 4, 174) == "STEP 2: +2 OVER A MIN9" and last_text(text, 122, 78) == "65" and last_text(text, 63, 78) == "BOTH",
              f"written: {' '.join(boxes(text))}; step 2 is two semitones over the root; the gate 65")
        b, sq = rec.read_bytes(), seqs.read_bytes()
        line = list(b[SET:SET + 16])
        check(line[:5] == [1, 0x80 | 0x40 | 10, 3, 0, 5] and b[ON] == 2 and b[GATE] == 65 and not any(b[SET + 16:SET + 64]),
              f"the record: root, +2 tied and accented, fifth, a rest, the octave {[hex(v) for v in line[:5]]}, marked an arrangement, gate {b[GATE]}")
        at = 4 + 5 * SEQ
        check(sq[at:at + 16] == b[SET:SET + 16] and sq[at + 84] == 2 and sq[4 + 6 * SEQ + 84] == 2 and
              list(sq[4 + 6 * SEQ:4 + 6 * SEQ + 4]) == [1, 0, 0, 3] and sq[4 + 84] == 0,
              "SAVE: the line in the sequences' bank, the other backings' the factory's, a BAND setup's sequences as they were")
        _, text, _ = play(0, 2, -1, "", {"ORRERY_RECORD": str(rec)}, verbose=True)
        check(last_text(text, 4, 24) == "BASS A" and boxes(text) == mine and last_text(text, 122, 78) == "65",
              "after a restart: the record's line, on its page")
        _, text, _ = play(5, 3, -1, to_page, {"ORRERY_BANK": str(bank), "ORRERY_SEQS": str(seqs)}, verbose=True)
        check(boxes(text) == mine, "with the banks alone (another unit's record gone): the line SAVE kept")
        _, text, _ = play(6, 3, -1, to_page, {"ORRERY_BANK": str(bank), "ORRERY_SEQS": str(seqs)}, verbose=True)
        check(boxes(text)[:4] == ["D2", "-", "-", "A2"], f"and setup 7's is its own {boxes(text)[:4]}")
        # a record from before the line could be written: sequences all zero (or a song switched on)
        for name, on in (("zero", 0), ("song on", 1)):
            old = bytearray(b)
            old[SET:SET + 85] = bytes(85)
            old[ON] = on
            (d / "old").write_bytes(old)
            _, text, _ = play(0, 2, -1, "", {"ORRERY_RECORD": str(d / "old")}, verbose=True)
            check(boxes(text) == factory and last_text(text, 122, 78) == "55", f"a record from before ({name}): the factory's line and gate")
        wild = bytearray(b)
        wild[SET + 2], wild[SET + 3], wild[SET + 4], wild[GATE], wild[SET + 20] = 6, 0x20, 0x47, 250, 99   # (0x20: DOWN with no note)
        (d / "wild").write_bytes(wild)
        _, text, _ = play(0, 2, -1, "", {"ORRERY_RECORD": str(d / "wild"), "ORRERY_RECORD_OUT": str(d / "back")}, verbose=True)
        check(boxes(text)[:5] == ["A1", "B1", "-", "-", "-"] and last_text(text, 122, 78) == "55",
              f"steps that are none in a record are rests, a gate out of range the factory's {boxes(text)[:5]}")
        # the keyboard an octave down gives the same notes: the first key of the root is the root; a key left of it is
        # under the root
        _, text, _ = play(5, 3, -1, to_page + ",500:b0,600:k4,650:k4^,700:k16,750:k16^,800:k0,850:k0^", verbose=True)
        check(boxes(text)[:3] == ["A1", "A2", "F1"], f"OCT- changes nothing: the first A, the A over it, the F left of it under it {boxes(text)[:3]}")
        # NOTE by the knob: a semitone a click, a tone of the chord by its name, under the root a rest
        _, text, _ = play(5, 3, -1, to_page + ",600:e2:3,2000:e0:0", verbose=True)
        a = last_text(text, 4, 174)
        _, text, _ = play(5, 3, -1, to_page + ",600:e2:-1,2000:e0:0", verbose=True)
        check(a == "STEP 1: 3RD OF A MIN9" and last_text(text, 4, 174) == "STEP 1: REST", f"KNOB1 three up from the root: {a}; one down: a rest")

    # stopped, a key is heard as the line will play it: on the bass, not the lead
    held = to_page + ",2200:k4,2700:k4^"
    bass, _, _ = play(5, 4, 0, held)
    lead, _, _ = play(5, 4, 1, held)
    check(max(bass[225:265]) > 500 and max(bass[:215]) < 10 and max(lead) < 10,
          f"stopped, a key sounds its note on the bass ({max(bass[225:265]):.0f}), the lead stays silent ({max(lead):.0f})")

    print("written while it plays (120 BPM: PLAY at 500 ms, a bar 2000 ms, the first chord two bars)")
    rests = ",".join(f"{3000 + 20 * k}:{ARP_KEY}" for k in range(16))
    script = f"600:{SEQ_KEY},650:{SEQ_KEY}," + rests + ",5000:e0:4,5100:k11,5150:k11^"   # all rests in bar 2; the E on step 5 in bar 3
    rms, text, _ = play(5, 12, 0, script, verbose=True)
    runs = sounding(rms, 40, gap=30)
    # step 5 is the bar's second quarter: 500 ms on from a bar line (bars at 500, 2500, 4500, 6500 ...)
    ok = len(runs) >= 2 and runs[0][0] <= 520 and 3000 <= runs[0][1] <= 3700 and runs[1][0] in range(6990, 7011)
    check(ok, f"the bass: {runs[:3]} (out when its steps went, back on step 5 of the next bar at 7000)")
    check(boxes(text, 2900)[0] == "A1" and boxes(text, 4900)[0] == "-" and boxes(text, 6000)[4] == "E2",
          f"the page: the chord that plays names the notes (the E written in F MAJ7's bars: {boxes(text, 6000)[4]})")
    rms, _, _ = play(5, 12, 3, script)
    runs = sounding(rms, 40, gap=60)
    check(len(runs) == 1 and runs[0][0] <= 520 and runs[0][1] >= 11900, f"the drums: one stretch through the writing {runs}")
    rms, _, _ = play(5, 9, 0, f"600:{SEQ_KEY},650:{SEQ_KEY}," + rests)
    # (the 2600 leaves 4 or 5 of 32767 standing once it has played, after STOP too: a held note is 2900)
    check(max(rms[450:]) < 10, f"with every step a rest the bass is silent from 4.5 s on (loudest 10 ms {max(rms[450:]):.1f} of a note's 2900): nothing hangs")


def smk37():
    SMK = {"ORRERY_BOARD": "smk37"}
    print("an SMK-37")
    r = subprocess.run([str(BIN), "0", "2", os.devnull, "-1", "400:b0,900:b1,1000:b1", "-vv"], capture_output=True, text=True, env={**os.environ, **SMK})
    bases = [int(l.split()[2]) for l in r.stderr.splitlines() if " key_base " in l]
    check(bases == [65, 53, 65, 77], f"the first key's note told at the start and with each octave: {bases}")
    r = subprocess.run([str(BIN), "0", "1", os.devnull, "-1", "", "-vv"], capture_output=True, text=True)
    lamps = {int(l.split()[2]) for l in r.stderr.splitlines() if len(l.split()) == 4 and l.split()[1] == "led"}
    check(" key_base " not in r.stderr and lamps and max(lamps) < 128,
          "an FM-1's host is asked nothing of it, and no lamp of the SMK's buttons is sent")
    # > on the LEAD page in bar 2 (setup 6: bars at 500, 2500, 4500): LIFT from the line; the INTRO pad in bar 3
    script = "600:b6,3000:b17,5000:m992C64,5050:m892C00"
    rms, text, _ = play(5, 9, 0, script, SMK, verbose=True)
    runs = sounding(rms, 40)
    check(last_text(text, 124, 24, 3500) == "> LIFT" and last_text(text, 124, 24, 4800) == "LIFT" and
          last_text(text, 124, 24, 6000) == "> INTRO" and last_text(text, 124, 24, 7000) == "INTRO",
          "> asks for LIFT, the pad for INTRO: the header says what waits, then what plays")
    check(len(runs) == 1 and 6300 <= runs[0][1] <= 6900, f"the bass leaves on INTRO's line at 6500: {runs}")
    # the key pads, KNOB BANK and FADER BANK
    _, text, _ = play(5, 6, -1, "600:b14,1000:m993064,1100:m993064,1200:m993164,3600:b15,3700:mB0467F,3800:mB04700,3900:mB04840", SMK, verbose=True)
    r2 = last_text(text, 4, 158, 2400)
    check(last_text(text, 4, 24) == "PLAY" and r2 == "KEY A MIN > G# MIN" and last_text(text, 4, 158, 3500) == "KEY G# MIN",
          f"KNOB BANK opens PLAY; two pads down and one up: {r2}, then {last_text(text, 4, 158, 3500)}")
    check(last_text(text, 4, 78) == "+50" and last_text(text, 63, 78) == "0" and last_text(text, 122, 78) == "0",
          f"FADER BANK: the faders are INTENSITY, MOVEMENT, BRIGHTNESS ({last_text(text, 4, 78)}, {last_text(text, 63, 78)}, {last_text(text, 122, 78)})")
    _, text, _ = play(5, 4, -1, "600:b14,800:b14,3000:mB04700,3500:b4", SMK, verbose=True)
    check(last_text(text, 4, 24, 3400) == "LEAD" and last_text(text, 181, 78) == "0",
          "KNOB BANK again goes back; with FADER BANK off the second fader is the bass's level")
    # the pitch wheel: the lead alone, a key held; the same run without the wheel is the same up to it
    held = "600:b7,1500:k12"
    plain, _, _ = play(5, 5, 1, held, SMK)
    bent, _, _ = play(5, 5, 1, held + ",3000:mE07F7F", SMK)
    same = max(abs(a - b) for a, b in zip(plain[:295], bent[:295]))
    moved = max(abs(a - b) for a, b in zip(plain[305:400], bent[305:400]))
    check(same == 0 and moved > 100, f"the pitch wheel changes the held lead note from the moment it moves (before {same:.0f}, after {moved:.0f})")
    # the outer keys on the bass line's page: the C under the first key (the third of A MIN9), the G# over the last
    to_page = "400:b11,450:b11"
    _, text, _ = play(5, 3, -1, to_page + ",600:m903C64,650:m803C00,700:m905C64,750:m805C00", SMK, verbose=True)
    check(boxes(text)[:3] == ["C1", "G#3", "G2"], f"an SMK-37's outer keys write steps (the one under the root under it): {boxes(text)[:3]}")
    bass, _, _ = play(5, 6, 0, to_page + ",2200:m903C64,2700:m803C00", SMK)
    check(max(bass[225:265]) > 500 and max(bass[500:]) < 10, f"and are heard on the bass while held ({max(bass[225:265]):.0f}; {max(bass[500:]):.0f} two seconds after)")
    _, text, _ = play(5, 3, -1, to_page + ",600:m903C64,650:m803C00", verbose=True)
    lead, _, _ = play(5, 3, 1, to_page + ",2200:m903C64,2700:m803C00")
    check(boxes(text)[0] == "A1" and max(lead[225:265]) > 100, "on an FM-1 the same MIDI note writes nothing and plays the lead")


def studio():
    SEQ_KEY, ARP_KEY, SAVE, REC, PLAY, OCT_DN, OCT_UP, SEL = "b11", "b10", "b9", "b13", "b12", "b0", "b1", "b3"
    factory = "A1 E2 G2 E2 A1 E2 A2 E2 A1 E2 G2 E2 C2 E2 G2 E2".split()
    to_steps = f"400:{SEQ_KEY},450:{SEQ_KEY}"
    to_sections = to_steps + f",480:{SEQ_KEY}"
    print("two bass patterns, their length, copy and undo (setup 6, stopped)")
    _, text, _ = play(5, 3, -1, to_steps + ",600:e1:1,2200:e0:0", verbose=True)
    check(last_text(text, 4, 24) == "BASS B" and boxes(text) == ["-"] * 16, "ALGORITHM: pattern B, empty")
    _, text, _ = play(5, 3, -1, to_steps + f",600:e1:1,700:{OCT_UP},800:e5:-2,900:e0:9,2200:e0:0", verbose=True)   # (16, 12, 8)
    check(boxes(text) == factory and last_text(text, 181, 78) == "8" and last_text(text, 4, 174).startswith("STEP 2:"),
          f"OCT+ copies A into it; STEPS 8: the cursor goes round the eight ({last_text(text, 4, 174)})")
    _, text, _ = play(5, 5, -1, to_steps + f",600:k6,650:k6^,700:k6,750:k6^,3000:{OCT_DN},4200:e0:0", verbose=True)
    was = boxes(text, 2900)[:2]
    check(was == ["B1", "B1"] and boxes(text)[:2] == ["A1", "E2"], f"OCT-: the two notes just written ({was}) are taken back {boxes(text)[:2]}")
    _, text, _ = play(5, 6, -1, to_steps + f",600:k6,650:k6^,3000:{OCT_DN},4000:{OCT_DN},5200:e0:0", verbose=True)
    check(boxes(text)[0] == "B1", "OCT- again: forward")

    print("sections of one's own (setup 6 playing: bars at 500, 2500, 4500 ...)")
    # SECTIONS, the cursor on MAIN, its BASS key (the second white key): MAIN without the bass, at once
    script = f"600:{SEQ_KEY},650:{SEQ_KEY},700:{SEQ_KEY},3000:e0:1,3100:k2,3150:k2^"
    rms, text, _ = play(5, 8, 0, script, verbose=True)
    runs = sounding(rms, 40)
    check(last_text(text, 4, 24) == "SECTIONS" and len(runs) == 1 and 3100 <= runs[0][1] <= 3700, f"MAIN's bass taken out while it plays: the bass {runs}")
    rms, _, _ = play(5, 8, 3, script)
    check(len(sounding(rms, 40, gap=60)) == 1 and sounding(rms, 40, gap=60)[0][1] >= 7900, "the drums go on")
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        rec = d / "rec"
        # a chord a bar; pattern B: a root; LIFT plays B (the fifth white key) with ENERGY two clicks up; the order
        # switched on from LIFT (its first entry), then INTRO and LIFT again
        make = (f"400:{SEQ_KEY},420:e1:-1,450:{SEQ_KEY},500:e1:1,600:k4,650:k4^,"
                f"700:{SEQ_KEY},800:e0:2,900:k7,950:k7^,1000:e2:2,1100:e1:1,1200:e3:1,1300:e4:1,1400:e3:1,1500:e4:3")
        _, text, _ = play(5, 5, -1, make, {"ORRERY_RECORD_OUT": str(rec)}, verbose=True)
        order = [last_text(text, 6 + 29 * k, 185) for k in range(8)]
        b = rec.read_bytes()
        arr = b[SET:SET + 88]
        check(order[:4] == ["L1", "I1", "L1", "-"], f"the order on the page: {order[:4]}")
        check(arr[16] == 1 and arr[64 + 2] & 3 == 1 and arr[64 + 3] & 0x80 and arr[64 + 8] & 0x90 == 0x90 and arr[64 + 9] == 35,
              f"the record: pattern B, a bar a chord, the order on, LIFT the player's own with pattern B and energy +35 ({arr[64:80].hex()})")
        (d / "r2").write_bytes(b)
    # the order plays: INTRO (no bass) for four bars, then MAIN ... : INTRO once, MAIN once, round; a chord a bar
    make = (f"400:{SEQ_KEY},420:e1:-1,450:{SEQ_KEY},470:{SEQ_KEY},500:e1:1,600:e3:1,700:e4:2,2000:{PLAY}")
    rms, text, _ = play(5, 32, 0, make, verbose=True)
    runs = sounding(rms, 40, gap=60)
    order = [last_text(text, 6 + 29 * k, 185) for k in range(3)]
    ok = len(runs) == 2 and abs(runs[0][0] - 10000) <= 10 and 17900 <= runs[0][1] <= 18900 and abs(runs[1][0] - 26000) <= 10
    check(order == ["I1", "M1", "-"] and ok, f"the order {order}: INTRO's four bars without the bass, MAIN's four with it, round: the bass {runs}")
    # a section asked for by hand holds the order until the next PLAY
    rms, text, _ = play(5, 22, 0, make + f",3000:{SEQ_KEY},3050:b7,3100:b7,4000:e0:-1", verbose=True)
    runs = sounding(rms, 40, gap=60)
    check(len(runs) == 0 or runs[0][0] > 21000 or not runs, f"INTRO asked by hand on the PLAY page: the order waits, no bass {runs}")

    print("a chord from the keys held (the CHORDS page, REC)")
    chord = lambda text, k: (last_text(text, 4 + 29 * k, 134), last_text(text, 4 + 29 * k, 150))
    _, text, _ = play(5, 3, -1, f"400:{SEQ_KEY},500:{REC},600:k7,650:k11,700:k14,800:k7^,810:k11^,820:k14^,2200:e0:0", verbose=True)
    check(chord(text, 0) == ("C", "MAJ"), f"C E G held: {chord(text, 0)}")
    _, text, _ = play(5, 3, -1, f"400:{SEQ_KEY},500:{REC},600:k11,650:k14,700:k19,800:k11^,810:k14^,820:k19^,900:e0:1,"
                                "1000:k4,1010:k7,1020:k11,1030:k14,1100:k4^,1110:k7^,1120:k11^,1130:k14^,2200:e0:0", verbose=True)
    check(chord(text, 0) == ("C", "MAJ") and chord(text, 1) == ("A", "MIN7"), f"E G C is C MAJ still; A C E G: {chord(text, 1)}")
    _, text, _ = play(5, 3, -1, f"400:{SEQ_KEY},500:{REC},600:k2,650:k9,700:k19,800:k2^,810:k9^,820:k19^,900:e0:1,1000:k2,1100:k2^,2200:e0:0", verbose=True)
    check(chord(text, 0) == ("G", "SUS4") and chord(text, 1) == ("G", "MAJ7"), f"G D C: {chord(text, 0)}; one key is the root, the kind stays: {chord(text, 1)}")
    _, text, _ = play(5, 3, -1, f"400:{SEQ_KEY},500:e1:-1,2200:e0:0", verbose=True)
    check(last_text(text, 4, 200) == "SELECT CHORD  ALGO BARS: 1", "ALGORITHM on CHORDS: a bar a chord")

    print("not saved yet")
    with tempfile.TemporaryDirectory() as d:
        bank, seqs = Path(d) / "bank", Path(d) / "seqs"
        _, text, _ = play(5, 6, -1, f"400:b4,2500:e2:1,4000:{SAVE},5000:e0:0", {"ORRERY_BANK_OUT": str(bank), "ORRERY_SEQS_OUT": str(seqs)}, verbose=True)
        check(last_text(text, 124, 24, 2400) == "PRESETS: SETUP" and last_text(text, 124, 24, 3900) == "NOT SAVED YET" and last_text(text, 124, 24) == "PRESETS: SETUP",
              "the header says NOT SAVED YET from a change until SAVE")
        _, text, _ = play(5, 4, -1, "400:b4,2500:e2:1,3000:e6:1,3900:e0:0", verbose=True)
        check(last_text(text, 4, 2) == "7 OPEN WATER" and last_text(text, 124, 24) == "NOT SAVED YET", "and on another setup while the first's change is not kept")

    print("the macros, the swing, the blank setup")
    mean = lambda r: sum(r[300:780]) / 480
    quiet, _, _ = play(5, 8, 3, "600:b7,1000:e2:-10")
    loud, _, _ = play(5, 8, 3, "600:b7,1000:e2:10")
    # (this bass's filter is opened by its envelope at each note: the cutoff is heard in its level more than its edge)
    dark, _, _ = play(5, 8, 0, "600:b7,1000:e4:-10")
    open_, _, _ = play(5, 8, 0, "600:b7,1000:e4:10")
    knob_lo, _, _ = play(5, 8, 0, "600:b4,1000:e2:-8")
    knob_hi, _, _ = play(5, 8, 0, "600:b4,1000:e2:8")
    same_way = (mean(open_) - mean(dark)) * (mean(knob_hi) - mean(knob_lo)) > 0
    check(mean(loud) > 2 * mean(quiet) and abs(mean(open_) - mean(dark)) > 0.03 * mean(dark) and same_way,
          f"INTENSITY moves the drums ({mean(quiet):.0f} to {mean(loud):.0f}); BRIGHTNESS moves the bass as its CUTOFF knob does "
          f"({mean(dark):.0f} to {mean(open_):.0f}; the knob {mean(knob_lo):.0f} to {mean(knob_hi):.0f})")
    # swing 66: the bass's second sixteenth of each pair comes later (a pair 250 ms: the second at 165, not 125)
    straight, _, _ = play(5, 6, 0, "600:b4")
    swung, text, _ = play(5, 6, 0, "400:b4,450:e3:16,1000:b12", verbose=True)
    check(last_text(text, 63, 78) == "66" and max(abs(a - b) for a, b in zip(straight[60:300], swung[110:350])) > 200,
          f"SWING on the BASS page of a backing: {last_text(text, 63, 78)}, and the line is not where it was")
    rms, text, out = play(15, 4, -1, "", verbose=True)
    check(last_text(text, 4, 2) == "16 BLANK" and max(rms) < 10 and "clipped 0" in out, f"setup 16 BLANK plays nothing yet (loudest {max(rms):.0f})")
    # written from nothing: a chord by the keys (REC, A C E), a bass root, PLAY
    rms, text, _ = play(15, 8, -1, "400:b11,500:b13,600:k4,620:k7,640:k11,700:k4^,710:k7^,720:k11^,800:b13,900:b11,1000:k4,1050:k4^,2500:b12", verbose=True)
    check(max(rms[300:]) > 300 and boxes(text)[0] == "A1", f"BLANK with a chord held in and a bass note: it plays (loudest {max(rms[300:]):.0f})")

    print("played in (REC on the bass's page; bars at 2500, 4500: a sixteenth 125 ms)")
    script = f"600:{SEQ_KEY},650:{SEQ_KEY},700:{REC},3120:k6,3170:k6^,3760:k6,3800:k6^"
    _, text, _ = play(5, 6, -1, script, verbose=True)
    got = boxes(text, 4400)
    check(got[5] == "B1" and got[10] == "B1" and got[4] == "A1" and last_text(text, 4, 190) == "REC: PLAY IT IN",
          f"two keys played while it runs land on the steps the bar was at (6 and 11): {got[4:11]}")


def drum_parts():
    print("the rhythm machine's parts (DRUMS: the black keys C# D# F# G# A#; setup 6, Slow Rock and Rock 2)")
    page = "400:b5"
    whole, text, _ = play(5, 8, 3, page + ",1500:b12", verbose=True)
    parts = lambda t: [last_text(t, 5 + 46 * k, 116) for k in range(5)]
    check(parts(text) == ["BASS", "SNARE", "HATS", "LOW", "HIGH"], f"the page names the five parts {parts(text)}")
    with tempfile.TemporaryDirectory() as d:
        rec = Path(d) / "rec"
        # the snares, the hats and the high percussion out: the bass drum is what is left of these two rhythms
        less, _, _ = play(5, 8, 3, page + ",600:k10,650:k10^,700:k13,750:k13^,800:k17,850:k17^,1500:b12", {"ORRERY_RECORD_OUT": str(rec)})
        e = lambda r: sum(v * v for v in r[200:])
        xmask = rec.read_bytes()[29]                                 # set_t.rh_xmask
        check(0.05 * e(whole) < e(less) < 0.7 * e(whole) and xmask >> 3 == 2 | 4 | 16 and xmask & 7 == 0,
              f"three parts out: the drums' energy {e(less) / e(whole):.2f} of the whole rhythm's, kept in the record ({xmask:#x}), no extra switched on")
        play(2, 5, -1, "400:b5,600:e4:1", {"ORRERY_RECORD_OUT": str(rec)})
        own = rec.read_bytes()[29]
        check(own >> 3 == 16 and rec.read_bytes()[65] == 2, f"setup 3 starts with the high percussion out ({own:#x})")
        again, _, _ = play(5, 8, 3, page + ",600:k10,650:k10^,700:k13,750:k13^,800:k17,850:k17^,900:k10,950:k10^,1000:k13,1050:k13^,1100:k17,1150:k17^,1500:b12")
        check(abs(e(again) - e(whole)) < 0.02 * e(whole), "the same keys again: the whole rhythm back")
    none, _, _ = play(5, 8, 3, page + ",600:k8,650:k8^,700:k10,750:k10^,800:k13,850:k13^,860:k15,870:k15^,900:k17,950:k17^,1500:b12")
    check(max(none[200:]) < 10, f"all five out: no drums (loudest 10 ms {max(none[200:]):.0f})")


def main():
    build()
    print("the backings play by themselves")
    for setup, name in ((5, "HIGH CLOUDS"), (6, "OPEN WATER"), (7, "EVENING HORIZON"), (8, "NIGHT TRANSIT"), (9, "BLUE ATMOSPHERE"), (14, "WIDE SKY")):
        rms, text, out = play(setup, 8, verbose=True)
        loud = max(rms)
        first = next((i * 10 for i, v in enumerate(rms) if v > 200), None)
        head = last_text(text, 4, 2)
        check(head == f"{setup + 1} {name}" and first is not None and first < 2500 and "clipped 0" in out,
              f"{setup + 1} {name}: sound from {first} ms, loudest 10 ms {loud:.0f}, not clipped")

    print("a section lands on the bar line (setup 6, 120 BPM: PLAY at 500 ms, a bar 2000 ms)")
    script = "600:b7,3000:e0:-1,7000:e0:1"                       # the PLAY page; INTRO asked in bar 2, MAIN in bar 4
    for part, name in ((0, "bass"), (3, "drums")):
        rms, _, _ = play(5, 14, part, script)
        runs = sounding(rms, 40)
        # (Slow Rock's last triplet is where the machine plays it, 3.67 beats in: its ring ends a little after 4900)
        ok = len(runs) == 2 and runs[0][0] <= 520 and 4300 <= runs[0][1] <= 4950 and 8490 <= runs[1][0] <= 8510
        check(ok, f"{name}: sounding {runs} (out from the line at 4500, back on the one at 8500)")
    rms, text, _ = play(5, 14, 2, script, verbose=True)
    runs = sounding(rms, 40)
    check(len(runs) == 1 and runs[0][1] >= 13900, f"strings: one stretch through both changes {runs}")
    check(last_text(text, 4, 136, 3500) == "MAIN > INTRO" and last_text(text, 4, 136, 5000) == "INTRO" and
          last_text(text, 4, 136, 7500) == "INTRO > MAIN" and last_text(text, 4, 136, 9000) == "MAIN",
          "the page shows what waits, then what plays")

    print("the key")
    with tempfile.TemporaryDirectory() as d:
        rec = Path(d) / "rec"
        _, text, _ = play(5, 9, -1, "600:b7,3000:e1:2", {"ORRERY_RECORD_OUT": str(rec)}, verbose=True)
        check(last_text(text, 4, 158, 2900) == "KEY A MIN" and last_text(text, 4, 158, 3500) == "KEY A MIN > B MIN" and
              last_text(text, 4, 158, 5000) == "KEY B MIN", "asked in bar 2, the key from bar 3: A MIN, A MIN > B MIN, B MIN")
        b = rec.read_bytes()
        chords = b[CHORD:CHORD + 16]                             # set_t.chord: eight of root, kind
        check(len(b) == SET + SEQ and b[SETUP] == 5 and b[SCENE] == 2 and struct.unpack_from("<H", b, TEMPO)[0] == 120,
              "the record: 240 bytes, setup 6, BACKING, 120 BPM (the offsets this check reads)")
        check(list(chords[0:8:2]) == [11, 7, 4, 6], f"its four chords a tone up: roots {list(chords[0:8:2])} (B G E F#)")

    print("STOP and the lead")
    rms, _, _ = play(5, 12, 1, "600:b7,2000:k12,4000:b12,7000:b10")   # the lead alone: a key held, STOP at 4 s, ARP at 7 s
    mean = lambda a, b: sum(rms[a // 10:b // 10]) / ((b - a) // 10)
    before, after, gone = mean(2500, 3900), mean(4500, 6900), mean(11000, 12000)
    check(max(rms[150:195]) < 5 and after > 0.7 * before and gone < 0.05 * after,
          f"a held key sounds on through STOP ({before:.0f} before, {after:.0f} after) to ARP's all notes off ({gone:.0f} four seconds on, its echo gone)")

    print("what is kept")
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        rec, bank, seqs = d / "rec", d / "bank", d / "seqs"
        env_out = {"ORRERY_RECORD_OUT": str(rec), "ORRERY_BANK_OUT": str(bank), "ORRERY_SEQS_OUT": str(seqs)}
        # INTENSITY five clicks up, SPACE three down, then SAVE
        _, text, _ = play(7, 6, -1, "600:b7,1000:e2:5,1200:e5:-3,2000:b9", env_out, verbose=True)
        b, bk, sq = rec.read_bytes(), bank.read_bytes(), seqs.read_bytes()
        macro = struct.unpack_from("<bbb", b, SET + 85)
        check(macro == (25, -15, 0) and last_text(text, 4, 78) == "+25" and last_text(text, 181, 78) == "-15",
              f"the macros in the record: INTENSITY, SPACE, BRIGHTNESS {macro}")
        check(len(bk) == 4 + 16 * SET and len(sq) == 4 + 16 * SEQ and struct.unpack_from("<bbb", sq, 4 + 7 * SEQ + 85) == (25, -15, 0),
              f"SAVE: sixteen setups ({len(bk)} bytes) and their sequences ({len(sq)}), setup 8's macros in them")
        # (the record was saved on the PLAY page: it comes back on it)
        _, text, _ = play(0, 3, -1, "", {"ORRERY_RECORD": str(rec), "ORRERY_BANK": str(bank), "ORRERY_SEQS": str(seqs)}, verbose=True)
        check(last_text(text, 4, 2) == "8 EVENING HORIZON" and last_text(text, 4, 78) == "+25" and last_text(text, 181, 78) == "-15",
              "after a restart: the same setup, the macros where they were")
        # a bank of fewer setups (ten), with an edit: PULSE at 97 BPM
        old = bytearray(bk[:4 + 10 * SET])
        struct.pack_into("<H", old, 4 + 1 * SET + TEMPO, 97)
        (d / "old").write_bytes(old)
        (d / "oldseq").write_bytes(sq[:4 + 10 * SEQ])
        env = {"ORRERY_BANK": str(d / "old"), "ORRERY_SEQS": str(d / "oldseq")}
        _, text, _ = play(1, 2, -1, "", env, verbose=True)
        check(last_text(text, 150, 2).startswith("97 "), f"a bank of ten setups is read: PULSE at its saved tempo ({last_text(text, 150, 2)})")
        _, text, _ = play(14, 2, -1, "", env, verbose=True)
        check(last_text(text, 4, 2) == "15 WIDE SKY" and last_text(text, 150, 2).startswith("68 "),
              "and the setups after it are the factory's")
        # a bank from when there were twenty-six setups has another magic ("RRB1"): a setup's number meant another setup
        was = bytearray(old)
        was[0:4] = b"RRB1"
        (d / "was").write_bytes(was)
        _, text, _ = play(1, 2, -1, "", {"ORRERY_BANK": str(d / "was")}, verbose=True)
        check(bytes(bk[0:4]) == b"RRB2" and last_text(text, 150, 2).startswith("120 "),
              f"a bank of the twenty-six setups' time is not used: PULSE at the factory's tempo ({last_text(text, 150, 2)})")
        # a record of the 240 bytes before the macros had a place: the three bytes zero
        plain = bytearray(b)
        plain[SET + 85:SET + 88] = b"\0\0\0"
        (d / "plain").write_bytes(plain)
        _, text, _ = play(0, 2, -1, "", {"ORRERY_RECORD": str(d / "plain")}, verbose=True)
        check(last_text(text, 4, 78) == "0" and last_text(text, 181, 78) == "0", "a record with those bytes zero: the macros at the setup's own")
        # out of range, another layout, a scene the setup cannot be
        wild = bytearray(b)
        wild[SET + 85:SET + 88] = bytes((200, 90, 128))
        (d / "wild").write_bytes(wild)
        _, text, _ = play(0, 2, -1, "", {"ORRERY_RECORD": str(d / "wild")}, verbose=True)
        check(last_text(text, 4, 78) == "0" and last_text(text, 122, 78) == "0" and last_text(text, 181, 78) == "0",
              "macros out of range in a record: put back to 0")
        bad = bytearray(b)
        bad[0] ^= 0xFF
        (d / "bad").write_bytes(bad)
        _, text, _ = play(0, 2, -1, "", {"ORRERY_RECORD": str(d / "bad")}, verbose=True)
        check(last_text(text, 4, 2) == "1 DRIFT", "a record with another magic is not used: the first setup")
        wrong = bytearray(b)
        wrong[SETUP] = 1                                         # PULSE, a BAND setup, with BACKING in its scene byte
        (d / "wrong").write_bytes(wrong)
        _, text, out = play(0, 3, -1, "", {"ORRERY_RECORD": str(d / "wrong")}, verbose=True)
        check(last_text(text, 4, 2) == "2 PULSE" and "clipped 0" in out, "BACKING on a setup that has no bass line: the setup's own scene, and it plays")
        short = d / "short"
        short.write_bytes(bk[:4 + 3 * SET + 7])                  # a bank cut in the middle of a setup
        _, text, _ = play(1, 2, -1, "", {"ORRERY_BANK": str(short)}, verbose=True)
        check(last_text(text, 150, 2).startswith("120 "), "a bank cut short is not used: the factory's")
    bass_line()
    smk37()
    studio()
    drum_parts()
    print("FAILED" if failed else "all passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
