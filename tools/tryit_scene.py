#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A scene file (.orrery) as a try-out script for fm1-emu's page: the page's "Play Part IV in your browser".

fm1-emu's page takes ?script=URL (its web/tryout.js): fm1-live's FM1_BENCH_KEYS on the emulated clock, where
`ms:mHEX` is MIDI into the DIN jack and `ms:id` / `ms:id^` a button pressed / released. fm1-dock's catalog gives the
flash (ORRERY installed); this script, as fm1-dock's tools/tryit.py and tools/dock.py do it:
  1500 ms  SELECT ORRERY (fm1-dock takes SysEx from ~350 ms after the boot)
  4000 ms  the scene in MODULE frames, as `tools/dock.py send FILE` sends them: B [size][arg 0], D [at][bytes], E
           (fm1-dock's hbdeploy.send_file; ORRERY's scene_data takes them while it is stopped)
  then     PLAY (button 12 on the FM-1)
Each frame is fm1-dock's SysEx: F0 7D 48 42 cmd seq pack7(payload + its CRC-32, little endian) F7.

    tools/tryit_scene.py site/oxygene-iv.orrery > build/site/tryit/oxygene-iv.txt
"""
import struct
import sys
import zlib

MAN = bytes([0x7D, 0x48, 0x42])
SELECT, MODULE = 0x22, 0x23
CHUNK = 256
PLAY = 12


def pack7(b):
    out, acc, nb = bytearray(), 0, 0
    for x in b:
        acc |= x << nb
        nb += 8
        while nb >= 7:
            out.append(acc & 0x7F)
            acc >>= 7
            nb -= 7
    if nb:
        out.append(acc & 0x7F)
    return bytes(out)


def frame(cmd, seq, payload=b""):
    return b"\xF0" + MAN + bytes([cmd, seq & 0x7F]) + pack7(payload + struct.pack("<I", zlib.crc32(payload))) + b"\xF7"


def script(scene, name="ORRERY", select_at=1500, send_at=4000, step=400):
    sel = frame(SELECT, 1, name.encode("latin-1")[:23].ljust(24, b"\0"))
    out = [f"{select_at}:m{sel.hex()}"]
    steps = [b"B" + struct.pack("<II", len(scene), 0)]
    steps += [b"D" + struct.pack("<I", at) + scene[at:at + CHUNK] for at in range(0, len(scene), CHUNK)]
    steps.append(b"E")
    t = send_at
    for i, st in enumerate(steps):
        out.append(f"{t}:m{frame(MODULE, 2 + i, st).hex()}")
        t += step
    out += [f"{t + 600}:{PLAY}", f"{t + 700}:{PLAY}^"]
    return ",".join(out) + "\n"


if __name__ == "__main__":
    sys.stdout.write(script(open(sys.argv[1], "rb").read()))
