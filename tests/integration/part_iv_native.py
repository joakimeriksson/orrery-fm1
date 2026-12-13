#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The opening of Oxygène IV set up from BLANK on the panel (tools/part_iv.py's steps, the film's), played natively
on the module itself (tools/render_setups.c, as tests/integration/backing_native.py), then checked against the score:

  - the screens the steps end on: the chords' patterns, the bass's twelve steps, the rhythms, the order
  - the form: two bars of the wind alone, six of bass and drums without the strings, then everything
  - the bass's notes, a bar of each chord in each section: every attack on its triplet is the score's note

    python3 tests/integration/part_iv_native.py"""
import array, math, os, re, subprocess, sys, tempfile, wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools")); sys.path.insert(0, str(ROOT / "tests" / "integration"))
import part_iv  # noqa: E402
from backing_native import BIN, build, check  # noqa: E402
import backing_native  # noqa: E402

T0 = 400
SCORE = {"Cm": [36, 34, 36, 31, 34, 31], "Gm": [38, 36, 38, 38, 36, 34], "F": [41, 39, 36, 41, 39, 36]}
ATTACKS = [0, 3, 5, 8, 9, 11]                    # triplets a new note starts on (step 2 repeats step 0's)
FORM = ["-", "-"] + ["Cm"] * 6 + ["Cm", "Cm", "Cm", "Cm", "Gm", "Gm", "F", "F"] * 2


def render(part, seconds, script):
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "a.wav"
        r = subprocess.run([str(BIN), "15", str(seconds), str(out), str(part), script] + (["-vv"] if part == -1 else []),
                           capture_output=True, text=True)
        if r.returncode: raise SystemExit(f"render_setups failed: {r.stderr[-400:]}")
        w = wave.open(str(out))
        pcm = array.array("h", w.readframes(w.getnframes()))
    return [(pcm[i] + pcm[i + 1]) / 2 for i in range(0, len(pcm), 2)], w.getframerate(), r.stderr


def level(x, sr, a, b):
    seg = x[int(a * sr):int(b * sr)]
    return 20 * math.log10(math.sqrt(sum(v * v for v in seg) / max(1, len(seg))) + 1)


def note(x, sr, t):
    """the note at t: the candidate whose first four harmonics together are strongest (Goertzel, a product)"""
    seg = x[int((t + 0.02) * sr):int((t + 0.12) * sr)]
    n = len(seg); win = [0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1)) for i in range(n)]
    seg = [v * w for v, w in zip(seg, win)]
    def power(f):
        k = 2 * math.cos(2 * math.pi * f / sr); s1 = s2 = 0.0
        for v in seg: s1, s2 = v + k * s1 - s2, s1
        return s1 * s1 + s2 * s2 - k * s1 * s2
    best, at = -1e99, 0
    for m in range(26, 54):
        f = 440 * 2 ** ((m - 69) / 12)
        s = sum(math.log(power(f * h) + 1) for h in range(1, 5))
        if s > best: best, at = s, m
    return at


def main():
    build()
    ev, lines, end = part_iv.schedule(T0, pace=part_iv.FILM_PACE)
    play = end + 300
    script = part_iv.native(ev) + f",{play}:b12,{play + 160}:b12^"
    bar = part_iv.BAR_MS / 1000; go = play / 1000; T = bar / 12
    secs = int(go + 25 * bar) + 1
    print(f"{len(part_iv.STEPS)} steps from BLANK, {len(ev)} events, PLAY at {go:.1f} s")

    # ---- the screens
    _, _, log = render(-1, secs, script)
    shown = []
    for line in log.splitlines():
        p = line.split(None, 3)
        if len(p) == 4 and p[1] == "text": shown.append((int(p[0]), line.split(" text ", 1)[1]))
    def screen_at(ms): return " | ".join(s for t, s in shown if t <= ms)
    full = screen_at(play)
    check(all(f" {e}" in full for e in ("I1", "M3", "L16")), "the order is I1 M3 L16")
    check("SLOW ROCK   LEVER B" in full, "the rhythm: SLOW ROCK on lever B")
    check("TAMB ON" in full and "QUIJ ON" in full, "tambourine and quijada enabled")
    check("ALGO PATTERN: TRIPLETS" in full and "PHASER L 0 BOX 2" in full,
          "the FX box plays TRIPLETS with phaser 2")
    check("100/100  SWELL LEAD" in full, "SWELL LEAD selected for the playable saws")
    knobs = {}
    for line in log.splitlines():
        match = re.match(r"\s*(\d+)\s+text\s+(\d+),\s*(\d+)\s+(.*)", line)
        if not match:
            continue
        ms, x, y = map(int, match.groups()[:3])
        value = match[4]
        if ms > play:
            break
        if y == 78:
            knobs[x] = value
    check(knobs.get(4) == "0" and knobs.get(63) == "16" and knobs.get(122) == "0",
          "the lead has its default cutoff, resonance 16 and glide off")
    check("126" in full, "the tempo 126")
    check("BASS C" in full and "BASS B" in full, "the bass's patterns A, B and C written")

    # ---- the form: each part's level in the INTRO (bars 1-2), MAIN (3-8) and LIFT (9-16)
    parts = {}
    for name, part in (("bass", 0), ("strings", 2), ("drums", 3), ("box", 4)):
        parts[name] = render(part, secs, script)[:2]
    def lv(name, b0, b1):
        x, sr = parts[name]
        return level(x, sr, go + b0 * bar + 0.05, go + b1 * bar - 0.05)
    print("  levels dB   INTRO  MAIN  LIFT")
    for name in parts: print(f"  {name:9s} {lv(name, 0, 2):6.1f} {lv(name, 2, 8):5.1f} {lv(name, 8, 16):5.1f}")
    check(lv("box", 0, 2) > 45, "INTRO: the wind")
    check(lv("bass", 0, 2) < 20 and lv("drums", 0, 2) < 20, "INTRO: no bass and no drums")
    check(lv("bass", 2.2, 8) > 50 and lv("drums", 2.2, 8) > 50, "MAIN: bass and drums")
    check(lv("strings", 2.5, 8) < lv("strings", 9, 16) - 25, "MAIN: no strings until bar 9")
    check(lv("strings", 9, 16) > 55, "LIFT: the strings")

    # Leave the wind fader at zero to measure the pulse alone.
    air_start, air_end, _ = next(line for line in lines if line[2].startswith("FX to PARTS"))
    no_wind = [(ms, event) for ms, event in ev
               if not (air_start <= ms / 1000 < air_end and event.startswith(f"e{part_iv.KNOB1}:"))]
    pulse_script = part_iv.native(no_wind) + f",{play}:b12,{play + 160}:b12^"
    pulse, pulse_sr, _ = render(4, secs, pulse_script)
    check(level(pulse, pulse_sr, go + .05, go + 2 * bar - .025) < 20,
          "the upper triplets are silent during INTRO")
    for bar_index in (2, 12, 14):
        at = go + bar_index * bar
        onsets = [at + k * T for k in range(12)]
        check(all(level(pulse, pulse_sr, t + .005, t + .023)
                  > level(pulse, pulse_sr, t - .022, t - .004) + 5 for t in onsets),
              f"bar {bar_index + 1}: all 12 upper triplets produce audible attacks")
    check(level(pulse, pulse_sr, go + 2 * bar - .05, go + 2 * bar - .005) < 20 and
          level(pulse, pulse_sr, go + 2 * bar + .005, go + 2 * bar + .06) > 40,
          "the first upper triplet lands with the bass entrance")

    # ---- the bass against the score: a bar of each chord in each section (bars 3, 9, 13, 15, 17, 21, 23)
    x, sr = parts["bass"]
    good = total = 0
    for b in (2, 8, 12, 14, 16, 20, 22):
        want = SCORE[FORM[b]]
        got = [note(x, sr, go + b * bar + k * T) for k in ATTACKS]
        ok = [g % 12 == w % 12 for g, w in zip(got, want)]
        good += sum(ok); total += len(ok)
        if not all(ok): print(f"  bar {b + 1} {FORM[b]}: wanted {want}, heard {got}")
    check(good == total, f"the bass: {good} of {total} attacks the score's note (the pitch class)")
    sys.exit(1 if backing_native.failed else 0)


if __name__ == "__main__":
    main()
