#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ARGO itself on this computer, without the emulator: argo_native.c drives its ui(), midi() and render() under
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
out = ROOT / 'build/argo_native'
out.parent.mkdir(exist_ok=True)
sources = ['tests/integration/argo_native.c', 'instruments/cs80.c', 'instruments/ensemble.c', 'instruments/electronic_fx.c',
           'engines/ens_engine.c', 'core/instrument.c', 'core/effect.c', 'effects/reverb.c', 'effects/echo.c']
subprocess.run(['cc', '-std=c11', '-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                '-idirafter', dock / 'firmware/dock', '-I.', '-Iengines', '-idirafter', 'module', *sources, '-o', out],
               cwd=ROOT, check=True)
piece = ROOT / 'build/argo/pieces/silver-sky.argo'
subprocess.run([sys.executable, 'tools/argo_piece.py', 'argo/pieces/silver-sky.json', piece], cwd=ROOT, check=True)
subprocess.run([out], cwd=ROOT, check=True, env={**os.environ, 'ARGO_PIECE': str(piece)})
print('PASS')
