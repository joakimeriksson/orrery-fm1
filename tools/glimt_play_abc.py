#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""An ABC score (a melody voice, chord names over the other) as a key script for fm1-emu, for GLIMT to play.

    python3 tools/glimt_play_abc.py SCORE.abc FIRST_BAR BARS SCENE_CLICKS [BPM [BAR:PART ...]] > keys.txt

Chords go under the split (C4), the melody over it: notes of the tune below C4 go up an octave. Long notes are leaned on, and
softer in QUIET. BAR:PART (counted from the first bar played) is where a part begins: 0 QUIET, 1 BUILD, 2 FULL."""
import re, sys

path, first, count, scene = sys.argv[1], *map(int, sys.argv[2:5])
bpm = float(sys.argv[5]) if len(sys.argv) > 5 else 118
UNIT = 60 / bpm / 8                                   # L:1/32
STEP = dict(C=0, D=2, E=4, F=5, G=7, A=9, B=11)
FLATS, SHARPS = 'BEADGCF', 'FCGDAEB'
FIFTHS = dict(C=0, G=1, D=2, A=3, E=4, B=5, F=-1, Bb=-2, Eb=-3, Ab=-4, Db=-5) | {'F#': 6, 'C#': 7, 'G#': 8}
tonic, minor = re.search(r'^K:([A-G][#b]?)(m?)', open(path).read(), re.M).groups()
fifths = FIFTHS[tonic] - (3 if minor else 0)
KEY = {n: 1 for n in SHARPS[:max(fifths, 0)]} | {n: -1 for n in FLATS[:max(-fifths, 0)]}
voice, bars = None, {'Vocal': [], 'Ins': []}
for line in open(path):
    line = line.strip()
    if line.startswith('V:'):
        voice = line[2:].split()[0]
    elif voice and line and not re.match(r'[A-Z]:|%', line):
        for bar in line.strip('|').split('|'):
            rests = re.fullmatch(r'Z(\d*)', bar)
            bars[voice] += [''] * int(rests[1] or 1) if rests else [bar]
TOKEN = re.compile(r'"([^"]*)"|([\^_=]?)([A-Ga-gz])([,\']*)(\d*)(-?)')
events, T = [], 5.0
def ev(t, order, text): events.append((round(t * 1000), order, text))

def chord_notes(name):
    root, kind = re.match(r'([A-G][#b]?)([^/]*)', name).groups()
    r = (STEP[root[0]] + ('#' in root) - ('b' in root)) % 12
    if kind.startswith('sus4'): shape = (5, 7)
    else: shape = (3 if kind.startswith('m') and not kind.startswith('maj') else 4, 7)
    if '7' in kind: shape += (11 if 'maj' in kind else 10,)
    return [36 + r] + sorted(48 + (r + s) % 12 for s in (0,) + shape)

parts = sorted(tuple(map(int, a.split(":"))) for a in sys.argv[6:])
def part_at(bar): return ([p for b, p in parts if b <= bar] or [2])[-1]
last = None
for i, bar in enumerate(bars['Vocal'][first:first + count]):
    at = 0
    for name, _, letter, _, length, _ in TOKEN.findall(bar):
        if name and name != last:
            last, t = name, T + (i * 32 + at) * UNIT
            for k, n in enumerate(chord_notes(name)):
                ev(t + .002 * k, 1, f'm90{n:02X}55'); ev(t + 1.2, 0, f'm80{n:02X}00')
        elif letter: at += int(length or 1)
tune, tied = [], False
for i, bar in enumerate(bars['Ins'][first:first + count]):
    at, sharp = 0, dict(KEY)
    for name, acc, letter, octave, length, tie in TOKEN.findall(bar):
        if name: continue
        length = int(length or 1)
        if letter != 'z':
            up = letter.upper()
            if acc: sharp[up] = {'^': 1, '_': -1, '=': 0}[acc]
            n = 60 + STEP[up] + sharp.get(up, 0) + 12 * letter.islower() + 12 * (octave.count("'") - octave.count(','))
            while n < 60: n += 12
            if tied and tune[-1][1] == n: tune[-1][2] += length
            else: tune.append([i * 32 + at, n, length])
            tied = tie == '-'
        else: tied = False
        at += length
for start, n, length in tune:
    part = part_at(start // 32)
    if parts and length < 3: continue               # (a figure the scene's own line plays)
    t, d = T + .05 + start * UNIT, length * UNIT - .025
    ev(t, 1, f'm90{n:02X}{(56, 80, 104)[part]:02X}'); ev(t + d, 0, f'm80{n:02X}00'); ev(t + .006, 2, f'mA0{n:02X}10')
    top, was = min((44, 80, 127)[part], 40 + length * 5), 16
    for ms in range(40, int(d * 1000) - 30, 45):
        s = ms / 1000 - min(.3, d * .25)
        p = 0 if s < 0 else min(1, s / .3) if s < d * .6 else max(.3, 1 - (s - d * .6) / 1.2)
        v = int(16 + (top - 16) * p)
        if v != was: ev(t + ms / 1000, 2, f'mA0{n:02X}{v:02X}'); was = v
end, now = T + count * 32 * UNIT, 0
for b, p in parts:                                    # SEQ steps through the parts; a change waits for the next bar, FULL a bar more
    if b: 
        for k in range((p - now) % 3):
            t = T + (b - (2 if p == 2 else 1) + .4) * 32 * UNIT + .15 * k
            ev(t, 3, '11'); ev(t + .06, 3, '11^')
    now = p
for ms, k in ((0, '0'), (.05, '1'), (.02, '13'), (.1, '13^'), (.3, '0^'), (.35, '1^')):
    if '13' not in k or part_at(count - 1): ev(end + ms, 3, k)   # (no hit after a QUIET end)
if not parts: ev(3.0, 0, '13'); ev(3.05, 0, '13^')
events.sort()
print(f'1500:e1:{scene},' + ','.join(f'{t}:{k}' for t, _, k in events))
