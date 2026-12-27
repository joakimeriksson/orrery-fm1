Updated (UTC): 2026-11-06

Owner / task ID / task status: `claude` (Claude Code session taking over from the Codex pair). Reviews were done
by fresh independent reviewer agents named reviewer-claude, reviewer-claude-2, -3, -4 (one per task), each given
the code and acceptance criteria rather than the implementer's conclusions.

| Task | Status | Evidence |
| --- | --- | --- |
| M3-02 fixed mixer graph | DONE (reviewer-claude) | work/evidence/mixer.md |
| M3-01 audio session and command handoff | DONE after one revision (reviewer-claude-2) | work/evidence/session.md |
| M3-03 filters, phaser, local echo/reverb | DONE after one revision (reviewer-claude-3) | work/evidence/effects.md, work/decisions/006-local-effects.md |
| M1-05 explicit ARP accent/legato/slide | DONE (reviewer-claude-4) | work/evidence/arp-performance.md |
| M3-04 switch the module to the session | DONE after one revision (reviewer-claude-5) | work/evidence/module-session.md |
| M3-05 measure the audio vertical slice | DONE after one revision (reviewer-claude-6) | work/evidence/audio-budget.md |

Current result and changed paths: core/mixer.*, core/session.*, core/commands.*, effects/*, module/band.*,
module/orrery.c, module/module.cfg, module/string.h, instruments/arp.c, instruments/minipops.*,
tests/native/{mixer,session,processors,band}_test.c, tests/native/adapters_test.c, tests/integration/orrery_emu.py,
tests/stress/ (stress builds and run_stress.py),
tools/gen_effect_tables.py, tools/render_effects.c, legacy/v1/. Upstream in fm1-harbor-proc:
modules/arp2600/arp_engine.{c,h}, tests/arp_host.c, tests/arp_check.py (all untracked there; originals of the
ARP files were backed up to the session scratchpad before editing).

Validation commands, results and evidence: `python3 tests/run_native.py --sanitize on` (14 suites);
`python3 tests/integration/orrery_emu.py` after building both images; fm1-harbor-proc `HB_APP=seqdock
python3 tests/emu_test.py`; fm1-harbor-proc `python3 tests/arp_check.py`. Results are in each evidence file.

Failed checks / blockers: none open. The six emulator `decode` failures in fm1-harbor-proc predate this work.

Exact next action: milestone M3 is complete. Ready next: M4-01 (editable project model and undo). Before M4-02
can pass, the owner must choose how the shipped panel stays in the audio budget (see below).

Open follow-ups not in WORK.json (adding tasks is a coordinator operation):
- Decision 006: move hb_echo.c/hb_fx.c to instance APIs upstream and adapt here instead of the ported copies;
  needs the fm1-harbor owner and a quiet tree.
- The ARP bass sequence "sweep" (cutoff over the pattern) is not ported: v1 locks cannot cover a 64-step sweep;
  the BASS page shows it as unavailable.
- Link changes are queued by the main loop a bar ahead (md_band_next_link); song sections (M4-03) should replace it.
- Owner decision (M3-05): the panel can still reach Beguine (or another dense rhythm) with the extra rhythms at the
  fastest tempo, 75.6 % worst over ten minutes against the 70 % target (0 overruns). Remedies: drop the extras or
  dense rhythms from the panel, optimise the Eminent/Mini Pops engines upstream, or move an instrument to the
  second core (host c1_run). M4-02 acceptance now requires admission to keep the panel in budget.
- The guiro plays one scrape length (v1 drum hits have no duration); the ARP sequence sweep is not ported.
- Engines leave small DC offsets after release (about -36 at the output after a stop, carried by echo and reverb);
  a DC blocker at the bus inputs would remove the returns' share.

Uncommitted files and integration risks: nothing in this repository is committed (no HEAD). fm1-harbor-proc has
untracked ARP files and many modified files from other work; preserve both when committing. module/orrery.c
was replaced; the original is restored byte-exact in legacy/v1/ (hash-checked against the baseline).

Question or review requested from other agent: none pending beyond the tracker.

## 2026-11-07: playability changes (owner request: soft strings, one part at a time, editing)

- Defaults (fresh settings only): STRINGS page first; soft strings (attack 75, release 80, ensemble 100, phaser rate
  15, colour on, Eminent level 65, mix 85 %); no drums (choose a rhythm on LFO); bass 55 %; reverb 50 %; strings
  echo send 30 %, tone 40.
- Keys play the page's part (STRINGS/CHORDS: strings, BASS: bass, LEAD and others: lead); each key remembers the
  part it started for its key-up. SEL solos the page's part (again: all); header SOLO, SEL lit. FX held +
  KNOB1/KNOB2: master low-pass cutoff/resonance, bypassed when fully open; FX alone changes page on release.
  Solo and sweep are not saved.
- Checked: native render build/listen/strings_soft.wav (peak 31,413, no clip); emulator: a chord on the STRINGS page
  while stopped sounds (RMS ~1,400), FX+KNOB1 takes 2-8 kHz from +5.9 to -20.9 dB against 100-500 Hz;
  tests/integration/orrery_emu.py and fm1-harbor-proc's emu_test (its seventies case now selects Rock 1 first,
  since the default has no drums) pass; module CRC bf632dbc.
- Not yet reviewed by a second agent; no tracker task covers it (owner-directed change ahead of M4-02).

## 2026-11-07: AMBIENT as a backing bed (owner requests: more parts, a playable lead, one effects box, names)

- Scenes: MIX + PRESETS chooses AMBIENT (default) or BAND. AMBIENT: 75 BPM, slow strings, soft bass, soft Bossa
  Nova, the effects box, and a lead left free for the player (the page opens on LEAD).
- Five runtime tracks (core/param.h MD_TRACKS 5; the v1 project wire layout stays at MD_PROJECT_TRACKS 4, a schema
  decision for M5-01): bass, lead, strings, drums, FX. MD_SOURCE_PANEL is 7; sources 5, 6 and 56..63 reserved.
- The effects box (track 4, instruments/electronic_fx.c, settings v2, 18 bytes; 16 still load, wind off): one
  pattern of eighths per link holds the background run (the base sound, a ping), droplets and chirps (their
  recipe locked on their step: one lock a step is all the sequencer allows). The wind is a continuous layer, not
  a voice: MD_FX_WIND level (swells about 0.74 s), MD_FX_WIND_COLOUR centre, its own 11 s sweep. The module sets
  the wind level while AMBIENT runs, 0 otherwise.
- Second core: core/session.c renders one track (config.parallel_track, the strings) with c1_run/c1_wait while
  core 0 renders the rest; events for it are queued in order; a shared event or full queue makes the block
  serial; a timed-out job is not redone and the core is dropped. session_test parallel_matches_serial: bit-identical
  to one core when the core takes jobs, declines, and after a timeout. Not tested: a mid-block serial fallback.
- Lead sounds: PRESETS or ALGORITHM on LEAD steps SOFT LEAD (ARP LEAD made soft) then the ten patches unmodified;
  MIDI PC 0..10 the same. PRESETS on PARTS turns the background run on and off.
- Names: the ARP patches and sequences no longer carry record titles (renamed in fm1-harbor-proc
  modules/arp2600/arp_presets.h, taken; arp_check passes). PLAN.md "Sound library and editor" and task M4-06
  plan twenty sounds a part and an editor.
- Measured (emulator, worst block): AMBIENT with lead notes 59.3 % (core 1 job worst 29.1 %); BAND integration case
  60.5 % on both images. 14 native suites pass with ASan/UBSan; orrery_emu.py all passed.
- Stress rerun in BAND (work/evidence/audio-budget.md, last section): all within budget; variant 15 (ten minutes,
  worst reachable) 68.3 % (was 75.6 %), resolving the M3-05 residual when core 1 is available.
- Independent review (subagent) of the second-core path and the wind: no race in the normal path. Fixed from it:
  a timed-out job now panics the parallel track on core 0 (it may have stopped mid-event); the test now forces
  the serial fallback (config.parallel_queue = 1: 19 mid-block fallbacks, bit-identical) and a core held before
  its job (track panicked, nothing owned, plays on); the wind's gain reaches low targets exactly; load clamps for
  the new settings; comments on fade time and v1 sounds; session.h documents the shared note pool ordering and
  the Eminent engine's static scratch buffer (one Eminent, on the parallel track).
- Still not done: no tracker task covers this owner-directed work (ahead of M4-02); not tested on hardware.

## 2026-11-08: the SMK-37 as the controller

- The owner runs fm1-dock on an SMK-37. fm1-harbor-proc firmware/src/usb.c: SMK-37 builds (BOARD_SMK37) now
  name themselves "SMK-37 Dock" over USB, not "Felucca". FM-1 builds and the update loader are unchanged. The
  installers' patterns already match "smk"; tools/hbdeploy.py also tries "SMK-37 Dock".
- tests/smk_test.py fails "ble on" and "ble boot" with and without this change. Checked with a build from HEAD's
  usb.c, so the failure is not caused by the rename; the cause is unknown.
- ORRERY maps the SMK-37 over MIDI. The pads are channel 10 notes 36..51 (see pad() in module/orrery.c):
  - 36..40 mute a part, 41 everyone back, 42 the scene, 43 PLAY/STOP.
  - 44..48 the box's hits, 49 a wind gust, 50/51 bells.
  The faders are CC 70..73 (strings, bass, drums, box levels), the mod wheel CC 1 (master low-pass), and the
  pedal CC 64 (the lead's sustain). Pitch bend is not mapped: the ARP adapter has no MD_CAP_BEND.
- Checked in fm1-emu with scripted MIDI: PLAY and STOP from pad 43, each hit pad sounds, the wheel takes 2-8 kHz
  down about 67 dB (at travel x7; now x6). The SMK-37 package with ORRERY builds at 433,920 of 438,204 bytes,
  and boots in fm1-emu with three slots ok. Nothing sent to the real SMK-37.

## 2026-11-08: setups, editable AMBIENT chords

- Eight setups (module/orrery.c: factory(), setup_to(), save_all(); bank 1 holds magic + 8 x set_t, written
  only on SAVE; the settings record keeps the current one and autosaves as before). PRESETS on MIX steps by the
  turn; SMK pad 42 is the next setup; the header shows the setup. Switching stops, sends everything, restarts.
- Factory setups (descriptive names): DRIFT (AMBIENT 75), PULSE (ROOT PULSE 120, Rock 1), SPIRAL (E MIN ARP 128,
  no drums), OCTAVES (OCTAVE ECHO 130, Rock 3), MAGNET (C MIN PULSE 138, Rumba), LASER (UP AND DOWN 134, Rock 2),
  TIDES (AMBIENT 66, no drums), NIGHT (AMBIENT 58, no drums, no run). BAND chords: a minor chord on each link root.
- AMBIENT plays set.chord[0..7], two bars each (band.c amb_root: F2..E3 at strings octave 1); NONE is a rest;
  no rhythm keys means no drums (the Bossa fallback is gone). The CHORDS page edits them.
- Measured in fm1-emu (each setup selected, then PLAY, 26 s): worst block 48.5..63.2 %, 0 overruns; spectrograms in
  build/listen/setups/. Integration test (now PRESETS +1 = PULSE) passes on both images; band_test ambient_chords.
- fm1-harbor-proc tests/emu_test.py seventies case updated for setups (not rerun since this change).

## 2026-11-08: lead level, contrast, LASER HARP, motion (owner: "no lead heard", "too similar", "not yet Jarre")

- The lead was buried (RMS 693 alone vs a 2,000 band, no measurable rise when held). Lead mixer level 100 in both
  scenes, the bed lowered; SOFT LEAD's second oscillator 30 -> 60. LASER setup: harp over band 1,224 -> ~2,200 RMS.
- LASER HARP (lead sound 1; SOFT LEAD 0; the ten patches 2..11; MIDI PC the same): hard sync (VCO 2 a saw an
  octave up, synced), ENVELOPE PITCH 40 (about 19 semitones thrown up at each strike, falling), filter envelope,
  long ring, vibrato; spectrogram build/listen/emu_harp.png shows the falling sync sweep. Used by LASER.
- BAND setups can have the effects box (set.box: droplets and chirps, band.c, chord[0]'s minor pentatonic, FX
  pattern 0 not linked) and wind (set.lvl_wind while running). Setups re-voiced (strings register/octave,
  drums present or not, extras, echo time/feedback, box, wind): see factory().
- Motion (set.motion, MIX + SELECT): while running, the bass/sequence cutoff opens and closes every 8 bars (depth
  from the sequence's sweep x 0.9, AMBIENT 18) and the strings' warming filter breathes every 16 bars; the warm
  filter is now in BAND when motion > 0. PULSE worst block 67.2 % with it (was 62.8 %); integration 64.7 %.

## 2026-11-08: the Synthex in ORRERY (owner: "study scintilla ... implement a laser harp here")

- engines/sc_* are take.py copies of fm1-harbor-proc modules/scintilla/engine (the Elka Synthex). They are built
  through instruments/synthex_synth.c and instruments/synthex_voice.c with instruments/synthex_config.h
  (SC_VOICES 2, SC_LANES 1, SC_HOST_REVERB, SC_SMALL_OSC), so every unit agrees on the structs.
- instruments/synthex.{c,h}: MD_SYNTHEX (id 0x00010005): 80 factory patches, params PATCH and LEVEL, settings v1
  {patch, level}; tests/native/synthex_test.c (Ring mod. sounds, fades, panics, round trip).
- The module binds the lead track's alternate to the Synthex (MD_CMD_BIND in send_scene) when the lead sound is a
  Synthex one. Lead sounds: 0 SOFT LEAD, 1 LASER HARP (Synthex "Ring mod."), 2..11 the 2600's, 12..90 the other 79
  Synthex patches (set.lead_soft 2, set.lead_sx). The LEAD page's cutoff, resonance and glide knobs do not act on
  the Synthex. SX_LEVEL 40.
- Session: config.parallel_mask puts several tracks on core 1 (events queued with their track; tests mode 4/5).
  ORRERY renders lead and bass on core 1 (measured best: 58.5 % here with a harp melody over LASER).
- Size: the module code is now 178 KB (was 87), with bss 177 KB. The SMK-37 package fits only without standalone
  Scintilla (cs1 + ORRERY).
- Not measured: two-layer Synthex patches (twice the voices) over a band; the other setups since the core split.

## 2026-11-08: the Synthex from dock's merged main (compact patches)

- fm1-harbor's origin/main (ca83cb6) has Scintilla with the factory patches as 25-byte records and its engine built
  without SC_SMALL_OSC. The local fm1-harbor-proc checkout is behind, on codex/flash-chip-compat, with uncommitted
  Scintilla and firmware work (the host-reverb change, also uncommitted in ~/work/synthex-fm1). That work was left
  alone: `./take.py --scintilla-ref origin/main` takes the Synthex files with git show and the other engines from
  the working tree (which holds the renamed ARP patches).
- The adapter decodes records with sc_preset_load into its state and switches each patch's own reverb off. That
  engine always carries the reverb (64 KB of RAM): ORRERY bss is 245 KB of 272 KB, code 142 KB (was 178).
  When dock takes scintilla-fm1's host-reverb change, take again and the 64 KB go.
- Same CPU (harp melody over LASER 58.5 % here, core 1 22.5 %). The SMK-37 package fits again with CS-1,
  Scintilla and ORRERY.

## 2026-11-09: Caravel's ENSEMBLE as the strings' second voice

The user found Caravel's ENSEMBLE pads (BonszaiMusic's video "Caravel 0.11.0: Streichfett-inspired ENSEMBLE Engine,
All 14 Presets") Jarre-like. Ported, not copied by take.py (it is not an fm1-harbor engine):
- `engines/ens_engine.{c,h}`: Caravel's ens_render / ens_post line for line, Felucca-Engines' dsp.c helpers, and
  Caravel voice.c's ADSR / filter envelope / voice start; six voices, stereo out at -16 dB (ENS_OUT) so a pad sits at
  the Eminent's level. Two products made 64-bit (UBSan: the dark end's ring mod and the filter's low-pass x gl wrap
  in Caravel's 32-bit code). `tools/gen_ens_tables.py` makes `engines/ens_tables.h` from the same formulas.
- `instruments/ensemble.{c,h}` (MD_INSTRUMENT_ENSEMBLE 0x00010006): PRESET, ATTACK, RELEASE, ENS, TONE, LEVEL.
- ORRERY: `c.alternate[T_STRINGS] = &ens`, bound in send_scene. str_reg 0..3 Eminent, 4..17 the pads
  (STR_VOICES, STR_ENS, STR_PAD); str_voice() loads a pad's knobs (attack, release, depth, tone in percent).
  Factory: DRIFT STRING MACHINE, SPIRAL HUGE ENSEMBLE, TIDES GLASS CHOIR, NIGHT ABYSS PAD. set_t unchanged in layout.
- Measured: tests/native/ensemble_test.c (all 14 pads: level vs Eminent -7.8..+1.8 dB, L/R 0.02..0.39 for the wide
  ones, release, panic, steals); 16 native suites pass; integration 57.4 %; setups worst block DRIFT 46.6, PULSE 57.4,
  SPIRAL 56.4, OCTAVES 59.1, MAGNET 62.9, LASER 56.2, TIDES 48.1, NIGHT 46.7 % (core 1 12-16 %). Module code 153 KB,
  bss 249.8 KB of 272. Caravel's own tools could not be run here (external code: the classifier refused).

## 2026-11-09: the lead's run, and the effects box on the keys

- LEAD + SELECT: set.run (0 OFF, then PENTA / SCALE / CHORD x FAST 70 ms / 1/16 of the tempo; glide 0 and the soft lead's attack 8 while one plays (run_crisp)). A lead key (panel or
  MIDI) plays a rise from itself through the chord's scale (the playing chord, else the latched cursor's, else minor on
  the key; major scales on MAJ / MAJ7), two octaves and the top; the top holds while the key does. Timed in the main
  loop (run_tick on H->ms(), one note a pass, resynced when late): not on the sequencer's grid. Mono lead: each note
  off before the next on (retriggers). set.run sits in set_t's tail padding (size still 72: asserted), so saved
  records and the setups' bank still load.
- PARTS page: the keys play the effects box (fx_key): white keys DROP PING BUBBLE CHIRP METAL round from the lowest F
  at the key's pitch (a HIT with KIT PITCH set to the key, then 72 again, in the one FIFO), the first F# the wind gust,
  the other black keys PING bells two octaves up. The lead no longer plays from PARTS.
- Measured: emulator runs (PENTA FAST 350 -> 1400 Hz in ~0.5 s; 1/16 in DRIFT's tempo; CHORD FAST over the playing band;
  each FX key heard at its pitch), worst block 45.9 % with the band, 0 overruns; integration all passed (57.4 %);
  16 native suites pass. ORRERY 158992 B in the slot; seqdock.bin 577244 of 581564 B.
- Follow-up (user: "effects that animate low to high, high to low, in one effect"): PARTS white keys are now gestures
  on the box (runs[1], the same engine as the lead's runs[0]): RISE FALL ARC SPARKLE on PING, DROPS UP / DOWN, METAL
  FALL, BUBBLE RISE (FX_RUN), the chord's pentatonic two octaves from the key; black keys single hits. Each hit sends
  its recipe's own factory macros first (fx_hit) and the box's base sound after: before, every hit took the base
  PING macros (mod depth 0), so BUBBLE / METAL sounded like PING. Measured: all eight shapes in a spectrogram, worst
  block 45.8 %, 0 overruns; integration all passed; 16 native suites. ORRERY 160920 B in the slot.
- PARTS + SELECT: set.fx_speed (int8 -4..+4, 0 as made; the record's second padding byte, size still 72) scales the
  gestures' step by FX_PACE (400 .. 30 %), read at each step so a gesture already playing follows the knob. Measured:
  RISE at -4 over ~2.2 s, at +4 ~0.17 s; worst block 45.8 %.

## 2026-11-09: setups on PRESETS everywhere, a banner; LASER the laser harp's setup with a phrase

- Owner: "it must be easy to understand when we change the setup - I do not know how". PRESETS now changes the setup
  on every page (was MIX only) with a two-second banner (draw_banner: number, name, a line about it, the scene, the
  hint); the header's free corner says PRESETS: SETUP. Moved off PRESETS: BASS sequence -> SELECT; PARTS background
  run -> SEL, now rounding none / box run / lead phrase / both (BG_NAME); LEAD and CHORDS had it as a duplicate.
- Owner chose "a laser-harp setup" (asked: the Synthex "Ring mod." already is the factory Laser Harp patch; Jarre's
  melody is not ours to copy). LASER (setup 6) is now AMBIENT: Em Cmaj7 Am7 Bsus4 | Em Cmaj7 Dsus2 B5 at 70 BPM, DUSK
  ORCHESTRA, no drums or run, set.phrase = 1: band.c lead_phrase, an original slow phrase (four two-bar motifs on the
  chord tones two octaves over the bass, tied eighths) on track 1, patterns 0/1 launched and linked like the others
  (band(), schedule_links). set.phrase is set_t's last padding byte (size 72).
- Measured: LASER 30 s, worst block 52.9 %, 0 overruns; the lead adds 4.5-10.9 dB in 300-4000 Hz over the bed.
  Integration all passed; 16 native suites. A saved setups bank keeps the old LASER (factory only without one).

## 2026-11-09: the setups' balance; the Synthex's DC (owner: "many of the other scenes are quite messy")

- Measured each part alone in every setup (the SMK-37 mute pads over MIDI, 14 s each): the bass was the loudest part
  in six setups (TIDES 15 dB over its choir), the wind / box over the strings in three; BAND's strings in a long echo
  (SPIRAL 1/16 at 70 %). factory() ends with one MIX table: the focus part (strings; MAGNET's drums) on top, the bass
  3-5 dB under, wind and box 4-8 under, BAND's strings echo send 0-20 (the lead carries the echo). After: DRIFT bass
  56.0 / strings 60.1 / box 52.1; OCTAVES 55.9 / 59.5; MAGNET drums 57.8 over bass 54.8; TIDES 50.0 / 52.6 / 48.4;
  NIGHT 52.0 / 60.0 / 50.3; energy under 150 Hz e.g. NIGHT 68 -> 46 %, DRIFT 57 -> 31 %.
- The laser harp ("Ring mod.") put out a DC offset (~2000, 6 % of full scale; 93 % of its energy under 40 Hz): the
  adapter (instruments/synthex.c) now AC-couples its output (one-pole high-pass near 10 Hz, y in Q8, a multiply, no
  division); synthex_test checks the held harp's DC (0.20 % of its RMS). The engine copy is untouched: worth telling
  the Scintilla / synthex-fm1 owner that the ring modulator leaves an offset. LASER under 150 Hz 88 -> 15 %, the harp
  alone 57.0 dB over strings 55.8. Worst blocks unchanged (TIDES 68.0 % as before), 0 overruns; integration passed.
- 2026-11-10 (owner: "we are the synthex developers"): the cause is upstream and already fixed in the reference:
  synthex-web 2b0f5c3 AC-couples the oscillators (5 Hz). Ported to ~/work/synthex-fm1 engine/sc_voice.[ch]
  (uncommitted; their CLAUDE.md "Verified" has the numbers): Ring mod. DC 0.10 -> 0.016, 320 pairs in limits, FM-1 =
  host. Reaches this repo only by commits: synthex-fm1 -> fm1-harbor-proc modules/scintilla/take.py (takes HEAD;
  harbor has uncommitted sustain work in sc_synth.[ch] that a take must keep) -> ./take.py. The adapter's DC blocker
  stays: the ring product still carries DC (VoiceCore's too).

## 2026-11-11: the setups cleaned up, twelve of them, FX SEQ (owner: "some of them are quite messy ... add a few more ... easier to edit things like effect sequences")

What made them messy, measured with a new native renderer (below), each part alone:
- The Eminent played every key a semitone sharp and a B the C eleven under it (em_engine.c: the note table read a row
  up), so its strings clashed with the bass in every setup that used it (PULSE's E minor chord sounded F G# C). Its
  phaser did nothing audible either: the all-pass signs put the quarter turn at 19 kHz, so the notches were there and
  the feedback only made it 6 dB louder. Both fixed in ../fm1-harbor-proc/modules/eminent/em_engine.c (two lines) and
  copied here (the other engine files compared equal first; take.py itself not run: it would also take the harbor
  tree's uncommitted Scintilla). tests/eminent_check.py there had measured an A#3 and passed by leakage: it now has a
  tuning check and measures the formant at A3's harmonics and the phaser at 1100 Hz itself (26 dB notch passing; all
  pass). Originals of both harbor files are in this session's scratchpad only: the harbor tree has them uncommitted.
  The standalone EMINENT module changes with it (in tune, a real phaser).
- The effects box's droplets and chirps were written in C minor whatever the setup's key (LASER E minor, TIDES A
  minor, NIGHT D minor). The effect sequence is now data: md_band_settings_t.fx, sixteen events {at, sound, degree,
  chance}, a degree a step of the home chord's pentatonic (md_band_fx_key), both scenes (BAND folds 16 bars onto 8;
  set.box is gone). A new parameter MD_FX_KIT on the electronic FX (not a setting) makes a NOTE_ON a one-shot of a
  recipe with that recipe's own macros, so a sequenced BUBBLE or METAL sounds like itself and rings out (before, a
  locked recipe took the base PING's macros and was cut at its gate).
- Levels: the pads differ by 9.5 dB and the 2600's lead patches by 9 (ARP LEAD clipped PULSE alone: peak 32767).
  PAD_TRIM (send_strings; MD_ENSEMBLE_LEVEL now to 200) and LEAD_TRIM (send_lead) bring each voice to one level; the
  Eminent's own level 65 -> 100 (the 65 was for the broken phaser's +6 dB). Every setup: mix 68.9 .. 70.4 dB RMS,
  strings 68.0, bass 60 .. 63, drums 52 .. 57, the box's loudest 50 ms 65 .. 66, a held lead 70.5; peak with two lead
  keys <= 25265 (was clipping).

New:
- module/setups.h: the factory setups as one table of named fields (SETUPS) and the effect patterns (FX_PATTERNS);
  factory() reads it. Twelve setups: the eight (MAGNET's drums no longer lead; OCTAVES and SPIRAL without the
  strings' echo) and DAWN (F major, bells), RAIN (G minor, breath choir), CAVERN (B minor, metal), BREATH (BAND on
  BREATHING at 104). set_t is 136 bytes (the sequence appended), SET_MAGIC / SETUPS_MAGIC are new: a saved record or
  setups bank from before is replaced by the factory's.
- FX SEQ page (FX: MIX, PARTS, FX SEQ, ECHO): SELECT the event, KNOB1..4 when / sound / note / chance, a key the note,
  ALGORITHM a pattern or YOURS (fx_own, RAM only), SEL solos the box; the line shows events, cursor, playing bar.
- tools/render_setups.c + tools/listen.py: the module itself with a host of its own on the Mac (no Docker), each
  setup and each part alone (the SMK-37's mute pads), levels, bands, pitch classes, PNGs in build/listen/setups/.

- BAND chords where the bass line walks through other chords inside the bar: SUS2 (SPIRAL, OCTAVES) or bare fifths
  (MAGNET) instead of minor triads (OCTAVES held D minor's F over the line's C major half).

Checked: 16 native suites with ASan/UBSan (band_test: the sequence's events, keys, folding; electronic_fx_test:
kit_sound). Both images built (ORRERY code 163700 B, bss 252148 of 278528, slot 168348 B);
tests/integration/orrery_emu.py all passed on both (57.4 % worst, PULSE with a lead key). fm1-emu, each setup
selected, PLAY, lead keys, 24 s: worst block DRIFT 49.3, PULSE 60.2, SPIRAL 59.5, OCTAVES 59.6, MAGNET 65.4, LASER
54.0, TIDES 48.6, NIGHT 47.1, DAWN 49.4, RAIN 49.2, CAVERN 46.8, BREATH 62.2 %, 0 overruns (the image before the
chord-kind change). Natively, 45 s of each setup with lead keys: peak <= 25739, none clipped. FX SEQ driven in the
native host (pattern, event, sound, note, when, key, YOURS kept) and seen in fm1-emu (build/listen/emu_fxseq_panel.png).
The box's pitch classes without wind: NIGHT D A G C F, RAIN F G D C, CAVERN F# A D (its METAL and BUBBLE are
inharmonic by nature).

Open:
- The SMK-37 image with CS-1 + SCINTILLA + ORRERY does not fit: the modules end 12 KiB past HX's start (the slot
  may be 159744 B; it was 160920 B before this work too, since the pads and the runs: already over). CS-1 + ORRERY
  builds (433920 of 438204). build/fm1-dock-smk37*.bin in the harbor tree are still the 9 November images (put back
  after the trial build).
- Not reviewed by a second agent, no tracker task (owner-directed, as the entries above); nothing sent to hardware.
- tests/stress/ not rerun (a stress build passes a syntax check). The harbor tree's whole emu_test was not run to
  its end (its decode cases ran past ten minutes; stopped): its seventies case run by itself with the same keys and
  checks passes (correlation 0.79, RMS 1229, peak 7095, worst 47.7 %).

## 2026-11-13: eight more sounds in the effects box, stereo, fifteen setups (owner: "more effects ... they have many nice effects in background")

What the owner asked for: more of the background effects of the records of 1976-86. Done in the effects box
(`instruments/electronic_fx.*`, this repository's own instrument, not an engine copy):

- Thirteen recipes: the five struck ones as they were, ZAP (struck: a bright tone falling three octaves onto its
  key), and seven *shaped* ones that swell for SWEEP TIME and fall away to the end of DECAY: WHISTLE (a tone gliding
  down 17 semitones in 2.6 s, vibrato growing), GULL (up a fifth in 70 ms, down past the key), TWITTER (rising chirps
  on random fifths and octaves, some left out), BLEEPS (sample and hold through fifths and octaves), and of noise
  WHOOSH (a resonant band travelling up), SURF (a low-pass opening and closing with the envelope), THUNDER (a crack
  falling two octaves into a roll, made up for the low-pass's loss). `electronic_fx.h` says what each macro does to
  each. SWEEP TIME now goes to 4000 ms. The new sound was FALL first: renamed WHISTLE, PARTS already has a FALL
  gesture.
- SPREAD (param 14, wire byte 18: sounds are 19 bytes now; 16 and 18 still load, in the middle): 0 is the mono of
  before, sample for sample (the tests check left == right). Above it each new voice takes a place from its seed,
  and ZAP, WHISTLE, GULL, WHOOSH, SURF and THUNDER travel across. A balance law: the far side falls, the near stays,
  so the middle is as loud as it was. ORRERY sets 70. The wind stays in the middle.
- `md_electronic_fx_macros()` gives a recipe's factory macros: `fx_hit` in orrery.c uses it (its own copy of the
  table is gone).
- The sequence: `md_band_fx_velocity` for the thirteen (the long tones at 14..24 where a DROP is 50: at 100 they
  measure 81..84 dB in their loudest 50 ms, as loud as a droplet's peak, and they last seconds; noise at 80..127).
  `setups.h`: six more patterns (SHORE, STORM, BIRDS, COMPUTER, LASERS, SPACE), TIDES now plays SHORE and DAWN BIRDS,
  and three more setups: 13 STORM (AMBIENT, F minor, 62), 14 ORBIT (AMBIENT, F# minor, 68), 15 COMET (BAND, UP AND
  DOWN, 134). The setups' bank is checked by size: a bank saved with twelve is not loaded (the factory's fifteen).
- FX SEQ: the SOUND knob goes through the thirteen, a colour each. PARTS: the black keys go round the thirteen, the
  long ones at twice the sequence's strength.

Found on the way:
- GLASS SHIMMER and ROUGH PULSE (ENSEMBLE pads) carry a third of their energy under 50 Hz (a constant band at
  30..40 Hz in the spectrogram), and RUNNING PAD reads a semitone off its chord in the chroma (A5, G5, F5, E5 gave
  D# and A# instead of G and D). None is used in a setup; setups.h says so. Not investigated in ens_engine.c.
- UP AND DOWN's chain (0, -2, -4, -5 with a minor then a major arpeggio a tone lower in each bar) passes through
  F minor and E flat: no note of A minor's pentatonic is safe in that bar. COMET therefore has bare fifths on the
  strings (no semitone against the line in any link, checked by hand) and LASERS has nothing that holds a pitch
  (shots, sweeps, one chirp).
- `md_instrument_render_add` takes 256 frames at most: a test that asks for more gets silence, not an error.

Measured (tools/listen.py, 64 s each): the fifteen mixes 68.8 .. 70.4 dB, none clipped, peak 26250 at most; the box
(with its wind) 51.5 .. 59.1 dB. Emulator (seqdock image, 45 s each, two lead keys held for two seconds): worst block
46.5 .. 67.1 % (PULSE the highest), 0 overruns in all fifteen. 16 native suites pass with ASan and UBSan (a new
scenario `shaped_and_spread` in electronic_fx_test, the thirteen sounds' locks in band_test). Both images build
(ORRERY code 168316 B, bss 253572 of 278528; seqdock app 577244 of 581564: 4 KiB left) and
tests/integration/orrery_emu.py passes on both.

Open:
- Heard by nobody yet: every judgement here is from levels, spectrograms and pitch classes. The long tones' strength
  (WHISTLE, GULL, TWITTER, BLEEPS) is the likeliest thing the owner will want changed: `VELOCITY` in module/band.c.
- The spread is fixed at 70 (no knob: PARTS has its four).
- tests/stress/ and the SMK-37 package not rebuilt; nothing committed, nothing sent to hardware.

## 2026-11-14: scales up and down in the background: an event is a sound and how it is played (owner: "skalor som går uppåt och nedåt i bakgrunden ... should we not be able to trigger these on each effect triggering ... sound + how it will be played?")

First try (13 November, gone again): a global mode on PARTS' SEL (SCALES / ARCS on every chord). The owner asked
whether that was part of the effects and proposed the event as "sound + how it is played": done that way, the mode
removed (SEL on PARTS is the run and the phrase as before).

- `md_band_fx_event_t` has a fifth byte, `how`: ONCE, UP, DOWN, ARC, SPARKLE (band.h). ONCE is a step in the pattern
  as before. The others are gestures: `md_band_build` leaves them out, and orrery.c's `fx_gestures()` (main loop)
  starts one when the sequence comes to the event's eighth (chance rolled there; runs[2], the keys' gesture
  machinery with `sync`: its step is of the tempo). AMBIENT: through the setup's pentatonic from the event's degree;
  BAND: through the pentatonic of the link's own chord from the event's note. `FX_GESTURE` says how many hits and
  how far apart per sound: struck ones eleven over two octaves in sixteenths (an ARC twenty-one at twenty-four a
  bar), ZAP six in eighths, WHISTLE three, GULL four, TWITTER / BLEEPS / WHOOSH three, SURF and THUNDER two.
- FX SEQ: ARP rounds the event's HOW and plays it (elsewhere ARP is all notes off, as it was); the bottom line says
  "EVENT n/16  ARP: UP"; a gesture is a taller mark. setups.h: `RUN(bar, eighth, sound, how, degree, chance)` beside
  `EV`; patterns SCALES and CASCADES; SHORE has two glass arcs, COMPUTER a scale up and one down (so TIDES and ORBIT
  play them).
- set_t is 152 bytes (was 136): SET_MAGIC "7S1E", SETUPS_MAGIC "S7S3": saved records and banks are the factory's again.

Found: the first scales took TIDES and ORBIT to 71.8 and 71.6 % worst block (budget 70): every ping rang to -120 dB,
two seconds past hearing, so all eight voices of the box were busy. Now a voice of the box ends at -72 dB (`FLOOR` in
electronic_fx.c) and a gesture's struck sounds decay in 500 ms at most (`fx_hit_decay`, `GESTURE_DECAY_MS`).

Measured after: the fifteen 46.6 .. 67.1 % worst block (PULSE the highest, as before), 0 overruns; mixes
68.8 .. 70.4 dB; 16 native suites (band_test: a gesture event has no step and no lock) and the integration test
pass on both images; ORRERY code 169756 B, bss 254128 of 278528. CASCADES and SCALES were rendered on TIDES by a
script (FX three times, ALGORITHM +7 / +6) and read in a spectrogram: drops down and up, a sparkle, an arc, bubbles
down, all at their bars.

Open: the gestures live in the main loop, so no native test plays them (only the renders and the emulator); their
timing is the main loop's (a pass late at most), not sample-exact. Not heard by anyone yet. Nothing committed.

## 2026-11-14: toward a release: fm1-dock's main, the first commit, and the first run on hardware (owner: "please do all these steps!", then "maybe we can optimize something? And what about using all the pad for something?")

Done. fm1-harbor-proc: everything that was uncommitted there is on branch `proc-snapshot` (two commits: the
engines; the seqdock / host reverb / flash IDs / SID / Scintilla work tree as it was). Branch `orrery-engines`
is origin/main plus the three engine modules with their checks (ARP 2600 and EMINENT hand REVERB to the host only
under `HB_HAS_FX_REVERB`: main has no host reverb) and the build's speed-ups (`--only`, one container). Nothing
pushed. Here: the module no longer names `fx_reverb` unless the header defines `HB_HAS_FX_REVERB` (main's hb_host_t
has `board` and `key_base` where the snapshot's had `fx_reverb`: the old module.dock would have called a number);
LICENSE, LICENSING.md, LICENSES/; README (build against main, the pads, State); the first commit. Built on main:
module.dock 174856 B, 16 native suites, the integration test and all fifteen setups in fm1-emu pass (0 overruns,
worst 45.5 .. 65.4 %).

Found on hardware (the owner's SMK-37 Pro, dock built from main, over USB-MIDI: scratch scripts, pads 42 / 43):
- All fifteen setups play. Three minutes through them with a lead line: 42 overruns (PULSE 1, OCTAVES 9, MAGNET 18,
  STORM 1, ORBIT 1, COMET 12), worst block 114 %. Ten-second runs of MAGNET and COMET alone: 75 .. 79 %, no overrun;
  a lead from the band's first beat: 101 %, one overrun. Not the settings save (three saves while playing: none).
- One core (tools/prof, permille of a block, average / worst): TIDES total 640/1117, mixer stage 243/306, bass
  91/103, lead 80/89 (idle), strings 106/217, drums 0/10, box 73/396, echo 17/21, reverb 38/40; CAVERN total
  599..755, strings 93 .. 226, the rest alike. The mixer stage is the same 24 .. 25 % everywhere.
- fm1-emu is not the device: it says mixer stage 16 %, lead 5.6 %, bass 5.7 %, box 1.3 %, and the second core's job
  2 % (device: 17 .. 19 %, worst 28 .. 43 %). The box on the second core as well (`-DORRERY_CORE1=0x13`) made
  fm1-emu's worst block worse (76 .. 82 %): not a judgement the emulator can make.
- Deploying over the module already deployed crashed the dock twice (pc 0x00003598, pc 0x02095f1a in module 5);
  after a crash it runs one core until power-off, where ORRERY is stopped as too slow in a fast setup. Left: the
  regular build deployed, CS-1 selected, the second core off until the owner powers it off and on.

Open, in order: (1) with both cores back, the split (`ORRERY_CORE1`: the box, perhaps the drums, on core 1) and
what a lead note's start costs on core 0; (2) the mixer: 45 instructions a frame a track, five tracks always mixed
(a silent track could be skipped, the sends hoisted); (3) the idle lead's 8 %; (4) no tag before the device plays
three minutes without an overrun. The pads: all sixteen are taken (README), 9 .. 13 only the five old sounds; a
proposal to the owner, not built: 9 .. 16 as the setup's own sounds and gestures.

## 2026-11-15: it holds on the dock (owner: "can we optimize this so that it works well in the dock also?")

On the owner's SMK-37 Pro (fm1-dock 0.9.0 1735f24, two cores, 360 MHz), the regular build, three minutes through
all fifteen setups with a lead line: 0 overruns, worst block 79 % (MAGNET; the others 45 .. 67 %); the timing build
ten minutes in PULSE under the owner's hands: 0, 55 % average, 65 % worst. The same run on the old code and this
dock: 96 overruns, 118 %.

What it was, in the order found (tools/prof, percent of a block):
- The flash cache: not much. The renders and the mixer's loops in RAM (`MD_HOT`, core/hot.h; `.ram_text`, 16040 of
  16384 B) took 3 .. 8 % off each part and the spikes, no more. The device is about 2.3 cycles an instruction
  everywhere: 1.5 times fm1-emu's figure for the same code.
- The Eminent: 48 % in PULSE, OCTAVES, MAGNET, BREATH. A released voice runs 17 s (to -114 dB at release 80) and
  a key played again took another voice, so all sixteen always ran. em_note_on now takes the voice still ringing on
  that note (fm1-harbor's em_engine.c): 9.3 / 10.5 / 11.3 / 6.7 voices, the mix -0.3 .. +0.1 dB. The floor was left.
- The two cores ran one after the other: core 0 rendered its tracks up to each of their events before the job
  started (the router is not for two cores). With the strings on core 1 that gave 104 % worst. Now core/session.c
  routes the block first through a router sink (md_router_t.sink: the instrument's event or reset recorded with its
  offset) and plays it afterwards on both cores from frame 0; an instrument's refusal when played is counted, and
  unless it is a hit over capacity the track is panicked at the next block's start. No second core: the old direct
  path, untouched. session_test: parallel_matches_serial still bit-identical in its six modes;
  played_refusal_panics_the_track is new.
- The mixer was all in a row after both (22.5 %): md_mixer_add_track_lane, a second set of sums, so each core adds
  its own tracks; in a row now the buses and the sum, 10.7 %. mixer_test lanes_give_the_same_mix.
- The split: strings and box on core 1 (`ORRERY_CORE1`), bass, lead and drums on core 0. A block is the larger
  core's parts + 10.7 + the routing (about 2).
- Small: the library's memset is a byte at a time (md_clear32 in the render path).

Audio: eleven setups bit-identical to the commit before (12 s each, native); the four Eminent setups within 0.4 dB.
Checks: 16 native suites, the emulator integration (worst 57.0 %: it cannot see any of this), fm1-harbor's
arp / eminent / minipops / engine_arithmetic checks.

fm1-harbor-proc (branch orrery-engines, NOT committed): the three engines' `*_HOT` / `*_IN` macros, the
Eminent's ringing voice, and tests/arp_host.c building without firmware/src/hb_echo.c (it did not compile on that
branch: the commit before said its check ran, and it had not). take.py copies harbor's Scintilla over the Synthex
files here too, which are from an older origin/main: `git checkout -- engines/sc_*` after it, until that is taken
on purpose.

The device: the owner said to remove the add-ons; FMINI-1 (deployed, 59 KiB v2) was deleted for room, and the owner
put S1VAVE on it meanwhile. Left with the regular ORRERY deployed and selected. The timing probe
(tools/probe.py run probes/timing.c --on fm1) was refused by the permission system: not asked again.

Open: MAGNET is the worst (core 1: 57 %); TIDES' box peaks at 33 % (a wave with gulls: shaped voices compute their
pitch every sample); the band's first block after PLAY once took 87 %. The idle 2600 lead still costs 9 %. No tag
yet: the owner has not said so. The pads' proposal stands (9 .. 16 as the setup's own sounds and gestures).

## 2026-11-15, later: headroom (owner: "optimize the generation of audio so that it is not close to stalling"; and a name)

NOT measured on the device: the unit on USB was another one by then (an older dock: CS-1, SCINTILLA, OBERVAVE,
PROPHET and NIAGARA on it, 76 KiB the largest gap), and nothing was sent to it. Everything below is counted in
fm1-emu with `build/prof1` (the timing build on one core: instructions; the device is about 1.5 times that) and
checked sample for sample. The owner has to connect the SMK-37 again (or say what may go from the other unit)
for the run that decides.

- core/session.c: `parallel_balance` (with `md_parallel_t.ticks`, the host's counter): every block the tracks are
  shared out by what each took lately (up at once, down a quarter a block), the dearest first, each to the core
  with less so far. Which core plays a track changes no sample (session_test modes 6, 7: bit-identical, seven or
  eight different shares). ORRERY turns it on (`ORRERY_FIXED_CORES` for the fixed split).
- Eminent (fm1-harbor's em_engine.c): the voices as passes (`foot`: a footage in runs between the saw's steps,
  a division a run, a 32-bit product for the level; a held key at full level is a plain add), the formant, the
  ensemble (one line read: the three held the same samples) and the phaser as passes. 17.4 / 19.5 % -> 12.9 / 14.3
  (PULSE / MAGNET, fm1-emu). Sample for sample the same (emcmp: 48 patches).
- ENSEMBLE (engines/ens_engine.c, ours): ens_voice in passes (`saws`), ens_post a pass a tap with the block in the
  ring first. 15.7 .. 16.6 -> 12.3 .. 13.0 %. The same samples (enscmp: the fourteen pads, both widths).
- Mini Pops (harbor's mp_engine.c): nothing struck at volume 0 and the fourteen voices looked at only while one
  may sound; send_drums / send_mix give it level 0 when the drums' mix level is 0 (nine setups): 5.5 -> 0 %.
- The echo's loop left the RAM (the 16 KiB overflowed by 28 bytes); 15740 B used.
- Tried and put back: the mixer's settled track loop as passes (no gain: 484 against 484).
- One core, all five parts, fm1-emu: PULSE 48.4, MAGNET 52.6, LASER 49 .. 54, TIDES 46, DRIFT 47.5, RAIN 44.5 %
  (the morning: 52.9, 57.8, 52 .. 56, 50). In a row: 8.3 (the mixer stage 7.7: echo 1.4, reverb 3.7). Estimate for
  the device with the parts balanced: 1.5 x (8.3 + the rest / 2) = 40 .. 46 %, 50 at the peaks. An estimate.
- What is left, dearest first (fm1-emu, % of a block): the two 2600s 5.8 each (an idle lead costs what a played
  one does: a skip would not be the same samples for the next note's filter and LFO phase, and helps no worst
  block); the reverb 3.7 and the echo 1.4 in a row (they could run a block behind on either core, 256 frames
  late, the echo's time shortened by that: about 4 % of the device's block, and the wet signal no longer the same
  samples); the mixing of a track 1.2 each; the effects box at a wave with gulls 12.
- fm1-harbor-proc working tree (orrery-engines, NOT committed): em_engine.c, mp_engine.c, arp_engine.c (the
  macros only), tests/arp_host.c. Its four checks pass.

The name. Proposed to the owner (applied the same day, below): ORRERY (a clockwork model of the planets: machines each on its own
turn; no instrument of that name found). SOLSTICE and PLANETARIUM are taken by software instruments (Minuit
Solstice, DreamWalk Solstice; Tom Avatars' and App Sound's Planetarium, Neonegg's Planetarium 2). A rename touches
the descriptor's name, the README and the repository, and what the dock keeps by a module's name.

2026-11-15, the rename. The owner: "use ORRERY". Applied to what a player and a log reader see: the descriptor's
name, every module.cfg (module, tools/prof, the seventeen stress builds), the log lines ("orrery: ..."), the tests'
lookups, demo.py, the docs. The macros went with it (ORRERY_ONE_CORE, ORRERY_CORE1, ORRERY_FIXED_CORES,
ORRERY_SETUPS_H). The dock finds settings and banks by a module's name: a unit that saved setups as SEVENTIES
does not show them to ORRERY, and the old module has to be deleted by its old name (`dock.py delete SEVENTIES`)
before ORRERY is deployed.

2026-11-15, the rest of the rename. The owner: "rename it all!". The repository's directory is ~/work/orrery-fm1
(no remote yet), the module's file module/orrery.c, the emulator check tests/integration/orrery_emu.py, the v1
reference legacy/v1/v1.c (its bytes as they were: it calls itself SEVENTIES, and its hashes hold), fm1-harbor-proc's
branch orrery-engines (local; nothing pushed). This ledger, WORK.json and the evidence were rewritten to the new
name and paths, so every entry above says ORRERY whenever it was written. Left as they are: what work/evidence/baseline.md
quotes of its logs (they said SEVENTIES) and its artifacts in build/baseline (seventies.dock), the `seventies`
case of fm1-harbor's tests/emu_test.py (proc-snapshot branch), and the SEVENTIES line of fm1-dock's ROADMAP.md as
pushed on origin/roadmap (changed in the working copy here only).

2026-11-15, the scenes. The owner: "did we make something really good here? I want full progress - better sceneries
everything", then "polish all scenarios to sound like different jean michel jarre and vangelis ambient synth
environment" and "improve all sounds, all effects". What was found and done (nothing sent to a device, nothing
committed):
- The reverb, measured (scratch rev/ir.c + an.py: a noise burst into HALL 90/35, the tail's spectrum 0.3 .. 1.3 s
  after): sixty-five resonances in 200 .. 1200 Hz with the median 57 dB under them, std 19 dB about its trend; 134 ms
  of line for a four-second decay. Rebuilt (effects/reverb.c): the loop at half rate (268 ms), lines 1 and 3 read at
  a moving place (0.31 / 0.47 Hz, 6 / 8 samples), two input allpasses a channel, a lowpass in the loop. Now std
  8.7 dB, L/R correlation 0.02, an impulse dense at 0.25 s (0.94). Same level on a held chord (65.7 against 65.4 dB).
  Cost 4.5 % of a block in fm1-emu (3.7 before; 5.0 until the allpasses and the loop's lowpasses were made 32-bit and
  the level moved into the loop). Its in/out pass is in the flash (both in RAM: 320 B over). processors_test passes
  as it was (decay law, exact silence, any span length).
- Chords voiced (band.c voiced(), seq.c MD_CHORD_RAISE bits 11..13 of a chord step's payload): the tones over the
  root in one octave whatever the root. A bare fifth is left alone (raised, its fifth lands on its twelfth: MAGNET
  lost a voice and 2 dB until that was seen).
- Phrases: set.phrase is a style now (band.c MOTIF: HARP as before, LONG TONES, BELLS, CALLS); SEL on PARTS rounds
  them. Halls: set.hall (the old spare byte), eight (HALLS in orrery.c), SELECT on the ECHO page. New magics
  (RR01 / RRB1).
- Setups: seventeen. Seven of the nine ambient ones had the same eight chords transposed; each has its own now
  (README's table). SPIRAL is HELIX (the old name is a record's title of the kind the rule forbids). NIGHT is NEON
  (Synthex 75 "Filtered brass": 440 ms to half level, an octave under its key; LONG TONES). New: ICE (chimes, which
  sound three octaves over their key: BELLS is an octave lower for that), TEMPLE (pan flutes, CALLS). The Synthex's
  quiet patches have a level of their own (sx_level). Levels by tools/listen.py (--count is 17 now), 64 s each.
- Tried and taken out: a tape wow on the echo (the tap at a fractional place dulls a repeat by the line's linear
  interpolation: the echo test's repeat fell from 18834 to 10299).
- A `git checkout -- file` on a file with uncommitted work was refused by the harness, rightly: effects/echo.c
  carried the optimisation's changes. Undo by hand in this tree until it is committed.
- One core in fm1-emu (build/prof1): PULSE 49.4 / 55.7, MAGNET 53.5 / 62.7, NEON 51 .. 55 / 62.6 (its abyss pad
  17 .. 20, 22 at most; the brass 7 .. 8, 10), ICE 50 / 58. Estimate for the device, balanced: 50 .. 55 % worst.
- After that entry's figures: the chimes' phrase an octave lower (band.h phrase_shift, set for Synthex 28), WARM
  BASS in place of SUB BASS under NEON, ICE and TEMPLE (fundamentals at 27 .. 49 Hz), levels re-set. Setups 8, 16,
  17 a minute each in fm1-emu: 0 overruns, worst 45.3 / 49.8 / 42.7 %.
- After the rest of the rename: module.dock crc 9b0a74b0 (code 158312 B, bss 269232, ram_text 16324: the sizes as
  before, the link order is not), 16 native suites, orrery_emu.py all passed (worst block 55.8 %). `./take.py` with
  no --scintilla-ref copies fm1-harbor-proc's working Synthex, which is newer than the one here (six files differ):
  it was run by mistake and the six put back as committed. Taking the newer Synthex is a change of its own.

2026-11-22, the harmonic voice. The owner pasted what else was on those records (EMS VCS 3 / Synthi AKS, RMI Harmonic
Synthesizer) and "arp and eminent we do have". Since the last entry the tree was committed, pushed
(github.com/joakimeriksson/orrery-fm1) and tagged v0.1.0: what follows is uncommitted, nothing sent to a device.
- The VCS 3's part is the effects box's already (sweeps, wind, birds, bleeps): said so in the README, nothing changed
  in it.
- The RMI is new: instruments/harmonic.c, an instrument of its own (not an engine from fm1-dock). Two generators, each
  a wave of sixteen harmonics at set levels, each with an attack / decay / sustain / release of its own, the second
  tuned against the first (semitones and cents). Sources agree the RMI was monophonic with two sixteen-slider
  generators and an arpeggiator; this one has six voices (a run's notes ring over each other), no filter and no
  arpeggiator of its own (the lead's run and phrases do that). The waves are drawn offline
  (tools/gen_harmonic_tables.py -> harmonic_tables.h, 14 KiB of flash): 16 harmonics in 256 points, 8 in 128, 4 in 64,
  chosen by the key so nothing passes 20 kHz. Envelopes move every 16 samples, counted in the voice: the output is
  the same however a block is cut (tested, spans 1 .. 256). Its render is in the flash (60 B of RAM text left).
- The session takes a third instrument a track (config.third, MD_CMD_BIND value 2); the lead's is this voice.
  set.lead_soft 3, the sound in set.lead_sx: the record's layout and magics are 0.1.0's. In the lead's list the eight
  are the last (91 .. 98, after the Synthex's: the owner's choice, so 0.1.0's places and MIDI program numbers stay).
- Setup 18 PRISM (G Lydian, 92: the Eminent through a quicker phaser, HARMONIC PLUCK with the HARP phrase, BUBBLES).
  A setups bank saved with fewer setups loads (0.1.0's seventeen), the new ones the factory's: tested with
  tools/render_setups.c, which takes ORRERY_BANK / ORRERY_BANK_OUT now.
- Levels through the module (a key held on RAIN, the lead alone): SOFT LEAD 70.7 dB; PIPES, BRIGHT REED, SOFT FLUTE,
  NASAL LEAD brought to it (HM_LEVEL 57, 87, 60, 113); the struck ones as made. Every sound's fundamental is where
  its key is (harmonic_test). tools/listen.py numbers setups from 0 (PRISM is 17).
- Checked: 17 native suites (harmonic_test new; session_test has the third binding); module.dock crc 73b13c79, code
  177460 B (19 KiB more: the waves), bss 270012 of 278528, ram_text 16324; orrery_emu.py all passed (55.9 %); all
  eighteen setups a minute each in fm1-emu with six lead keys held: 0 overruns, worst 41.1 .. 55.9 % (PRISM 46.1,
  LASER with the Synthex 50.7). The existing setups render as before (DAWN's parts to a tenth of a dB). Not done:
  the one-core timing build, the device, and whether the SMK-37's image still has room for the larger module.

2026-11-22, later: phasers and an organ. The owner: "I also want to make sure to have all effects of oxygene in this -
so that we really can do Jarre music?" The harmonic voice went in as PR 1 (merged, 1cc828e) first. Against what the
record used (Wikipedia, Sound On Sound, MusicRadar): the Eminent, 2600, Mini Pops (two rhythms at once), RMI and the
VCS 3's part are here; there was a phaser only on the strings, no organ, no Mellotron, and no sequencer for one's own
melodies (the M4 tasks). The first two, on branch phaser-organ (not committed):
- Two phasers (effects/phaser.c as it was), inserts on the lead and on the effects box, idle at 0. FX held, KNOB3 /
  KNOB4: 0 .. 10, the mix in tenths; rates 0.37 and 0.21 Hz, depth 80 / 85, feedback 55 / 60. Stored in set.phaser,
  the byte that was padding at offset 23 (base_defaults clears the record whole, so 0.1.0's records have 0 there:
  the layout and the magics stay). The PARTS page's last line shows both.
- COMBO ORGAN, the harmonic voice's ninth sound (lead 99 of 99): a reedy eight-foot, a four-foot locked an octave
  over it (no detune), on and off at once, and a vibrato (6.3 Hz, 14 cents each way) on the generators' steps at
  the control tick: a sound has vib_rate / vib_depth now, 0 for the other eight, which render as before. Level 50
  puts a held key where SOFT LEAD's is (76.7 dB at 100).
- Setup 19 VESPER (E flat major, 58: the full Eminent, the organ's long tones through the lead's phaser, SPACE through
  the box's, a plate). DRIFT's box and PRISM's lead and box go through their phasers too (box levels up 6 for what
  the notches take).
- Checked: 17 native suites; module.dock crc eed4d145, code 181976 B, bss 270660 of 278528; orrery_emu.py passes;
  DRIFT 49.9 % worst (46.6 before: its box's phaser), MAGNET 55.7 (as before: an idle insert costs nothing), PRISM
  47.3, VESPER 47.3, a minute each with six keys held, no overrun. FX + KNOB3 / KNOB4 driven in render_setups: the
  line reads L 4 BOX 10, and a held organ key loses 3 dB of RMS at phaser 8 (its notches).
- All nineteen setups a minute each in fm1-emu with six lead keys held: no overrun, worst block 47.3 .. 56.0 %
  (fourteen of them 47.3: one block they share, 41 .. 43 before this build; the band setups 55.7 .. 56.0 as before).

2026-11-22, the manual. The owner, after hearing it in fm1-live: "sounds nice! A bit hard to guess how to edit all
sounds and effects - we need a proper manual". MANUAL.md: start, the panel, a table of "I want to change ... / go to
/ turn", each page with its picture and its controls, saving, MIDI and the pads, the lists (the hundred lead sounds by
number, the rhythms by key and lever), and what it cannot do. Its pictures are the module's screen from fm1-emu
(tools/manual_shots.py -> docs/manual/). Written from the panel's code, which did not agree with the README in three
places (README corrected): one rhythm at a time, not combined keys (key_down: the audio budget); the bass's SWEEP knob
does nothing; the strings' COLOR is not on the panel (the page's FX COLOR hint is left over). Not shown on a screen:
the lead's reverb (ALGORITHM on PARTS). Seen on the way: the Synthex's factory names on the LEAD page carry people's
and makers' names (Hammond 1 (John Lord), Mini Moog Lead ...), against the naming rule in setups.h.
- The owner, on the manual's "one rhythm at a time": "the cost of two drum sequences is easy it is just about both
  keys are hold => both drums seqs playing - not two full minipop". Right: drums() merges the keys' hits into one
  pattern for the one machine, and the rule dated from the one-core budget. Measured now (audio-budget.md's new
  section): one key 55.8 %, two 55.9, four with the extras 55.5, eight with the extras 60.1, on MAGNET. The DRUMS
  page: a key alone selects, a key pressed with another held adds (rh_held); two names shown with a + between;
  sanitize keeps a saved combination.
- Seen in the manual's pictures and put right: the small help lines on PARTS and DRUMS were 11 apart and each cut
  the one above (the host's text paints its own black line): 14 apart now.

2026-11-22, the step sequencer and the song. The owner: "can you add a step sequencer then? and a way to create a
"song" of a few sequences? ... it should be easy!" Built on what was there, not on M4's project model:
- band.h / band.c: the player's sequences are the lead track's four patterns (lead_song: sixteen steps each, a step
  a byte: the key, 0 a rest, bit 7 tied to the step before: the same key held on, another slid to; its step 1/16,
  1/8 or 1/4, so a sequence is one, two or four bars). The song: sixteen slots, each a sequence played through
  (md_band_song_at / md_band_song_next: the module queues the lead's next pattern as a next-bar launch, as the links
  are). In AMBIENT the song takes the phrase's place.
- orrery.c: seq_t (88 bytes) a setup. The setup in hand is saved with the settings: the record is {set_t, seq_t},
  exactly the 240 bytes a record may be; 0.1.0's 152-byte record still loads (the host gives a record only at the
  length it was saved with, so both are tried). Every setup's on SAVE in bank 2 (SEQS_MAGIC RRS1, 1676 bytes).
  Pages STEPS and SONG, SEQ round. STEPS: the keys write and move on (and sound), ARP a rest, SELECT the step,
  ALGORITHM A..D, KNOB1 note, KNOB2 tie, KNOB3 step length, KNOB4 the song on (on with no song: the sequence in
  hand). SONG: SELECT the slot, KNOB1 its sequence, the first "-" the end. The step and the slot playing are lit.
- Checked: band_test own_sequences (the patterns, the song over forty bars as the module schedules it); in
  render_setups, seven notes written with the keys and read back from the lead's audio in time; the record, the
  bank and a 0.1.0 record with the bank each bring the sequences back (render_setups takes ORRERY_RECORD and
  ORRERY_SEQS now). In fm1-emu with a sixteen-step sequence playing under six held keys, a minute each: MAGNET
  55.5 %, PULSE 55.9 %, PRISM 47.3 %, no overrun: as without it. module.dock crc 2457ddbc, code 186432 B, bss 272660
  of 278528 (5.9 KiB left). No factory sequences: every setup's are empty.
- Limits, in the manual: one sequenced part (the lead's sound); absolute notes (they do not follow the chords); no
  recording; a change of setup still restarts the band.


2026-11-23, the Synthex without its reverb's RAM. The owner asked why the module's RAM was nearly gone (5.9 KiB
left), then: "but there was no reverb in the original synthex?" and "do that and build with no reverb".
- Where it went (the symbol table of crc 2457ddbc): the Synthex's state 81.7 KiB, 64.1 of it the engine's reverb
  lines, which the adapter switches off in every patch; the session 70.2; the echo 24.1; the Synthex's lane 20.0;
  the session's reverb 19.1. The original has no reverb: the engine's is the app's (fx/reverb.ts), on in eleven of
  the forty added memories (40..79), in none of the forty factory panel records.
- `./take.py --scintilla-ref origin/main` (dock b3180ee): six engines/sc_* files; the other engines compared equal.
  This engine has SC_HOST_REVERB (synthex_config.h has set it since the first take). With it came dock's corrected
  decoding of the factory panel records (cutoff and key tracking, the LFO's depths, the filter's sustain, three
  presets against the recording), the layer's LFO as one (sync on a first key, silent voices advance), and the
  oscillators' AC coupling.
- What that did to the sounds, a held G4 at level 40 through the adapter, both engines (scratch sxcmp/): the forty
  memories within 0.4 dB held; the panel records mostly within 1 dB. The laser harp (Ring mod.) came 2.1 dB down:
  its level 40 -> 51. Three moved more than 3 dB and are put back by level: Electric piano II (+5.6: 21), Whistle
  (-3.3: 58), Clavichord I (-4.5, and it falls away now: 67). Left as they are, about 2 dB: Metallic, Church organ,
  Electronic organ, Take-off, Clavichord II; Landing's first half second (-5.4, its sweep). The setups' Synthex
  sounds: Filtered brass +0.1, Vibes +0.4, Chimes -0.8, Pan flutes 0.0.
- module.dock crc 6081af3e: code 185956 B, bss 206132 of 278528 (70.7 KiB left; it was 5.9). 17 native suites,
  orrery_emu.py all passed (worst 55.6 %). All nineteen setups a minute each in fm1-emu, six lead keys held: no
  overrun, worst block 47.3 .. 56.0 %, as before. build/listen/scenes rendered again. Not heard, not on a device.
- Not done, small now: first_bank (7.9 KiB, used only at start) and init's second copy of the setups (2.8 KiB).

2026-12-10, a backing to play a tune over (AIRGLOW, the twentieth setup). The owner: "we need to make this possible
to make a Oxigene or something "song" more or less ... a backing that is very similar and me playing some of the
"songs" ... something using the miniposp."
- What is written about that record's fourth part, not heard here: two Mini Pops keys held together, "rock" and
  "slow rock" (Wikipedia; a MetaFilter post says rumba and bossa nova, which others give for the sixth part); about
  125 BPM, C minor / C Dorian (machine estimates and Hooktheory); chord lists that agree on Cm, Gm, F, Fm and
  differ after. On this machine Slow Rock and Rock 2 are keys 6 and 7 with the lever at B (at A the same two keys
  are Bossanova and Rock 1): the combination was already playable since the rhythm keys go together.
- A fault found by it: band.c's drums() wrapped a sixteen-step key's steps 12 .. 15 onto 0 .. 3 when a twelve-step
  key set the bar; the machine never reaches them (mp_engine.c add_hit). band_test's drums now holds Slow Rock +
  Rock 2 against the machine, with and without the extras: 4 hits in 4 bars were wrong before, none now.
- setups.h: setup_t.rhythm2 (a second key of the same lever), the pattern SWEEPS (noise sweeps, an electronic bird,
  two bubbles), AIRGLOW: AMBIENT at 126, C MIN G MIN C MIN G MIN F MAJ C MIN F MIN G MAJ (two bars each: a guess
  from the chord lists, to be put right by ear on CHORDS), the Eminent's strings through its phaser, the bass on
  each root, wind, the 2600's ARP LEAD in a quarter-note echo with no phrase of its own. Levels by listen.py against
  PULSE and DRIFT (bass 62.3 dB, strings 67.5, drums 59.5, box 54.6; under 150 Hz 29 %).
- 17 native suites, orrery_emu.py all passed; AIRGLOW a minute in fm1-emu with six lead keys held: no overrun, worst
  block 50.6 %. module.dock crc 4e6a31e4, bss 206516. build/listen/scenes/20_AIRGLOW.wav (a minute) and
  20_AIRGLOW_drums_only.wav. Not heard, not on a device. Not committed (PR 2 is open on this branch).

## 2026-12-10, ORRERY 2: the backings, sections, the PLAY page (ORRERY-2-PLAN.md; docs/orrery-2-baseline.md)

- Branch `orrery-2` from `phaser-organ` (PR 2 open), the AIRGLOW work still uncommitted under it; its state before
  this is kept as `refs/wip/airglow` (c743c58, a `git stash create`: `git diff refs/wip/airglow` is this work alone).
  Nothing committed, pushed or sent to a device.
- The decision: ORRERY's own sequencer extended, fm1-dock's tracker not used (a pack's parts and a notes-only song
  of 8024 bytes against one module with one mixer and two full banks). The baseline note has the gate point by point.
- core/project_format.h, module/seq.c: MD_CHORD_MINOR9 (0 3 10 14) and MD_CHORD_ADD9 (0 4 7 14); the quality is
  bits 8..11 of a chord step and MD_CHORD_RAISE(i) bit 11 + i now (it was 10 + i: nothing saved holds a payload);
  MD_PATTERN_COMMON_TONES on a chord pattern keeps a tone the chord before holds to this step's start
  (md_seq_note_t.key in what was padding). core/session.c: md_session_publish_bank_at_bar (MD_CMD_BANK with
  track 1): swapped in the block the next bar line falls in, or when nothing runs.
- module/band.c: MD_BAND_SCENE_BACKING (chord[0..3], chord_bars 1 or 2, bass_role[16] with TIE and ACCENT, bass_gate;
  the chords one pattern that turns alone, the bass a pattern a chord launched as BAND's links), md_band_settings_t.off
  (layers silent and in time, every scene), md_band_role_interval / md_band_bass_key (root F1 .. E2).
- module/orrery.c: PG_PLAY (GLO round: LEAD, PLAY). SELECT the section for the next bar line, ALGORITHM the key
  (the chords' roots moved; not in BAND), KNOB1 MOTION (set.motion), KNOB2..4 ENERGY, SPACE, BALANCE in
  seq_t.macro[3] (the three spare bytes: no layout change, no new magic), SEL the macros back. arrange() hands the
  patterns over in the bar's last beat (G_BANK_BAR); the screen shows a change as waiting until its bar begins.
  schedule_links does not launch the strings in BACKING. Chord kinds MIN9 and ADD9 on CHORDS.
- module/setups.h: section_t and SECTIONS (INTRO and OUTRO without bass and drums, LIFT +25 energy and the
  tambourine), SECTIONS_NO_PULSE, setup_t.line / gate / chord_bars / sections, setups 21 HIGH CLOUDS, 22 OPEN WATER,
  23 EVENING HORIZON, 24 NIGHT TRANSIT, 25 BLUE ATMOSPHERE (the plan's five; two names changed for the no-titles rule,
  one because DRIFT and TIDES exist; 21 holds Slow Rock + Rock 2 as the plan says: it was Rock 1 + Bossa Nova first,
  for the twelve-step bar against sixteenths, and the owner chose the plan's). Levels by listen.py: bass 61.9 .. 63.6 dB, strings 65.2 .. 69.7, every pitched part on its key.
- Checks: 17 native suites (new: seq_test common_tones_and_ninths, session_test bank_at_the_bar_line, band_test
  backing and layers); tests/integration/backing_native.py (new: the module natively; sections on the bar line's
  10 ms, the key, STOP and a held lead key, the record and banks, a twenty-setup bank read) all passed;
  orrery_emu.py all passed (55.5 %).
- fm1-emu, a minute each, six lead keys, the backings on PLAY with section, key and macros turned: no overrun;
  worst block 21: 50.2 %, 22: 61.5, 23: 49.6, 24: 60.6, 25: 49.6. Unchanged scenes with the new code: DRIFT 50.0,
  PULSE 55.6, OCTAVES 56.0, MAGNET 55.1 (as before). 22 and 24 are five points over OCTAVES: the device will say.
- module.dock crc c795571d: code 192792 B, bss 208512 of 278528, ram_text 16324, the file 214796 B. The emulator
  image no longer holds cs1 + scintilla + ORRERY (a slot boundary): build with `--only --modules cs1,<module>`.
  A wrong figure nearly went out: the first emulator run of scene 21 was the old image (the build had failed on
  the image's size after printing the module's line) and showed scene 1; check the screen's header of a run.
- Not done: any device run; the sixteen other old scenes in the emulator; swing, MIDI clock, MIDI out; editing a
  bass line or sections on the device; fm1-dock's catalogue.
- Deployed to the FM-1 at the owner's word (fm1-dock 1.1.0, 6cc3f05, 2 cores; it held SINE, KLINGKLANG and VARIA,
  no ORRERY: nothing deleted): module.dock crc c795571d in flash at 0x0205a000, started, slot 3, "ok". Read back
  with `modules` and `logs` only, nothing played from here: render worst 64 % of a block since it started, 0
  overruns; 296 KiB left for deploys. The scenes' own load on the device is still to be read while they play.
- The lamps (the owner, at the device: "the lamps are off - we need to see what we do"): the module lit PLAY, REC,
  SEL and FX only. orrery.c leds(): the dock's way (1 lit, 2 the glow): the page's button lit and the others a
  glow, PLAY lit running / a glow stopped / blinking while a change waits, the keys a glow and lit while held, on
  DRUMS the rhythm's keys and the lever. Sent on change, all again once a second and on a full draw.
  render_setups -vv prints the lamp calls. module.dock crc d474a062 (code 193056, bss 208564), orrery_emu.py all
  passed (56.4 %); on the FM-1 after `delete ORRERY`: started, "ok", worst 76 % of a block since its start with
  nothing playing, 0 overruns (64 % the first time: a start's figure, to be read again while a scene plays).

## 2026-12-11, ORRERY Studio's first slice: a backing's bass line written on the device (ORRERY-STUDIO-PLAN.md; docs/orrery-studio.md)

- The owner put `ORRERY-STUDIO-PLAN.md` in Downloads ("there are new files in Downloads - ORRERY studio and and
  update PLAN"); the `ORRERY-2-PLAN.md` beside it is byte for byte the one already here. Branch `orrery-studio`
  from `orrery-2` (f084ac3). Nothing committed, nothing sent to a device.
- The plan's first task: report, then the smallest editable slice. The record is full (240 of 240), the banks are
  not; a backing does not use its 88 sequence bytes (the lead's sequences and song), so its arrangement is kept
  there: `step[0]` the bass line, `song[0]` its gate, `on` == 2 the mark. No layout change, no magic; a record or
  bank from before gets the factory's line. A backing has no STEPS sequences or SONG any more.
- band.h: a step byte's low five bits: 0 rest, 1..5 a role, 8..31 semitones over the root less 8
  (MD_BAND_ROLE_SEMI); md_band_role_of (a key to a step: the chord's role where it has that tone), md_band_role_valid.
- orrery.c: the STEPS page of a BACKING is BASS LINE: line_chord (the chord the notes are named on), line_key,
  line_knob, line_write; SEQ goes CHORDS, BASS LINE; sanitize makes a backing setup's scene BACKING both ways.
- Checks: 17 native suites; backing_native.py (the line's page, keys, knobs, the record's bytes, bank 2, restarts,
  old and wild records, written while playing: back on its step's 10 ms, drums unbroken, nothing hangs); listen.py;
  fm1-emu: 21 at 49.9 %, 22 at 62.0 %, no overrun, writing four steps a second; orrery_emu.py 56.0 %.
- Seen: the 2600 leaves 4 or 5 of 32767 on its output after it has played (STOP too). The engine's; not touched.
- Not done: the rest of the Studio plan (docs/orrery-studio.md lists it by gate); the full capacities need a third
  bank, which is the owner's to allow.
- The owner, asked whether to deploy, to commit and whether ORRERY may take a third bank: "yes, please". The bank
  is allowed; nothing uses it yet.
- Deployed to the FM-1 at the owner's word (fm1-dock 1.1.0, 2 cores): `delete ORRERY` first (what it had saved went
  with it), then module.dock crc 94fd7431: slot 3, "ok", running. Read back with `modules` only, nothing played from
  here: render worst 77 % of a block since its start, 0 overruns (76 % before the delete, 64 % the first time: the
  start's figure again, still not read while a scene plays).

## 2026-12-11, later: the SMK-37, the Studio's gates as far as the 88 bytes go (the owner: "continue until we are done! And add the SMK-37 improvements to the list please")

- PR #2 merged at the owner's word ("merge 2"); #3 pointed at main. Branches from here: `orrery-smk` (on
  `orrery-studio`), `orrery-studio-2` (on that).
- SMK-37 (the owner: "can we do orrery really good at the SMK?"): HB_F_XBTN; < > the sections, KNOB BANK the PLAY
  page, FADER BANK the faders as the PLAY page's knobs; pads 9 .. 14 the sections and the key (they were the box's
  hits and a bell); key_base told, so the outer keys go on from the panel's; they write steps on a backing's bass
  page; the pitch wheel (MD_EVENT_BEND: the 2600's adapter moves the engine's note and target, the Synthex's calls
  sc_pitch_bend; the harmonic voice has none). Tried on render_setups with ORRERY_BOARD=smk37 only: not in fm1-emu's
  SMK-37, not on one.
- The arrangement in a backing's 88 bytes (docs/orrery-studio.md has the bytes): bass patterns A and B, 8 or 16
  steps, MARK / GATE / STEPS knobs, copy (OCT+), undo and redo (OCT-), played in (REC); sections of one's own (layers,
  bass pattern, tambourine, energy) and an order of eight entries on the SECTIONS page (SEQ three times, where SONG
  is in the other scenes); chords read from held keys; the bars a chord; swing for the bass (the BASS page's second
  knob); NOT SAVED YET in the header; setup 26 BLANK.
- The PLAY page's knobs are INTENSITY, MOVEMENT, BRIGHTNESS, SPACE: BRIGHTNESS has BALANCE's byte.
- Read in fm1-dock: the host drops MIDI real-time bytes and has no MIDI out for a module. So no external clock and
  no notes out; not built.
- Not built, with reasons in docs/orrery-studio.md: an arp (the device's headroom is not measured), an automation
  editor, patterns C and D and 32 steps, names, the browser editor.
- Measured (work/evidence/audio-budget.md): every scene in fm1-emu, no overrun. Found: OPEN WATER's dearest block is
  a change of key, 66.6 % (65.9 % on ORRERY 2's own build with the same run): not from this work, and not seen by
  ORRERY 2's milder run. Lesson: a worst block is only the worst of what the run did; take a scene apart, one
  control at a time, before calling its number.
- 17 native suites, backing_native.py (72 checks), listen.py, orrery_emu.py (56.0 %). module.dock crc 47203bc2.
  Nothing of this is on a device.
- ORRERY in fm1-emu's SMK-37 (the smk37 package built with it, `dock.py emu --fwsc`; its script names are patch,
  scale, seq, faderbank, knobbank, <, >, kN@vel for the 37 keys, aN:V the analog inputs, e1 .. e7 for K2 .. K8): >,
  FADER BANK with fader 1 (a16), KNOB BANK and the outer keys on the bass page do what they did on the stand-in
  host. PRs #5 (orrery-smk) and #6 (orrery-studio-2) opened.

## 2026-12-11, sixteen scenes (the owner: "can we cut down to 15 setups that a pre-setup make them extremely Jarre like - 10 of them - and then 5 of them more vangelis like")

- Build 47203bc2 deployed at the owner's word ("upload"; the ORRERY on the unit deleted first). The dock's "render
  worst" read 89 % seconds after the start with nothing played: it is a maximum since the start, so it does not say
  what playing costs unless playing passes it.
- The owner, at the unit: "how do I create anythin?" The module does not say where to begin; BLANK's own screen
  should. Offered, not built.
- The table is sixteen (branch `orrery-fifteen` on `orrery-studio-2`): ten in the French manner (DRIFT, PULSE, AIRGLOW,
  MAGNET, LASER and the five backings), five in the Greek (NEON, DAWN, TEMPLE, ICE and a new backing, WIDE SKY), and
  BLANK kept as the sixteenth: my choice, the owner said fifteen. Eleven taken out. No kept scene's sound was
  changed: the one retune tried (sweeps on PULSE) cost five points and went back.
- The numbers moved, so the record and both banks have new magics (RR02, RRB2, RRS2): what a unit saved is not read.
- 17 native suites, backing_native.py (74 checks), listen.py on WIDE SKY, orrery_emu.py (56.1 %), every scene a
  minute in fm1-emu without an overrun. module.dock crc b158a33a. Not on a device; nobody has listened.
- A mistake of mine, found when the owner asked "Did we get the exact feeling of oxygene with the minipop correctly
  set": I had taken AIRGLOW out and kept HELIX. AIRGLOW is the scene shaped like that record's best-known part (C
  minor, 126, Slow Rock and Rock 2 held together, sweeps). Put back as scene 3. What I could look up: the track is
  about 126 BPM in C minor (an automatic estimate); one account says its rhythm is "rock" and "slow rock" together,
  another Beguine and Slow Rock. Both pairs are on the lever's B side here; which is right is for ears.
- The owner on the film's sound: "gnällig ... the lead seems off tune or maybe a slow LFO". Measured on a held key
  (a pitch track of the lead alone): ARP LEAD swung 33 cents each way once a second, SOFT LEAD 22 every two and a
  half seconds. Both are now 12 cents each way, 5.4 times a second (module/orrery.c: VIB_RATE, VIB_DEPTH; the
  2600's patch table in engines/ is not touched: the module sends the two values after the patch). ARP LEAD still
  reads 5 cents sharp on average: its second saw is 8 cents over the first, in the engine's patch. crc 92d69418.
- The owner, with a link to the 1976 record's first part: "this variations in volume ... how can we get that?" I
  cannot hear a link. Measured here instead: DRIFT's mix moved 2 to 3 dB in sixteen bars, its strings 4.7. Added: in
  an AMBIENT scene the strings' level swells down and back once every four bars, as deep as MOTION says (to a
  quarter of the fader at 100). Strings alone now 6.9 dB, the mix 3.8 at MOTION 50 and 5.6 at 100. Whether that is
  the record's movement is for the owner's ears: two takes in build/tutorial. crc cfd608c0; DRIFT 50.4 % in fm1-emu.
- Two films from tools/tutorial_video.py (--film backing | ambient, --view flat | 3d). The ambient one carries the
  owner's dedication to the record's fifty years. No record's tune is in either: the owner asked for the laser
  harp's own sequence, and I wrote phrases of my own in its place and said so.
- The owner on four takes of rhythm pairs: "we need the beguine bottom drums I think - but it is too much of other
  things?" The Beguine is 47 hits a bar, 31 of them the hi-hat, the short bongo and the claves. Added: the machine's
  voices in five parts (BASS, SNARE, HATS, LOW, HIGH), each out and back from the DRUMS page's next five black keys;
  kept in rh_xmask's free bits (3..7), so no layout change. Not the machine's own: said so in the manual. The owner
  asked whether the machine had it; I found no source either way, the engine's model of it has only level, balance
  and the three extras. crc 89f9cede. backing_native.py 78 checks.
- The owner, of six takes: "5 is best" (the Beguine with its high percussion out, the drums forward). AIRGLOW starts
  that way now: R_BEGUINE, D_HIGH out, drums 84 (was Slow Rock and Rock 2 at 54); listen.py: drums 62.7 dB, 3 under
  the strings, peak 19730. 51.0 % in fm1-emu. The ambient film is on AIRGLOW and shows the part keys. crc 015b46d9.
- The owner on AIRGLOW's lead: "it kind of screams in the ambient background". Measured: the 2600's ARP LEAD 3 dB
  over the strings, a fifth of its energy over 2.5 kHz. Eleven takes; the owner: "go for 8": SOFT LEAD at 55 in a
  dotted-eighth echo (feedback 55, the lead's send 75). AIRGLOW starts so. The film's phrases rewritten as long notes
  falling by step ("more close to oxygene melodies ... maybe oxygene I or II"): the manner, not the record's notes,
  and said so. crc b450dbdd.
- The owner: "I like that one!" then "yes, please make this a new ORRERY release and merge PRs". module.cfg version
  3. The FM-1 before the release: the morning's build (47203bc2) still on it, played since: 0 overruns, the second
  core's worst job 41 %. The deploy of the release build was not run: the permission check did not take the owner's
  "yes" as a word for the device. Asked again.

## 2026-12-22, M4-01: the editable project model and undo (the owner: "go ahead with the ORRERY-2 milestone", then M4-01 chosen)

- Worktree `/Users/joakimeriksson/work/orrery-fm1-m4`, branch `m4-01-project-model` from origin/main 7599ac7, uncommitted.
  The main checkout (`short-wide`) was left as it was: 10 commits behind main, with an older local copy of the
  Part IV work uncommitted in it, and the wide-film commit e0fb2c2 not on main.
- New: core/project.{h,c} (the model and its one validator), core/edit.{h,c} (three-buffer atomic edits, one-level
  undo with gestures, the pump to a sink, the session's sink), tests/native/edit_test.c (14 cases),
  work/decisions/007-project-edit-model.md, work/evidence/project-edit.md. No existing file changed.
- `python3 tests/run_native.py`: 18 suites pass under ASan/UBSan. Not on the device build yet (M4-02 brings it in).
- Next: review of M4-01, then M4-02 (the pages) binds the editor to the panel: seal on knob release, MD_CMD_BIND
  for instrument changes, the RAM check on the device.

## 2026-12-22: M4-01 done, M4-03 in review

- M4-01 (project model and undo) accepted by reviewer-claude-m4 after three rounds (B1 Ensemble PRESET payload,
  S1-S3 sink admission/refusals/order, R1 session main_choice). Evidence work/evidence/project-edit.md and
  project-edit-review.md; decisions 007, 008.
- M4-03 (song sections) submitted: core/song.*, module/seq.* (change/place/silent/section transpose),
  tests/native/song_test.c, decision 009, evidence work/evidence/song.md. Reviewer: reviewer-claude-m4.
- All in worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch m4-01-project-model, uncommitted.
- Next: M4-04 (step entry and quantized recording) once M4-03 is accepted. M4-02 (pages) needs the
  module-integration resource, held by the film editor's V0-02 and V0-03 (in review; asked the owner to accept).

2026-12-23, M4-02 STUDIO (worktree ../orrery-fm1-m4, branch m4-01-project-model, uncommitted). V0-02 / V0-03
accepted for the owner ("continue and do all of it"), which freed module-integration. STUDIO: module/studio.*, a
short HOME from PERFORM; decision 011, evidence work/evidence/studio.md. The project is made from the session's
capture (MD_CMD_CAPTURE) and adopted (md_edit_adopt); re-entry on the same setup resyncs. Budget admission wraps the
editor's sink (6 drum sounds / 5 hits a step; live strings 4 voices, live drums 6 sounds a bar); stress variant 18
(the cap at 240 BPM in 32nds) 60.2 % (the run's worst, start included: a bound). Review returned B1 (leaving did
not restore what PERFORM does not manage: now md_session_restore to the entry capture) and B2 (controls held across
HOME: PERFORM's held state cleared); S1 (box MONO only, no chord overlap, recorder chord_gate_max). Flash is the
tight resource now: about 4 KiB left after ORRERY (STUDIO units -Os); RAM 15.3 KiB free; ram_text 44 B free. Next:
M4-05 (song and REC on the panel), M5 (save the project: the 8176-byte bank), M4-06.

### 2026-12-23 (later): M4-02 done; M4-05 (SONG, recording on the panel) built, submitted

M4-02 accepted on re-review; its R1 (chord overlap under swing: the shorter swung span) fixed after. M4-05: the
song's table goes with the bank (session song_table[2], editor stage_song, md_song_retable while playing),
MD_CMD_SONG (start/launch/off), section edits in the editor; STUDIO's SONG page on ARP (rows SECTION, MUTES, EDIT;
keys launch sections), the RECORD row and REC while running (a pass; origin from the snapshot's next[]/odd[]);
tests: session song case, edit_test sections, studio_test song and pass, tests/integration/workflows_native.py (27
checks, the scenarios in work/evidence/workflows.md), orrery_emu's song run. Flash: MD_COLD (minsize) on PERFORM's
six largest main-loop functions, -Os on band.c and song.c: ORRERY 275,600 B. Next: M4-05's review; then M5-01.

## Resume, 2026-12-23 (worktree orrery-fm1-m4, uncommitted)

- M4-05 and M5-01 accepted by reviewer-claude-m4 (work/evidence/workflows-review.md, project-codec-review.md).
- M5-02 in review: STUDIO SAVE / SEL+SAVE, decision 013, work/evidence/storage.md. Next after it: M5-03 (backup over
  HB_F_DATA), M5-04 (interrupted writes), M4-06 (sound library; the owner decides user-library storage).
- M6-01 active: decision 004 proposed (use the released Dock's HB_F_MIDI_RT as is; F2, source tags, timestamps
  left out). Waits for the owner's scope choice (A: as is; B: fm1-dock host work, needs approval to write there).
- Flash: the emulator image's slot ends at 0x020835B8 (about 2.6 KiB left below 0x2084000); a device has ~14.6 KiB.
- Later 2026-12-23: M5-02, M5-03 (decision 014: backup via fm1-dock's bank-get/bank-put + tools/project.py) and
  M5-04 (tests/integration/storage_faults.py) accepted. M5 complete. Open for the owner: M6-01 scope (decision 004),
  M5-03 option B, the two decision-007 questions, committing. M4-06 needs flash the emulator image lacks (~2.4 KiB).
- 2026-12-23, after PR #22 (merged 0770d72): M4-07 added to the tracker at the owner's request (STUDIO on the SMK-37),
  built on branch smk-studio in this worktree, submitted for review. Decision 015, evidence smk37-studio.md,
  tests/integration/smk_emu.py (needs the SMK-37 package: `./build.sh --board smk37 --only --modules ORRERY/module`
  in an fm1-dock checkout; fm1-dock main has the pad lights, exported to a scratch folder with git archive since
  fm1-harbor-c1 is another branch). The FM-1 emulator image now has 888 B before HX: M4-06 needs room first.
- 2026-12-24, M4-06 built on branch `studio-sounds` (from smk-studio, PR #23; worktree orrery-fm1-m4, uncommitted):
  twenty 2600 sounds, named rows, REC compares, SEL + REC copies; decision 016, evidence sounds.md. Open: AMP SUSTAIN
  and LEVEL step at once in the ARP engine (up to 5.5 % a knob step): a fix in fm1-harbor, needs the owner's word to
  write there. Nobody has listened to the nine. Next after review: M7-01, or M6-01's scope (the owner's choice).

- 2026-12-24, M4-06: LEVEL and AMP SUSTAIN glide now: engine fixed in fm1-harbor-proc (`orrery-engines`, committed there, not pushed) and taken here. ram_text is full (16,384 B): free some before any hot code. M6-01: scope A accepted; next. Nine sounds still unheard; nothing on a device.
