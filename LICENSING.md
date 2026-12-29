# Licensing

ORRERY (this repository, orrery-fm1) is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a module built from it, give them its
complete source under the same licence too.

## Who made what

| | |
| --- | --- |
| The module `module/`, the portable session `core/`, the instruments' adapters, the effects box and the harmonic voice `instruments/`, the effects `effects/`, the tools and the tests | Joakim Eriksson |
| The ARP 2600 with its 1601 sequencer `engines/arp_*`, the Eminent 310 with the Small Stone `engines/em_*`, the Korg Mini Pops 7 `engines/mp_*` | Joakim Eriksson, written for [fm1-dock](https://github.com/joakimeriksson/fm1-dock); copied in by `take.py` |
| The Elka Synthex `engines/sc_*` | Joakim Eriksson ([Scintilla](https://github.com/joakimeriksson/scintilla-fm1)), by way of fm1-dock |
| The ENSEMBLE pads `engines/ens_engine.c`, `ens_engine.h`, `ens_tables.h` (`tools/gen_ens_tables.py`) | ported from [Caravel](https://github.com/bonszaimusic/caravel) 0.11.0's ENSEMBLE by bonszaimusic (GPL-3.0-only), with the DSP blocks it uses from [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) by Leo Kuroshita (@kurogedelic), Hügelton Instruments (MIT) |
| The CS-80 voice `engines/cs1_*.h` and its sounds `instruments/cs80_sounds.h`; `instruments/cs80.c` and `glimt/ribbon.h` are written after them | twochannels ([CS-1](https://github.com/twochannels/CS-1), GPL-3.0-only), by way of fm1-dock; its oscillators, soft clip and filter follow [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita, Hügelton Instruments (GPL-3.0-only); as an instrument here, Joakim Eriksson |
| The wave bass `instruments/wave_bass.c` and its tables (`tools/gen_wave_bass.py`) | Joakim Eriksson: ARGO STAGE's bass; computed, nothing recorded |
| The numbers of CS BRASS 2, CS BRASS 3 and CS STRING 1 in `instruments/cs80_own.h` | fitted here by measuring mogigrumbles' recordings of a Yamaha CS-80 (freesound.org packs 29634, 29635, 29625; CC BY-NC 3.0); no recording is in this repository or the module |
| The reverb `effects/reverb.c` and the tape echo `effects/echo.c` | Joakim Eriksson: fm1-dock's echo as an instance a session owns; the reverb began as Scintilla's (by way of fm1-dock) and keeps its lines and laws, with a half-rate loop, moving taps and input allpasses of its own |
| The clock's arithmetic `core/transport.c` | Joakim Eriksson, following the remainder carry of `int_clock_units` in [Melodee](https://github.com/keremimo/melodee) (Kerem Kilic, GPL-3.0); no function of Melodee's is copied |

The module is built against fm1-dock's module interface (`firmware/dock/hb_module.h` in its tree, GPL-3.0-only);
that file is not in this one.

## Music

The GPL covers this project's own code. Oxygène Part IV remains the property of its rights holders and is not licensed
under it. That includes the composition as it appears in the play-along scene `oxygene-iv.orrery`, in
`tools/part_iv.py` and in the example in `MANUAL.md`.

Oxygène Part IV (1976), composed by Jean-Michel Jarre. Independent play-along arrangement.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Felucca-Engines' DSP blocks (`src/dsp.c`: the fixed-point helpers, the sine, the polyBLEP) in `engines/ens_engine.c` | MIT, Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments | `LICENSES/MIT-Felucca-Engines.txt` |

## Names

CS-80, ARP 2600, Eminent 310, Korg Mini Pops 7, Electro-Harmonix Small Stone and Elka Synthex are the names of the
instruments these engines are modelled on, and belong to their owners; RMI Harmonic Synthesizer, EMS VCS 3 and
Synthi AKS are named for a principle and a part (the harmonic voice, the effects box), not as models; so do "M-VAVE", "FM-1", "Felucca" and
"Hügelton Instruments". Nothing here is made or endorsed by them, and no recording or sample of anyone's is in it:
every sound is synthesized.
