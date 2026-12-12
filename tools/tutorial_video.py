#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A tutorial film of ORRERY, played by a script in fm1-emu: the whole panel with its sound and a line of text under
it. Three films: a 45-second upright one of scene 3 from its strings alone to its filter closing (--film short,
with --view 3d; --wide lays it down, 1920x1080), and two tutorials: a factory backing and then a backing written from the empty scene (--film backing), or an ambient
scene shaped and played over, with a dedication to the sound of 1976 (--film ambient). No record or artist is named
in a film's text, as on the device.

    python3 tools/tutorial_video.py [--harbor ../fm1-harbor-proc] [--out build/tutorial/orrery-tutorial.mp4] [--until MS]

    uv run --with numpy --with playwright tools/tutorial_video.py --view 3d      (the FM-1 as fm1-emu's 3D model)

Needs fm1-emu's fm1-live (FM1_LIVE, or ~/work/fm1-emu/target/release/fm1-live), ffmpeg with libass, and the image
built with the module in it (README, Build). --view 3d also needs Google Chrome and the network (the model's page
loads three.js): the run is read off the flat panel (its screen, its lamps) and drawn again on the model, frame by
frame. Nothing is sent to a device."""
import argparse, os, re, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser()
ap.add_argument("--harbor", type=Path, default=ROOT.parent / "fm1-harbor-proc")
ap.add_argument("--out", type=Path, help="the film (build/tutorial/orrery-tutorial[-ambient][-3d].mp4)")
ap.add_argument("--until", type=int, help="stop the film here (ms): a short take to look at")
ap.add_argument("--film", choices=("backing", "ambient", "short"), default="backing",
                help="backing: a factory backing, then one written from the empty scene; ambient: scene 3's background shaped and played over")
ap.add_argument("--view", choices=("flat", "3d"), default="flat", help="the emulator's flat panel, or its 3D model of the FM-1")
ap.add_argument("--wide", action="store_true", help="--film short lying down, 1920x1080: the same 45 seconds as an ordinary video")
ap.add_argument("--emu", type=Path, default=Path.home() / "work" / "fm1-emu", help="an fm1-emu checkout (--view 3d: its web/panel3d.js and fm1.glb)")
a = ap.parse_args()
a.out = a.out or ROOT / "build" / "tutorial" / (("orrery-short" + ("-wide" if a.wide else "") if a.film == "short" else "orrery-tutorial" + ("-ambient" if a.film == "ambient" else "") + ("-3d" if a.view == "3d" else "")) + ".mp4")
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
F, G, A, B, C, D, E = 0, 2, 4, 6, 7, 9, 11       # the first octave's white keys; + 12 the next (the top key is G + 24)
ev, text = [], []


def press(ms, b, hold=160): ev.extend(((ms, f"{b}"), (ms + hold, f"{b}^")))
def key(ms, k, hold=400):
    assert 0 <= k <= 26, f"key {k}: the keyboard is 27 keys, F to G"
    ev.extend(((ms, f"{14 + k}"), (ms + hold, f"{14 + k}^")))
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


if a.film == "backing":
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
    tune(31000, [(A + 12, 500), (C + 12, 500), (D + 12, 1000), (C + 12, 500), (A + 12, 500), (G + 12, 1000)])
    say(36.5, 39.3, "PLAY again stops it")
    press(36800, PLAY)

    # ---- 2: a backing of one's own, from BLANK, in the manner of the mid-seventies' records: C minor, the rhythm
    # machine's two keys held together, the 2600's lead. (126 BPM once the tempo is set: a bar 1.905 s, a chord two bars.)
    # Every note here is this script's own: no record's tune is written in.
    Eb, Ab, Bb = 10, 3, 5
    say(39.5, 44.8, "Scene 16, BLANK, is empty. A backing of your own takes four moves")
    ev.append((40000, f"e{PRESETS}:10"))
    say(45.0, 49.8, "1. Chords: SEQ, then REC. Hold the keys of a chord")
    press(45200, SEQ); press(46300, REC)
    chord(47600, (C, Eb, G + 12))
    say(50.0, 58.8, "SELECT moves to the next box. Four chords: C minor, G minor, F minor, G")
    turn(49300, SELECT, 1); chord(50200, (G, Bb, D))
    turn(51900, SELECT, 1); chord(52800, (F, Ab, C))
    turn(54500, SELECT, 1); chord(55400, (G, B, D))
    turn(57000, SELECT, -3, 200); press(58000, REC)
    say(59.0, 67.3, "2. Bass: SEQ again. Each key writes a step and moves on; ARP writes a rest")
    press(59300, SEQ)
    line = [C, None, C + 12, C, G + 12, None, C + 12, None, C, None, C + 12, C, G + 12, Eb, G + 12, C + 12]
    for n, k in enumerate(line):
        if k is None: press(60800 + 380 * n, ARP, 120)
        else: key(60800 + 380 * n, k, 200)
    say(67.5, 71.4, "3. Drums: LFO, and OCT+ for the lever's B side. Hold Slow Rock and add Rock 2: both play")
    press(67800, LFO); press(68600, 1)
    ev.extend(((69300, f"{14 + D}"), (70300, f"{14 + E}"), (70600, f"{14 + E}^"), (71100, f"{14 + D}^")))
    say(71.6, 73.8, "KNOB1 is the tempo: 126")
    turn(71700, KNOB1, 13, 130)
    say(74.0, 79.8, "4. PLAY. Your chords, bass and drums go round. All of it can be changed while it plays")
    BAR = 1905
    press(74000, PLAY)                                # the chords from here: Cm, Gm, Fm, G, 3.81 s each
    say(80.0, 91.8, "GLO: the lead is yours. The soft one here; ALGORITHM picks another")
    press(80200, GLO)
    Q = BAR // 4
    at = lambda chords: 74000 + chords * 2 * BAR
    tune(at(2) + Q, [(F + 12, Q), (Ab + 12, Q), (C + 12, 2 * Q), (Ab + 12, Q), (F + 12, Q)])                 # F minor
    tune(at(3), [(G + 12, Q), (B + 12, Q), (D + 12, 4 * Q)])                                                # G
    tune(at(4), [(C + 12, Q), (Eb + 12, Q), (G + 24, 2 * Q), (Eb + 12, Q), (C + 12, 3 * Q)])                  # C minor
    say(92.0, 99.8, "GLO again: the PLAY page. SELECT to the LIFT, INTENSITY up")
    press(92200, GLO)
    turn(93400, SELECT, 1); turn(95200, KNOB1, 5)
    tune(at(5), [(G + 12, Q), (Bb + 12, Q), (D + 12, 2 * Q), (Bb + 12, Q), (G + 12, 3 * Q)])                  # G minor
    tune(at(6), [(F + 12, Q), (Ab + 12, Q), (C + 12, 2 * Q), (F + 24, Q), (C + 12, 3 * Q)])                   # F minor
    say(100.0, 106.3, "SAVE keeps it. The header says NOT SAVED YET until you do")
    tune(at(7), [(G + 12, Q), (B + 12, Q), (D + 12, 2 * Q), (G + 24, 4 * Q)])                                # G
    press(102500, SAVE)
    say(106.5, 113.3, "SEQ a third time is SECTIONS: what each section plays, and their order")
    press(106800, SEQ); press(107500, SEQ); press(108200, SEQ)
    say(113.5, 122.0, "Any backing can be changed the same way. The manual: A backing of your own")
    press(113800, GLO); press(114400, GLO)
    turn(115200, SELECT, 1)                           # the OUTRO
    tune(at(11), [(D + 12, 2 * Q), (B + 12, 2 * Q), (G + 12, 4 * Q)])                                       # G
    tune(at(12), [(C + 12, 4 * Q)])                                                                         # and home
    press(at(12) + 4 * Q + 100, PLAY)
    TOTAL = a.until or 124000

elif a.film == "short":
    # ---- forty-five seconds, upright: scene 3 from its strings alone (INTRO) to the rhythm machine (MAIN), the soft
    # lead, the LIFT and the filter closing. The film starts at START: the list and the scene's banner are not in it.
    # Its text is in the film's own seconds. (126 BPM: a bar 1.905 s, a chord two bars; Cm, Gm, Cm, Gm, F, Cm, Fm, G.)
    if a.view != "3d": raise SystemExit("--film short is made with --view 3d")
    Eb, Ab, Bb = 10, 3, 5
    CH, Q, START, GO = 3810, 476, 8600, 9000
    press(2000, HOME); ev.append((3000, f"e{PRESETS}:{ORRERY}")); press(4300, HOME)
    turn(5400, PRESETS, 2, 350)
    press(6500, GLO); turn(7000, SELECT, -1)          # the PLAY page; the INTRO before it starts
    press(GO, PLAY)
    at = lambda chord: GO + chord * CH
    say(0.2, 7.6, "Strings through a phaser, and air")
    turn(at(2) - 1500, SELECT, 1)                     # MAIN, from the bar line where the third chord starts
    say(7.8, 15.4, "The rhythm machine: a Beguine's low drums")
    say(15.6, 30.6, "A soft lead in a dotted echo")
    tune(at(4), [(C + 12, 4 * Q), (A + 12, 2 * Q), (F + 12, 2 * Q)])                             # F
    tune(at(5), [(G + 24, 3 * Q), (F + 24, Q), (Eb + 12, 2 * Q), (D + 12, Q), (C + 12, Q)])      # C minor
    tune(at(6), [(F + 24, 3 * Q), (Eb + 12, Q), (C + 12, 2 * Q), (Ab + 12, 2 * Q)])              # F minor
    tune(at(7), [(D + 12, 3 * Q), (C + 12, Q), (B + 12, 2 * Q), (G + 12, 2 * Q)])                # G
    turn(at(8) - 1500, SELECT, 1)                     # the LIFT, from the bar line
    say(30.8, 36.6, "The LIFT: everything, harder")
    tune(at(8), [(C + 12, 2 * Q), (Eb + 12, 2 * Q), (G + 24, 3 * Q), (F + 24, Q)])               # C minor
    tune(at(9), [(D + 12, 3 * Q), (Bb + 12, Q), (G + 12, 4 * Q)])                                # G minor
    say(36.8, 41.4, "One knob closes the filter")
    ev.append((START + 37000, f"{FX}")); turn(START + 37600, KNOB1, -46, 60)
    say(41.6, 45.0, "Out now for the FM-1 and the SMK-37")
    TOTAL = a.until or START + 45000

else:
    # ---- an ambient background shaped and played over: scene 3, AIRGLOW (126 BPM: a bar 1.905 s, a chord two bars;
    # its chords from PLAY: Cm, Gm, Cm, Gm, F, Cm, Fm, G). Every note here is this script's own.
    Eb, Ab, Bb = 10, 3, 5
    CH, Q = 3810, 476
    say(0.3, 5.8, "ORRERY on the FM-1: an ambient background\\Nin the sound of 1976, fifty years on")
    press(2000, HOME); ev.append((3000, f"e{PRESETS}:{ORRERY}")); press(4300, HOME)
    say(6.0, 11.5, "Scene 3, AIRGLOW. PLAY, and it plays by itself: eight chords round")
    turn(5600, PRESETS, 2, 350)
    press(8500, PLAY)
    at = lambda chord: 8500 + chord * CH
    say(11.7, 20.0, "EDIT: the strings. KNOB4 is their phaser, the heart of this sound")
    press(12000, EDIT); turn(14500, KNOB4, 5, 400)
    say(20.2, 30.0, "LFO: the rhythm machine, here a Beguine's low drums. A black key brings a part back, or takes it out")
    press(20500, LFO); key(23000, 17, 200); key(27000, 17, 200)                  # the high percussion in, and out again
    say(30.2, 38.0, "FX twice: the background. KNOB1 is the wind, KNOB3 the effects box")
    press(30500, FX); press(31300, FX); turn(32800, KNOB1, 4, 300); turn(35000, KNOB3, 3, 300)
    say(38.2, 47.0, "The keys play the effects box here: a rise, a sparkle, a gust of wind")
    key(39200, F, 300); key(41800, B, 300); key(44000, F + 1, 2200)
    say(47.2, 55.0, "FX twice more: echo and hall. SELECT picks the hall, KNOB1 the echo's repeats")
    press(47500, FX); press(48300, FX); turn(49800, SELECT, 3, 400); turn(52000, KNOB1, 2, 400)
    # the lead's phrases: long notes that fall by step after a held high one, a quarter 476 ms, the dotted echo
    # answering in the gaps. In the manner of the 1976 record's slow first parts; the notes are this script's own
    say(55.2, 67.5, "GLO: the lead, soft, in its echo. Long notes over the strings")
    press(55500, GLO)
    tune(at(13), [(G + 24, 3 * Q), (F + 24, Q), (Eb + 12, 2 * Q), (D + 12, Q), (C + 12, Q)])     # C minor
    tune(at(14), [(F + 24, 3 * Q), (Eb + 12, Q), (C + 12, 2 * Q), (Ab + 12, 2 * Q)])             # F minor
    tune(at(15), [(D + 12, 3 * Q), (C + 12, Q), (B + 12, 2 * Q), (G + 12, 2 * Q)])               # G
    say(67.7, 76.0, "SELECT: the run. One key plays a rise from itself")
    turn(67800, SELECT, 1)
    key(at(16) + 300, C, 1600); key(at(17) + 300, G, 1600)                       # C minor, G minor
    turn(75500, SELECT, -1)
    say(76.2, 86.0, "GLO again: the PLAY page. MOVEMENT is the slow sweeps and swells, SPACE the echo and the hall")
    press(76500, GLO); turn(78200, KNOB2, 4, 300); turn(81000, KNOB4, 4, 300)
    say(86.2, 98.0, "SELECT asks for a section. The LIFT brings everything in, harder")
    turn(86500, SELECT, 1)
    tune(at(21), [(C + 12, 2 * Q), (Eb + 12, 2 * Q), (G + 24, 3 * Q), (F + 24, Q)])              # C minor
    tune(at(22), [(Eb + 12, 2 * Q), (C + 12, 2 * Q), (Ab + 12, 4 * Q)])                          # F minor
    say(98.2, 108.0, "Hold FX and turn KNOB1: a filter closes over everything, and opens again")
    # (a click is 15 of the filter's 990: forty-four take it down to a third, dark but not gone)
    ev.append((99300, f"{FX}")); turn(100000, KNOB1, -44, 60); turn(103400, KNOB1, 44, 60); ev.append((106500, f"{FX}^"))
    say(108.2, 115.0, "SAVE keeps the scene as you left it")
    press(109000, SAVE)
    say(115.2, 126.0, "SELECT to the OUTRO: the strings and the air alone")
    turn(115500, SELECT, 1)
    tune(at(29), [(Eb + 12, 3 * Q), (D + 12, Q), (C + 12, 4 * Q)])                               # C minor
    tune(at(30), [(Ab + 12, 4 * Q), (F + 12, 4 * Q)])                                            # F minor
    tune(at(31), [(G + 12, 5 * Q)])                                                              # G
    say(126.2, 133.5, "The sound of 1976, fifty years on")
    press(130200, PLAY)
    TOTAL = a.until or 134500

if a.film != "short":
    if a.wide: raise SystemExit("--wide is --film short lying down")
    START = 0
ev = sorted(e for e in ev if e[0] < TOTAL)
keys = ",".join(f"{ms}:{what}" for ms, what in ev)


def stamp(s): return f"{int(s // 3600)}:{int(s // 60 % 60):02d}:{s % 60:05.2f}"


a.out.parent.mkdir(parents=True, exist_ok=True)
SIZE = (1920, 1080) if a.wide else (1080, 1920) if a.film == "short" else (1280, 960) if a.view == "flat" else (1920, 1380)   # the picture with the text's band under it
PANEL_W, PANEL_X, PANEL_Y = (1340, 290, 128) if a.wide else (SIZE[0], 0, 560 if a.film == "short" else 0)   # the panel in it: how wide, and where
BACK = ("#101114", "#101114") if a.film == "short" else ("#2a2c30", "#0b0b0d")


def subtitles(wd):
    ass = wd / "text.ass"
    big = SIZE[0] / 1280
    head = "Format: Name, Fontname, Fontsize, PrimaryColour, OutlineColour, BackColour, Bold, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV\n"
    said = [(s_, e, line) for s_, e, line in text if s_ * 1000 < TOTAL - START]
    if a.wide:                                                  # the name and its line over the panel, the text under it
        end = (TOTAL - START) / 1000
        styles = ("Style: name,Helvetica Neue,84,&H003C96FF,&H00000000,&H00000000,1,1,0,0,7,70,70,34\n"
                  "Style: under,Helvetica Neue,40,&H0082CDEB,&H00000000,&H00000000,0,1,0,0,9,70,70,62\n"
                  "Style: line,Helvetica Neue,46,&H00FFFFFF,&H00000000,&H00000000,0,1,0,0,2,60,60,30\n")
        events = (f"Dialogue: 0,{stamp(0)},{stamp(end)},name,ORRERY 2.0\n"
                  f"Dialogue: 0,{stamp(0)},{stamp(end)},under,the sound of 1976, fifty years on\n")
    elif a.film == "short":
        end = (TOTAL - START) / 1000
        styles = ("Style: name,Helvetica Neue,150,&H003C96FF,&H00000000,&H00000000,1,1,0,0,8,40,40,170\n"
                  "Style: under,Helvetica Neue,52,&H0082CDEB,&H00000000,&H00000000,0,1,0,0,8,40,40,350\n"
                  "Style: line,Helvetica Neue,62,&H00FFFFFF,&H00000000,&H00000000,0,1,0,0,8,60,60,1400\n")
        events = (f"Dialogue: 0,{stamp(0)},{stamp(end)},name,ORRERY 2.0\n"
                  f"Dialogue: 0,{stamp(0)},{stamp(end)},under,the sound of 1976, fifty years on\n")
    else:
        styles = f"Style: line,Helvetica Neue,{34 * big:.0f},&H0082CDEB,&H00000000,&H00000000,0,1,0,0,2,40,40,{36 * big:.0f}\n"
        events = ""
    ass.write_text(f"[Script Info]\nScriptType: v4.00+\nPlayResX: {SIZE[0]}\nPlayResY: {SIZE[1]}\nWrapStyle: 0\n\n[V4+ Styles]\n" + head + styles
                   + "\n[Events]\nFormat: Layer, Start, End, Style, Text\n" + events
                   + "".join(f"Dialogue: 0,{stamp(s_)},{stamp(e)},line,{line}\n" for s_, e, line in said))
    return ass


def flat(wd, silent):
    """the emulator's own panel, straight into the encoder"""
    ass = subtitles(wd)
    emu = subprocess.Popen([str(live), "--bin", str(image), "--shot", str(TOTAL), "--record", "-"], cwd=wd, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, env=dict(os.environ, FM1_BENCH_KEYS=keys))
    enc = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "image2pipe", "-c:v", "ppm", "-framerate", "62.5", "-i", "-",
                          "-vf", f"fps=30,pad={SIZE[0]}:{SIZE[1]}:0:0:black,subtitles={ass.name}", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "20",
                          str(silent)], cwd=wd, stdin=emu.stdout)
    err = emu.stderr.read().decode(errors="replace")
    if emu.wait() or enc.returncode:
        raise SystemExit("the film was not made:\n" + err[-800:])
    return err


