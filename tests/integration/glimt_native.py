#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""GLIMT itself on this computer, without the emulator: glimt_native.c drives its ui(), midi() and render() under
the sanitizers. Needs a checkout of fm1-dock for hb_module.h: --dock DIR (default ../fm1-dock beside the repo's)."""
import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--dock', type=Path, default=ROOT.parent / 'fm1-dock')
dock = ap.parse_args().dock
out = ROOT / 'build/glimt_native'
out.parent.mkdir(exist_ok=True)
sources = ['tests/integration/glimt_native.c', 'instruments/cs80.c', 'instruments/wave_bass.c', 'instruments/ensemble.c', 'instruments/electronic_fx.c',
           'engines/ens_engine.c', 'core/instrument.c', 'core/effect.c', 'effects/reverb.c', 'effects/echo.c']
subprocess.run(['cc', '-std=c11', '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-idirafter', dock / 'firmware/dock', '-I.', '-Iengines', '-Itests/integration', '-idirafter', 'module', *sources, '-o', out],
               cwd=ROOT, check=True)
import glimt_songs  # noqa: E402
odd = ROOT / 'build/glimt/test'
glimt_songs.make(odd)
glimt_songs.refusals()
pieces = {'GLIMT_ODD': str(odd)}
for var, name in (('GLIMT_PIECE', 'silver-sky'), ('GLIMT_SONG', 'slow-harbour')):
    pieces[var] = str(ROOT / f'build/glimt/pieces/{name}.glimt')
    subprocess.run([sys.executable, 'tools/glimt_piece.py', f'glimt/pieces/{name}.json', pieces[var]], cwd=ROOT, check=True)
subprocess.run([out], cwd=ROOT, check=True, env={**os.environ, **pieces})
print('PASS')
