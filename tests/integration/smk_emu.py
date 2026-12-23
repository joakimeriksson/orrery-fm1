#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""M4-07: STUDIO on an SMK-37, in fm1-emu, on fm1-dock's SMK-37 package.

    python3 tests/integration/smk_emu.py [--harbor ../fm1-harbor-proc] [--fwsc PATH]

Builds nothing. Build the SMK-37 package with ORRERY alone first (the SMK-37's module area does not take CS-1 too):

    cd DOCK && HB_MOUNT=$HOME/work/orrery-fm1 ./build.sh --board smk37 --only --modules $HOME/work/orrery-fm1/module

DOCK is an fm1-dock checkout: fm1-harbor-proc works, a Dock with pad lights (HB_LED_PAD: fm1-dock main) also lets
the pad-light check run (it is skipped, and says so, on a Dock without them). The emulator is an SMK-37 only when it
boots a package (--fwsc), so the package is what is run. Each case picks ORRERY from the Dock's list (PATCH, K2,
SCALE), opens PULSE (FX, K4) and plays it (SEQ PLAY), then opens STUDIO with a short PATCH. Checks:
  studio   the module says STUDIO opened (log), no refusal
  mutes    pads 1..5 (the bottom row) mute the five tracks: the band goes quiet; pad 6 brings everyone back (a held
           chord at its next step)
  faders   the four faders down: the strings, bass, drums and box silent (the lead plays nothing)
  steps    on STEPS (SEQ) a pad writes a step: the screen differs from a run without the pad; with pad lights, the
           top row's first pad changes colour with step 9
  load     no overruns and the worst block under 70 % in every case
Writes audio.wav, log.txt and panel.png per case under build/integration/smk-*."""
import argparse
import math
import shutil
import struct
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SR = 44100
# ORRERY from the list (a click is lost to the list's opening: K2 to the top, then two down), PULSE (FX: MIX,
# K4 one up: two clicks, the first is lost), the band playing (SEQ PLAY), STUDIO (a short PATCH: it opens on LIVE)
START = ["900:patch", "1000:patch^", "1400:e1:-40", "2300:e1:2", "2600:scale", "2700:scale^",
         "3000:fx", "3050:fx^", "3200:e3:2", "3500:seqplay", "3550:seqplay^", "4500:patch", "4600:patch^"]


def pad(index, at, hold=100):
    """the pad's analog input (0..7 the top row left to right, 8..15 the bottom row): hit and let go"""
    return [f"{at}:a{index}:700", f"{at + hold}:a{index}:0"]


def run(harbor, fwsc, keys, ms, out):
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    r = subprocess.run([sys.executable, str(harbor / "tools" / "dock.py"), "emu", "--fwsc", str(fwsc), "--ms", str(ms),
                        "--keys", ",".join(keys), "--out", str(out)], capture_output=True, text=True, cwd=harbor)
    if r.returncode:
        raise SystemExit(f"{fwsc.name}: {r.stderr or r.stdout}")
    w = wave.open(str(out / "audio.wav"))
    d = w.readframes(w.getnframes())
    s = struct.unpack(f"<{len(d) // 2}h", d)
    log = (out / "log.txt").read_text()
    tail = log.split("---")[-1]
    worst = float(tail.split("worst ")[1].split("(")[1].split(" %")[0])
    overruns = int(tail.split(" overruns")[0].split(",")[-1])
    return s[0::2], log, worst, overruns


def rms(x, a, b):
    seg = x[int(a * SR):int(b * SR)]
    return math.sqrt(sum(v * v for v in seg) / max(1, len(seg)))