PAGE = """<!doctype html><meta charset="utf-8"><style>html,body{margin:0;background:#000}#panel3d{display:block;width:1280px;height:820px}</style>
<div id="flat"></div><script type="module">
import { panel3d } from "./panel3d.js";
const v = await panel3d(document.getElementById("flat"));
const comp = document.createElement("canvas"), screens = new Map();
let last = "", shown = -1;
window.frame = async (f) => {                       // -> a JPEG of the model as f has it, or null: as the frame before
  const now = JSON.stringify([f.down, f.leds, f.enc]);
  if (now === last && f.lcd === shown) return null;
  if (f.lcd !== shown) {
    if (!screens.has(f.lcd)) screens.set(f.lcd, new Uint16Array(await (await fetch(`lcd_${f.lcd}.bin`)).arrayBuffer()));
    v.lcd(screens.get(f.lcd));
    shown = f.lcd;
  }
  last = now;
  v.draw({ down: f.down, leds: f.leds, encClicks: f.enc, pot: 700 });
  comp.width = v.canvas.width; comp.height = v.canvas.height;
  const c = comp.getContext("2d"), g = c.createLinearGradient(0, 0, 0, comp.height);
  g.addColorStop(0, "BACK0"); g.addColorStop(1, "BACK1");
  c.fillStyle = g; c.fillRect(0, 0, comp.width, comp.height);
  c.drawImage(v.canvas, 0, 0);
  return comp.toDataURL("image/jpeg", 0.93);
};
window.ready = true;
</script>"""
# the flat panel's layout (fm1-emu, crates/fm1-live/src/panel.rs) and its default theme's colours: where a lamp is read
LCD_X, LCD_Y, AMBER, GREEN = 370, 42, (0xf2, 0xa3, 0x3a), (0x62, 0xd3, 0x6e)
BTN = {0: (62, 398, 112, 44), 1: (186, 398, 112, 44)}
for r, row in enumerate(((2, 3, 4, 5, 6, 7), (8, 9, 10, 11, 12, 13))):
    for i, b in enumerate(row): BTN[b] = (906 + i * 58, 232 + r * 76, 50, 64)
