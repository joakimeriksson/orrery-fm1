#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fits the CS-80's panel (instruments/cs80.c) to recordings of single notes, by their harmonics over time.

  uv run --with numpy tools/cs80_match.py DIR [--like TEXT] [--notes 45,57,69]    a folder of WAVs, one note each; the
        MIDI note and velocity are read from the name ("... 57 (A3) - vel 127", "...-57-a3-vel-127.wav")
  uv run --with numpy tools/cs80_match.py --self-test                             finds panels it made itself

One channel is fitted (a CS-80 tone preset is one). The recordings are measured, never copied: what comes out is a
panel's numbers. The printed error is the mean difference of the harmonics, dB, over all notes and moments; the same
for BLADE BRASS's first channel stands beside it as the start."""
import argparse
import ctypes
import json
import os
import re
import subprocess
import sys
import tempfile
import wave
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
LIB = ROOT / "build/cs80_match.dylib"
SCOPE = ROOT.parent / "specscope/target/release/specscope"
SR = 44100
CHAN = "feet wave pw pwm pwm_spd noise sine vcf_lv level hp_cut hp_res lp_cut lp_res f_il f_al f_a f_d f_r v_a v_d v_s v_r it_brill it_level at_brill at_level".split()
# what is fitted, and its range; `air` is the roll-off's lift (cs80_own.h)
FIT = [("feet", 0, 5), ("wave", 0, 1), ("pw", 0, 110), ("sine", 0, 127), ("hp_cut", 0, 110), ("hp_res", 0, 100), ("lp_cut", 10, 127), ("lp_res", 0, 110),
       ("f_il", 20, 110), ("f_al", 40, 120), ("f_a", 0, 110), ("f_d", 0, 127), ("v_a", 0, 110), ("v_d", 0, 127), ("v_s", 0, 127), ("air", 0, 480),
       ("kb_bl", 14, 114), ("kb_bh", 14, 114)]
LOW, HIGH = np.array([f[1] for f in FIT], float), np.array([f[2] for f in FIT], float)
MOMENTS = (0.02, 0.05, 0.1, 0.18, 0.3, 0.5, 0.9, 1.5)
HARMONICS, FLOOR = 24, -55.0


def panel(x):
    ch = dict.fromkeys(CHAN, 0)
    ch.update(vcf_lv=127, level=110, f_r=60, v_r=50)
    air, keyboard = 0, []
    for (name, _, _), v in zip(FIT, np.rint(x).astype(int)):
        if name == "air":
            air = int(v)
        elif name[:2] == "kb":
            keyboard.append(int(v))
        else:
            ch[name] = int(v)
    p = np.zeros(107, np.uint8)
    p[:26] = [ch[c] for c in CHAN]
    for at, v in ((57, 64), (58, 64), (59, 100), (60, 64), (93, keyboard[0]), (94, keyboard[1]), (95, 64), (96, 64), (104, 64), (105, 64), (106, 64)):
        p[at] = v
    return p, air


lib = None


def note(x, key, vel, seconds):
    global lib
    if lib is None:
        lib = ctypes.CDLL(str(LIB))
    p, air = panel(x)
    n = int(seconds * SR)
    out = np.zeros(n, np.float32)
    if lib.cs80_note(p.ctypes.data_as(ctypes.c_void_p), 0, air, key, vel, 0, n + 1, n, out.ctypes.data_as(ctypes.c_void_p)):
        raise SystemExit("cs80_note failed")
    return out.astype(float)


@lru_cache(64)
def combs(f0, size):
    """a windowed sine and cosine a harmonic, for one product with the sound"""
    f = np.arange(1, HARMONICS + 1) * f0
    e = np.exp(-2j * np.pi * f[:, None] * np.arange(size) / SR) * np.hanning(size) * 4 / size
    e[f > 14000] = 0
    return np.concatenate([e.real, e.imag])


def partials(x, at, f0, size):
    """levels of the harmonics around a moment, dB"""
    s = x[at:at + size]
    if len(s) < size:
        s = np.pad(s, (0, size - len(s)))
    v = combs(f0, size) @ s
    return 10 * np.log10(v[:HARMONICS] ** 2 + v[HARMONICS:] ** 2 + 1e-18)


def size_for(key):
    return int(min(8192, max(1024, 5 * SR / (440 * 2 ** ((key - 69) / 12)))))


def features(x, key, f0=None):
    f0 = f0 or 440 * 2 ** ((key - 69) / 12)
    m = np.stack([partials(x, int(t * SR), f0, size_for(key)) for t in MOMENTS])
    return np.maximum(m - m.max(), FLOOR)      # its loudness is not the panel's


