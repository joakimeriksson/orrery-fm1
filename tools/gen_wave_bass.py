#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""instruments/wave_bass_tables.h: uv run --with numpy tools/gen_wave_bass.py

The wave bass is a list of partial strengths and two envelopes, nothing recorded and no notes: the bass of ARGO STAGE (PR #27),
shaped by hand against the spectrum of a sequenced analog bass. A period holds two cycles of the note: the even partials are
the note, the odd ones an octave under it. `open` is the strike, `soft` what it darkens into. Each table is made again
for higher notes with fewer partials, so that none passes half the sample rate (STAGE has the first one for all notes)."""
from pathlib import Path

import numpy as np

SIZES, PARTIALS = (2048, 1024, 512, 256, 128), (158, 79, 38, 19, 9)
k = np.arange(1, 159)
phase = .33 * k + .041 * k * k + np.random.default_rng(108).uniform(-1.5, 1.5, len(k))
strike = np.interp(k, [1, 2, 3, 7, 12, 22, 34, 50, 78, 110, 140, 158], [.17, .70, .53, .46, .32, .26, .26, .30, .255, .205, .125, 0])
strike *= np.where(k % 2 == 0, 1, .62)
soft = strike * np.interp(k, [1, 12, 36, 65, 112, 158], [1, .89, .73, .60, .44, .21])


def wave(amp, size, n):
    w = np.sin(np.outer(np.arange(size) * 2 * np.pi / size, k[:n]) + phase[:n]) @ amp[:n] * 2250
    assert abs(w).max() < 32766
    return np.rint(np.append(w, w[0])).astype(int)      # (one more, the first again: to read between points)


t = np.arange(200) * 64 / 44100
level = np.interp(t, [0, .008, .021, .037, .060, .098, .127, .144, .172, .23, .284], [0, .04, .57, 1, .78, .63, .51, .39, .2, .04, 0])
bright = np.interp(t, [0, .026, .057, .12, .18], [.64, 1, .9, .52, .11])


def table(kind, name, size, values):
    rows = [", ".join(map(str, values[i:i + 24])) for i in range(0, len(values), 24)]
    return f"static const {kind} {name}[{size}] = {{\n    " + ",\n    ".join(rows) + "};\n"


out = ["/* SPDX-License-Identifier: GPL-3.0-only */\n/* Made by tools/gen_wave_bass.py: do not edit. */\n",
       "#define WAVE_BASS_BANDS %du\n#define WAVE_BASS_POINTS %du\n" % (len(SIZES), len(t))]
for name, amp in (("OPEN", strike), ("SOFT", soft)):
    out.append(table("int16_t", f"WAVE_BASS_{name}", sum(SIZES) + len(SIZES), np.concatenate([wave(amp, s, n) for s, n in zip(SIZES, PARTIALS)]).tolist()))
out.append("/* Q12, a point every 64 frames */\n")
out.append(table("int16_t", "WAVE_BASS_OPEN_ENV", len(t), np.rint(level * bright * 4096).astype(int).tolist()))
out.append(table("int16_t", "WAVE_BASS_SOFT_ENV", len(t), np.rint(level * (1 - bright) * 4096).astype(int).tolist()))
(Path(__file__).resolve().parents[1] / "instruments/wave_bass_tables.h").write_text("".join(out))