def panel(out):
    from PIL import Image
    p = out / "panel.png"
    return Image.open(p).convert("RGB") if p.exists() else Image.open(out / "panel.ppm").convert("RGB")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--harbor", type=Path, default=ROOT.parent / "fm1-harbor-proc", help="where dock.py emu is run")
    ap.add_argument("--fwsc", type=Path, help="the SMK-37 package (default HARBOR/build/fm1-dock-smk37.fwsc)")
    a = ap.parse_args()
    fwsc = (a.fwsc or a.harbor / "build" / "fm1-dock-smk37.fwsc").resolve()
    if not fwsc.exists():
        raise SystemExit(f"no {fwsc}: build the SMK-37 package with ORRERY first (see --help)")
    base = ROOT / "build" / "integration"
    failures = []

    def check(case, ok, why):
        print(f"  {'ok  ' if ok else 'FAIL'} {case}: {why}")
        if not ok:
            failures.append(case)

    def load(case, worst, overruns):
        check(f"{case} load", overruns == 0 and worst < 70.0, f"{overruns} overruns, worst block {worst} % (budget 70 %)")

    # mutes and faders: STUDIO on LIVE while PULSE plays; pads 1..5 from 5.6 s, 300 ms apart (the Dock reads a pad by
    # its force: hits closer than that are not all told apart), pad 6 at 8.0 s; the faders up a little (a fader
    # sends only when it moves) and down at 14.4 s
    keys = START[:]
    for i, t in enumerate(range(5600, 7100, 300)):
        keys += pad(8 + i, t)
    keys += pad(13, 8000)
    keys += [f"14000:a{16 + f}:300" for f in range(4)] + [f"14400:a{16 + f}:0" for f in range(4)]
    out = base / "smk-studio"
    left, log, worst, overruns = run(a.harbor, fwsc, keys, 16500, out)
    check("studio", "orrery: STUDIO open" in log and "studio:" not in log,
          "PATCH opened STUDIO" if "orrery: STUDIO open" in log else f"not opened: {log[-400:]}")
    # (the audio runs about 0.5 s ahead of the script's times; a muted track's notes stop, and a held chord sounds
    # again at its next step: PULSE's strings two bars after pad 6, so "back" is measured from 12 s)
    playing, muted, back, down = rms(left, 4.6, 5.4), rms(left, 6.7, 7.3), rms(left, 12.0, 13.4), rms(left, 15.0, 16.2)
    check("mutes", playing > 500 and muted < playing / 8 and back > playing / 2,
          f"RMS playing {playing:.0f}, pads 1..5 {muted:.0f}, pad 6 {back:.0f}")
    check("faders", down < back / 8, f"RMS with the four faders down {down:.0f} (before {back:.0f})")
    load("studio", worst, overruns)

    # steps: STEPS (SEQ: the bass's A) and the top row's first pad (step 9), then SEQ PLAY to stop it (the SMK-37's
    # screen waits while the band plays); against the same run without the pad
    shots = {}
    for name, extra in (("smk-steps-0", []), ("smk-steps", pad(0, 5500))):
        keys = START + ["5000:seq", "5050:seq^"] + extra + ["6500:seqplay", "6550:seqplay^"]
        out = base / name
        _, log, worst, overruns = run(a.harbor, fwsc, keys, 7500, out)
        load(name, worst, overruns)
        shots[name] = panel(out)
    lcd = (262, 40, 742, 520)
    changed = shots["smk-steps-0"].crop(lcd).tobytes() != shots["smk-steps"].crop(lcd).tobytes()
    check("steps", changed, "a pad on STEPS changed the steps on the screen" if changed else "the screen is the same")
    top_left = (822, 306)                            # the top row's first pad (pad 9: step 9), its lit strip
    before, after = shots["smk-steps-0"].getpixel(top_left), shots["smk-steps"].getpixel(top_left)
    lit = [px[2] - px[0] > 20 for px in (before, after)]   # (fm1-emu draws a lit pad's strip in its colour)
    if not any(lit):
        print(f"  skip pad lights: the top row is dark in both runs (a Dock without HB_LED_PAD, or step 9 a rest "
              f"before and after): {before} {after}")
    else:
        check("pad lights", lit[0] != lit[1], f"the first top-row pad {before} -> {after} as step 9 changed")
    if failures:
        print(f"FAILED: {', '.join(failures)}")
        return 1
    print("all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