def scope(*args):
    """../specscope (Joakim's, Rust) measures and draws: the pitch the fit needs, and a judge that is not the fit's own"""
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([str(SCOPE), *map(str, args), "--json", d + "/j"], check=True, capture_output=True)
        return json.loads(Path(d + "/j").read_text())


def keep(path, x):
    with wave.open(str(path), "w") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((x / np.abs(x).max() * 26000).astype("<i2").tobytes())


def load(path):
    with wave.open(str(path)) as w:
        n, ch, width, sr = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        raw = np.frombuffer(w.readframes(n), np.uint8).reshape(-1, width)
    if width == 1:
        v = raw[:, 0].astype(float) - 128
    else:
        v = raw[:, -1].astype(np.int8).astype(float)
        for k in range(width - 2, -1, -1):
            v = v * 256 + raw[:, k]
    v = v.reshape(-1, ch).mean(1)
    if sr != SR:
        v = np.interp(np.arange(int(len(v) * SR / sr)) * sr / SR, np.arange(len(v)), v)
    e = np.abs(v)
    return v[max(0, int(np.argmax(e > 0.02 * e.max())) - 20):]         # from where it speaks


def error(args):
    x, targets = args
    total = 0
    for key, vel, goal in targets:
        got = features(note(x, key, vel, MOMENTS[-1] + 0.2), key + FEET[int(x[0])])
        weight = np.clip((np.maximum(goal, got) - FLOOR) / 30, 0, 1)    # what neither has does not count
        total += (np.abs(got - goal) * weight).sum() / (weight.sum() + 1e-9)
    return total / len(targets)


FEET = (-12, 0, 7, 12, 19, 24)


def fit(targets, pool, feet=1, say=True, waves=(0, 1), begin=()):
    """each waveform by itself: a good pulse otherwise loses early to a middling sawtooth, and never comes back"""
    found = [search(targets, pool, feet, w, 1 + w, say, begin) for w in waves]
    if say:
        print("  " + ", ".join(f"{('sawtooth', 'pulse')[w]} {f[1]:.2f} dB" for w, f in zip(waves, found)))
    return min(found, key=lambda f: f[1])


def search(targets, pool, feet, shape, seed, say, begin=(), rounds=60, size=54):
    """differential evolution: the panel is integers and its error is no smooth hill"""
    r = np.random.default_rng(seed)
    x = r.uniform(LOW, HIGH, (size, len(FIT)))
    for k, b in enumerate(begin):                 # an earlier find and some near it
        x[6 * k:6 * k + 6] = np.clip(b + r.normal(0, 5, (6, len(FIT))) * (np.arange(6)[:, None] > 0), LOW, HIGH)
    x[:, :2] = feet, shape
    e = np.array(list(pool.map(error, [(v, targets) for v in x], chunksize=4)))
    for k in range(rounds):
        best = x[np.argmin(e)]
        a, b = x[r.integers(size, size=size)], x[r.integers(size, size=size)]
        y = x + r.uniform(0.4, 0.8, (size, 1)) * (best - x) + r.uniform(0.3, 0.8, (size, 1)) * (a - b)
        y = np.where(r.random(y.shape) < 0.8, y, x)
        out = (y < LOW) | (y > HIGH)
        y = np.where(out, r.uniform(LOW, HIGH, y.shape), y)
        y[:, :2] = feet, shape
        f = np.array(list(pool.map(error, [(v, targets) for v in y], chunksize=4)))
        x[f < e], e[f < e] = y[f < e], f[f < e]
        if say and k % 20 == 19:
            print(f"  round {k + 1}: {e.min():.2f} dB", flush=True)
    b, least = np.rint(x[np.argmin(e)]), e.min()
    for step in (12, 5, 2, 1):                    # then each control by itself, up and down, as long as it helps
        for _ in range(4):
            tries = [np.clip(b + d * step * (np.arange(len(FIT)) == k), LOW, HIGH) for k in range(2, len(FIT)) for d in (-1, 1)]
            f = list(pool.map(error, [(v, targets) for v in tries], chunksize=2))
            if min(f) >= least:
                break
            b, least = tries[int(np.argmin(f))], min(f)
    return b, least


def show(x):
    return " ".join(f"{n}={int(round(v))}" for (n, _, _), v in zip(FIT, x))


