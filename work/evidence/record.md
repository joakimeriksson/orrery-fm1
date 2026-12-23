# M4-04 evidence: step entry and quantized recording

Owner: claude. Date: 2026-12-22. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch m4-01-project-model on
origin/main 7599ac7 (with M4-01 and M4-03, accepted), uncommitted. Decision: work/decisions/010-recording.md.

| File | SHA-1 |
| --- | --- |
| core/record.h | 7cfea47bcfc0b20bc25f503241c5abaff3118ce2 |
| core/record.c | a333717e88f3f5f4a92bf8ae7fdd9c223bde373c |
| core/edit.h | 507b2292b0c94aa8b9ce39f4d6ab8b2f15948213 |
| core/edit.c | 96999947dbfbbedb90e9735a1bf47b0f5d7d5b33 |
| tests/native/record_test.c | 9eb9d15f8b02582c6d125e09025671dd7a004fd7 |
| work/decisions/010-recording.md | 36602cdc0af82ec723231af54194a994820c04d4 |

## Commands and results

- `python3 tests/run_native.py`: PASS, 21 native suites (ASan/UBSan); edit_test unchanged and passing with the
  editor's group and multi-step additions.
- `python3 tests/run_native.py record`: 13 cases pass (after the review's revise: see below).
- Device build: not changed by this task. core/record.c and core/edit.c are not in module/module.cfg yet (M4-05
  brings them in); the last device build (M4-03's, crc 1ed827e9) covers every file the module compiles.

## Cases (tests/native/record_test.c)

| Case | Shows |
| --- | --- |
| chords | Every quality with every raise pattern (72), played by the real sequencer, named back by md_record_chord: four different keys give the same payload; a raise onto another tone (three keys) gives a chord that sounds them all. Two keys, an inversion, five keys, a tone two octaves up refused; repeats ignored; an open voicing named with its raise |
| quantize_midpoint | Swung 60 % sixteenths (0, 2880, 4800, 7680): 1439 to step 0, 3839 to step 1, exactly halfway (6240) to step 3; gate from the hold in straight steps |
| wrap_and_window | Count-in from the next bar line; a note in the count-in ignored and counted; one halfway before the pass on step 0; one nearer the next step 0 wraps to step 0 with no tie, its long hold clamped and counted; one nearer the last step on step 15 |
| gate_and_ties | One step held: gate 100; 3.5 steps: gate 100, tie 100, tie 150; a long note followed by another two steps later is tied only up to it (clamped, counted) |
| end_of_pass | A note on the last step held over the end is written when let go (gate 150), inputs after the end ignored, then off; a note never let go is written at its longest end (tie, 200, counted) when the clock gets there |
| unsupported_chord | C and E-flat: refused, the keys kept, nothing written. A minor triad from two sources within half a step: one chord, written at its last release, the loudest velocity, gate from the first press to the last release |
| sources | The same key from panel and MIDI: two notes, the first's ties ending at the second; a re-press ends the first; release_source lets go of all of a source's keys; an unmatched release counted; seventeen keys at once: refused and counted |
| pass_undo | A pass (with a seal in it) is one undo back to the exact pattern and one redo; replace clears at the pass start and one undo brings everything back |
| drums | Kit voices by MIDI note: a kick and an early snare merged onto a hat step, loudest velocity; an unmapped key counted; drum releases not counted; step entry of two hits held together; tie refused on drums |
| step_entry | A note entered on release with the entry gate; a tie; a rest; the cursor wraps at the length; undo takes back only the last step; two keys on a mono pattern refused with the cursor kept; a chord entered on its last release |
| count_in | Armed mid-bar with one bar: count-in the next bar, the pass from the following line on the 3-step pattern's step 0; no count-in: the next line's visit 32 goes to step 0 at visit 33; one pass at a time; ranges |

## After the first review (work/evidence/record-review.md: revise)

- B1: ties follow playback: a note held into the next step ties it; the pass's end and a mono note's successor
  cut it; the chain's last gate stays within its step. `test_playback`: 1500 random single holds (every division,
  swing 50..75, lengths 1..16) recorded and played through module/seq.c sound from their quantized start for as
  long as held (to the 1 % gate) or to the pass's end / this pass's step 0 (exactly those counted in `truncated`).
- B2: an old tie after a new note is cleared; the reviewer's replace-then-wrap case plays 64 for half a step and
  60 afresh from step 1 to step 3.
- S1: chord naming by raise mask; every one of the 72 quality and raise voicings is named and sounds the keys
  played (exactly them for four different keys).
- S2: `md_record_stop` closes the pass for any position (`test_stop_closes`); decision 010 item 12 says when the
  caller must stop.
- Nits: drum entry overflow keeps no hit; out-of-order stamps join a chord; a mono note cut by the next note is
  not counted; undo during a pass documented.
- `python3 tests/run_native.py`: PASS, 21 native suites.

## After acceptance (the re-review's N1, N2)

- N1: a held note is written at its cap when it has been held as long as the cap allows from its own press (the
  cap is measured from its quantized start), so a late press is not lengthened or counted. `test_playback` now
  ticks every 27 units between press and release in half of its 1500 holds.
- N2: a step a note goes on from has the step's own span as its gate (up to 150 % swung), so a head whose
  continuation a later note takes sounds to the next step's start (`test_swung_chain`: 61 to 6528, not 6000).
- `python3 tests/run_native.py`: PASS, 21 suites.
