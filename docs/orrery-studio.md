# ORRERY Studio: what is built, what it takes, what is left

Written 2026-12-11 against `ORRERY-STUDIO-PLAN.md` (in this repository's root), which sits on top of
`ORRERY-2-PLAN.md` and `docs/orrery-2-baseline.md`. It says where the Studio's data lives, what each of the plan's
gates has now, what was measured, and what is not done. `MANUAL.md` is the player's side of it.

Nothing here has been measured on a device or heard by a person. The SMK-37's controls were tried on a host that
says it is an SMK-37 (`tools/render_setups.c`, `ORRERY_BOARD=smk37`) and, for its buttons, a fader and the outer
keys, in fm1-emu's SMK-37 (below); not on one.

## Architecture: unchanged

The decision of `docs/orrery-2-baseline.md` stands: ORRERY's own sequencer and session, one transport, no tracker.
The Studio's logical tracks are ORRERY's five:

| Studio's track | ORRERY's | State |
| --- | --- | --- |
| STRINGS | track 2: Eminent or an ENSEMBLE pad | four chords, by the knobs or read from held keys |
| BASS | track 0: an ARP 2600 | two patterns written or played in on the device |
| RHYTHM | track 3: Mini Pops | rhythm keys held together, lever, extras (DRUMS page) |
| LEAD | track 1: 2600, Synthex or the harmonic voice | the keys, always free |
| ATMOS | track 4: the effects box and the wind | the effect sequence (FX SEQ), the slow sweeps (MOVEMENT) |
| ARP | none | **not built** (below) |

## Storage: the record is full, the banks are not

| Where | Size | Used | Written |
| --- | ---: | ---: | --- |
| the settings record | 240 B | 240 B (`set_t` 152 + `seq_t` 88) | two seconds after a change |
| bank 1, the setups | 8176 B | 2436 B (16 x 152 + 4; 3956 B when there were 26) | SAVE |
| bank 2, their sequences | 8176 B | 1412 B (16 x 88 + 4; 2292 B when there were 26) | SAVE |
| a third bank | 8176 B | none. The owner allowed one on 2026-12-11; nothing uses it yet | |

A backing does not use its 88 sequence bytes for the lead's sequences and song (its lead is the player's), so **a
backing's arrangement lives in those 88 bytes**: in the record after two seconds like every other change, in bank 2
by SAVE, with no new layout and no new magic. Every byte not named is 0, and 0 always means "as the factory has it",
so a record or bank of any earlier build reads as it was.