KEY = {}
for i, n in enumerate((0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26)): KEY[14 + n] = (61 + i * 73, 680, 62, 106)
for n, after in ((1, 0), (3, 1), (5, 2), (8, 4), (10, 5), (13, 7), (15, 8), (17, 9), (20, 11), (22, 12), (25, 14)):
    KEY[14 + n] = (61 + (after + 1) * 73 - 5 - 31, 574, 62, 94)
ENC_OF = {0: 0, 6: 1, 1: 2, 2: 3, 3: 4, 4: 5, 5: 6}            # the script's encoder -> the model's knob


def model(wd, silent):
    """the run read off the flat panel, then drawn on fm1-emu's 3D model in Chrome, a frame at a time"""
    import base64, functools, http.server, shutil, threading
    import numpy as np
    from playwright.sync_api import sync_playwright
    web = wd / "web"; web.mkdir()
    for f in ("panel3d.js", "fm1.glb"): shutil.copy(a.emu / "web" / f, web / f)
    (web / "film.html").write_text(PAGE.replace("BACK0", BACK[0]).replace("BACK1", BACK[1]))

    def lit(c, base, tint, full):                               # how far a pixel has gone from its colour to the lamp's
        d = np.array(tint, float) - base
        return float(np.clip(np.dot(np.array(c, float) - base, d) / np.dot(d, d) / full, 0, 1))
    def mix(x, y, t): return np.array(x, float) * (1 - t) + np.array(y, float) * t
    rgb = lambda v: ((v >> 16) & 255, (v >> 8) & 255, v & 255)
    btn_base, key_base = mix(rgb(0x4B4E54), rgb(0x3B3D42), 6 / 64), mix(rgb(0x6a5557), rgb(0x4f3f42), 0.5)

    # ---- the run: every second frame of the flat panel (32 ms), its screen and its lamps
    emu = subprocess.Popen([str(live), "--bin", str(image), "--shot", str(TOTAL), "--record", "-"], cwd=wd, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, env=dict(os.environ, FM1_BENCH_KEYS=keys))
    frames, screens, n = [], {}, 0
    while True:
        head = emu.stdout.readline()
        if not head: break
        w, h = map(int, emu.stdout.readline().split()); emu.stdout.readline()
        buf = emu.stdout.read(w * h * 3)
        if len(buf) < w * h * 3: break
        n += 1
        if n % 2: continue
        im = np.frombuffer(buf, np.uint8).reshape(h, w, 3)
        px = im[LCD_Y:LCD_Y + 480:2, LCD_X:LCD_X + 480:2].astype(np.uint16)
        lcd = ((px[:, :, 0] >> 3) << 11 | (px[:, :, 1] >> 2) << 5 | px[:, :, 2] >> 3).astype("<u2").tobytes()
        k = screens.setdefault(lcd, len(screens))
        if k == len(screens) - 1 and not (web / f"lcd_{k}.bin").exists(): (web / f"lcd_{k}.bin").write_bytes(lcd)
        leds = [0.0] * 41
        for b, (x, y, bw, bh) in BTN.items(): leds[b] = round(lit(im[y + 6, x + bw // 2], btn_base, GREEN if b == 12 else AMBER, 0.84), 2)
        for kk, (x, y, kw, kh) in KEY.items(): leds[kk] = round(lit(im[y + kh // 2, x + kw // 2 - 14], key_base, AMBER, 0.9) / 0.6, 2)
        # (the model glows more for the same level than the flat panel's tint does: the dim "you can press this" stays dim)
        frames.append({"ms": n * 16, "lcd": k, "leds": [round(min(1.0, v) ** 1.6, 2) for v in leds]})
    err = emu.stderr.read().decode(errors="replace")
    if emu.wait(): raise SystemExit("fm1-live failed:\n" + err[-800:])
    # what is held and how far each knob is turned comes from the script itself
    down, enc, at = [0] * 41, [0] * 7, 0
    for f in frames:
        while at < len(ev) and ev[at][0] <= f["ms"]:
            what = ev[at][1]; at += 1
            if what.startswith("e"): e, c = what[1:].split(":"); enc[ENC_OF[int(e)]] += int(c)
            else: down[int(what.rstrip("^"))] = 0 if what.endswith("^") else 1
        f["down"], f["enc"] = list(down), list(enc)
    print(f"{len(frames)} frames, {len(screens)} screens; drawing the model", flush=True)

    # ---- the model, in Chrome
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *args): pass
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(web)))
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    ass = subtitles(wd)
    enc_p = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "image2pipe", "-c:v", "mjpeg", "-framerate", "31.25", "-i", "-",
                              "-vf", f"fps=30,scale={PANEL_W}:-2,pad={SIZE[0]}:{SIZE[1]}:{PANEL_X}:{PANEL_Y}:color={BACK[1] if PANEL_Y else 'black'},subtitles={ass.name}", "-c:v", "libx264",
                              "-pix_fmt", "yuv420p", "-crf", "20", str(silent)], cwd=wd, stdin=subprocess.PIPE)
    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="chrome", headless=True, args=["--use-angle=metal", "--enable-webgl", "--ignore-gpu-blocklist"])
        page = browser.new_page(viewport={"width": 1280, "height": 820}, device_scale_factor=1.5)
        page.on("pageerror", lambda e: print("page:", e))
        page.goto(f"http://127.0.0.1:{srv.server_address[1]}/film.html")
        page.wait_for_function("window.ready === true", timeout=60000)
        jpg = None
        for i, f in enumerate(frames):
            got = page.evaluate("f => window.frame(f)", {k: f[k] for k in ("lcd", "leds", "down", "enc")})
            if got: jpg = base64.b64decode(got.split(",", 1)[1])
            if f["ms"] >= START: enc_p.stdin.write(jpg)
        browser.close()
    enc_p.stdin.close()
    if enc_p.wait(): raise SystemExit("ffmpeg could not make the picture")
    srv.shutdown()
    return err