BRASS = dict(feet=1, wave=0, pw=0, sine=38, hp_cut=0, hp_res=0, lp_cut=88, lp_res=57, f_il=83, f_al=88, f_a=75, f_d=110, v_a=62, v_d=125, v_s=127, air=0, kb_bl=64, kb_bh=64)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dir", nargs="?", type=Path)
    ap.add_argument("--like", default="")
    ap.add_argument("--notes", default="45,57,69")
    ap.add_argument("--check", default="51,64,75", help="notes to judge the panel on, not fitted")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--waves", default="0,1", help="0 sawtooth, 1 pulse")
    ap.add_argument("--begin", action="append", default=[], help="a panel as this prints it, to start from")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    LIB.parent.mkdir(exist_ok=True)
    subprocess.run(["cc", "-O2", "-w", "-shared", "-fPIC", "-I", str(ROOT), str(ROOT / "tools/cs80_match.c"),
                    str(ROOT / "core/instrument.c"), "-o", f"{LIB}.{os.getpid()}"], check=True)
    os.replace(f"{LIB}.{os.getpid()}", LIB)       # (two may run at once)
    start = np.array([BRASS[f[0]] for f in FIT], float)
    keys = [int(k) for k in a.notes.split(",")]
    with ProcessPoolExecutor(a.jobs) as pool:
        if a.self_test:
            r, bad = np.random.default_rng(7), 0
            for k in range(2):
                hidden = r.uniform(LOW, HIGH)
                hidden[0] = 1
                hidden[[6, 9, 10, 12, 14]] = [60 + 30 * k, 90, 50, 30, 100]       # (one that can be heard)
                targets = [(key, 127, features(note(hidden, key, 127, 1.7), key)) for key in keys]
                x, e = fit(targets, pool, say=False)
                print(f"hidden {show(hidden)}\nfound  {show(x)}\n  {e:.2f} dB off (BLADE BRASS {error((start, targets)):.2f})")
                bad += e > 2.0
            return int(bad > 0)
        if not a.dir:
            ap.error("a folder of recordings, or --self-test")
        sets = {False: [], True: []}
        held = [int(k) for k in a.check.split(",") if k]
        for path in sorted(a.dir.rglob("*.[wW][aA][vV]")):
            m = re.search(r"(\d{2,3})[ _-]*\(?[A-Ga-g](?:#|s|b|-?sharp)?-?\d\)?.*?vel[ _-]*(\d+)", path.stem)
            if not m or a.like.lower() not in path.stem.lower() or int(m[1]) not in keys + held:
                continue
            key, vel, x = int(m[1]), int(m[2]), load(path)
            f0 = scope("pitch", path)["tuning"]["median_hz"]     # a CS-80 is never quite in tune
            up = 12 * np.log2(f0 / 440) + 69 - key
            feet = min(range(6), key=lambda k: abs(FEET[k] - up))
            print(f"note {key} velocity {vel}: {('16', '8', '5 1/3', '4', '2 2/3', '2')[feet]}' {100 * (up - FEET[feet]):+.0f} cents")
            sets[key in held].append((key, vel, features(x, key, f0), path, feet))
        if not sets[False]:
            raise SystemExit("no recording there with these notes in its name")
        feet = sets[False][0][4]
        begin = [np.array([dict(BRASS, **{k: int(v) for k, v in (w.split("=") for w in b.split())})[f[0]] for f in FIT], float)
                 for b in a.begin]
        start[0] = feet
        targets, check = ([s[:3] for s in sets[k]] for k in (False, True))
        x, e = fit(targets, pool, feet, waves=[int(w) for w in a.waves.split(",")], begin=begin)
        print(f"{show(x)}\n{e:.2f} dB off (BLADE BRASS's first channel: {error((start, targets)):.2f})")
        if check:
            print(f"{error((x, check)):.2f} dB off on notes it was not fitted to (BLADE BRASS {error((start, check)):.2f})")
        out = ROOT / "build/cs80_match" / (a.like or a.dir.name)     # specscope's word on it: recording against panel
        out.mkdir(parents=True, exist_ok=True)
        for key, vel, _, path, _ in sets[False] + sets[True]:
            keep(out / f"{key}_found.wav", note(x, key, vel, 2.0))
            keep(out / f"{key}_recorded.wav", load(path)[:2 * SR])
            scope("ab", out / f"{key}_recorded.wav", out / f"{key}_found.wav", "-o", out / f"{key}_ab.png")
            one, two = (scope("partials", f"{out / f'{key}_{w}.wav'}:0.5:1.5")["partials"] for w in ("recorded", "found"))
            near = [(p["level_db"], q["level_db"]) for p, q in zip(one, two) if p["level_db"] > -40]
            print(f"note {key}: specscope's partials differ by {np.mean([abs(p - q) for p, q in near]):.1f} dB over {len(near)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
