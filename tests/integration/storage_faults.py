#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""M5-04: STUDIO's saved project under faults, in fm1-emu with its flash kept in a file (decisions 013, 014).

A project is saved (STUDIO on PULSE at 150 BPM, SAVE), then the dock's flash is changed as a power loss or a flash
fault would leave it, and the unit is booted from it: STUDIO, SEL + SAVE (PROJECTS), REC, PLAY. Each case says what plays (the
hat's period: 200 ms is the saved 150 BPM, 250 ms the scene's 120) and that the boot is a normal one. The dock writes
a bank by erasing it, writing the bytes, then its 16-byte header [magic "HBK2", key, length, CRC-32] last, so:

  erased        power lost after the erase: the bank's 8 KiB all 0xFF
  no header     power lost after the bytes, before the header: the bytes there, the header 0xFF
  bad bytes     a byte of the project changed under a good header: the dock's CRC refuses it
  bad project   the same with the dock's CRC made right: the dock loads it, ORRERY's codec refuses it
  restored      a fresh unit (no bank) given the saved bank as bank-put would write it: it loads and plays 150

No case claims the previous project survives: there is one bank and it is written in place (decision 013 (8))."""
import shutil
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests" / "integration"))
from orrery_emu import SR, periodicity, rms, run, slot_index  # noqa: E402

MAGIC = 0x324B4248
BANK = 0x2000
PROJECT = 8096


def find_bank(blob):
    for at in range(0, len(blob) - 16, 0x1000):
        m, key, n, crc = struct.unpack_from("<IIII", blob, at)
        if m == MAGIC and n == PROJECT and blob[at + 16:at + 20] == b"MDP1":
            return at, key
    return None, None


def main():
    harbor = ROOT.parent / "fm1-harbor-proc"
    image = harbor / "build" / "fm1-dock_xip.bin"
    idx = slot_index(harbor, image, "ORRERY")
    out = ROOT / "build" / "integration" / "storage-faults"
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    failures = []

    def check(name, ok, why):
        print(f"  {'ok  ' if ok else 'FAIL'} {name}: {why}")
        if not ok:
            failures.append(name)

    start = f"700:8,750:8^,900:e6:{idx},1100:8,1150:8^,1180:2,1200:2^,1220:e6:1,1400:7,1420:7^,2000:8,2150:8^"
    saved = out / "saved.bin"
    _, log = run(harbor, image, start + ",2500:e1:30,3000:9,3050:9^", 4500, out / "save", saved)
    blob = saved.read_bytes()
    at, key = find_bank(blob)
    check("saved", at is not None and "bank saved" in log, f"the project's bank at {at:#x}" if at else "no bank")
    if at is None:
        print(f"FAILED: {', '.join(failures)}")
        return 1
    fresh = out / "fresh.bin"
    run(harbor, image, start, 2500, out / "fresh", fresh)          # a unit that never saved a project

    def flash(name, change, base=saved):
        b = bytearray(base.read_bytes())
        change(b)
        f = out / f"{name}.bin"
        f.write_bytes(bytes(b))
        return f

    def erased(b):
        b[at:at + BANK] = b"\xff" * BANK

    def no_header(b):
        b[at:at + 16] = b"\xff" * 16

    def bad_bytes(b):
        b[at + 16 + 2000] ^= 0x04

    def bad_project(b):
        b[at + 16 + 2000] ^= 0x04
        struct.pack_into("<I", b, at + 12, zlib.crc32(bytes(b[at + 16:at + 16 + PROJECT])))

    def restored(b):
        slot = next(s for s in range(at, len(b) - BANK, BANK) if struct.unpack_from("<I", b, s)[0] != MAGIC)
        data = blob[at + 16:at + 16 + PROJECT]
        b[slot:slot + BANK] = b"\xff" * BANK
        b[slot + 16:slot + 16 + PROJECT] = data
        b[slot:slot + 16] = struct.pack("<IIII", MAGIC, key, PROJECT, zlib.crc32(data))

    cases = [("erased", erased, saved, False, "NOTHING SAVED THERE"), ("no header", no_header, saved, False, "NOTHING SAVED THERE"),
             ("bad bytes", bad_bytes, saved, False, "NOTHING SAVED THERE"),
             ("bad project", bad_project, saved, False, "SAVED ONE DAMAGED"),
             ("restored", restored, fresh, True, "LOADED")]
    for name, change, base, loads, says in cases:
        f = flash(name.replace(" ", "-"), change, base)
        s, log = run(harbor, image, start + ",2500:3,2600:9,2650:9^,2700:3^,2800:13,2850:13^,3200:12,3250:12^", 8000,
                     out / name.replace(" ", "-"), f)
        left = s[0::2]
        hat = left[int(4.5 * SR):int(7.8 * SR)]
        p200, p250 = periodicity(hat, 0.2 * SR), periodicity(hat, 0.25 * SR)
        playing = rms(hat)
        tail = log.split("---")[-1]
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        booted = "strings, lead, bass, drums on one session" in log and "crash" not in log.lower()
        tempo_ok = (p200 > p250 + 0.1) if loads else (p250 > p200 + 0.1)
        loaded = "bank loaded" in log
        host_ok = loaded if name in ("bad project", "restored") else not loaded
        check(name, booted and tempo_ok and host_ok and overruns == 0 and playing > 800,
              f"{'the saved 150' if loads else 'the scene at 120'} plays (hat 200 ms {p200:.2f}, 250 ms {p250:.2f}, RMS "
              f"{playing:.0f}); the dock {'loaded' if loaded else 'gave no'} bank (STUDIO's message for it, as studio_test checks: {says}); "
              f"{overruns} overruns; {'a normal boot' if booted else 'NOT a normal boot'}")
    print("all passed" if not failures else f"FAILED: {', '.join(failures)}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
