#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""M3-04 integration: ORRERY on the portable session, in fm1-emu, on fm1-dock's image.

    python3 tests/integration/orrery_emu.py [--harbor ../fm1-harbor-proc] [--ms 12000] [--images A_xip.bin,B_xip.bin]

Builds nothing: build the image first (CLAUDE.md). For each image (fm1-dock_xip.bin; others by --images) it loads
ORRERY from the picker, presses PLAY, plays a lead key over the band and records the audio. Checks:
the module started on the session; no overruns; worst block under 70 %; the dock's own room is off (no host
reverb line in the log); the band's hi-hat repeats every eighth at 120 BPM (Rock 1 under ROOT PULSE: the PULSE setup); the
lead key adds level while held. Writes audio.wav, log.txt and a spectrogram per image under
build/integration/. Sample-exact timing of every part is proven natively by tests/native/band_test.c."""
import argparse
import math
import struct
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SR = 44100


def run(harbor, image, keys, ms, out, flash=None):
    out.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([sys.executable, str(harbor / "tools" / "dock.py"), "emu", "--bin", str(image), "--ms", str(ms),
                        "--keys", keys, "--out", str(out), *(["--flash", str(flash)] if flash else [])],
                       capture_output=True, text=True, cwd=harbor)
    if r.returncode:
        raise SystemExit(f"{image.name}: {r.stderr or r.stdout}")
    w = wave.open(str(out / "audio.wav"))
    d = w.readframes(w.getnframes())
    return struct.unpack(f"<{len(d) // 2}h", d), (out / "log.txt").read_text()


def slot_index(harbor, image, name):
    sys.path.insert(0, str(harbor / "tools"))
    import hbmod  # noqa: E402
    img = image.read_bytes()
    names = []
    for i in range(32):
        magic, at, size, _ = struct.unpack_from("<IIII", img, 0x30000 + 16 * i)
        if magic != 0x544F4C53:
            break
        h, _, _ = hbmod.parse(img[at - 0x02000000:at - 0x02000000 + size])
        names.append(h["name"])
    return 1 + names.index(name)


def periodicity(left, lag_frames):
    """correlation of the twice-differenced signal's envelope at the lag (the hat's highs under a held chord)"""
    w = int(0.01 * SR)
    dif = [left[i] - left[i - 1] for i in range(1, len(left))]
    dif = [dif[i] - dif[i - 1] for i in range(1, len(dif))]
    env = [math.sqrt(sum(v * v for v in dif[i:i + w]) / w) for i in range(0, len(dif) - w, w // 2)]
    m = sum(env) / len(env)
    e0 = [v - m for v in env]
    lag = round(lag_frames / (w // 2))

    def r(k):
        n = len(e0) - k
        den = math.sqrt(sum(v * v for v in e0[:n]) * sum(v * v for v in e0[k:k + n]))
        return sum(e0[i] * e0[i + k] for i in range(n)) / max(1e-9, den)
    return max(r(k) for k in (lag - 1, lag, lag + 1))


def rms(x):
    return math.sqrt(sum(v * v for v in x) / max(1, len(x)))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--harbor", type=Path, default=ROOT.parent / "fm1-harbor-proc")
    ap.add_argument("--ms", type=int, default=12000)
    ap.add_argument("--images", default="fm1-dock_xip.bin", help="the images in the checkout's build/, comma separated")
    a = ap.parse_args()
    failures = []
    for image_name in a.images.split(","):
        image = a.harbor / "build" / image_name
        if not image.exists():
            print(f"  FAIL {image_name}: not built")
            failures.append(image_name)
            continue
        idx = slot_index(a.harbor, image, "ORRERY")
        # picker -> ORRERY (its DRIFT setup); FX opens MIX and PRESETS +1 selects PULSE (the band on ROOT PULSE at
        # 120 with Rock 1); GLO (LEAD page) so the keys play the lead; PLAY at 1.5 s; a lead key held 6.0 .. 8.0 s
        keys = (f"700:8,750:8^,900:e6:{idx},1100:8,1150:8^,1180:2,1200:2^,1220:e6:1,1400:7,1420:7^,"
                "1500:12,1550:12^,6000:21,8000:21^")
        out = ROOT / "build" / "integration" / image_name.replace("_xip.bin", "")
        s, log = run(a.harbor, image, keys, a.ms, out)
        left = s[0::2]
        tail = log.split("---")[-1]
        worst = float(tail.split("worst ")[1].split("(")[1].split(" %")[0])
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        band = left[int(3.0 * SR):int(5.8 * SR)]
        r8 = periodicity(band, 0.25 * SR)
        before, held = rms(left[int(4.0 * SR):int(5.8 * SR)]), rms(left[int(6.2 * SR):int(7.8 * SR)])
        peak = max(abs(v) for v in left)
        checks = [
            ("session", "strings, lead, bass, drums on one session" in log, "module started on the session"),
            ("overruns", overruns == 0, f"{overruns} overruns"),
            ("budget", worst < 70.0, f"worst block {worst} % (budget 70 %)"),
            ("room", "host reverb" not in log, "the dock's room is off (no host reverb in the processing section)"),
            ("band", r8 > 0.4, f"hat envelope repeats every 250 ms: correlation {r8:.2f}"),
            ("lead", held > before * 1.05, f"lead key adds level: RMS {before:.0f} -> {held:.0f}"),
            ("level", 800 < before and peak < 32767, f"band RMS {before:.0f}, peak {peak}"),
        ]
        for case, ok, why in checks:
            print(f"  {'ok  ' if ok else 'FAIL'} {image_name} {case}: {why}")
            if not ok:
                failures.append(f"{image_name} {case}")
        subprocess.run(["uv", "run", "--with", "numpy", "--with", "pillow", str(ROOT / "tools" / "spectrogram.py"),
                        str(out / "audio.wav"), str(out / "spectrogram.png"), f"ORRERY on the session ({image_name})"],
                       capture_output=True, cwd=ROOT)
        # STUDIO with the band playing: the same start, then a short HOME at 2.5 s, ENV (the bass's sound) and KNOB1
        # six clicks, SEQ (the bass's A) and keys 1 and 3 toggled; it ends in STUDIO (panel.ppm is its STEPS page)
        keys = (f"700:8,750:8^,900:e6:{idx},1100:8,1150:8^,1180:2,1200:2^,1220:e6:1,1400:7,1420:7^,"
                "1500:12,1550:12^,2500:8,2650:8^,3200:4,3250:4^,3500:e2:6,4200:11,4250:11^,4500:14,4550:14^,"
                "4700:16,4750:16^")
        out = ROOT / "build" / "integration" / (image_name.replace("_xip.bin", "") + "-studio")
        s, log = run(a.harbor, image, keys, 6500, out)
        left = s[0::2]
        tail = log.split("---")[-1]
        worst = float(tail.split("worst ")[1].split("(")[1].split(" %")[0])
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        r8 = periodicity(left[int(3.0 * SR):int(6.3 * SR)], 0.25 * SR)
        playing = rms(left[int(3.0 * SR):int(6.3 * SR)])
        checks = [
            ("studio", "studio:" not in log, "STUDIO opened (no refusal in the log)"),
            ("studio overruns", overruns == 0, f"{overruns} overruns in STUDIO"),
            ("studio budget", worst < 70.0, f"worst block {worst} % with STUDIO's edits (budget 70 %)"),
            ("studio band", r8 > 0.4 and playing > 800, f"the band plays on in STUDIO: correlation {r8:.2f}, RMS {playing:.0f}"),
        ]
        for case, ok, why in checks:
            print(f"  {'ok  ' if ok else 'FAIL'} {image_name} {case}: {why}")
            if not ok:
                failures.append(f"{image_name} {case}")
        # the macros in STUDIO (decision 017): the same start, a short HOME at 2.5 s (STUDIO opens on LIVE), SEL + keys
        # 2, 3 and 5 (the lead, the strings and the box muted: the bass and the drums alone), then KNOB1 (INTENSITY)
        # ten clicks down at 6.5 s (the drums at half, the bass at three quarters) and REC at 10 s (back as saved: 0);
        # against the same run without them, in the same windows (the bars differ from one to the next)
        base = (f"700:8,750:8^,900:e6:{idx},1100:8,1150:8^,1180:2,1200:2^,1220:e6:1,1400:7,1420:7^,"
                "1500:12,1550:12^,2500:8,2650:8^,3000:3,3100:15,3150:15^,3200:16,3250:16^,3300:18,3350:18^,3500:3^")
        tag = image_name.replace("_xip.bin", "")
        s0, _ = run(a.harbor, image, base, 12500, ROOT / "build" / "integration" / (tag + "-macros-0"))
        s1, log = run(a.harbor, image, base + ",6500:e2:-10,10000:13,10050:13^", 12500,
                      ROOT / "build" / "integration" / (tag + "-macros"))
        tail = log.split("---")[-1]
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        down0, down1 = (rms(x[0::2][int(7.5 * SR):int(9.9 * SR)]) for x in (s0, s1))
        back0, back1 = (rms(x[0::2][int(10.6 * SR):int(12.4 * SR)]) for x in (s0, s1))
        checks = [
            ("macros studio", "studio:" not in log, "STUDIO opened (no refusal in the log)"),
            ("macros intensity", down1 < 0.85 * down0, f"bass and drums RMS {down0:.0f}, with INTENSITY -50 {down1:.0f}"),
            ("macros rec", abs(back1 - back0) < 0.05 * back0, f"after REC (as saved) {back1:.0f}, without the macros {back0:.0f}"),
            ("macros overruns", overruns == 0, f"{overruns} overruns"),
        ]
        for case, ok, why in checks:
            print(f"  {'ok  ' if ok else 'FAIL'} {image_name} {case}: {why}")
            if not ok:
                failures.append(f"{image_name} {case}")
        # a song in STUDIO: the same start, a short HOME at 2.5 s, ARP (SONG), REC twice (two sections, the second a
        # copy), KNOB1 (its bass B), PLAY to stop the band and PLAY again: the song from the second section, looping
        keys = (f"700:8,750:8^,900:e6:{idx},1100:8,1150:8^,1180:2,1200:2^,1220:e6:1,1400:7,1420:7^,"
                "1500:12,1550:12^,2500:8,2650:8^,3000:10,3050:10^,3200:13,3250:13^,3400:13,3450:13^,3600:e2:1,"
                "4000:12,4050:12^,4300:12,4350:12^")
        out = ROOT / "build" / "integration" / (image_name.replace("_xip.bin", "") + "-song")
        s, log = run(a.harbor, image, keys, 9000, out)
        left = s[0::2]
        tail = log.split("---")[-1]
        worst = float(tail.split("worst ")[1].split("(")[1].split(" %")[0])
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        sung = rms(left[int(5.0 * SR):int(8.8 * SR)])
        quiet, _ = run(a.harbor, image, keys.rsplit(",4300:", 1)[0], 9000, out.with_name(out.name + "-stopped"))
        stopped = rms(quiet[0::2][int(5.0 * SR):int(8.8 * SR)])   # the same, stopped and not started again
        checks = [
            ("song", "studio:" not in log, "STUDIO opened, the song made (no refusal in the log)"),
            ("song overruns", overruns == 0, f"{overruns} overruns with the song"),
            ("song budget", worst < 70.0, f"worst block {worst} % with the song playing (budget 70 %)"),
            ("song plays", sung > 800 and sung > stopped * 2, f"the song plays: RMS {sung:.0f} (stopped instead: {stopped:.0f})"),
        ]
        for case, ok, why in checks:
            print(f"  {'ok  ' if ok else 'FAIL'} {image_name} {case}: {why}")
            if not ok:
                failures.append(f"{image_name} {case}")
        # saved, then a power cycle (M5-02): STUDIO on PULSE, ALGORITHM +30 on LIVE (150 BPM), SAVE; the next boot from
        # that flash: STUDIO, SEL + SAVE (PROJECTS), REC (the saved project), PLAY at 3.2 s. The hat's period says which tempo plays:
        # 200 ms at 150, 250 at 120 (the same boot without the load, from the same flash)
        start = f"700:8,750:8^,900:e6:{idx},1100:8,1150:8^,1180:2,1200:2^,1220:e6:1,1400:7,1420:7^,2000:8,2150:8^"
        base = ROOT / "build" / "integration" / (image_name.replace("_xip.bin", "") + "-storage")
        flash = base / "flash.bin"
        if flash.exists():
            flash.unlink()
        _, log_saved = run(a.harbor, image, start + ",2500:e1:30,3000:9,3050:9^", 4500, base / "save", flash)
        import shutil
        shutil.copy(flash, base / "flash-load.bin")
        shutil.copy(flash, base / "flash-plain.bin")
        play = ",3200:12,3250:12^"
        s, log_loaded = run(a.harbor, image, start + ",2500:3,2600:9,2650:9^,2700:3^,2800:13,2850:13^" + play, 8000, base / "load",
                            base / "flash-load.bin")
        plain, _ = run(a.harbor, image, start + play, 8000, base / "plain", base / "flash-plain.bin")
        left, other = s[0::2], plain[0::2]
        quiet, playing = rms(left[int(2.2 * SR):int(3.1 * SR)]), rms(left[int(4.5 * SR):int(7.8 * SR)])
        plain_quiet = rms(other[int(2.2 * SR):int(3.1 * SR)])
        got = (periodicity(left[int(4.5 * SR):int(7.8 * SR)], 0.2 * SR), periodicity(left[int(4.5 * SR):int(7.8 * SR)], 0.25 * SR))
        was = (periodicity(other[int(4.5 * SR):int(7.8 * SR)], 0.2 * SR), periodicity(other[int(4.5 * SR):int(7.8 * SR)], 0.25 * SR))
        tail = log_loaded.split("---")[-1]
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        checks = [
            ("save", "bank saved" in log_saved and "bank not saved" not in log_saved, "STUDIO's SAVE wrote the bank"),
            ("load", "bank loaded" in log_loaded, "after the power cycle PROJECTS and REC read it back"),
            ("no autoplay", quiet < playing / 3 and quiet < plain_quiet * 1.5 + 50,
             f"nothing starts until PLAY after the boot and the load: RMS {quiet:.0f} (without the load {plain_quiet:.0f}, playing {playing:.0f})"),
            ("tempo", got[0] > 0.4 and got[0] > got[1] + 0.1 and was[1] > was[0] + 0.1,
             f"the saved 150 BPM plays: hat at 200 ms {got[0]:.2f} / 250 ms {got[1]:.2f} (without the load {was[0]:.2f} / {was[1]:.2f})"),
            ("load overruns", overruns == 0, f"{overruns} overruns"),
        ]
        for case, ok, why in checks:
            print(f"  {'ok  ' if ok else 'FAIL'} {image_name} {case}: {why}")
            if not ok:
                failures.append(f"{image_name} {case}")
        # SAVE AS (M4-09): the same 150 BPM saved on PROJECTS into its last slot (SELECT well past it: the dock's
        # numbered bank, not the first); after a power cycle the last slot loads it and plays 150, the first has
        # nothing and the scene's 120 plays
        projects = ",2500:3,2600:9,2650:9^,2700:3^,2800:e0:10"
        slots = base.with_name(base.name + "-slots")
        sflash = slots / "flash.bin"
        if sflash.exists():
            sflash.unlink()
        _, log_saved = run(a.harbor, image, start + ",2300:e1:30" + projects + ",3000:9,3050:9^", 4500, slots / "save", sflash)
        shutil.copy(sflash, slots / "flash-first.bin")
        s, log_loaded = run(a.harbor, image, start + projects + ",2950:13,3000:13^" + play, 8000, slots / "load", sflash)
        first, _ = run(a.harbor, image, start + ",2500:3,2600:9,2650:9^,2700:3^,2950:13,3000:13^" + play, 8000, slots / "first",
                       slots / "flash-first.bin")
        win = slice(int(4.5 * SR), int(7.8 * SR))
        got = (periodicity(s[0::2][win], 0.2 * SR), periodicity(s[0::2][win], 0.25 * SR))
        was = (periodicity(first[0::2][win], 0.2 * SR), periodicity(first[0::2][win], 0.25 * SR))
        tail = log_loaded.split("---")[-1]
        overruns = int(tail.split(" overruns")[0].split(",")[-1])
        checks = [
            ("save as", log_saved.count("bank saved") == 1, "PROJECTS' SAVE wrote one bank"),
            ("slot tempo", got[0] > 0.4 and got[0] > got[1] + 0.1,
             f"the last slot's 150 BPM plays after the power cycle: hat at 200 ms {got[0]:.2f} / 250 ms {got[1]:.2f}"),
            ("first slot", was[1] > was[0] + 0.1,
             f"the first slot was not written: the scene's 120 plays (hat 200 ms {was[0]:.2f} / 250 ms {was[1]:.2f})"),
            ("slot overruns", overruns == 0, f"{overruns} overruns"),
        ]
        for case, ok, why in checks:
            print(f"  {'ok  ' if ok else 'FAIL'} {image_name} {case}: {why}")
            if not ok:
                failures.append(f"{image_name} {case}")
    print("all passed" if not failures else f"FAILED: {', '.join(failures)}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
