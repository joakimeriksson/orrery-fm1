# SPDX-License-Identifier: GPL-3.0-only
"""Run with python3 .../glimt_smk.py DOCK OUT after building GLIMT alone for SMK-37."""
import subprocess
import sys
import wave
from pathlib import Path
import numpy as np

dock, out = map(Path, sys.argv[1:])
pick = "900:patch,1000:patch^,1400:e1:2,1900:scale,2000:scale^,"
# The eighth pad: LAST FLIGHT. FADER BANK shows the mixer, then its rows: the fourth is FX, where the first two faders are
# the echo and the hall. Each picks its level up on the way, then takes it out
bank = ",".join(f"{2400 + 80 * i}:faderbank,{2440 + 80 * i}:faderbank^" for i in range(4)) + ","
keys = ("2150:a15:700,2280:a15:0," + bank + "2760:a16:1000,2860:a16:0,2960:a17:1000,3060:a17:0,"
        "3300:k12@100,4100:a0:800,4800:a6:800,5500:a6:0,6200:a0:0,"
        "6900:a20:950,7600:a20:535,8300:k12^")
subprocess.run([sys.executable, str(dock / 'tools/dock.py'), 'emu', '--fwsc', str(dock / 'build/fm1-dock-smk37.fwsc'),
                '--ms','8800','--mhz','360','--out',str(out),'--keys',pick+keys], check=True)
with wave.open(str(out / 'audio.wav')) as w:
    x = np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1,2)[:,0]
    sr = w.getframerate()
start = 8.8 - len(x)/sr
log = (out / 'log.txt').read_text()
assert 'glimt: CS-80' in log and ' 0 overruns' in log
# The second harmonic can be louder than the fundamental. Use the first
# substantial spectral peak, with a noise floor below the lowest note.
for i, semis in enumerate([0, -12, 7, -12, 0, 12, 0]):
    n = int((3.75 + i*.7 - start)*sr)
    y = x[n:n+8820]
    f = abs(np.fft.rfft(y*np.hanning(len(y)), 65536))
    peaks = np.where((f[1:-1] > f[:-2]) & (f[1:-1] > f[2:]) & (f[1:-1] > f.max()*.12))[0]+1
    hz = peaks[peaks*sr/65536 > 100][0]*sr/65536
    actual = 12*np.log2(hz/261.626)
    print(f'{semis:+3} semitones, measured {actual:+.2f}')
    assert abs(actual-semis) < .20