with tempfile.TemporaryDirectory() as wd:
    wd = Path(wd); (wd / "work").mkdir()
    silent = wd / "silent.mp4"
    err = (flat if a.view == "flat" else model)(wd, silent)
    # (the audio is 24 MHz / 544 = 44117.6 Hz: tagged so, resampled for the AAC; bench_video.sh of fm1-emu). The
    # module's level leaves headroom for the device's output: the film is raised so its loudest sample is at -2 dB
    raw = ["-f", "s16le", "-ar", "44118", "-ac", "2", "-ss", f"{START / 1000:.3f}", "-i", str(wd / "work" / "audio.raw")]
    fade = f",afade=t=out:st={(TOTAL - START) / 1000 - 2.2:.1f}:d=2.2" if a.film == "short" else ""
    r = subprocess.run(["ffmpeg", "-hide_banner", *raw, "-af", "volumedetect", "-f", "null", "-"], capture_output=True, text=True)
    m = re.search(r"max_volume: (-?[0-9.]+) dB", r.stderr)
    gain = max(0.0, -2.0 - float(m.group(1))) if m else 0.0
    r = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(silent), *raw, "-af", f"volume={gain:.1f}dB{fade}",
                        "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-ar", "44100", "-shortest", str(a.out)])
    if r.returncode: raise SystemExit("ffmpeg could not add the sound")
    print("\n".join(l for l in err.splitlines() if "overrun" in l or "halt" in l))
print(a.out, f"{a.out.stat().st_size / 1e6:.1f} MB, {TOTAL / 1000:.0f} s, the sound raised {gain:.1f} dB")
