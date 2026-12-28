#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PLAY-ALONG in fm1-emu: a song sent over MIDI as the computer sends it, a transfer that breaks off, SAVE and a power cycle.

    uv run --with numpy tests/integration/glimt_song_emu.py --dock CHECKOUT [--image build/fm1-dock_xip.bin] [--song SONG.glimt]

CHECKOUT is an fm1-dock whose FM-1 image has GLIMT as its first module, as glimt_emu.py. (The SMK-37 has no MIDI jack to send
into.) The song is glimt/pieces/slow-harbour.json's unless one is named. A whole pass of it is played, under a lead of held
chords with after-touch; then the same flash is started again and it has to play without a transfer."""
import argparse
import re
import struct
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
PICK = "700:8,750:8^,900:e6:1,1100:8,1150:8^,"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dock", type=Path, required=True)
    ap.add_argument("--image", default="build/fm1-dock_xip.bin")
    ap.add_argument("--song", type=Path)
    ap.add_argument("--out", type=Path, default=ROOT / "build/integration/glimt_song")
    a = ap.parse_args()
    a.out = a.out.resolve()
    a.out.mkdir(parents=True, exist_ok=True)
    if not a.song:
        a.song = ROOT / "build/glimt/pieces/slow-harbour.glimt"
        subprocess.run([sys.executable, "tools/glimt_piece.py", "glimt/pieces/slow-harbour.json", str(a.song)], cwd=ROOT, check=True)
    sys.path.insert(0, str(a.dock / "tools"))
    from hbdeploy import MODULE, frame
    blob = a.song.read_bytes()
    kinds = re.search(r"enum \{ (K_BACK.*?)K_CS = K_KEPT", (ROOT / "glimt/glimt.c").read_text(), re.S)[1]
    tempo_at = re.findall(r"K_(\w+)", kinds).index("TEMPO")
    keys, t, seq = [], 3000, 1

    def send(data, upto=None):                  # a frame at a time, at the jack's speed
        nonlocal t, seq
        parts = [b"B" + struct.pack("<II", len(data), 0)] + [b"D" + struct.pack("<I", i) + data[i:i + 200] for i in range(0, len(data), 200)] + [b"E"]
        for f in parts[:upto]:
            msg = frame(MODULE, seq & 127, f)
            for i in range(0, len(msg), 3):
                keys.append(f"{t}:m{msg[i:i + 3].hex().upper()}")
                t += 1
            t += 40
            seq += 1

    def press(at, button, held=80):
        keys.extend([f"{at}:{button}", f"{at + held}:{button}^"])

    def run(name, ms):
        r = subprocess.run([sys.executable, "tools/dock.py", "emu", "--bin", a.image, "--ms", str(ms), "--flash", str(flash),
                            "--out", str(a.out / name), "--keys", PICK + ",".join(sorted(keys, key=lambda k: int(k.split(":")[0])))],
                           cwd=a.dock, capture_output=True, text=True)
        assert r.returncode == 0, r.stdout + r.stderr
        log = (a.out / name / "log.txt").read_text()
        with wave.open(str(a.out / name / "audio.wav")) as w:
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2).mean(axis=1)
            sr = w.getframerate()
        print(name, *re.findall(r"render: .*|second core: .*", log), sep="\n   ")
        assert " 0 overruns" in log, log[-900:]
        return log, x, sr, ms / 1000 - len(x) / sr

    flash = a.out / "flash.bin"
    flash.unlink(missing_ok=True)
    send(blob)
    t += 700
    press(t, 9)                                 # SAVE
    t += 1200
    bad = bytearray(blob)
    bad[len(bad) // 2] ^= 1
    play = t
    press(play, 12)                             # PLAY; and while it plays a damaged file, then one that breaks off
    t += 5000
    send(bytes(bad))
    send(blob, 3)
    steps, tempo = struct.unpack_from("<H", blob, 57)[0], blob[26 + tempo_at]
    six = 15 / tempo
    end = play + int((steps + 16) * six * 1000)
    for i in range(int((end - play - 12000) / 2600)):   # three keys at a time, the next while the last ones ring
        for key in ((21, 25, 28), (23, 26, 30), (21, 24, 29))[i % 3]:
            at = play + 9000 + i * 2600
            keys.extend([f"{at}:{key}@90", f"{at + 700}:{key}~110", f"{at + 2400}:{key}^"])
    log, x, sr, start = run("arrives", end + 5000)
    assert log.count("glimt: a song came") == 1 and "glimt: scenes saved" in log, log[-1500:]
    rms = lambda a_, b_: float(np.sqrt(np.mean(x[int((a_ - start) * sr):int((b_ - start) * sr)] ** 2)))
    p = play / 1000
    clicks = [rms(p + i * 4 * six, p + i * 4 * six + .12) for i in range(4)]
    body, tail = rms(p + 40 * six, p + steps * six), rms(end / 1000 + 4, end / 1000 + 4.8)
    print("count", np.round(clicks), "the song", round(body), "after its end", round(tail))
    assert min(clicks) > 60 and body > 400 and tail < body / 8
    # the power goes: the same flash, no transfer
    keys, press_at = [], 3200
    press(press_at, 12)
    log, x, sr, start = run("again", 14000)
    assert "a song came" not in log and "damaged" not in log
    p = press_at / 1000
    body = rms(p + 16 * six + .5, 13.5)
    print("after a power cycle", round(body))
    assert body > 200
    print("PASS")


if __name__ == "__main__":
    main()
