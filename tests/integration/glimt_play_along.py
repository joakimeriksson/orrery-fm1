#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise NIGHT FALL from the SMK-37 panel with GLIMT as Dock's first module.

    python3 tests/integration/glimt_play_along.py DOCK OUT

Requires numpy and fm1-live. Keep the emulator audio, panel and log under OUT.
"""
import argparse
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dock", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    # Open GLIMT, turn K3 back round the end of the list to NIGHT FALL (one detent lost opening
    # the module), start the backing with no lower keys held. Leave the
    # first four seconds clear so a lead or a pad cannot mask a silent bed.
    gestures = [
        "900:patch", "1000:patch^", "1400:e1:2", "1900:scale", "2000:scale^",
        "2600:e2:-6", "3100:seqplay", "3200:seqplay^",
        "7200:k28@89", "7870:a21:470", "8250:a21:365",
        "8600:seqrec", "8700:seqrec^", "9900:a21:500", "10400:a21:629",
        "12500:k28^", "12700:k28@88", "13700:k28^",
    ]
    duration_ms = 14300
    subprocess.run([sys.executable, str(args.dock / "tools/dock.py"), "emu",
                    "--fwsc", str(args.dock / "build/fm1-dock-smk37.fwsc"),
                    "--ms", str(duration_ms), "--mhz", "360", "--out", str(args.out),
                    "--keys", ",".join(gestures)], check=True)
    log = (args.out / "log.txt").read_text()
    assert "glimt: CS-80" in log and " 0 overruns" in log, log
    with wave.open(str(args.out / "audio.wav")) as audio:
        rate = audio.getframerate()
        x = np.frombuffer(audio.readframes(audio.getnframes()), "<i2").reshape(-1, 2).mean(axis=1)
    start = duration_ms / 1000 - len(x) / rate

    def spectrum(at, width):
        i = round((at - start - width / 2) * rate)
        y = x[i:i + round(width * rate)]
        window = np.hanning(len(y))
        return np.abs(np.fft.rfft(y * window, 65536)) * 2 / window.sum()

    hz = np.fft.rfftfreq(65536, 1 / rate)
    # Check sustained, pitched energy in the opening strings. Overall
    # loudness alone would also pass with wind and rumble but no chord.
    bed = spectrum(6.3, 1.0)
    peaks = [bed[np.abs(hz - f) < 3].max() for f in (123.47, 185.00, 196.00, 246.94)]
    print("Opening chord peaks (PCM)", np.round(peaks, 1))
    assert sum(v > 35 for v in peaks) >= 2, "missing NIGHT FALL accompaniment"

    # Follow the fundamental among the harmonics and delayed repeats.
    for at, target in [(8, 0), (10, -4.1), (12.4, -11), (13.4, 0)]:
        f = spectrum(at, .14)
        band = (hz > 300) & (hz < 720)
        peak = hz[band][f[band].argmax()]
        bend = 12 * np.log2(peak / 659.255)
        print(f"{at:.1f}s: {peak:.1f} Hz ({bend:+.2f} semitones)")
        assert f[band].max() > 70 and abs(bend - target) < .6, "lead fall or recovery missing"


if __name__ == "__main__":
    main()
