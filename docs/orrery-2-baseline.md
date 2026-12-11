# ORRERY 2: baseline, architecture and results

Written 2026-12-10 against `ORRERY-2-PLAN.md` (in this repository's root). It says what the code already had, what
was decided, what was built, what was measured and what was not. Nothing here has run on a device.

## Where the code is

The plan names the fm1-dock repository. ORRERY's source is not there: it is this repository
(`joakimeriksson/orrery-fm1`), built with fm1-dock's toolchain (`HB_MOUNT`); fm1-dock carries only the built
`orrery.dock` (0.1.0) in its catalogue. The work was done here, on branch `orrery-2` (from `phaser-organ`, PR #2),
and fm1-dock was not touched.

| What | Where |
| --- | --- |
| the module: pages, settings, the main loop | `module/orrery.c` |
| the factory scenes, effect patterns, sections | `module/setups.h` |
| the parts as sequencer patterns | `module/band.c`, `module/band.h` |
| the sequencer (sample-exact, five tracks, four patterns each) | `module/seq.c` |
| transport, session, mixer, router | `core/` |
| engines (copies from fm1-dock: do not fork) | `engines/` |
| fm1-dock's tracker and packs (KLINGKLANG, BAND) | `~/work/fm1-dock/modules/lib/tracker.c`, `pack.c` |

## What the plan asks for that was already there

| Plan | State before this work |
| --- | --- |
| one master clock for every timed part | `core/transport.c`: 96 PPQN in hundredths of a tick, fractional carry, no drift (`transport_test`) |
| events on their sample, offs before ons at one timestamp | `module/seq.c` (priorities RESTORE, LOCK, RELEASE, TRIGGER) |
| note ownership: STOP does not end a held lead key | the sequencer owns its notes by token; the panel is another source |
| pattern changes on the next bar | `md_seq_launch`, used for the bass sequence's links |
| automatic strings, bass, Mini Pops, a free lead | twenty scenes (AMBIENT: held bass; BAND: a 1601 bass line) |
| shared echo and reverb, per-part sends | `core/mixer.c`, `effects/` |
| slow motion of the filters | `motion()`: the bass's cutoff over eight bars, the strings' filter over sixteen |
| saved scenes, an older bank still read | settings record (240 bytes), banks 1 and 2; a bank of fewer setups is read |
| Mini Pops rhythms held together | `band.c drums()`, checked against the engine (`band_test`) |

What was missing: a bass line that follows the chords, ninth chords, common tones kept between chords, sections,
changes that wait for the bar line when they need new patterns, macros, a page to perform from, the five scenes.

## Architecture decision

**ORRERY's own sequencer is extended. The tracker is not used.** The plan's gate, point by point:

1. KLINGKLANG has no code of its own: it is a pack (`parts = ...` in a `module.cfg`), four separate modules with
   the dock's tracker in front. ORRERY is one module with one session; its engines are not parts of a pack, and it
   shares one echo, one reverb and a mixer between them, which a pack does not have.
2. The tracker stores notes, not chords or roles: a song is 8024 bytes and a module's bank 8176. ORRERY's two
   banks already hold its setups and its sequences.
3. ORRERY's sequencer already had the transport, the bar-quantised launch and the note ownership the plan asks
   for. It needed three small additions (below), each tested by itself.
4. ORRERY stays one module. Nothing calls across modules.

No second transport was made.

## What was built

| Phase | What | Where | Check |
| --- | --- | --- | --- |
| B | two four-voice ninths (MIN9: root, third, seventh, ninth; ADD9: root, third, fifth, ninth); the chord quality is four bits of a chord step now | `core/project_format.h`, `module/seq.c` | `seq_test: common_tones_and_ninths` |
| B | common tones: a chord pattern can keep the notes two chords share sounding (no off, no new attack) | `module/seq.c: keep_common` | same |
| B | a bank published for the next bar line: swapped in the block the line falls in, before its steps | `core/session.c: bank_at_bar` | `session_test: bank_at_the_bar_line` |
| C | the BACKING scene: four chords, a bass line of sixteen roles, layers that can be off and stay in time | `module/band.c: backing, finish` | `band_test: backing, layers` |
| D | five factory scenes (21 to 25) and four sections each | `module/setups.h` | `tools/listen.py`, `backing_native.py` |
| E | the PLAY page (GLO twice): section, key, four macros | `module/orrery.c` | `backing_native.py`, emulator |
| F | macros kept in three bytes that were spare; twenty-five setups in the banks; older banks and records read | `module/orrery.c` | `backing_native.py: what is kept` |

How a section or key change lands on the bar: the main loop builds the patterns as they will be and, in the bar's
last beat, hands them to the session for the bar line (`arrange`, `send_bank(1)`). The session swaps them in the
block that contains the line. No step of any pattern lies between a block's start and a bar line inside it, so the
old patterns play to the bar's last step and the new ones from its first. A layer that is off keeps its patterns'
lengths with nothing in them, so it comes back in time. What a section does to the levels and the bass's cutoff
(its energy) is not in the patterns: it starts moving when the patterns are handed over, up to a beat before the line,
and takes about a fifth of a second.

The settings layout did not change (`set_t` 152 bytes, `seq_t` 88: no new magic). The key is not a new field: it
moves the scene's chords. ENERGY, SPACE and BALANCE are in `seq_t`'s three spare bytes, which every older record
and bank has as zero, and zero means "as the scene is".

## Where this differs from the plan

- **Names.** The project's rule is that nothing a player sees names an artist, record or track. "Oxygen Clouds"
  and "Neon Equinox" became HIGH CLOUDS and NIGHT TRANSIT. "Ocean Drift" became OPEN WATER (there is a DRIFT and a
  TIDES already).
- **Scene 21's rhythm is the plan's**: Slow Rock + Rock 2 (lever B, keys 6 and 7). Slow Rock's bar is twelve
  triplet steps, so the drums roll in threes under a bass in straight sixteenths. It was first built with Rock 1 +
  Bossa Nova to avoid that; the owner chose the plan's pairing. To compare on the DRUMS page: lever A on the same
  two keys is Bossa Nova + Rock 1.
- **The existing setups are twenty, not seventeen**, and keep their numbers; the new ones are 21 to 25.
- **Sections are layers and energy**, one table of four for all scenes and one of its own for scene 25. They are
  not editable on the device.
- **A backing's bass line is the factory's** (shown on the BASS page, not editable). The chords are editable, and
  the line follows them.
- **Swing, external MIDI clock, MIDI out of the backing, a scene file format: not built.** The clock is internal,
  as before.
- **Macros are offsets on what is sent**, never written into the scene's own levels. They are saved with the
  scene by the same two-second rule as every other change, not on every click.

## Measurements

Built with fm1-dock's toolchain from `orrery-engines` (dd948cd). Emulator: fm1-emu, two cores.

| | before (AIRGLOW, twenty setups) | after (twenty-five) | limit |
| --- | ---: | ---: | ---: |
| code | 186 276 B | 192 792 B | |
| `.data` | 48 B | 48 B | |
| `.bss` | 206 516 B | 208 512 B | 278 528 B (74.9 % used) |
| RAM code | 16 324 B | 16 324 B | 16 384 B |
| the `.dock` file | 208 280 B | 214 796 B | 278 528 B |

The module grew past a 4 KiB slot boundary: the emulator image no longer holds CS-1, SCINTILLA and ORRERY
together. Build it with `--modules cs1,<module>` (CLAUDE.md and the README say so now).

Worst block of a minute in fm1-emu, six lead keys held from the sixth second, 10 304 blocks each, no overrun in
any run. The backings were run on the PLAY page with a section asked for every five seconds, the key moved every
fifteen and the macros turned between.

| Scene | worst block |
| --- | ---: |
| 21 HIGH CLOUDS | 50.2 % |
| 22 OPEN WATER | 61.5 % |
| 23 EVENING HORIZON | 49.6 % |
| 24 NIGHT TRANSIT | 60.6 % |
| 25 BLUE ATMOSPHERE | 49.6 % |
| 1 DRIFT, 2 PULSE, 4 OCTAVES, 5 MAGNET (unchanged scenes, the new code, on their LEAD page) | 50.0, 55.6, 56.0, 55.1 % (before: 50.0, 55.6, 56.0, 55.4) |

Scenes 22 and 24 are about five points over the dearest scene before (OCTAVES, 56.0 %). The plan's line is 70 %
on the device. **The emulator is not the device**: the device takes more time for the same code and shares it
between its cores differently (CLAUDE.md). These two are the ones to measure first.

Later (2026-12-11, `docs/orrery-studio.md`): the run above moved the key two semitones every fifteen seconds and did
not find OPEN WATER's dearest block. With the key alone moved by four and six semitones every few seconds this
build gives 65.9 %.

## Checks run

- `python3 tests/run_native.py`: 17 suites, with the address and undefined-behaviour sanitizers. New cases:
  common tones and ninths, the bank at the bar line, the backing (every bass note of nine bars on its sample, the
  chord's key, accents; the strings' offs and ons at each chord change; STOP; a held lead note), the layers.
- `python3 tests/integration/backing_native.py`: the module itself, natively. Every backing plays; bass and
  drums leave and return on the bar line's 10 ms; the key; STOP and all-notes-off; the record and the banks,
  among them a twenty-setup bank with an edit, a record with the macro bytes zero, out of range, another magic,
  and a scene byte that does not fit its setup.
- `tools/listen.py`: every backing's parts, levels and pitch classes (all on the scene's key).
- fm1-emu: the table above, and `tests/integration/orrery_emu.py` (all passed, worst block 55.5 %).

## Not done, not checked

- **No device.** No deploy, no timing, no listening on hardware. Nothing was heard by a person at all: levels
  were set by measurement.
- The thirty-minute run, the one-core fallback, power-cycle recall on a unit, an SMK-37: the plan's hardware list.
- Clock tests at 40 .. 180 BPM over thirty minutes were not added: `transport_test` already checks the
  transport's long run without drift, and nothing in the transport changed.
- The sixteen unchanged scenes not in the table were not run again in the emulator after this change.
- The manual's other pictures were not retaken (their pages did not change).
- fm1-dock's catalogue entry, release notes and a release build.

## On a device, when it is allowed

1. `tools/dock.py modules` (two cores, free space); back up ORRERY's banks. Delete ORRERY before deploying over it
   (CLAUDE.md: a deploy over a module that is there has crashed the dock).
2. Deploy `build/modules/module.dock`. Step through scenes 1 to 20: they should sound as before.
3. Scenes 21 to 25: PLAY, then solo. On the PLAY page turn SELECT (sections), ALGORITHM (key) and the four knobs
   while it plays. Listen for a late or doubled first beat after a section change, a stuck note, a click.
4. `tools/dock.py logs` after five minutes of each, then thirty of scene 22 with six keys held: worst block,
   overruns.
5. SAVE, power off and on: the scene, its key, the macros.
