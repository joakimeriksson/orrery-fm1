#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A tutorial film of ORRERY, played by a script in fm1-emu: the whole panel with its sound and a line of text under
it. A factory backing first, then a backing written from the empty scene.

    python3 tools/tutorial_video.py [--harbor ../fm1-harbor-proc] [--out build/tutorial/orrery-tutorial.mp4] [--until MS]

Needs fm1-emu's fm1-live (FM1_LIVE, or ~/work/fm1-emu/target/release/fm1-live), ffmpeg with libass, and the image
built with the module in it (README, Build). Nothing is sent to a device."""
import argparse, os, re, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument("--harbor", type=Path, default=ROOT.parent / "fm1-harbor-proc")
ap.add_argument("--out", type=Path, default=ROOT / "build" / "tutorial" / "orrery-tutorial.mp4")
ap.add_argument("--until", type=int, help="stop the film here (ms): a short take to look at")
a = ap.parse_args()
harbor = a.harbor.resolve()
sys.path.insert(0, str(harbor / "tools"))
import hbmod  # noqa: E402
image = harbor / "build" / "fm1-dock_xip.bin"
img = image.read_bytes(); names = []
for i in range(32):
    magic, at, size, _ = struct.unpack_from("<IIII", img, 0x30000 + 16 * i)
    if magic != 0x544F4C53: break
    names.append(hbmod.parse(img[at - 0x02000000:at - 0x02000000 + size])[0]["name"])
ORRERY = 1 + names.index("ORRERY")
live = Path(os.environ.get("FM1_LIVE", Path.home() / "work/fm1-emu/target/release/fm1-live"))

# the panel's controls as the emulator's script numbers them (CLAUDE.md), the keys from the left: F is 0
FX, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13
SELECT, ALGORITHM, KNOB1, KNOB2, KNOB3, KNOB4, PRESETS = range(7)
F, G, A, B, C, D, E = 0, 2, 4, 6, 7, 9, 11       # the first octave's white keys; + 12 the next
ev, text = [], []


def press(ms, b, hold=160): ev.extend(((ms, f"{b}"), (ms + hold, f"{b}^")))
def key(ms, k, hold=400): ev.extend(((ms, f"{14 + k}"), (ms + hold, f"{14 + k}^")))
def turn(ms, e, clicks, every=280):
    for n in range(abs(clicks)): ev.append((ms + n * every, f"e{e}:{1 if clicks > 0 else -1}"))
def chord(ms, keys, hold=900):
    for n, k in enumerate(keys): ev.extend(((ms + 60 * n, f"{14 + k}"), (ms + hold + 20 * n, f"{14 + k}^")))
def say(start, end, line): text.append((start, end, line))
def tune(ms, notes):
    """notes: (key, length in ms) one after the other; None is a rest"""
    for k, length in notes:
        if k is not None: key(ms, k, length - 60)
        ms += length
    return ms


# ---- 1: the list, a factory backing (HIGH CLOUDS: 120 BPM, a bar 2 s, a chord two bars)
say(0.3, 5.8, "ORRERY on the FM-1: play a backing, then write one of your own")
press(2000, HOME); ev.append((3000, f"e{PRESETS}:{ORRERY}")); press(4300, HOME)
say(6.0, 10.3, "PRESETS picks a scene. Scenes 6 to 10 and 15 are backings: they play by themselves")
turn(6400, PRESETS, 5, 330)
say(10.5, 15.3, "PLAY starts it: strings, bass and the rhythm machine, four chords round")
press(11000, PLAY)
say(15.5, 23.3, "The keys are the lead. Play over it")
tune(15000, [(E + 12, 1000), (A + 12, 1000), (G + 12, 500), (E + 12, 1500), (C + 12, 1000), (A + 12, 1000), (G + 12, 500), (E + 12, 1500)])
say(23.5, 29.3, "GLO again is the PLAY page. Its four knobs build the backing up and bring it down")
press(23600, GLO)
turn(25000, KNOB1, 5)
say(29.5, 36.3, "SELECT asks for a section: INTRO, MAIN, LIFT, OUTRO. It changes on the bar line")
turn(29800, SELECT, 1)
tune(31000, [(A + 12, 500), (C + 24, 500), (D + 24, 1000), (C + 24, 500), (A + 12, 500), (G + 12, 1000)])
say(36.5, 39.3, "PLAY again stops it")
press(36800, PLAY)

# ---- 2: a backing of one's own, from BLANK (100 BPM: a bar 2.4 s, a chord two bars)
say(39.5, 44.8, "Scene 16, BLANK, is empty. A backing of your own takes four moves")
ev.append((40000, f"e{PRESETS}:10"))
say(45.0, 49.8, "1. Chords: SEQ, then REC. Hold the keys of a chord")
press(45200, SEQ); press(46300, REC)
chord(47600, (A, C, E))
say(50.0, 58.8, "SELECT moves to the next box. Four chords: A minor, F, C, G")
turn(49300, SELECT, 1); chord(50200, (F, A, C))
turn(51900, SELECT, 1); chord(52800, (C, E, G + 12))
turn(54500, SELECT, 1); chord(55400, (G, B, D))
turn(57000, SELECT, -3, 200); press(58000, REC)
say(59.0, 67.3, "2. Bass: SEQ again. Each key writes a step and moves on; ARP writes a rest")
press(59300, SEQ)
line = [A, None, A, E, A + 12, None, E, C, A, None, A, E, A + 12, E, C, E]
for n, k in enumerate(line):
    if k is None: press(60800 + 380 * n, ARP, 120)
    else: key(60800 + 380 * n, k, 200)
say(67.5, 73.3, "3. Drums: LFO, then a white key picks a rhythm. Hold one and add a second")
press(67800, LFO)
ev.extend(((69300, f"{14 + E}"), (70500, f"{14 + D}"), (70800, f"{14 + D}^"), (71300, f"{14 + E}^")))
say(73.5, 79.8, "4. PLAY. Your chords, bass and drums go round. All of it can be changed while it plays")
press(74000, PLAY)
say(80.0, 91.8, "GLO: the lead is yours")
press(80200, GLO)
t = tune(81600, [(E + 12, 600), (A + 12, 600), (C + 24, 1200), (A + 12, 600), (G + 12, 600), (E + 12, 1200),
                 (D + 12, 600), (E + 12, 600), (G + 12, 1200), (E + 12, 600), (D + 12, 600), (C + 12, 1200)])
say(92.0, 99.8, "GLO again: the PLAY page. SELECT to the LIFT, INTENSITY up")
press(92200, GLO)
turn(93400, SELECT, 1); turn(95200, KNOB1, 5)
tune(96800, [(A + 12, 600), (C + 24, 600), (D + 24, 600), (E + 24, 1200), (D + 24, 600), (C + 24, 600), (A + 12, 1200)])
say(100.0, 106.3, "SAVE keeps it. The header says NOT SAVED YET until you do")
press(102500, SAVE)
say(106.5, 113.3, "SEQ a third time is SECTIONS: what each section plays, and their order")
press(106800, SEQ); press(107500, SEQ); press(108200, SEQ)
say(113.5, 121.5, "Any backing can be changed the same way. The manual: A backing of your own")
press(113800, GLO); press(114400, GLO)
turn(115200, SELECT, 1)                           # the OUTRO
tune(116000, [(E + 12, 1200), (C + 12, 1200), (A, 2400)])
press(120500, PLAY)
TOTAL = a.until or 123000

ev = sorted(e for e in ev if e[0] < TOTAL)
keys = ",".join(f"{ms}:{what}" for ms, what in ev)


def stamp(s): return f"{int(s // 3600)}:{int(s // 60 % 60):02d}:{s % 60:05.2f}"


a.out.parent.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as wd:
    wd = Path(wd); (wd / "work").mkdir()
    ass = wd / "text.ass"
    ass.write_text("[Script Info]\nScriptType: v4.00+\nPlayResX: 1280\nPlayResY: 960\n\n[V4+ Styles]\n"
                   "Format: Name, Fontname, Fontsize, PrimaryColour, OutlineColour, BackColour, Bold, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV\n"
                   "Style: line,Helvetica Neue,34,&H0082CDEB,&H00000000,&H00000000,0,1,0,0,2,40,40,36\n\n[Events]\n"
                   "Format: Layer, Start, End, Style, Text\n"
                   + "".join(f"Dialogue: 0,{stamp(s)},{stamp(e)},line,{line}\n" for s, e, line in text if s * 1000 < TOTAL))
    silent = wd / "silent.mp4"
    emu = subprocess.Popen([str(live), "--bin", str(image), "--shot", str(TOTAL), "--record", "-"], cwd=wd, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, env=dict(os.environ, FM1_BENCH_KEYS=keys))
    enc = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "image2pipe", "-c:v", "ppm", "-framerate", "62.5", "-i", "-",
                          "-vf", f"fps=30,pad=1280:960:0:0:black,subtitles={ass.name}", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "20",
                          str(silent)], cwd=wd, stdin=emu.stdout)
    err = emu.stderr.read().decode(errors="replace")
    if emu.wait() or enc.returncode:
        raise SystemExit("the film was not made:\n" + err[-800:])
    # (the audio is 24 MHz / 544 = 44117.6 Hz: tagged so, resampled for the AAC; bench_video.sh of fm1-emu). The
    # module's level leaves headroom for the device's output: the film is raised so its loudest sample is at -2 dB
    raw = ["-f", "s16le", "-ar", "44118", "-ac", "2", "-i", str(wd / "work" / "audio.raw")]
    r = subprocess.run(["ffmpeg", "-hide_banner", *raw, "-af", "volumedetect", "-f", "null", "-"], capture_output=True, text=True)
    m = re.search(r"max_volume: (-?[0-9.]+) dB", r.stderr)
    gain = max(0.0, -2.0 - float(m.group(1))) if m else 0.0
    r = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(silent), *raw, "-af", f"volume={gain:.1f}dB",
                        "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-ar", "44100", "-shortest", str(a.out)])
    if r.returncode: raise SystemExit("ffmpeg could not add the sound")
    print("\n".join(l for l in err.splitlines() if "overrun" in l or "halt" in l))
print(a.out, f"{a.out.stat().st_size / 1e6:.1f} MB, {TOTAL / 1000:.0f} s, the sound raised {gain:.1f} dB")
