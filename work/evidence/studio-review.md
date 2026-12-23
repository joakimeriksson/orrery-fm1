# M4-02 review: STUDIO (instrument, FX, LIVE and STEPS pages)

Reviewer: reviewer-claude-m4. Date: 2026-12-23. Worktree `/Users/joakimeriksson/work/orrery-fm1-m4`, uncommitted.
What I read:
- `module/studio.{h,c}`;
- the STUDIO block in `module/orrery.c` (`studio_*`, `ui`, `midi`, `draw`);
- `core/session.{h,c}` (MD_CMD_CAPTURE) and `core/edit.c` (`md_edit_adopt` / `md_edit_resync`);
- decision 011, `work/evidence/studio.md` and audio-budget.md's new section.

I checked independently. I drove the real module natively, using a copy of `tools/render_setups.c` that prints the
session's base table, mixer and snapshot at given times. I measured the budget in fm1-emu with variants of my own,
built from a scratch copy of the tree.

**Verdict: revise.** There are two blocking findings, both at the boundary between PERFORM and STUDIO:
- leaving STUDIO does not restore PERFORM (B1);
- controls held across the HOME switch leave PERFORM's state stuck, one of them a sound (B2).

The capture → project flow, re-entry, key-up ownership inside STUDIO and the drum cap check out. The admission
items are should-fix.

## Blocking

