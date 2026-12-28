#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""GLIMT in fm1-emu, played from its own panel: touch key by key, the automatic curve, poly after-touch over MIDI, the
ribbon, the glide.

    uv run --with numpy tests/integration/glimt_emu.py --dock CHECKOUT [--image build/fm1-dock_xip.bin]

Builds nothing: CHECKOUT is an fm1-dock whose image has GLIMT as its first module (./build.sh --no-package --only
--modules .../glimt, HB_MOUNT as in CLAUDE.md). The runs are independent and go four at a time. A pressure in fm1-emu
is its model of the key's pill, not a finger on a real one."""
import argparse
import subprocess
import sys
import wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
PICK = "700:8,750:8^,900:e6:1,1100:8,1150:8^,"
# the detents of a turn come one after another, so a page is left only when its turns are done
DRY = "1150:mC000,1200:2,1230:2^,1260:e2:-9,1260:e4:-31,"      # the ROOM page: no echo, no hall
PLAIN = "1800:5,1830:5^,1860:e3:-17,2150:7,2160:7^,2170:e2:-9,2170:e3:-10,2170:e4:-10,2900:3,2910:3^,2920:e2:-16,2920:e3:-13,2920:e4:-18,"               # the TOUCH page: no vibrato (it would smear what is measured)
AUTO = "2100:5,2130:5^,"                      # LFO again on its page: the automatic after-touch on
MS = 5400
# note keys are 14 + k; k 7 is C4, 14 G4 (both sense); k 22 is D#5, on the row that does not
RUNS = {
    "rest": "2400:21@90,2420:28@90",
    "lean": "2400:21@90,2420:28@90,3000:28~127",
    "top": AUTO + "2400:21@90,2420:36",
    "top_off": "2400:21@90,2420:36",             # as it comes: no automatic after-touch
    "midi_rest": "2400:m903C5A,2410:m90435A,2450:mA03C00,2460:mA04300",
    "midi_lean": "2400:m903C5A,2410:m90435A,2450:mA03C00,2460:mA04300,3000:mA0437F",
    "midi_curve": AUTO + "2400:m903C5A",
    "midi_plain": "2400:m903C5A",
    "ribbon": "2400:21@90,3400:e0:8",
}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dock", type=Path, required=True)
    ap.add_argument("--image", default="build/fm1-dock_xip.bin")
    ap.add_argument("--out", type=Path, default=ROOT / "build/integration/glimt")
    a = ap.parse_args()

    def run(name):
        out = a.out.resolve() / name
        r = subprocess.run([sys.executable, "tools/dock.py", "emu", "--bin", a.image, "--ms", str(MS), "--out", str(out),
                            "--keys", PICK + DRY + PLAIN + RUNS[name]], cwd=a.dock, capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(f"{name}: {r.stdout}{r.stderr}")
        w = wave.open(str(out / "audio.wav"))
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2)[:, 0].astype(float)
        return x, w.getframerate(), (out / "log.txt").read_text()

    with ThreadPoolExecutor(4) as ex:
        got = dict(zip(RUNS, ex.map(run, RUNS)))

    def level(name, note, t0, t1):
        """the first two partials of a note (the third of C4 is G4's second), dB; times on the emulator's clock (the sound begins a little into it)"""
        x, sr, _ = got[name]
        lead = MS / 1000 - len(x) / sr
        seg = x[int((t0 - lead) * sr):int((t1 - lead) * sr)]
        f = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 1 << 18)) * 4 / len(seg)
        hz = np.fft.rfftfreq(1 << 18, 1 / sr)
        b = 440 * 2 ** ((note - 69) / 12)
        return 20 * np.log10(np.sqrt(sum((f[(hz > b * h * .985) & (hz < b * h * 1.015)] ** 2).sum() for h in (1, 2))))

    def pitch(name, t0, t1, around):
        x, sr, _ = got[name]
        lead = MS / 1000 - len(x) / sr
        seg = x[int((t0 - lead) * sr):int((t1 - lead) * sr)]
        f = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 1 << 18))
        hz = np.fft.rfftfreq(1 << 18, 1 / sr)
        m = (hz > around * .8) & (hz < around * 1.9)
        return 12 * np.log2(hz[m][f[m].argmax()] / around)

    bad = 0

    def check(name, ok, what):
        nonlocal bad
        bad += not ok
        print(("ok    " if ok else "FAIL  ") + f"{name}: {what}")

    for name, (_, _, log) in got.items():
        if "glimt: CS-80" not in log or " 0 overruns" not in log:
            check(name, False, "did not start, or ran late:\n" + log)
    d = {(p, n): level(p + "lean", n, 4.2, 5.2) - level(p + "rest", n, 4.2, 5.2) for p in ("", "midi_") for n in (60, 67)}
    check("panel touch", d["", 67] > 2.5 and abs(d["", 60]) < 1.2, f"G4 leaned on {d['', 67]:+.1f} dB, C4 held beside it {d['', 60]:+.1f} dB")
    check("MIDI poly after-touch", d["midi_", 67] > 2.5 and abs(d["midi_", 60]) < 1.2,
          f"G4 pressed {d['midi_', 67]:+.1f} dB, C4 {d['midi_', 60]:+.1f} dB")
    own = level("top", 75, 4.4, 5.2) - level("top_off", 75, 4.4, 5.2)
    beside = level("top", 60, 4.4, 5.2) - level("rest", 60, 4.4, 5.2)   # (played at the same moment: its two voices beat alike)
    check("automatic curve", own > 2.5 and abs(beside) < 1.2,
          f"a key that cannot sense {own:+.1f} dB with it, the sensing key beside it {beside:+.1f}")
    curve = level("midi_curve", 60, 4.4, 5.2) - level("midi_rest", 60, 4.4, 5.2)
    check("MIDI without pressure", curve > 2.5, f"plays the curve when it is on: {curve:+.1f} dB over a hand that rests")
    plain = level("midi_plain", 60, 4.4, 5.2) - level("midi_rest", 60, 4.4, 5.2)
    check("nothing opens by itself", abs(plain) < 1.2, f"MIDI without pressure, as it comes: {plain:+.1f} dB")
    up = max(pitch("ribbon", 3.4 + i / 50, 3.48 + i / 50, 261.63) for i in range(25))
    back = pitch("ribbon", 4.9, 5.3, 261.63)
    check("ribbon", up > 1.0 and abs(back) < 0.2, f"up {up:.1f} semitones, then back to {back:+.2f}")
    print("FAILED" if bad else "PASS")
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
