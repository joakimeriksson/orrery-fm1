# ORRERY Studio: the first slice, and what the rest would take

Written 2026-12-10 against `ORRERY-STUDIO-PLAN.md` (in this repository's root), which sits on top of
`ORRERY-2-PLAN.md` and `docs/orrery-2-baseline.md`. The plan's first task: say what reusing the tracker and the
sequencers means for the architecture and the resources, then build the smallest editable slice (a chord
progression, a bass pattern, a Mini Pops rhythm, a free lead, save and reload) and stop there. This is that report.
Nothing of it has run on a device.

## Architecture: unchanged

The decision of `docs/orrery-2-baseline.md` stands: ORRERY's own sequencer and session, one transport, no tracker.
The Studio plan adds nothing that changes its reasons (a pack's parts are separate modules without a shared mixer;
a tracker song is notes, not chords and roles). What the Studio plan calls logical tracks are ORRERY's five:

| Studio's track | ORRERY's | State |
| --- | --- | --- |
| STRINGS | track 2: Eminent or an ENSEMBLE pad | chords written on the CHORDS page (root, kind, the keys set the root) |
| BASS | track 0: an ARP 2600 | **new: a line written on the device** |
| RHYTHM | track 3: Mini Pops | rhythm keys held together, lever, extras (DRUMS page) |
| LEAD | track 1: 2600, Synthex or the harmonic voice | the keys, always free |
| ATMOS | track 4: the effects box and the wind | the effect sequence (FX SEQ), the slow sweeps (MOTION) |
| ARP | none | not built. Track 4 already plays a run up each chord in AMBIENT scenes: the cheapest place for it. A third 2600 has not been measured |

## Storage: the record is full, the banks are not

| Where | Size | Used | Written |
| --- | ---: | ---: | --- |
| the settings record | 240 B | 240 B (`set_t` 152 + `seq_t` 88) | two seconds after a change |
| bank 1, the setups | 8176 B | 3804 B (25 x 152 + 4) | SAVE |
| bank 2, their sequences | 8176 B | 2204 B (25 x 88 + 4) | SAVE |
| further banks | 8176 B each | none | the dock has nine bank places for all its modules together |

The record has no spare byte. A backing scene, though, does not use its 88 sequence bytes: they hold the lead's four
sequences and its song, and a backing leaves the lead to the player. So **a backing's arrangement lives in those 88
bytes**, with nothing new in flash and the same two-second rule as every other change:

| Bytes of `seq_t` in a BACKING scene | |
| --- | --- |
| `step[0]`, 16 | the bass line: a step a sixteenth (below) |
| `step[1..3]`, 48 | 0: room for three more sixteen-step patterns |
| `song[0]` | the line's gate, percent of a sixteenth, 10 .. 100 |
| `song[1..15]`, `div[0..3]`, 19 | 0: room for sections (four of three bytes) and a little more |
| `on` | 2: these bytes are an arrangement (0 or 1: a record or bank from before, which gets the factory's line) |
| `macro[3]` | the PLAY page's ENERGY, SPACE, BALANCE, as before |

A step byte (`module/band.h`): bits 0 .. 4 are 0 a rest, 1 .. 5 a role of the chord (root, third, fifth, seventh,
octave), 8 .. 31 that many semitones over the root less 8; bit 6 tied to the step before, bit 7 accented; bit 5 is 0.
A role follows the chord's kind; semitones move with its root. These are the plan's TONES and ROOT follow modes, a
step at a time. Its OFF (absolute notes) is not there.

No layout changed and no magic: older records and banks are read, and a unit that goes back to the build before
plays the factory's lines again.

**What the plan's full capacities would take.** Four patterns of 32 steps for bass and for an arp are 256 bytes a
scene; with chord events, sections, a chain and automation about 400. That is not in the record, and 25 scenes of
it are 10 000 bytes: more than a bank. It needs a third bank of ORRERY's own (one of the dock's nine), which then
holds either all 25 scenes at about 320 bytes each or fewer scenes at full size, and it would be written by SAVE
only. That was the owner's decision (the plan: no change of what is in flash without approval), and on 2026-12-11
the owner allowed it: ORRERY may take a third bank. This build does not use one yet. Inside the 88 bytes
there is room for a second bass pattern, an arp of two patterns and editable sections, sixteen steps each.

## The slice

| The plan's slice | How |
| --- | --- |
| one chord progression | the CHORDS page, as before: four chords, root and kind by the knobs, the root by a key (REC) |
| one bass pattern | **the BASS LINE page** (SEQ twice in a BACKING scene): the keys write a step and go on, ARP a rest, SELECT the step, KNOB1 .. 4 note, tie, accent, gate |
| Mini Pops rhythm | the DRUMS page, as before |
| independent live lead | every page but BASS LINE and the parts' own; MIDI notes always |
| save and reload | the record after two seconds, every scene's by SAVE (bank 2) |
| edit while it plays | a written step is in the pattern at once and is heard at its next turn; the clock, the drums and the lead go on |

A key is a note on the chord that plays (stopped: the CHORDS page's chord). If the chord has that tone the step is
kept as its role, else as its semitones over the root. The keyboard's first key of the root is the root at the
bass's own pitch, and the keys from there are the two octaves over it; the OCT buttons change nothing, so a line can
be written from wherever the keyboard stands. Stopped, a key is heard on the bass as the line will play it; running,
it is not sounded by hand (the bass has one voice, and the line is using it).

`MANUAL.md` has the page for a player ("Bass line").

## Measurements

Built with fm1-dock's toolchain from `orrery-engines` (dd948cd): `module.dock` crc 94fd7431.

| | ORRERY 2 with the lamps (d474a062) | this build | limit |
| --- | ---: | ---: | ---: |
| code | 193 056 B | 197 252 B | |
| `.data` | 44 B | 44 B | |
| `.bss` | 208 564 B | 208 564 B | 278 528 B |
| RAM code | 16 324 B | 16 324 B | 16 384 B |
| the `.dock` file | not recorded | 219 508 B | 278 528 B |

No RAM was added: the editor works on the settings the module already holds. The emulator image with CS-1 beside
it is 577 244 of 581 564 bytes: about 4 KiB from the next thing not fitting.

Worst block of a minute in fm1-emu, two cores, 10 304 blocks, six lead keys held from the sixth second, the scene on
its BASS LINE page with a step written every quarter of a second while it plays (each one a rebuilt bank swapped
into the sequencer), the note and the gate turned between:

| Scene | worst block | overruns | on the PLAY page before |
| --- | ---: | ---: | ---: |
| 21 HIGH CLOUDS | 49.9 % | 0 | 50.2 % |
| 22 OPEN WATER (the dearest backing) | 62.0 % | 0 | 61.5 % |

`tests/integration/orrery_emu.py`: all passed, worst block 56.0 %. **The emulator is not the device.**

## Checks run

- `python3 tests/run_native.py`: 17 suites. New in `band_test`: a step of semitones on every kind of chord and in a
  built line (the same over each root), a key to a step and back for every kind and all 24 semitones, which bytes
  are steps.
- `python3 tests/integration/backing_native.py`: the module played natively. New: the line's page and its names;
  written with keys, ARP and the knobs; the bytes in the record and in bank 2; back after a restart, from the record
  and from the banks alone; a record from before (zero, or a song switched on) gets the factory's line; bytes that
  are no step become rests; the keyboard an octave down writes the same notes; stopped, a key sounds on the bass and
  not the lead; written while it plays, the bass stops with its steps and comes back on its step's 10 ms, the drums
  never stop, and with every step a rest nothing is left sounding.
- fm1-emu: the table above, `tests/integration/orrery_emu.py`.

## Seen, not changed

- The 2600 leaves 4 or 5 of 32 767 standing on its output once it has played (after STOP too): 76 dB down,
  constant. It is the engine's (a copy from fm1-harbor), and was there before this work.

## Not done

Against the Studio plan's gates. Gate 1 (the slice) is what is above.

- **Gate 2, chords:** capturing a whole chord from held keys (a key sets the root only), a length for each chord
  (one or two bars for all four, the factory's), inversions, more than four chords.
- **Gate 3, steps:** patterns A to D, 8 or 32 steps, a gate for each step, copy, clear, rotate, undo, a way back to
  the factory's line, a mark for changes SAVE has not kept.
- **Gate 4:** the four macros by the Studio's names. The PLAY page still has ORRERY 2's MOTION, ENERGY, SPACE and
  BALANCE; INTENSITY and MOVEMENT are ENERGY and MOTION by other names, SPACE is SPACE, BRIGHTNESS is new and
  BALANCE would go. An arp track. An automation editor (MOTION is one depth for two fixed sweeps).
- **Gate 5:** recording while it plays, editable sections, a chain of sections.
- **Gate 6:** a blank scene, named user scenes, a quick start by the real controls.
- **Gate 7:** the browser editor.
- **Hardware:** all of it. The plan's times (a backing in three minutes, a note in three moves) are the owner's to
  try: SEQ twice, SELECT to the step, a key is three.
