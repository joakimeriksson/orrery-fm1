# M4-02 evidence: STUDIO, the instrument, FX, LIVE and STEPS pages

Owner: claude. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch m4-01-project-model on
origin/main 7599ac7 (with M4-01, M4-03 and M4-04, accepted), uncommitted. Decision: work/decisions/011-studio-panel.md.

| File | SHA-1 (after the review) |
| --- | --- |
| module/studio.h | 3795653ac61d1a4c6297c8aa44e64737e50b8cd2 |
| module/studio.c | 4525a28fef7e48050d91be1a08a078155b3ae634 |
| module/orrery.c | 6c319e2da8aaf7cf513c4ea5a34a2232be4f6d23 |
| module/module.cfg | 4b9d122e47413fa21b72355519a107678e80ae0c |
| module/string.h | b1b6adb72dc4f04649dde03a0d03779e9b30c2ab |
| core/commands.h | 881b14ba0af4cd95128e1f54bfb13dc5c76c6267 |
| core/session.h | 039d0d170020710ffdb9ada0bc1eba639fed9755 |
| core/session.c | d35c0362755de3280745abf3298e57eb257de1ed |
| core/edit.h | 478b801c4940eb45bbf26fb362a233c38c84a12a |
| core/edit.c | 4e28ef8115c3a1043e5fb9d39a903d6ee4db30f4 |
| core/record.h | d49110b781d604cc1fab611ee4d3eb1494fe4822 |
| core/record.c | 03555e661f879d0b37aec66ea3f612c29acb95aa |
| tests/native/studio_test.c | aab4be1dd53775a8b4cfc0e64753b5f6cf411959 |
| tests/native/record_test.c | fe40f07d18d51385a5b510130483db531eb42e96 |
| tests/integration/studio_native.py | e34d06e2d3fd0ef7e57e053f1d360db993a80788 |
| tests/integration/orrery_emu.py | e25fb836fcc433923ddd00dc922dfe779987a51d |
| tests/stress/stress_common.h | a4aa44f888d501c418c844c3eb3b8f6e42cbe4b7 |
| tests/stress/run_stress.py | 35325d82f5231e8a4722cc19fc350a591b9043ac |
| tests/stress/stress18/module.cfg | 2f318eb8c5824a3c10efe36b7ac8b18c50cefef8 |
| tests/stress/stress18/stress.c | ca5085af57f1214cfb39a743a1727c2b3be4e8f1 |
| tools/render_setups.c | e0bbf1dcb4ae1405b74830f454356d10787c2b9e |
| tools/manual_shots.py | 4b8b16cd3402490802c16bad9ca12b2e90d89434 |
| tools/listen.py | 9b7c8c416c0644b53afc41c17f7b0fe3a94dc5a7 |
| tools/prof/module.cfg | f572d867797d03bbb5fd3dd84a6c5b36361ae0ee |
| MANUAL.md | 57b7fd175ac28aeaed32821aa6872b4716af97a2 |
| docs/manual/studio-live.png | 860c95d8bde35a13e04572b42cdf0cb5d188cce5 |
| docs/manual/studio-sound.png | b1ce60be9aa772b45c6254a1565db6df6394b25e |
| docs/manual/studio-steps.png | fc1408021ec5ee18174b44737cf8dbcda9dca951 |
| docs/manual/studio-mix.png | c6eefb4e336357ad6286c4ad1f32b70c319c5c4c |
| docs/manual/studio-inserts.png | 6ed7fdbc94c28ba50e559eb1ae719c73171a79cc |
| work/decisions/011-studio-panel.md | 61399a74f2aae913a9633e7aa61a6653fff408c6 |
| work/evidence/audio-budget.md | c385fd3c4d81660164dec5f576de6726eb7a9eed |

## Acceptance, item by item

- **Every promised control has a documented physical path.** module/studio.h's header and MANUAL.md's STUDIO
  section (with five pictures from fm1-emu, tools/manual_shots.py `studio-*`) give each page's buttons, knobs and
  keys; studio_test drives every page through `st_ui` exactly as the module forwards the dock's events (button,
  encoder, key; module/orrery.c static-asserts that STUDIO's numbering is the dock's).
- **Page and octave changes keep key-up ownership.** test_modifiers: a lead note held while the page changes to
  STEPS and the octave moves, released: no note left (`owned_notes` 0). test_budget: a MIDI note held while the
  live track changes, released on the track it sounded on; one held when STUDIO is left, released. SEL's release
  after the modifier map changes no row; FX's release after FX + KNOB opens no page.