| Bytes of `seq_t` in a BACKING scene | |
| --- | --- |
| `step[0]`, `step[1]`, 16 each | the bass's patterns A and B: a step a sixteenth (below) |
| `step[2]`, `step[3]`, 16 each | 0: kept for a second voice's two patterns |
| `song[0]` | the bass's gate, percent of a sixteenth, 10 .. 100 |
| `song[1]` | 0 (a second voice's gate) |
| `song[2]` | bits 0 .. 1 the bars a chord (0 the factory's, 1 or 2); bit 2 + i: pattern i is eight steps |
| `song[3]` | bit 7 the order plays; bits 0 .. 4 the bass's swing over 50 percent |
| `song[4 .. 11]` | the four sections, two bytes each: bit 7 the player's own (else the factory's), bits 0 .. 3 the layers out, bit 4 the bass plays B, bit 6 the tambourine; then the energy, -60 .. 60 |
| `song[12 .. 15]`, `div[0 .. 3]` | the order: eight entries, each bit 7 set, bits 0 .. 1 the section, bits 2 .. 5 the times round less one; the first 0 ends it |
| `on` | 2: these bytes are an arrangement (0 or 1: from before, which gets the factory's line) |
| `macro[3]` | INTENSITY, SPACE, BRIGHTNESS, -50 .. 50 (MOVEMENT is `set_t.motion`) |

A step byte (`module/band.h`): bits 0 .. 4 are 0 a rest, 1 .. 5 a role of the chord (root, third, fifth, seventh,
octave), 8 .. 31 that many semitones over the root less 8; bit 6 tied to the step before, bit 7 accented; bit 5 is 0.
A role follows the chord's kind; semitones move with its root: the plan's TONES and ROOT follow modes, a step at a
time. Its OFF (absolute notes) is not there.

`macro[2]` was BALANCE in ORRERY 2: a value saved as that is read as BRIGHTNESS now.

**What does not fit.** The plan's full sizes (four patterns of 32 steps for two voices, chord events with
inversions and lengths, automation curves, names) are about 400 bytes a scene: not in the record, and more than a
bank for 26 scenes (the scenes are sixteen since: 400 bytes each is 6400, and would fit one). They would go in the third bank, written by SAVE only. The 88 bytes are now used but for the
second voice's 34.

## The plan's gates

| Gate | Built | Not built |
| --- | --- | --- |
| 1. One editable slice | chords, a bass pattern, the rhythm, a free lead, save and reload | |
| 2. Chords | a chord read from held keys (any inversion; sevenths and ninths also without the fifth); one or two bars a chord; the bass follows by role or by semitones | a length for each chord, more than four, inversions to choose, absolute (OFF) notes |
| 3. Steps | patterns A and B; 8 or 16 steps (the other eight kept); tie, slide, accent, rest, one gate; copy; one level of undo and redo; the factory's arrangement back; NOT SAVED YET | patterns C and D, 32 steps, a gate for each step, clear and rotate, paste between scenes |
| 4. Rhythm, mixer, motion, macros | INTENSITY, MOVEMENT, BRIGHTNESS, SPACE on the PLAY page and an SMK-37's faders, reset by SEL; swing for the bass | **an arp track**; an automation editor (MOVEMENT is one depth for the two built-in sweeps); a rhythm queued for the bar line (it changes at once, as before) |
| 5. Live record, sections, chain | the bass played in while it runs, to the nearest step, over what is there; each section's layers, bass pattern, tambourine and energy; an order of eight entries with repeats | a count-in, replace mode (it overdubs), recording the lead |
| 6. Templates | the backings are editable and BLANK (26 then, 16 now) is empty; "a backing of your own" in the manual, by the real controls | names for user scenes, more than 26 scenes, save as, duplicate, delete |
| 7. Browser editor | | all of it |

**Why there is no arp.** The cheapest place for a second sequenced voice is the effects box (track 4), which already
plays a run up the chords in AMBIENT scenes. Each of its notes is one of the box's eight voices ringing for most of a
second, and the dearest backing is at 62 to 67 percent of a block in the emulator with no arp. The plan makes the arp
depend on measured headroom, and the device's headroom has not been measured. The bytes for it are kept.

## On an SMK-37

| | |
| --- | --- |
| the outer ten keys | go on from the panel's in the module's octave (`key_base`); on a backing's bass page they write steps |
| < and > | the section before and after, from the next bar line, on any page |
| KNOB BANK | the PLAY page and back |
| FADER BANK | the faders are four levels, or the PLAY page's four knobs |
| pads 9 .. 12, 13 and 14 | the four sections; the key down and up (they were the effects box's hits) |
| pitch wheel | bends the lead two semitones (the 2600 and the Synthex; not the harmonic voice) |

In fm1-emu's SMK-37 (`./build.sh --board smk37 --only --modules cs1,<module>`, then `tools/dock.py emu --fwsc
build/fm1-dock-smk37.fwsc`), two runs, read from the screen at their end: **>** put LIFT on the header, FADER BANK
(lit) made fader 1 INTENSITY (+38), KNOB BANK (lit) opened PLAY; on HIGH CLOUDS' bass page the low outer C wrote C2,
the top outer C wrote C3 and the first middle key F2, as on the stand-in host: the outer keys come in the module's
octave. The pads, the pitch wheel and < were not run there.

## What fm1-dock does not give a module

Read in `firmware/src/dock.c` and `firmware/dock/hb_module.h` of the tree this is built with:

- **MIDI clock.** The host drops real-time bytes before a module sees them, so ORRERY cannot follow an external
  clock.
- **MIDI out.** There is no call for a module to send MIDI, so the backing cannot be sent as notes.

Both are fm1-dock changes first; neither was made.

## Measurements

Built with fm1-dock's toolchain from `orrery-engines` (dd948cd): `module.dock` crc 47203bc2. fm1-emu, two cores.

| | ORRERY 2 with the lamps (d474a062) | this build | limit |
| --- | ---: | ---: | ---: |
| code | 193 056 B | 207 980 B | |
| `.data` | 44 B | 44 B | |
| `.bss` | 208 564 B | 209 220 B | 278 528 B |
| RAM code | 16 324 B | 16 324 B | 16 384 B |
| the `.dock` file | not recorded | 230 236 B | 278 528 B |

The emulator image holds CS-1 and ORRERY (`--only --modules cs1,<module>`), as before.

Worst block of a minute, six lead keys held from the sixth second, 10 304 blocks, no overrun in any run. (The
numbers in these tables are the scenes' of the time, when there were twenty-six: the sixteen of now are measured
under [Sixteen scenes](#sixteen-scenes), below.)

| Scenes, on their LEAD page | worst block | ORRERY 2 |
| --- | ---: | ---: |
| 1 DRIFT | 50.4 % | 50.0 % |
| 2 PULSE, 4 OCTAVES, 5 MAGNET | 56.5, 56.4, 56.5 % | 55.6, 56.0, 55.1 % |
| 15, 20 | 49.8, 49.7 % | not run then |
| 3, 6 .. 14, 16 .. 19 (fourteen scenes) | 47.9 % each | 47.3 % (before ORRERY 2) |

All twenty older scenes were run: the sixteen that ORRERY 2 left unmeasured are in the last two rows. They are
about half a point over their figures of before, the same in every one. (Thirteen of the fourteen in the last row
were run on the build one change before this one, crc 9a16e4e8, which differs by the order parameters are sent in
and a line of text; scene 3 was run on both: 47.9 % each time.)

| Backing | PLAY page: sections, key and macros turned | bass page: a step written every 250 ms |
| --- | ---: | ---: |
| 21 HIGH CLOUDS | 53.3 % | |
| 22 OPEN WATER | 66.6 % | 62.0 % |
| 23 EVENING HORIZON | 51.8 % | |
| 24 NIGHT TRANSIT | 62.3 % | |
| 25 BLUE ATMOSPHERE | 50.0 % | |

**OPEN WATER's dearest moment is a change of key.** Taken apart, a minute each: nothing turned 61.6 %; sections
alone 62.0; each macro alone 61.7 to 62.4; the key alone, moved by four and six semitones every few seconds,
66.6 %. Five minutes with nothing turned: 62.9 % (its effects box plays by chance, so a longer run finds a dearer
block); five minutes with everything turned: 65.4 %. This is not new: ORRERY 2's build (d474a062) gives 65.9 % with
the same key-only run. Its 61.5 % in `docs/orrery-2-baseline.md` came from a run that moved the key by two
semitones every fifteen seconds. The plan's line is 70 % on the device, and **the emulator is not the device**: this
scene, with the key moved while it plays, is the first thing to measure there.

Sending the parameter groups one a main-loop pass while the band plays (`pump`) was tried against that peak and did
not move it; it is kept, since it cannot make a block dearer.

`tests/integration/orrery_emu.py`: all passed, worst block 56.0 %.

## Sixteen scenes

2026-12-11, the owner: "can we cut down to 15 setups that a pre-setup make them extremely Jarre like - 10 of them -
and then 5 of them more vangelis like". The table (`module/setups.h`) is sixteen: the fifteen, and BLANK kept as the
sixteenth because writing a backing from nothing starts there (the owner has not said whether it counts).

| Now | Was | Kind | |
| --- | --- | --- | --- |
| 1 DRIFT | 1 | ambient | unchanged |
| 2 PULSE | 2 | band | unchanged |
| 3 AIRGLOW | 20 | ambient | its rhythm since: the Beguine without its high percussion, forward (the owner's choice of six takes); it was Slow Rock and Rock 2, far back |
| 4 MAGNET | 5 | band | unchanged |
| 5 LASER | 6 | ambient | unchanged |
| 6 HIGH CLOUDS | 21 | backing | unchanged |
| 7 OPEN WATER | 22 | backing | unchanged |
| 8 EVENING HORIZON | 23 | backing | unchanged |
| 9 NIGHT TRANSIT | 24 | backing | unchanged |
| 10 BLUE ATMOSPHERE | 25 | backing | unchanged |
| 11 NEON | 8 | ambient | unchanged |
| 12 DAWN | 9 | ambient | unchanged |
| 13 TEMPLE | 17 | ambient | unchanged |
| 14 ICE | 16 | ambient | unchanged |
| 15 WIDE SKY | new | backing | D major, 68: a root pulse in sixteenths, a dusk orchestra, bells, no rhythm machine; the lead is the Synthex's filtered brass |
| 16 BLANK | 26 | backing | unchanged |

Taken out: HELIX, OCTAVES, TIDES, RAIN, CAVERN, BREATH, STORM, ORBIT, COMET, PRISM, VESPER. Why these: OCTAVES and
NIGHT TRANSIT are the same band (bright violins, Rock 3), TIDES and OPEN WATER the same sea, BREATH and DRIFT the
same far Bossa Nova; HELIX has neither the string ensemble nor the rhythm machine; the others were places of
neither manner. (AIRGLOW was taken out at first, as HIGH CLOUDS' double, and HELIX kept. That was wrong: the owner
asked for the feeling of the 1976 record, and AIRGLOW is the scene shaped most like its best-known part: C minor at
126, the two rhythm keys, the sweeps. Put back the same day in HELIX's place.) Their
sounds, sequences, rhythms and effect patterns are all still chosen on the pages; the blocks are in the history
(the commit before this one).

**What "in the manner of" rests on here.** One to ten were chosen, not retuned: each already stood on the string
ensemble through its phaser, the rhythm machine, the 2600's lines and the box. One retune was tried and taken back:
the box's noise sweeps through its phaser on PULSE cost five points of a block (61.6 % against 56.5 % in fm1-emu),
which would have made it as dear as OPEN WATER. Eleven to fifteen have no rhythm machine, and WIDE SKY is new.
Whether they sound like the records is for ears: nobody has listened to this table.

**Saved scenes of before are not read.** A bank and a record keep a scene by its number, and the numbers moved: new
magics (`RR02`, `RRB2`, `RRS2`). A unit that saved under the twenty-six starts on the factory's sixteen.

Measured as above (fm1-emu, two cores, a minute, six lead keys, 10 304 blocks, no overrun; crc b158a33a: code
206 484 B, bss 205 252 B, the file 228 740 B; all but AIRGLOW on the build before it was put back, crc 76b73f5e):

| Scene | worst block |
| --- | ---: |
| 1 DRIFT | 50.2 % |
| 2 PULSE | 56.3 % |
| 4 MAGNET | 56.1 % |
| 3 AIRGLOW | 49.7 % |
| 5 LASER, 11 NEON, 12 DAWN, 13 TEMPLE, 14 ICE, 16 BLANK | 47.9 % each |
| 6 HIGH CLOUDS | 52.1 % (PLAY page: sections, key and macros turned) |
| 7 OPEN WATER | 66.8 % (the same) |
| 8 EVENING HORIZON | 51.8 % (the same) |
| 9 NIGHT TRANSIT | 62.4 % (the same) |
| 10 BLUE ATMOSPHERE | 47.9 % (the same) |
| 15 WIDE SKY | 47.9 % (the same) |

47.9 % is the worst block of the start, before a scene is chosen: a scene that reads it never passed it. `listen.py`
on WIDE SKY: strings 68.3 dB, bass 62.7 (5.6 under), the box 48.7, peak 17 715 of 32 767; with a brass phrase
played, peak 19 120.

## Checks run

- `python3 tests/run_native.py`: 17 suites with the sanitizers. New: the step byte and key-to-step for every chord
  kind (`band_test`), the pitch wheel on the 2600's adapter (`adapters_test`).
- `python3 tests/integration/backing_native.py`: the module played natively. Besides ORRERY 2's checks: the bass
  page (keys, knobs, the record's bytes, bank 2, restarts, records from before and with bytes that are no step,
  writing while it plays); patterns A and B, eight steps, copy, undo and redo; a section's layer taken out while it
  plays; the record of an arrangement; the order played (a section's bass in on its bar line's 10 ms, round again)
  and held by a section asked for by hand; chords from held keys; NOT SAVED YET until SAVE; the bass played in;
  INTENSITY and BRIGHTNESS heard; swing; BLANK silent, then playing with a chord and a note written; an SMK-37's
  first key, < >, pads, KNOB BANK, FADER BANK, pitch wheel and outer keys, and an FM-1 host left alone.
- `tools/listen.py`, `tests/integration/orrery_emu.py`, and the table above in fm1-emu.

## Seen, not changed

- The 2600 leaves 4 or 5 of 32 767 standing on its output once it has played (after STOP too): 76 dB down,
  constant. It is the engine's (a copy from fm1-harbor), and was there before this work.
- HIGH CLOUDS' bass shows a turn of its cutoff in its level more than in its edge: its filter is opened by its
  envelope at every note. BRIGHTNESS does to it what its CUTOFF knob does.

## Not done

- **Hardware**, all of it: the load while scenes play (OPEN WATER and NIGHT TRANSIT first), thirty minutes, the
  one-core fallback, power-cycle recall, an SMK-37. The plan's times (a backing in three minutes, a note in three
  moves) are the owner's to try: SEQ twice, SELECT to the step, a key is three.
- Listening. Levels and the macros' ranges were set by measurement and by reading the code.
- What the gates' right-hand column lists, and the two things fm1-dock does not give.
- ORRERY 2's scene file format, and its release: fm1-dock's catalogue still carries ORRERY 0.1.0.