### B1. Leaving STUDIO does not restore PERFORM: STUDIO's edits to the inserts, the effects box, the echo, the master filter's type and two echo sends stay in PERFORM, even after another setup
`module/orrery.c:2855-2870` (`studio_leave`); decision 011 item 4 ("Every group of PERFORM's state is marked to be
sent ... PERFORM is as it was; what STUDIO changed is not kept by PERFORM").

`studio_leave` marks PERFORM's groups (`G_SCENE … G_ECHO`) and sends the mutes, solo and sweep. Those groups send
only the parameters PERFORM manages. STUDIO can edit every descriptor parameter of every instrument and effect, and
the sends of every track. Whatever lies outside PERFORM's lists keeps STUDIO's value. A setup change sends the same
groups, so it does not help either.

Reproduced natively (scratch `render_dump.c` + `leave_check.py`):
1. Setup 2 plays.
2. A short HOME opens STUDIO.
3. These edits are made: knob turns on every SOUND page row, MIX, INSERTS (each slot's rows, with the bypass toggled
   back to on), RETURNS and MASTER.
4. A short HOME returns to PERFORM. The state is read 4 s later and compared with a run of the same length that
   entered and left STUDIO without edits.
5. A third run also changes the setup and back in PERFORM.

| state after leaving (session slot / mix) | STUDIO, no edits | after STUDIO's edits | edits, then another setup and back |
| --- | --- | --- | --- |
| base 4 (the box's instrument) | `1 72 … 0 0 50` | `1 75 … 3 0 50` | `1 75 … 3 0 50` |
| base 7 (the lead's phaser) | `37 80 55 0` | `73 89 64 9` | `73 89 64 9` |
| base 9 (the strings' warm filter: type, …) | `0 745 10` | `2 745 19` | `2 745 19` |
| base 13 (the box's phaser) | `21 85 60 60` | `57 94 69 60` | `57 94 69 60` |
| base 15 (the echo) | `3 375 55 40` | `3 435 55 40` | `3 435 55 40` |
| base 17 (the master filter: type) | `0 990 …` | `2 990 …` | `2 990 …` |
| mix 0 / mix 3, echo send (the bass, the drums) | `0` / `0` | `1968` / `1968` | `1968` / `1968` |

What PERFORM does restore:
- the bass's, lead's, strings' and drums' instrument parameters;
- levels, pans and reverb sends;
- the bypasses;
- the tempo;
- the patterns, including STUDIO's launches (checked separately: B launched for three tracks in STUDIO, then
  PERFORM's PLAY plays A).

The rest stays until power-off. For example, the master filter left on another type changes every setup's sound.

Fix: restore the whole graph on leaving. One way is to keep the capture STUDIO was made from (or take a fresh one
before STUDIO's first edit) and send every base, every mix value and every bypass from it. The other is to have
PERFORM's groups send every parameter STUDIO can reach.

### B2. A control held across the HOME switch: its release goes to STUDIO and PERFORM's state stays as if it were still held
`module/orrery.c:2819-2825` (`studio_enter`), `:2872-2885` (`studio_ui` takes every event in WAIT and ON),
`:3070-3076` (`midi`: in STUDIO, channel 10's notes 36..51 are swallowed except 43). PERFORM's release-driven state:
- `key_up` `:2507-2516` (`gust_key`/`wind_gust`, `rh_held`, `latch_keys`, `line_held`);
- the FX button's release `:2968-2972` (`fx_held`);
- the pad's gust `:3043`.

A short HOME counts only buttons pressed while HOME is down (`studio_home_used`). So a key, a pad or FX held
*before* HOME stays down into STUDIO. `notes_off()` releases the notes but none of this state.

Reproduced natively (scratch `gust2.py`, `fxheld.py`):
- **The wind stuck at full.**
  1. On PARTS (FX twice), hold key 1 (the gust).
  2. A short HOME opens STUDIO, and key 1 is let go there.
  3. A short HOME returns.
  - Result: the band is stopped, but the wind plays on at full: RMS **938** at 10..14 s, against **60** for the
    same round trip without the gust or with key 1 let go in PERFORM. It stays on until key 1 is pressed and
    released again on PARTS.
  - The SMK-37's gust pad (MIDI pad 14) does the same, because STUDIO swallows its note-off.
- **FX stuck held.** FX held in PERFORM, a short HOME, FX let go in STUDIO, a short HOME back. KNOB1 on PERFORM's
  page then sweeps the master filter (cutoff 990 → 840) instead of doing the page's job, until FX is pressed again.
  The control run, without FX: 990 → 990.
- By the same path, `rh_held` keeps a rhythm key "held": on DRUMS, the next rhythm key combines with it into two
  rhythms. `latch_keys` and `line_held` also keep a key that is up.

This is the acceptance's "page/octave changes retain correct key-up ownership" and "without accidental actions",
across the one page change that is new here. Inside STUDIO, ownership is right (below).

Fix: in `studio_enter` (and on leaving), clear PERFORM's held state: `fx_held`/`fx_used`, `rh_held`, `latch_keys`,
`gust_key`/`wind_gust`, `line_held`, `studio_home`. The cleaner alternative is to keep the releases of controls
pressed in PERFORM going to PERFORM, as STUDIO does for its own keys.

## Should-fix

### S1. Admission: the effects box's patterns, chord overlap and the lead's chords are admitted without a measured case, and the stress figure behind the drum cap does not show the cap
`module/studio.c:182-196` (`b_admit`: the drum cap is applied to any drum pattern, the box's included);
audio-budget.md "STUDIO's admission".

- **The box.** Its patterns can be switched to DRUM (or CHORD) mode, since it is POLY|PERCUSSION. They are then
  held to the Mini Pops' cap: six of its 13 recipes, five a step, in 32nds at 240 BPM. Variant 18 does not measure
  that.
  - Measured here (scratch variants in a copy of the tree, fm1-emu, 15 s):
    - variant 18 (yours): worst 60.2 %, last block 29.2 %;
    - 18 with the box audible on its own pattern: 60.2 % / 29.2 %;
    - **18 with the box's four patterns at the cap: worst 56.6 %, last block 41.8 %, 0 overruns, band RMS 2116 → 7337**;
    - the box at the cap without the drums at theirs: 57.2 % / 41.8 %.
  - Natively, the box struck at the cap costs 19.0 µs a block, against 7.2 µs for the Mini Pops at the same cap and
    1.7 µs as PERFORM plays it.
  - So it fits in fifteen seconds, but adds about 12 points to an ordinary block. Record it, and run it for ten
    minutes, or cap the box separately.
- **The worst-block figure.** Variants 18, 21, 22 and 23 all report exactly **60.2 %** worst, whatever the drums do
  (22 and 23: Beguine B with the extras at 240 BPM, in 16ths and in 32nds). That worst block is therefore not the
  drum cap's: it is probably the module's start or the case's set-up. "The cap at its worst measured 60.6 %" is not
  shown by it. Measure the worst after the case has started; the last-block figures differ (29.2 / 36.4 / 35.3 /
  41.8 %).
- **Chord overlap.** A chord step's gate goes to 200 % on the NOTE row. In chord mode the sequencer does not cut
  the previous chord, so consecutive chords sound eight string voices, where the supported set says four. Natively
  the Eminent costs about the same (9.0 → 9.7 µs held; fast chord changes 17..21 µs against 19 µs for PERFORM's
  chord a bar, release tails included). It is cheap, but unmeasured and not refused.
- **The lead's chords.** With the Synthex or HARMONIC bound, the lead's patterns can be CHORD patterns. Natively,
  the Synthex goes from 6.0 µs for a held note to 10.5 µs for chords every 16th at 240 BPM. This is unmeasured on
  the target.
- **Division of a dense drum pattern.** A PERFORM pattern denser than the cap keeps its density ("had"), but STUDIO
  can still give it 32nds, a rate PERFORM never plays. Measured in variant 22: last block 35.3 % against 36.4 % at
  16ths. No visible cost, so this is a note, not a defect.

### S2. A MIDI note held through a panic gets a note-off for a token that is gone
`module/studio.c` `panic()` clears the panel keys' tokens but not `midi_key[]`. The later MIDI note-off sends
`md_session_note_off` with a dead token. In this session that is harmless, since the token is not found. Clear
`midi_key[]` in `panic()` as well, for symmetry with `st_leave`.

## Checked and found correct

- **The project equals what plays.** Scratch `rebuild.c` mirrors `st_project_from`'s sound: the init's encode,
  then every descriptor parameter written from the playing instance's values, in descriptor order. It ran 300
  random PERFORM-like parameter sequences per instrument, preset, patch and sound parameters included, then gave
  the payload to a fresh instance:

  | instrument | parameters differing | audio differing |
  | --- | --- | --- |
  | ARP 2600 | 0 | 0 |
  | EMINENT | 0 | 0 |
  | ENSEMBLE | 0 | 0 |
  | HARMONIC | 0 | 0 |
  | MINIPOPS | 0 | 0 |
  | SYNTHEX | 0 | 0 |

  The electronic FX differs only in KIT SOUND. That is a live control outside the payload, and `apply` leaves it
  alone, so it is not a defect.

  For the rest of the project:
  - effects are compared in `test_capture`;
  - choice, bypasses, mix, mutes, solos, tempo and the published bank come from the capture and the snapshot;
  - a queued launch counts as the pattern (`st_pattern_of`), and `md_edit_adopt` marks exactly those as sent.
- **Re-entry.** `md_edit_resync` resends bind, sound, effects, bank (at once), mutes, solos, launches, mix,
  bypasses and tempo. studio_native's re-entry case passes.
- **Key-up ownership inside STUDIO.**
  - Every key records its kind, track and token at press. The release goes there whatever the page, octave, SEL,
    entry or live track did since.
  - MIDI notes keep their track, and `st_leave` releases panel and MIDI notes.
  - Keys pressed during WAIT are swallowed, and their releases find `ST_KEY_NONE`.
  - Leaving with STUDIO keys down sends their releases to PERFORM's `key_up`, which finds no token: harmless.
- **The drum cap's routes.**
  - Key, HIT knob, paste, clear, half and double, mode change, a length that exposes hidden steps, and recorder
    passes all go through `b_admit`, which reads the result.
  - Undo returns only to admitted states.
  - Live drums count the playing pattern's sounds, and live strings count four for a playing chord pattern.
- **Hot path.**
  - MD_CMD_CAPTURE copies 18×48×4 = 3456 B of bases plus the mix at a block's head, about 0.1 % of a block.
  - `session.c`'s command handlers are not in RAM, as before.
  - Device build: ORRERY code 250,356 B, ram_text **16,340 B of 16,384**, crc e9581a96, the same as the author's.
- **The settings record.** `set_t`/`seq_t` and the magics are untouched: the static asserts hold at 152 B and 240 B.
- **Allocation, fixed point and audio.** No allocation, and nothing in STUDIO runs in render.

## Commands run

```
python3 tests/run_native.py                              # PASS: 22 native suite(s), exit 0
python3 tests/integration/studio_native.py               # all passed
fm1-harbor-proc ./build.sh --no-package --only --modules cs1,.../orrery-fm1-m4/module
    # module ORRERY: code 250356 B, bss 259240 B, ram_text 16340 B, crc e9581a96
python3 tests/integration/orrery_emu.py                  # all passed (PERFORM worst 56.0 %, STUDIO 53.6 %)
# scratch (/private/tmp/claude-501/s/647715523957/scratchpad/review/):
render_dump + leave_check.py   # B1: the table above
gust2.py                       # B2: wind RMS 938 after the round trip, against 60
fxheld.py                      # B2: KNOB1 in PERFORM after: master cutoff 990 -> 840 (control 990)
launch.py                      # STUDIO's launches restored on leaving (patterns 0 0 0 0 0)
rebuild                        # the project's sounds: 0 differences, six instruments x 300
cost                           # native costs quoted in S1
# a scratch copy of the tree with variants 19..23 (m4copy/tests/stress):
run_stress.py 18 19 20 21 22 23
    # 18: 60.2 % / last 29.2   21 (box audible): 60.2 / 29.2   19 (box at the cap): 56.6 / 41.8
    # 20 (box at the cap, drums not): 57.2 / 41.8   23 (Beguine B + extras, 240, 16ths): 60.2 / 36.4
    # 22 (the same in 32nds): 60.2 / 35.3   all 0 overruns
```

Nothing was sent to a device.

---

# Re-review (2026-12-23)

**Verdict: accept.** B1 and B2 are fixed; I checked both with my own harnesses rebuilt on the new code. S1 and S2
are addressed. One should-fix remains: the "no overlap" rule does not hold under swing (R1). It is cheap at the
measured costs, so it is not blocking.

## The fixes, checked

### B1, fixed
Leaving now runs `STU_LEAVE`:
1. Capture what plays now.
2. For a track STUDIO bound to another instrument, stage that instrument's starting sound and bind the entry's
   instrument back.
3. Capture again.
4. `md_session_restore` sends every base, mix value, return level and bypass that differs from the entry capture,
   resuming when the ring is full.
5. Then PERFORM's groups are sent.

I rebuilt `render_dump` on the new `orrery.c` and reran `leave_check.py` with two cases added: the lead's Synthex
and the strings' ENSEMBLE bound and edited in STUDIO, and an instrument bound, edited and bound back within STUDIO.
Every case ends with the session's state **equal line for line** to the round trip without edits: base table,
mixer, bypasses, bound instruments, return levels and snapshot. The cases were:
- all knob edits;
- the same, then another setup and back;
- Synthex and ENSEMBLE bound (at 20 s the dump shows `SYNTHEX`, `ENSEMBLE`; after leaving, `ARP 2600`, `EMINENT`);
- bound and back.

What I read in the code:
- The restore's parameters go by descriptor index for the instrument bound at that moment. Read-only parameters are
  skipped.
- Inserts and buses are checked for presence. A submit error other than a full ring is counted and logged
  ("settings not restored").
- Panel and MIDI input is swallowed during `STU_LEAVE`, and releases that arrive after it find no token.

### B2, fixed
`perform_let_go()` runs on entering and in `studio_left`. It clears the gust, FX, rhythm-key, latch, line and
outer-key state and forces the wind to be resent.
- `gust2.py`: the gust held into STUDIO now gives RMS 60 at 10..14 s, the same as without it (was 938).
- `fxheld.py`: KNOB1 in PERFORM afterwards leaves the master at 990 (was 990 → 840).
- `studio_native.py` now runs both checks.

### S1, addressed
- The box (`mono_only`) cannot be given drum or chord patterns it did not have at entry.
- Chord patterns are checked by `overlaps()`.
- A recorded chord's gate is capped at 100 (`chord_gate_max`).
- Lead chord patterns stay allowed. I accept the reasoning: PERFORM already plays the poly lead with keys held, and
  natively the Synthex's chords cost 10.5 µs against 6.0 µs for a held note.

### S2, fixed
`panic()` clears `midi_key[]`.

## Should-fix

### R1. `overlaps()` counts only gates over 100 %; under swing a gate of 100 % or less overlaps the next chord
`module/studio.c:165-172`.

The sequencer ends a chord at `on + straight × gate / 100` and, in chord mode, does not cut it at the next chord
(`module/seq.c` `prepare`: only mono flushes). A swung odd step lasts `2 × (100 − swing)` % of a straight step:
50 % at swing 75, and under 75 % from swing 63. So on those steps a chord with gate 51..100 overlaps the next
chord's attack, and the "CHORDS: NO OVERLAP (CPU)" rule does not see it.

STUDIO's default note gate is 75 (`st->last`), so a chord pattern at swing ≥ 63 overlaps by default. The recorder's
`chord_gate_max` of 100 has the same gap.

The cost is small: natively the Eminent at eight held voices is 9.7 µs against 9.0 µs at four. But the rule as
documented is not what is admitted. Fix: compare `straight × gate / 100` with the step's swung span
(`md_step_span_units(div, swing, parity)`). Parity alternates for odd lengths, so take the shorter span.

## Commands run (re-review)

```
python3 tests/run_native.py                      # PASS: 22 native suite(s), exit 0
python3 tests/integration/studio_native.py       # all passed (15 checks, the round trip, gust and FX included)
python3 tests/integration/backing_native.py      # all passed
python3 tests/integration/part_iv_native.py      # exit 0, no failure
fm1-harbor-proc ./build.sh --no-package --only --modules cs1,.../orrery-fm1-m4/module
    # module ORRERY: code 254372 B, bss 262856 B, ram_text 16340 B, crc 21896317 (as the author's)
python3 tests/integration/orrery_emu.py          # all passed: PERFORM 56.1 %, STUDIO 51.2 %, 0 overruns
# scratch (/private/tmp/claude-501/s/647715523957/scratchpad/review/), render_dump rebuilt on today's orrery.c:
leave_check.py   # 5 cases: every end state equal to the no-edit round trip
gust2.py         # 60 / 60 / 60
fxheld.py        # 990 -> 990 in both
```

Flash: ORRERY's code grew to 254,372 B. The author notes it ends about 4 KiB below the region's end, which is little
room for M4-05 and M4-06. Nothing was sent to a device.