- **Mute, solo, launch and FX editing work without accidental actions.** test_modifiers: SEL held, key 1 mutes the
  bass (heard: the snapshot's mute mask), key 12 launches its B, the release does nothing else; held 0.6 s opens
  LIVE with the map; FX + KNOB1 sets the master cutoff and switches the master in; MIX, INSERTS (the lead's phaser
  edited, undoable), RETURNS, MASTER round; HOME + PLAY silences everything and HOME's release stays in STUDIO.
- **Admission keeps the module inside the measured budget; a refused choice says why.** Decision 011 (6) and
  audio-budget.md's new section: the graph is fixed (an empty insert slot says "NONE: THE GRAPH IS FIXED"; an
  instrument outside the track's choices "ONE INSTRUMENT HERE"); drum patterns at most six sounds and five hits a
  step, from any route, said on screen (test_budget: a seventh sound by key, a sixth hit by the HIT knob); live
  strings within four voices counting the playing chord pattern, live drums six sounds a bar (test_budget: a key
  refused while the chord pattern plays, four keys sound and a fifth does not when stopped). The cap at its worst
  (tests/stress/stress18): the run's worst block, start included, 60.2 %, 0 overruns. Since the review also the
  box's patterns stay MONO and chords may not overlap (below).

## Commands and results

Figures below are after the review's revise (see the last sections); the first submission's are noted where they
differ.

- `python3 tests/run_native.py`: PASS, 22 native suites (ASan/UBSan); record_test has a fifteenth case (a recorded
  chord's gate ceiling). `python3 tests/run_native.py studio`: seven
  cases (capture: 83 parameters of the project, applied to fresh instruments and effects, read back as the session
  plays them after parameter changes, a bind, a mixer change and a bypass; sound pages; steps; modifiers; entry;
  the SMK-37's idle LCD; the budget).
- `python3 tests/integration/studio_native.py` (the module itself, natively): all passed. A short HOME opens
  STUDIO on LIVE, a held one does not; the bass's A cleared on the EDIT row goes silent at the next bar line (RMS 966
  -> 94, the bass alone); a short HOME returns to PERFORM and its PLAY brings the setup's bass back (1319); STUDIO
  again on the same setup brings its edit back (8); the rest of the band plays on in STUDIO; a scene upload while
  STUDIO is open is busy (3), taken after.
- `python3 tests/integration/backing_native.py`, `part_iv_native.py`: all passed (PERFORM unchanged).
- Device build (fm1-harbor-proc, `--only --modules cs1,.../module`): passes; ORRERY code 254,372 B, bss 262,856 B
  of 278,528 (15.3 KiB free; the entry capture kept for leaving is 3.5 KB of it), ram_text 16,340 B of 16,384, crc
  21896317. STUDIO, the editor, the project and the recorder are `-Os` (at `-O2` the modules overran their flash
  region by 8 KiB). ORRERY's slot ends at about 0x2082eb0: about 4 KiB remain below 0x2084000. That is the tightest
  resource now (M5's project codec needs room: the next candidates for `-Os` are module/band.c and the non-hot
  parts of module/orrery.c).
- `python3 tests/integration/orrery_emu.py` (fm1-emu, that image): all passed. PERFORM worst block 56.1 %, 0
  overruns; STUDIO opened with the band playing, a knob turned, steps toggled: worst 51.2 %, 0 overruns, the band
  on (correlation 0.82). (First submission: 56.0 and 53.6 %.)
- `python3 tests/stress/run_stress.py 18`: the run's worst block 60.2 %, the last 29.2 %, 0 overruns, band RMS
  2116 (fifteen seconds; first submission 60.6 %). The worst is the whole run's, its start included (the reviewer's
  variants with other drums reach the same): an upper bound on every block at the cap, not a measure of it.

## Found and fixed while testing

- Leaving STUDIO judged whether to stop the band from PERFORM's snapshot taken before STUDIO opened: a band
  started in STUDIO kept running and PERFORM's PLAY then stopped it. Leaving now reads a fresh snapshot and stops.
- STUDIO's encoder numbering differed from the dock's (ALGORITHM is 1, KNOB1..4 2..5); the static assert in
  module/orrery.c now holds it.
- A MIDI note's release went to whatever track was live by then; MIDI notes kept their track, and STUDIO releases
  them on leaving.
- A pattern PERFORM had queued for the next bar line is the one STUDIO shows and edits (`st_pattern_of`).
- Screen text: items and messages were cut at 21 characters (now 29, the line); hints and knob names shortened to
  fit (six letters a knob).

## After the review (reviewer-claude-m4: revise; work/evidence/studio-review.md)

- **B1, leaving did not restore PERFORM.** PERFORM's groups resend only what PERFORM manages; the inserts, the
  box's sound, the echo's other parameters, the master's type and the bass's and drums' echo sends stayed as STUDIO
  left them. Now the capture taken on entry is kept and leaving brings the session back to it
  (`md_session_restore` in core/session.c: every differing base parameter, mixer setting, return level and bypass;
  a track bound to another choice first gets that instrument's starting sound and its own bound back), then
  PERFORM's groups. Checked with the reviewer's state dump (its `leave_check.py`, rebuilt on the fix: the end state
  of a round trip with edits on every page equals one without, line for line, also after another setup and back)
  and in studio_native.py through ORRERY_DUMP, now in tools/render_setups.c: a round trip with the box, lead
  (Synthex), strings (ENSEMBLE), MIX, INSERTS, RETURNS and MASTER edited ends with 0 lines differing from one
  without edits, and after another setup and back. (Audio after the round trip is not identical: the phasers' LFO
  phase and the echo's buffer are state, not settings.)
- **B2, a control held across HOME.** Entering and leaving clear PERFORM's held state without sending (the gust,
  FX held, the rhythm keys held, the latch's keys, the bass line's held key, the outer keys' notes). The reviewer's
  `gust2.py` (gust held into STUDIO, let go there: 60, as without it) and `fxheld.py` (FX held into STUDIO: KNOB1
  in PERFORM after it leaves the master alone) pass; both are in studio_native.py.
- **S1, admission of things not measured.** The effects box's patterns stay MONO, as PERFORM plays them ("BOX: ONE
  SOUND A STEP (CPU)"); a chord pattern may not overlap the next chord's attack ("CHORDS: NO OVERLAP (CPU)": gate
  over 100 % only into a rest or a tie), and the recorder ends a recorded chord where the next begins in STUDIO
  (`md_record_t.chord_gate_max`, kept across arming; record_test `test_chord_gate_max`: 150 % uncapped, 100 % with
  it). Both rules exempt what a pattern had when STUDIO made the project. The stress figure is restated as the
  bound it is. Lead chord patterns (four voices on the Synthex or HARMONIC) stay allowed: PERFORM's setups were
  measured with six lead keys held.
- **S2.** STUDIO's panic clears its MIDI notes' tokens.
- **Re-review (accepted, M4-02 done) R1, swing.** The overlap rule compared gates with 100 % only; a swung step
  may be 2 x (100 - swing) % of a straight one, so a gate of 75 overlapped at swing 63 and over. Now the rule, STUDIO's
  new chord steps and the recorder's chord ceiling (recorded and entered) use that shorter span. studio_test: a gate
  of 75 is refused at swing 70 and 60 allowed; record_test `test_chord_gate_max`: a held chord ends at 60 % at swing
  70, and an entered one too. After it: 22 native suites, studio_native (14), backing_native (79), part_iv_native
  (31) pass; device build code 254,612 B, bss 262,856 B, ram_text 16,340 B, crc 3cb125b1 (about 4.1 KiB of flash
  left below 0x2084000); orrery_emu all passed, PERFORM worst 54.3 %, STUDIO 54.5 %, 0 overruns.
- **Flash, measured.** The 0x2084000 limit is the emulator image's only (CS-1 and ORRERY packed in the app slot
  below BLE-MIDI, tools/build.py). A deployed ORRERY goes in the dock's deploy area (firmware/src/dock.c DP_LO ..
  DP_HI, 0x70000 .. 0xB8000: 288 KiB, the larger of two), so on the FM-1 the module has about 16 KiB to spare with
  nothing else deployed there. module/band.c (scene building, run from the main loop) is now `-Os` too: 2,032 B
  less (276,400 B); orrery_emu after it: PERFORM 55.9 %, STUDIO 55.3 %, 0 overruns (54 .. 56 % run to run).

## Limits

- Emulator and native only: nothing was sent to a device.
- Ten-minute runs were not made for STUDIO or variant 18.
- The older stress variants' module.cfg do not link against today's module (they predate the Synthex, HARMONIC and
  ENSEMBLE); only variant 18 was built.
- SAVE, the song and REC workflow, and the sound library are later tasks (M5, M4-05, M4-06).
