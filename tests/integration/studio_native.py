#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""STUDIO (module/studio.c, decision 011) in the module itself, natively (tools/render_setups.c, as
tests/integration/backing_native.py): its controls pressed as the panel presses them, its screens read from the
host's text calls, the band heard.

  - a short HOME opens STUDIO on LIVE; a HOME held as for the dock's list does not
  - PLAY in STUDIO starts the band; an edit there is heard: the bass's steps cleared, the bass is gone
  - a short HOME again: PERFORM as it was (its screen, the setup's sound: the bass back); STUDIO again: its edit back
  - a scene upload while STUDIO is open is refused as busy

    python3 tests/integration/studio_native.py"""
import array, math, os, re, subprocess, sys, tempfile, wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tests" / "integration")); sys.path.insert(0, str(ROOT / "tools"))
import part_iv  # noqa: E402
from backing_native import BIN, build, check  # noqa: E402
import backing_native  # noqa: E402


def render(seconds, script, setup=2, part=-1, env=None):
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "a.wav"
        r = subprocess.run([str(BIN), str(setup), str(seconds), str(out), str(part), script, "-vv"], capture_output=True, text=True, env=env)
        if r.returncode: raise SystemExit(f"render_setups failed: {r.stderr[-400:]}")
        w = wave.open(str(out))
        pcm = array.array("h", w.readframes(w.getnframes()))
    return [(pcm[i] + pcm[i + 1]) / 2 for i in range(0, len(pcm), 2)], w.getframerate(), r.stderr


def dumps(seconds, script, at):                 # the session's settings at those times (tools/render_setups.c)
    r = subprocess.run([str(BIN), "2", str(seconds), "/dev/null", "-1", script], capture_output=True, text=True,
                       env={**os.environ, "ORRERY_DUMP": ",".join(str(ms) for ms in at)})
    if r.returncode: raise SystemExit(f"render_setups failed: {r.stderr[-400:]}")
    return [d.split("END")[0].split("\n", 1)[1] for d in r.stdout.split("DUMP ")[1:]]


def texts(log, t0=0, t1=1 << 30):
    return [(int(ms), s) for ms, s in re.findall(r"^\s*(\d+) text\s+\d+,\s*\d+ (.*)$", log, re.M) if t0 <= int(ms) < t1]


def level(x, sr, a, b):
    seg = x[int(a * sr):int(b * sr)]
    return math.sqrt(sum(v * v for v in seg) / max(1, len(seg)))


def low(x, sr, a, b, hz=180.0):                    # the bass's band: a one-pole low-pass, its level
    k = 1.0 - math.exp(-2.0 * math.pi * hz / sr)
    y, acc, n = 0.0, 0.0, 0
    for v in x[int(a * sr):int(b * sr)]:
        y += k * (v - y); acc += y * y; n += 1
    return math.sqrt(acc / max(1, n))


def main():
    build()
    # in at 0.2 s; PLAY 0.5 s; SEQ (the bass's A) 1.0; the bass's sixteen steps toggled 1.5 .. 3.1 (keys 0..15: a
    # step with a note goes to a rest, a rest gets one: the line changes either way) and, to be sure of silence,
    # the PATTERN row's length to 1 and that step a rest; out at 8 s
    keys = "200:b8,300:b8^,500:b12,560:b12^,1000:b11,1060:b11^"
    held = "9000:b8,10700:b8^"
    _, _, log = render(12, keys + ",8000:b8,8100:b8^," + held)
    shown = texts(log)
    check(any(s.startswith("STUDIO LIVE") for ms, s in shown if 300 <= ms < 1000), "a short HOME opens STUDIO on LIVE")
    check(any(s.startswith("STUDIO BASS A") for ms, s in shown if 1000 <= ms < 8000), "SEQ: the bass's steps")
    check(any("PRESETS: SETUP" in s for ms, s in shown if 8100 <= ms < 9000), "a short HOME: PERFORM's screen again")
    check(not any(s.startswith("STUDIO") for ms, s in shown if ms >= 8100), "HOME held 1.7 s does not open STUDIO")

    # the bass heard, then gone: STUDIO's pattern edit reaches the band (the bass's A cleared on the EDIT row:
    # SEL x4 to EDIT, KNOB1 to CLEAR, REC), then PERFORM's setup back with its bass
    clear = ("2000:b3,2050:b3^,2100:b3,2150:b3^,2200:b3,2250:b3^,2300:b3,2350:b3^,2400:e2:2,2600:b13,2650:b13^")
    # the bass alone (the harness's part 0: the pads mute the rest before the script)
    audio, sr, log = render(12, keys + "," + clear + ",6000:b8,6100:b8^,6500:b12,6560:b12^", part=0)
    shown = texts(log)
    cleared = [s for ms, s in shown if 2400 <= ms < 3000]
    before, after, back = level(audio, sr, 1.0, 2.0), level(audio, sr, 5.0, 6.0), level(audio, sr, 8.0, 11.0)   # (at the bar line)
    check(any("CLEAR" in s for s in cleared), f"the EDIT row offers CLEAR ({[s for s in cleared][:4]})")
    check(after < before * 0.1, f"the bass's A cleared in STUDIO, on the next bar line: RMS {before:.0f} -> {after:.0f}")
    check(back > before * 0.6, f"PERFORM again (PLAY): the setup's bass back, {back:.0f}")
    # STUDIO again on the same setup: its project comes back (the editor resynced), the bass cleared again
    audio, sr, log = render(12, keys + "," + clear + ",6000:b8,6100:b8^,6500:b12,6560:b12^,7500:b8,7600:b8^,8000:b12,"
                                "8060:b12^,8200:b12,8260:b12^", part=0)
    again, reopened = level(audio, sr, 6.6, 7.4), level(audio, sr, 9.0, 11.0)
    check(again > before * 0.6 and reopened < before * 0.1 and any(ms >= 7600 and s.startswith("STUDIO BASS")
          for ms, s in texts(log)), f"STUDIO again: its edit back (PERFORM {again:.0f}, STUDIO again {reopened:.0f})")
    audio, sr, _ = render(12, keys + "," + clear)
    check(level(audio, sr, 5.0, 6.0) > 300, f"the rest of the band plays on ({level(audio, sr, 5.0, 6.0):.0f})")
    # leaving brings back everything STUDIO changed, PERFORM's own settings and the rest (each sound's every
    # parameter, the inserts, the echo, the master, the sends, the bypasses): the same as a round trip without edits
    def pr(b, t): return f"{t}:b{b},{t + 60}:b{b}^"
    edits = ",".join([pr(5, 1000), pr(5, 1100), "1300:e2:5,1350:e3:-4,1400:e4:6",      # the box's sound
                      pr(7, 1500), "1550:e1:1,1600:e2:7",                                # the lead: the Synthex, edited
                      pr(6, 1650), "1700:e1:1,1750:e3:5",                                # the strings: the ENSEMBLE, edited
                      pr(2, 1800), "1850:e5:8,1900:e0:-9,1950:e4:6",                     # MIX: the bass's sends
                      pr(2, 2000), "2100:e0:2,2150:e6:1,2200:e2:5,2250:e3:5",           # INSERTS: the warm filter on, edited
                      pr(2, 2500), "2600:e2:4,2650:e3:4,2700:e4:3,2750:e5:3",           # RETURNS: the echo
                      pr(2, 2900), "3000:e4:2,3050:e2:-5,3100:e6:1"])                    # MASTER: type, cutoff, on
    trip = pr(8, 500) + "," + pr(8, 4000)
    plain, edited = dumps(8, trip, [6000]), dumps(8, trip + "," + edits, [6000])
    inside = dumps(8, trip + "," + edits, [3900])
    differ = [(a, b) for a, b in zip(plain[0].splitlines(), edited[0].splitlines()) if a != b]
    check(inside[0] != plain[0] and not differ,
          f"leaving restores every setting STUDIO changed ({len(differ)} lines differ from a round trip without edits"
          + (f": {differ[0][0][:60]} / {differ[0][1][:60]}" if differ else "") + ")")
    away = dumps(13, trip + "," + edits + ",6000:e6:1,8000:e6:-1", [12000])
    still = dumps(13, trip + ",6000:e6:1,8000:e6:-1", [12000])
    check(away == still, "and after another setup and back")

    # a control held across HOME: PERFORM's held state let go (the gust held on PARTS into STUDIO, let go there;
    # FX held into STUDIO: back in PERFORM, KNOB1 is its page's again, not the master filter)
    parts = "600:b2,650:b2^,700:b2,750:b2^"
    gust, sr, _ = render(14, parts + ",1000:k1,1500:b8,1600:b8^,2000:k1^,3000:b8,3100:b8^")
    calm, _, _ = render(14, parts + ",1500:b8,1600:b8^,3000:b8,3100:b8^")
    check(level(gust, sr, 10, 14) < level(calm, sr, 10, 14) * 1.5 + 20,
          f"the gust held into STUDIO is let go ({level(gust, sr, 10, 14):.0f}, without it {level(calm, sr, 10, 14):.0f})")
    fx = dumps(5, "1000:b2,1200:b8,1260:b8^,1600:b2^,2500:b8,2560:b8^,3500:e2:-10", [3400, 4500])
    master = [next(l for l in d.splitlines() if l.startswith(f"base 17:")) for d in fx]
    check(master[0] == master[1], "FX held into STUDIO: KNOB1 in PERFORM after it leaves the master filter alone")

    with tempfile.TemporaryDirectory() as d:
        scene = Path(d) / "part-iv.orrery"
        part_iv.export_scene(BIN, scene)
        env = {**os.environ, "ORRERY_SCENE": str(scene), "ORRERY_RECORD_OUT": str(Path(d) / "saved")}
        _, _, log = render(4, "200:b8,300:b8^,1000:import,2000:b8,2100:b8^,3000:import", env=env)
        check("scene import: 3" in log and "scene import: 0" in log,
              "a scene upload while STUDIO is open is busy; after it, taken")
    print("all passed" if not backing_native.failed else f"FAILED: {backing_native.failed}")
    return 1 if backing_native.failed else 0


if __name__ == "__main__":
    sys.exit(main())
