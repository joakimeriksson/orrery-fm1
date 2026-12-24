#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""M5-03: tools/project.py, STUDIO's project in fm1-dock's bank backups (decision 014).

Round trips are byte for byte and reproducible; the .hbk it writes is read by fm1-dock's own hbdeploy.hbk_unpack
(when a checkout of fm1-dock is there); damaged, cut, oversized, duplicated or foreign data is refused before
anything is written; and the project the module itself saved in fm1-emu (orrery_emu.py's storage run) passes the
deep check."""
import importlib.util
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import project  # noqa: E402

failures = []


def check(name, ok, why=""):
    print(f"  {'ok  ' if ok else 'FAIL'} {name}{': ' + why if why else ''}")
    if not ok:
        failures.append(name)


def tool(*args):
    r = subprocess.run([sys.executable, str(ROOT / "tools" / "project.py"), *map(str, args)], capture_output=True, text=True)
    return r.returncode, (r.stdout + r.stderr).strip()


def recrc(img):
    b = bytearray(img)
    b[12:16] = bytes(4)
    struct.pack_into("<I", b, 12, zlib.crc32(bytes(b)))
    return bytes(b)


def main():
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        sample = d / "sample.bin"
        r = subprocess.run([str(project.checker()), "--sample", str(sample)])
        check("sample", r.returncode == 0 and sample.stat().st_size == project.PROJECT_BYTES, "a valid image from the codec")
        img = sample.read_bytes()
        code, out = tool("info", sample, "--deep")
        check("info", code == 0 and '"BACKUP TEST", 132 BPM' in out and "ok:" in out, out.splitlines()[0])

        # a backup as dock.py bank-get writes it: ORRERY's three banks and another synth's
        scenes, seqs = bytes(range(256)) * 4, b"\x5a" * 600
        backup = d / "backup.hbk"
        backup.write_bytes(project.hbk_pack([dict(name="ORRERY", idx=1, version=7, data=scenes),
                                             dict(name="ORRERY", idx=0, version=7, data=b"\x00" * 100),
                                             dict(name="ORRERY", idx=2, version=7, data=seqs),
                                             dict(name="FM-1 SID", idx=1, version=3, data=b"sid")]))
        out1, out2 = d / "restore1.hbk", d / "restore2.hbk"
        code, out = tool("pack", sample, "-o", out1, "--with", backup)
        check("pack", code == 0, out)
        tool("pack", sample, "-o", out2, "--with", backup)
        check("reproducible", out1.read_bytes() == out2.read_bytes(), "the same project and backup give the same file")
        got = project.hbk_unpack(out1.read_bytes())
        keys = [(e["name"], e["idx"], e["version"]) for e in got]
        check("with backup", keys == [("ORRERY", 0, 7), ("ORRERY", 1, 7), ("ORRERY", 2, 7)] and
              got[1]["data"] == scenes and got[2]["data"] == seqs,
              f"the project first, the scenes' banks kept, the old project and other synths left out: {keys}")
        back = d / "back.bin"
        code, out = tool("extract", out1, "-o", back)
        check("round trip", code == 0 and back.read_bytes() == img, "extracted byte for byte")

        dock = Path.home() / "work" / "fm1-harbor-c1" / "tools" / "hbdeploy.py"
        if dock.exists():
            spec = importlib.util.spec_from_file_location("hbdeploy", dock)
            hd = importlib.util.module_from_spec(spec)
            try:
                spec.loader.exec_module(hd)
                theirs = hd.hbk_unpack(out1.read_bytes())
                check("fm1-dock reads it", [(e["name"], e["idx"], e["data"]) for e in theirs] ==
                      [(e["name"], e["idx"], e["data"]) for e in got], f"its hbdeploy.hbk_unpack ({dock})")
                mine = project.hbk_unpack(hd.hbk_pack(got))
                check("it reads fm1-dock's", [e["data"] for e in mine] == [e["data"] for e in got], "hbdeploy.hbk_pack")
            except SystemExit as e:
                check("fm1-dock reads it", False, str(e))
        else:
            print(f"  skip fm1-dock's own reader: no {dock}")

        # refusals: nothing written
        def refused(name, data, cmd="info", want=""):
            f = d / f"{name}.bin"
            f.write_bytes(data)
            o = d / f"{name}.out"
            args = ("pack", f, "-o", o) if cmd == "pack" else ("info", f, "--deep")
            code, out = tool(*args)
            check(f"refuses {name}", code == 1 and "refused" in out and want in out and not o.exists(), out)

        flipped = bytearray(img)
        flipped[900] ^= 0x10
        refused("a flipped bit", bytes(flipped), want="CRC")
        refused("a flipped bit (pack)", bytes(flipped), "pack", "CRC")
        refused("one byte short", img[:-1], want="8095 bytes")
        refused("one byte over", img + b"\0", want="8097 bytes")
        newer = bytearray(img)
        struct.pack_into("<H", newer, 4, 2)
        refused("a newer schema", recrc(newer), want="schema 2")
        foreign = bytearray(img)
        struct.pack_into("<I", foreign, 64, 0x12345678)          # track 1's instrument: one this ORRERY lacks
        refused("an unknown instrument", recrc(foreign), want="does not have")
        refused("an unknown instrument (pack)", recrc(foreign), "pack", "does not have")
        refused("another file", b"\x89PNG" + bytes(8092), want="magic")
        four = bytearray(img)
        four[52] = 4
        refused("four tracks (frame)", recrc(four), want="4 tracks")

        def refused_hbk(name, blob, want):
            f = d / f"{name}.hbk"
            f.write_bytes(blob)
            code, out = tool("extract", f, "-o", d / f"{name}.x")
            check(f"refuses {name}", code == 1 and want in out and not (d / f"{name}.x").exists(), out)

        good = out1.read_bytes()
        bad = bytearray(good)
        bad[16 + 40 + 100] ^= 1
        refused_hbk("a damaged backup", bytes(bad), "CRC")
        refused_hbk("a cut backup", good[:-10], "")
        refused_hbk("bytes after the banks", good + b"\0", "after its last bank")
        twice = project.hbk_pack([dict(name="ORRERY", idx=0, data=img), dict(name="ORRERY", idx=0, data=img)])
        refused_hbk("the project twice", twice, "twice")
        none = project.hbk_pack([dict(name="ORRERY", idx=1, data=scenes)])
        refused_hbk("no project", none, "no ORRERY project")
        big = project.HBK_MAGIC + struct.pack("<HH8x", 1, 1) + project.name24("ORRERY") + struct.pack(
            "<HHIII", 0, 0, 0, 9000, zlib.crc32(bytes(9000))) + bytes(9000)
        refused_hbk("an oversized bank", big, "length or CRC")

        # what ORRERY saved itself (orrery_emu.py's storage case: the dock's flash, the bank after its 16-byte header)
        flash = ROOT / "build" / "integration" / "fm1-dock-storage" / "flash.bin"
        if flash.exists():
            blob = flash.read_bytes()
            at = blob.find(project.MAGIC + struct.pack("<HHI", 1, 64, project.PROJECT_BYTES))
            saved = d / "saved.bin"
            saved.write_bytes(blob[at:at + project.PROJECT_BYTES] if at >= 0 else b"")
            code, out = tool("info", saved, "--deep")
            check("the module's own save", at >= 0 and code == 0 and "150 BPM" in out,
                  out.splitlines()[0] if out else "not found")
        else:
            print("  skip the module's own save: run tests/integration/orrery_emu.py first")
    print("all passed" if not failures else f"FAILED: {', '.join(failures)}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
