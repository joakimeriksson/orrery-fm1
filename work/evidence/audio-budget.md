# M3-05 audio budget of the vertical slice

Task M3-05, owner `claude`, 2026-11-06 UTC. Measured in fm1-emu on the seqdock image (the host's render timer:
256-frame blocks, 139,160 ticks of the 24 MHz counter each). Nothing was run on hardware: these are emulator
figures, and the emulator's cycle model is the only target timing available here.

## How it is measured

    python3 tests/stress/run_stress.py [variants]      # builds each variant, plays it, prints worst/last/overruns

`tests/stress/stress_common.h` builds the real module (module/orrery.c is compiled into the variant) with a
stress case set up through its `MD_STRESS_HOOK` (compiled only there). Variants 5 and 7 add timing proxies on every
instrument render and bus, plus `MD_SESSION_PROFILE` stage timers in core/session.c; they call the host's tick
counter inside render, which production code does not, and exist only to attribute cost.

## Supported combinations (the claim)

Every figure is the worst block over the run; the budget is 70 %. All builds use `-O2` (see below).

| Case | Worst | Within budget |
| --- | ---: | --- |
| **Supported stress case** (variant 6): MAGNETIC II at 138 BPM in sixteenths with 48 cutoff locks on the bass, a held lead note, the strings' four-note chord patterns, Rock 1 on the drums, echo and reverb on with sends from every track | 63.2 % | yes |
| Supported case for ten minutes, then stop (variant 4) | 68.2 % | yes |
| Supported case with the electronic FX replacing the lead (variant 8) | 58.7 % | yes |
| Supported case with the master sweep filter active (variant 10) | 66.5 % | yes |
| The shipped demo with a lead note (tests/integration/orrery_emu.py, both images) | 63.6 % | yes |

The supported set is: the four instruments as ORRERY binds them (or the electronic FX in place of one part),
four string voices (the chord patterns), one rhythm key without the extra rhythms, the echo and reverb buses, and
the master filter. Inserts and denser drums are not in it:

| Case (15 s unless stated) | Worst |
| --- | ---: |
| Supported case plus a filter insert on the lead and the phaser on the strings, master filter on (variant 9) | 76.5 % |
| Dense band: sixteen string voices, four rhythm keys with all three extra rhythms (variant 1) | 79.4 % |
| Dense band with the electronic FX replacing the lead (variant 3) | 76.8 % |
| Dense band with both inserts and the master filter (variant 2) | 94.7 % |
| Supported case with every rhythm key and the extras (variant 11) | 78.1 % |
| Supported case with two keys and the extras (variant 12) | 69.9 % |
| Supported case with Beguine (the densest single rhythm) and the extras (variant 13) | 69.9 % |

## What the shipped panel can reach (review finding)

The panel has no locks and no insert pages, and its chord patterns hold four voices; but the DRUMS page could
combine all ten rhythm keys with the three extra rhythms while the band plays. The reachable worst cases, with the
fastest sequence (MAGNETIC II, 138 BPM), the held lead and echo and reverb on, no locks:

| Case | Worst |
| --- | ---: |
| Two keys (Beguine and Cha-cha) with the extras (15 s) | 71.4 % |
| One key, Beguine, with the extras (variant 14, 15 s) | 69.8 % |
| The same for ten minutes (variant 15) | **75.6 %**, 0 overruns, no stuck notes |
| Beguine without the extras (variant 16, 15 s) | 65.6 % |
| Rock 1, the default rhythm, with the extras (variant 17, 15 s) | 67.3 % |

