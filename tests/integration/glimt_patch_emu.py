#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The PATCH page on an SMK-37 in fm1-emu, by its own buttons: a sound opened under a held key, the wave bass, SAVE, the power.

    uv run --with numpy --with pillow tests/integration/glimt_patch_emu.py DOCK OUT

DOCK is an fm1-dock built for the SMK-37 with GLIMT alone, as glimt_smk.py. OUT gets a picture of each page to look at."""
import re
import shutil
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np

dock, out = (Path(p).resolve() for p in sys.argv[1:3])
out.mkdir(parents=True, exist_ok=True)
flash = out / "flash.bin"
flash.unlink(missing_ok=True)
# (the emulator loses the first detent of each encoder: one more is sent. After "edit" the unit starts in GLIMT by itself)
PICK = "900:patch,1000:patch^,1400:e1:2,1900:scale,2000:scale^,2150:a15:700,2280:a15:0,"


def tap(at, name):
    return f"{at}:{name},{at + 60}:{name}^"


def run(name, ms, keys, save=True):
    f = flash if save else out / f"{name}.bin"
    if not save:
        shutil.copy(flash, f) if flash.exists() else f.unlink(missing_ok=True)
    r = subprocess.run([sys.executable, str(dock / "tools/dock.py"), "emu", "--fwsc", str(dock / "build/fm1-dock-smk37.fwsc"), "--ms", str(ms), "--mhz", "360",
                        "--flash", str(f), "--out", str(out / name), "--keys", (PICK if name == "edit" else "") + ",".join(keys)], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr
    log = (out / name / "log.txt").read_text()
    assert " 0 overruns" in log and "glimt: CS-80" in log, log[-800:]
    print(name, *re.findall(r"render: .*|second core: .*", log), sep="\n   ")
    with wave.open(str(out / name / "audio.wav")) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2).mean(axis=1)
        sr = w.getframerate()
    start = ms / 1000 - len(x) / sr

    def bright(at, wide=.5):                    # what is above 1 kHz against what is under it, dB
        y = x[int((at - start) * sr):int((at + wide - start) * sr)]
        p = abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2
        f = np.fft.rfftfreq(len(y), 1 / sr)
        return 10 * np.log10(p[(f > 1000) & (f < 9000)].sum() / p[(f > 150) & (f < 1000)].sum()), float(np.sqrt(np.mean(y ** 2)))
    return bright, log


PAGE = [tap(2600, "para")]                      # (GLIMT starts on PLAY: PATCH is the next)
# the lead's FILTERS row, both layers' low-pass from under a held key; then the sequenced bass to the wave bass; saved; the band in FULL
edit, log = run("edit", 15000, PAGE + ["3100:e1:2", "4000:k12@100", "5000:e6:40", tap(5300, ">"), "5400:e6:40", "7000:k12^", "7300:e2:2", "7500:e3:80",
                                       tap(8000, "bt"), tap(9000, "seqplay"), tap(9600, "seq"), tap(9900, "seq")])
assert "glimt: scenes saved" in log
(before, _), (after, loud) = edit(4.4), edit(6.2)
print(f"the held note: {before:+.1f} dB of brightness, opened {after:+.1f} dB")
assert after > before + 4 and loud > 60
band = edit(13.0, 1.5)[1]
# the power, and the same flash: the note is open from its start, and the bass is the wave bass
again, _ = run("again", 6000, PAGE + ["3100:e1:3", "4000:k12@100"], save=False)
kept = again(4.4)[0]
print(f"after a power cycle: {kept:+.1f} dB; the band {band:.0f}")
assert kept > before + 3 and band > 200
for name, keys in (("osc", []), ("env", ["3100:e1:6"]), ("layers", ["3100:e1:15"]), ("wave", ["3100:e2:2"]), ("held", ["3100:e2:3", "3300:e1:10"]), ("strings", ["3100:e2:4", "3300:e1:4"])):
    run("page-" + name, 3800, PAGE + keys, save=False)
print("PASS")