Ten-minute runs add about five to six points to a fifteen-second figure (rare coincidences of the drums' and the
strings' peaks): only the supported case without the extra rhythms (variant 4, 68.2 % over ten minutes) is shown
to stay under 70 % for long.

Changed: **the DRUMS page now takes one rhythm key at a time** (a key selects its rhythm, the lit key clears it;
the page says "ONE RHYTHM AT A TIME (CPU)"; a saved combination keeps its lowest key). Combinations measured
71 to 78 % in fifteen seconds and would approach overruns over long runs.

**Not resolved:** the panel can still reach dense single rhythms with the extra rhythms, which measured 75.6 % over
ten minutes: above the 70 % target, with no overrun. Removing the extra rhythms from the panel, or the denser
rhythms, would fit the budget at the cost of the machine's character. The capacity remedy is not in the module's
own code (session, mixer and buses are about 12 % of a block): it is the engines (the Eminent's fixed cost, the
Mini Pops' peaks) or running an instrument on the second core, as CS-1 and Scintilla do through the host's
c1_run. Both are decisions for the owner. EXECUTION.md's M4-02 acceptance now requires panel admission to keep the
module inside the measured budget.

## Where the time goes

Variant 7 (the supported case, profiled), per block, thousandths of the block:

| Part | Average | Worst |
| --- | ---: | ---: |
| Strings (Eminent, four voices) | 201 | 318 |
| Bass (ARP 2600) | 60 | 62 |
| Lead (ARP 2600, one held note) | 57 | 114 |
| Drums (Mini Pops, Rock 1) | 52 | 119 |
| Reverb bus | 37 | 37 |
| Echo bus | 14 | 14 |
| Mixer (tracks, sends, returns, output), from the stage timers less the buses | about 68 | |
| Sequencer, router and event dispatch beyond the instruments | about 5 | |
| Clearing four track buffers | 12 | 12 |
| Session total | 507 | 624 |

The engines dominate. The Eminent costs about a fifth of a block even at four voices (its ensemble and phaser),
reaching half a block at sixteen. The dense drums peak at 27 %. These are engine costs in fm1-harbor; reducing them
is upstream work.

## Changes made while measuring

- **`-O2` for the module.** module.cfg and every stress build compile with `-O2` instead of `-Os`: the supported case
  went from 65.6 % to 63.2 %, the demo from 66.2 % to 63.6 %, for code 57,228 to 70,300 bytes (flash is not scarce).
  The engines profit most.
- **Mixer: two passes folded.** For a track whose inserts will not run, the clamp moves after the gain (a gain of
  at most unity cannot enlarge a sample), and with an idle master slot the final clamp joins the output loop. Same
  output within the limit; all mixer tests still pass bit-exactly. Gain was small (0.2 points): the mixer's cost is
  its per-sample multiplies, which compile to native widening multiplies (checked in the disassembly).
- **Phaser clamp moved to 2^23.** `-2^22` is 0xffc00000, which fm1-harbor's hbmod rejects as a chip-ROM address
  reference; the phaser had never been linked into a module before variant 2.
- **Session stage timers** (`MD_SESSION_PROFILE`, off by default) and the module's `MD_STRESS_HOOK` points.
- **A fused all-tracks mixer pass was tried and reverted**: bit-exact, but slower on the target (64.5 % against
  63.2 %), because its per-frame loop over tracks kept the gains in memory.
- **The DRUMS page's one-key cap** (above).

## Ten minutes

Result of variant 4 (supported case, 600 s, then stop and release every live note, then 24 s more):

- 107,673 blocks (about 625 s): worst block 68.2 %, last 55.9 %, **0 overruns**, no strikes.
- The log shows "stress: stopped after ten minutes"; after the stop and release, the last 3 s carry an AC level of
  0.13 LSB RMS (below 1: **no stuck notes**) on a constant offset of -36.
- Peak output 12,628: no saturation, so no clipping and no accumulator wrap. Sample and position counters do not
  wrap within ten minutes (32-bit sample time wraps after 27 hours; the transport keeps musical position apart).
- Module CRC 836e08c3, code 70,964 bytes (the stress hooks add 664 bytes to the module's 70,300).

A first ten-minute run built with `-Os` measured worst 70.1 %, 0 overruns, and after the stop an AC level of
0.13 LSB RMS with a constant offset of -36: no stuck note. The offset is the engines' DC after release (bass 8, lead
10, strings 28, drums 1 at the track meters, natively) carried through the echo and reverb returns, which pass DC.
The check therefore measures the AC level after the stop and reports the DC. A DC-blocking stage at the bus inputs
would remove the returns' share; it is not added here.

## Memory, short spans, stack

| Item | Bytes |
| --- | ---: |
| Module code (`-O2`) | 70,300 |
| Module data + BSS | 16 + 122,276 (of 278,528) |
| RAM code | 0 |
| Session state (natively; includes mixer, two banks, ring, track buffers) | 55,096 |
| Command ring (128 commands of 32 bytes) | 4,096 |
| Echo delay line (12,288 x 16-bit) | 24,576 |
| Reverb lines (4 x 2,048 x 16-bit) | 16,384 |
| Track render buffers (4 x 256 stereo frames) | 8,192 |

Short spans, natively (the module's config, 20 s): per 256 frames, 42.3 us at 256-frame spans, 43.1 at 64, 46.0
at 16, 63.9 at 4 and 117.6 at 1. Spans of 16 frames or more cost within 10 % of whole blocks; single-frame spans
cost 2.8 times as much (per-call engine coefficient work). The host renders whole blocks; short spans occur only
where events split a track, and each track now splits only at its own events.

Stack: native (arm64) `-fstack-usage` gives the deepest frames md_seq_next 432, md_session_render 352,
effect_in_use 224, md_session_snapshot 144, reconcile/apply_param/md_mixer_finish 128 bytes; the render path
(render, session render, sequencer iterator, dispatch, router, adapter) is about 1.3 KB natively. The target's
stack was not measured; pointers are half the size there.

## Revision after review

reviewer-claude-6 returned the task: the claim that the shipped module stays in the supported set was false,
because the DRUMS page could combine every rhythm key with the extras. The variants 11 to 17 above measure
what the panel can reach; the panel now takes one key at a time; what it can still reach above 70 % is stated
as unresolved, with the remedies; M4-02's acceptance now carries the admission requirement. run_stress.py's
default is the short supported set, and known-unsupported variants report "over budget, as expected"; the
mixer's clamp comment states the over-limit change.

## STUDIO's admission (M4-02, 2026-12-23)

STUDIO (decision 011) edits the band on the panel; its admission keeps it to the set above. PERFORM already reaches
all three inserts on together (the lead's and the box's phasers by FX + KNOB3/4, the strings' warm filter with
motion) and tempo 40 .. 240, so STUDIO adds nothing there. What it could add is held at the edit:

- **Drum density** (`st_budget_sink`, module/studio.c): a drum pattern keeps at most six of the kit's sounds and
  five hits on a step, the densest single factory rhythm without the extras. Measured by converting all ten keys
  on both levers through module/band.c, with and without the extras: without them, Beguine on lever B is the
  densest (6 sounds, 5 on a step, 47 hits in 32 sixteenths); with them up to 9 sounds and 8 on a step (what PERFORM
  can still reach, above). A pattern PERFORM made denser keeps its density in STUDIO, never more.
- **Live keys**: the strings four voices counting the chord pattern while it plays; the drums six sounds a bar
  counting the pattern's.

The cap at its worst is **variant 18** (tests/stress/stress18, built with today's sources: the older variants'
module.cfg predate the Synthex, HARMONIC and ENSEMBLE and no longer link): variant 16's band (Beguine B, no extras,
the four-voice chords, the held lead, echo and reverb) at 240 BPM with the drums' pattern replaced by one at the
cap, six sounds (BD SD1 HH CY1 CY2 CB) and five hits on every step in 32nds, so every sound is struck every 31.25
ms (its high band's envelope correlates at every multiple of 31.25 ms and anti-correlates between them):
**worst block of the run 60.6 %, 0 overruns** in fifteen seconds in fm1-emu, the last block 29.2 %. The worst is
the whole run's, its start included: the reviewer's variants with other drums reached the same 60.2 .. 60.6 %, so
the start sets it, and every block at the cap is below it. The effects box is held to MONO patterns (one sound a
step, as PERFORM plays it: a drum pattern at the cap on it took a typical block from 29.2 to 41.8 % in the
reviewer's run), and chord patterns may not overlap the next chord (eight string voices). The shipped demo with STUDIO opened and edited
while the band plays (tests/integration/orrery_emu.py): 53.6 %. Ten-minute runs were not made for variant 18.

## Limits

- Emulator timing only; hardware cost unverified.
- Only one ten-minute run per build; rare worst-case coincidences can exceed a fifteen-second run's worst, as the
  `-Os` run did (70.1 % over ten minutes against 65.6 % in fifteen seconds).
- The unsupported cases above need engine work upstream or a lighter insert graph before they can be offered.

| File | SHA-256 (after revision) |
| --- | --- |
| tests/stress/stress_common.h | c77648aa5d942064901811737a686003f82ce9e372ef999c0b2e68719827611f |
| tests/stress/run_stress.py | 69a8ea1a639f157fbbfe60b7bcf97348f85bf60a9cd043019b984c3b46ea55e3 |
| module/orrery.c | 89f0fb98c9550679dfc90f773152e4ffb4de840d30e6597611da0bd4dba0e521 |
| module/module.cfg | 02a002dc57a23f93a876a30e25530bc4f8e0a7a425fbf5b11156d2294f7642c4 |
| core/mixer.c | ece51942b8c807a18659c29aaddbb4eb915582987e77e54f4ec809ee5cb35fd0 |
| core/session.c | 46b6f5a67c00e800973fb43c6132313ce6392b112ef81d2cb7f5f929d1e49f68 |
| core/session.h | bc8448a74936afd037cfebd8e9cde9b2e20ba13abf83cd5a5fdc2292557f7576 |
| effects/phaser.c | 3267dfa8273fb9f27417bbf02b074409f65b9064842a95055dffa9b00cab1dfd |

## Remeasured 2026-11-07: five tracks, the strings on the second core

What changed since the figures above:
- The strings render on core 1 through c1_run/c1_wait (core/session.c, config.parallel_track). Core 0 renders
  the other tracks at the same time.
- The effects box is a single electronic-FX instance on track 4, so MD_TRACKS is 5.
- Stress builds start in the BAND scene through a new stress-only hook phase. A first rerun without it measured
  AMBIENT instead and is discarded.

`python3 tests/stress/run_stress.py 6 8 10 14 4 15` (build/stress_rerun2.log). All runs had 0 overruns:

| Variant | Case | Worst block | Before |
| --- | --- | ---: | ---: |
| 6 | supported stress case | 61.6 % | 63.2 % |
| 8 | 6 with the electronic FX as the lead | 57.2 % | |
| 10 | 6 with the master filter | 64.9 % | |
| 14 | worst the panel reaches: Beguine on lever B with all extras, C MIN PULSE at 138 | 66.7 % | |
| 4 | 6 for ten minutes, then stopped | 64.3 % | 68.2 % |
| 15 | 14 for ten minutes, then stopped | 68.3 % | 75.6 % |

Both ten-minute runs ended with AC RMS 0.45 in the last 3 s (no stuck notes) and the known DC offset of -36.7.

The emulator logs core 1's job: worst 29.1 % of a block in AMBIENT with lead notes. The second-core path is
emulator evidence only, not tested on hardware.

Production images (CRC 334fb18d) measured in tests/integration/orrery_emu.py: BAND 60.4 % on both images.
AMBIENT with lead notes measured 59.3 %.

The residual over-budget reachable case reported above (variant 15) is now within budget, provided core 1 is
available. Without it, the session renders the strings on core 0 and the earlier figures apply. A host without
c1_run still has the old exposure.

## 2026-11-22: rhythm keys together again

The one-key rule above was set when a block of the band took 63 .. 68 % on one core and two keys measured 71 %. A
combination is not a second machine: band.c's drums() puts every held key's hits into the one pattern, on the one
Mini Pops' voices. Since then the parts render on both cores and in passes. Measured again in fm1-emu (this build,
MAGNET at 138 BPM, the dearest band setup, six lead keys held, a minute each, no overrun in any):

| Rhythm keys | Worst block |
| --- | ---: |
| one (Rumba, as the setup is) | 55.8 % |
| two (Rumba + Bossanova) | 55.9 % |
| two, with tambourine, guiro and quijada | 55.8 % |
| four, with the three extras | 55.5 % |
| all eight in four-four, with the three extras | 60.1 % |

So the DRUMS page takes combinations again: a key by itself is its rhythm, a key pressed while another is held adds
to it (orrery.c key_down). A saved combination is kept as it is. Not measured on the device.


## 2026-11-23: the Synthex taken again (dock b3180ee), without its reverb's state

`-DSC_HOST_REVERB` takes the engine's 64 KB of reverb lines out of the module's RAM: bss 206132 B of 278528 (it was
272660). The engine's other changes (the layer's LFO, the oscillators' AC coupling) did not move a block: all
nineteen setups in fm1-emu, a minute each with six lead keys held, no overrun, worst block 47.3 .. 56.0 % (OCTAVES
56.0, PULSE 55.6, MAGNET 55.4, DRIFT 50.0, the others 47.3). Not measured on the device.


## 2026-12-10, ORRERY 2 (the backings, sections, the PLAY page)

module.dock crc c795571d: code 192792 B, data 48, bss 208512 of 278528 (it was 206516), RAM code 16324 of 16384
(unchanged: nothing new runs from RAM), the file 214796 B. fm1-emu, two cores, a minute each (10304 blocks), six
lead keys held from the sixth second; the backings on their PLAY page with a section asked for every five seconds,
the key moved every fifteen, the macros turned between: no overrun in any run. Worst block: 21 HIGH CLOUDS 50.2 % (Slow Rock + Rock 2),
22 OPEN WATER 61.5, 23 EVENING HORIZON 49.6, 24 NIGHT TRANSIT 60.6, 25 BLUE ATMOSPHERE 49.6. Unchanged scenes on
the new code (LEAD page): DRIFT 50.0, PULSE 55.6, OCTAVES 56.0, MAGNET 55.1. Not measured on the device.


## 2026-12-11, the bass line editor (ORRERY-STUDIO-PLAN.md's first slice)

module.dock crc 94fd7431: code 197252 B (it was 193056 with the lamps), data 44, bss 208564 of 278528 (unchanged),
RAM code 16324 of 16384, the file 219508 B. fm1-emu, two cores, a minute each (10304 blocks), six lead keys held, the
scene on its BASS LINE page with a step written every 250 ms while it plays (a bank built and swapped each time):
no overrun; worst block 21 HIGH CLOUDS 49.9 %, 22 OPEN WATER 62.0 % (50.2 and 61.5 on the PLAY page before).
orrery_emu.py all passed, 56.0 %. Not measured on the device.


## 2026-12-11, the Studio's gates and the SMK-37 (docs/orrery-studio.md)

module.dock crc 47203bc2: code 207980 B (197252 with the bass line alone), data 44, bss 209220 of 278528, RAM code
16324 of 16384, the file 230236 B. fm1-emu, two cores, a minute each (10304 blocks), six lead keys held: no overrun.
All twenty older scenes on their LEAD page: DRIFT 50.4 %, PULSE 56.5, OCTAVES 56.4, MAGNET 56.5, 15 and 20 49.8 and
49.7, the other fourteen 47.9 (about half a point over before, in every one; thirteen of them on crc 9a16e4e8, one
change earlier). The backings on the PLAY page with
sections, key and macros turned: 53.3, 66.6, 51.8, 62.3, 50.0 %.

OPEN WATER taken apart: nothing turned 61.6 % (five minutes: 62.9); sections 62.0; each macro 61.7 .. 62.4; the key
alone, four and six semitones every few seconds, 66.6. The same key-only run on ORRERY 2's build (d474a062): 65.9 %.
So the scene's dearest block is a change of key, and was before; the 61.5 % of ORRERY 2's table did not find it.
Not measured on the device.

## 2026-12-11, sixteen scenes (docs/orrery-studio.md)

module.dock crc 76b73f5e: code 206468 B, data 44, bss 205252 of 278528, RAM code 16324 of 16384, the file 228724 B.
fm1-emu, two cores, a minute each (10304 blocks), six lead keys held: no overrun. DRIFT 50.2 %, PULSE 56.3, MAGNET
56.1; LASER, NEON, DAWN, TEMPLE, ICE and BLANK 47.9 (the start's own worst block). The backings on the PLAY
page with sections, key and macros turned: HIGH CLOUDS 52.1, OPEN WATER 66.8, EVENING HORIZON 51.8, NIGHT TRANSIT
62.4, BLUE ATMOSPHERE 47.9, WIDE SKY (new) 47.9. PULSE with the box's sweeps through its phaser: 61.6 (not kept).
Then AIRGLOW put back in HELIX's place (crc b158a33a: code 206484 B, the file 228740 B): 49.7 %, as it was.
Not measured on the device.
