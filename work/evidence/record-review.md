# M4-04 review: step entry and quantized recording

Reviewer: reviewer-claude-m4. Date: 2026-12-22. Scope: `core/record.{h,c}`, `core/edit.{h,c}` (md_edit_group,
md_edit_steps), `tests/native/record_test.c`, decision 010, `work/evidence/record.md`, against PLAN.md's REC
paragraph and how `module/seq.c` plays a pattern back.

**Verdict: revise.** Two blocking findings. Recorded notes do not play back for as long as they were held (B1).
A recorded note can be stretched by a tie left over from an earlier note (B2). The grid arithmetic (quantize,
midpoint, wrap index, count-in, pass window) checks out exactly against playback.

## Blocking

### B1. A recorded gate longer than its step's span is cut at the next step: notes play shorter than held
`core/record.c:133` (the tie loop), `core/record.c:119-122` (`cap_of`), `core/record.c:135-139`.

The recorder ties into the next step only when the hold passes **200 % of a straight step from the current
step's onset**. Otherwise it writes the remainder as one gate of up to 200 %. The sequencer cuts any gate that is
longer than the step's span. `module/seq.c:224` makes a rest flush the track's notes. In mono, the next note does
the same (`module/seq.c:237`). Only a following TIE step lets a note sound past the next step's start
(`module/seq.c:228-231`).

So a gate above the step's span plays as if it were the span. Swing makes this worse: an odd step at swing 66
lasts only 68 % of a straight step, so a hold of 73 % is already cut.

Reproduced by recording through `md_record_*` and playing the editor's bank through `module/seq.c`
(scratch `rec_play.c demo`). Straight sixteenths, an empty pattern:

| played | written | heard (units) | expected |
|---|---|---|---|
| step 0, held 0..3600 | `0:60/150` | 0..2400 | 0..3600 |
| step 4, held 3.5 steps (record_test's own `test_gate_and_ties` case) | `4/100 5/100T 6/150T` | 9600..16800 (3 steps) | 9600..18000 |

Random check (`rec_play 5000`): one held mono note into an empty pattern, with every division up to a quarter
plus the 8th triplet, swing 50..75 and lengths 1..16. Of the notes whose release falls inside the pass, 2192 of
2193 sound shorter than held. This includes 718 notes held for two straight steps or less, which are written with
no tie at all.

`test_gate_and_ties` asserts the stored steps, not what they play, so it passes.

The same mismatch shows at the end of a pass:
- `cap_of` allows a gate up to the last step's onset plus 200 %.
- Playback stops the note at the next loop's step 0, which is `r->end`.
- A note held past `r->end` is therefore cut there without being counted in `truncated`.

This fails the acceptance ("derive gate from release", "end-of-pass releases") and the REC paragraph.

Suggested fix: tie forward whenever the end is past the next step's onset: `while (i < last && end > onset(m, i + 1)) i++`. The last gate is then at most that step's own span, which is always 150 % or less. For a non-wrapped
note, cap at `onset(last + 1)`, so a hold past the pass's end counts as `truncated`.

### B2. Writing a note at the head of a step leaves the following step's old TIE in place, so it extends the new note
`core/record.c:140` (`put` of the chain); the wrapped write in the same line.

`write_group` writes the steps of the new chain only. If the step right after the chain already has `MD_STEP_TIE`,
playback ties it onto the new note: `module/seq.c:226-231` forces the off to that step and then extends it. That
tie can come from earlier in the same pass, or from the pattern being overdubbed. The new note then sounds longer
than held, and that step's own payload is never heard.

Reproduced (scratch `rec_play.c demo`, the second case):
1. A REPLACE pass. A note is held from step 0 for 3 steps, giving `0:60/100 1:60/200T`.
2. A short tap is played just before the next loop's step 0 (37800..39000). It wraps to step 0 with gate 50.
3. The pattern becomes `0:64/50 1:60/200T`.
4. Playback: 64 sounds 0..4800, four times its 1200-unit hold.

The same happens in OVERDUB whenever a note is recorded on the first step of an existing tied note, or inside its
chain. B1's fix makes this more frequent, because every hold longer than a step will then write ties.

`test_wrap_and_window` checks `!(step(0,1)->flags & MD_STEP_TIE)` only in a pattern where step 1 was never tied.

Suggested fix: after writing a chain that ends at step i, if step (i+1) mod length is a TIE that this write did not
produce, clear its tie. Either make it a rest or keep it as an untied note of its own payload; that is a design
choice to record in 010. A drum write already clears TIE/SLIDE on its own step (`record.c:366`) and is unaffected.

## Should-fix

### S1. Two of the sequencer's own voicings are refused as chords: the tone match is greedy
`core/record.c:38-48`; the test hides it at `tests/native/record_test.c:116`.

For the power chord (quality 6, tones 0/7/12/19), RAISE(1)+RAISE(3) and RAISE(1)+RAISE(2)+RAISE(3) play four
different keys: 48 67 60 79 and 48 67 72 79. Raising tone 1 (7) gives 19, which is tone 3's own place, so the first
pass claims tone 3 for the key at +19. The +31 key then finds no free tone, and the chord is refused as
`MD_ERR_UNSUPPORTED`.

Scratch `chord_check`, over every quality and raise from root 48:
- 70 voicings play four distinct keys;
- 2 of those 70 are refused;
- 0 are renamed to something else.

`test_chords` skips every UNSUPPORTED with the comment "tones repeat a pitch". That is not true for these two, so
the check never sees them.

Decision 010.7 says a tone at its place is preferred. The fix is to try the other assignment when the greedy one
fails: there are at most 3 tones, so the search is tiny. Then make the test `continue` only when fewer than four
keys are distinct.

### S2. An editor group can stay open with no way out
- `core/record.c:413-415`: `md_record_stop` returns `MD_ERR_RANGE` before `finish()` for a malformed or
  out-of-reach `now` (unit ≥ 9600, `reserved`, or more than 400000 quarters on). The recorder stays in PASS/TAIL
  and `md_edit_group` stays open.
- A recorder that is dropped without `md_record_stop` keeps the group open. So does one that stops getting
  `md_record_tick` because the transport stopped mid-pass. The editor then folds every later edit, from any page,
  into the pass's undo point, indefinitely.

Nothing in the editor bounds this. The recorder does not leak keys: tick writes every held group by its cap, and
`finish` clears count-in/tail keys. But it relies on its caller to keep ticking or to stop.

Suggested fix: make `md_record_stop` always end the pass and close the group. Write what it can at the last good
position, record the error, and still call `finish`. Also state in 010 that stopping the transport or leaving
REC must call `md_record_stop`, so M4-05 wires it.

## Nits

- `core/record.c:338`: in drum step entry, when the 16-key table is full, the hit is still merged into
  `g->hits`, but the key is not stored and `held` is not raised. If it was the only key, `group[0]` stays
  `used` with that hit, and the hit joins the next entry. This is counted in `overflow`, so it is visible but
  leaves stale state.
- `core/record.c:373`: `u - g->on` underflows when a key's timestamp is a little *earlier* than the chord's
  first key. This can happen when panel and MIDI timestamps arrive out of order. The key then starts its own
  group instead of joining the chord. Use a signed or absolute distance.
- `truncated` also counts a note shortened by a later note's start (`test_gate_and_ties` expects 1 there). That is
  a different thing from a hold longer than can be stored. With B1's fix, a later note simply ends the ties, and
  only holds past the pass's end (or past a wrapped step's 200 %) would be truncations.
- `md_edit_undo` during a pass undoes the pass so far, and the pass then goes on as a new undo point. In REPLACE
  mode the rest of the pass then overdubs onto the restored steps. This is consistent with the editor, but
  decision 010 should say it.

## Checked and found correct

- **Quantize/onset arithmetic.** `onset`/`nearest` match the sequencer's stepping (`prepare`, visit parity from
  the launch). Scratch `rec_play 5000` covered random divisions (32nd..quarter and 8th triplet), swing 50..75,
  lengths 1..16 (odd included), random onsets over the whole pass and wraps. Every note was heard at the step
  start computed by stepping `md_step_span_units` with halfway going later: **0 mismatches**. The formula is the
  same for half and whole-bar steps. `test_quantize_midpoint` covers the 60 % case.
- **Window and first visit.**
  - The window `before + (start − before + 1)/2` is the first unit that `nearest` sends to step 0, for both odd
    and even spans.
  - `r->first`: the starting `k` is at most `u − L·s`, and `onset(n) ≤ n·s + s/2`, so the loop always starts
    below `u` and ends at the first visit of step 0 at or after it.
  - The count-in starts at the next bar line, or at this one if the clock is on it.
  - uint32 reach: the cap is 400000 quarters (3.84e9 units).
- **Wrap.** A note nearer the next loop's step 0 goes to index 0, with a cap of 200 % and no ties. Notes after
  `end` are `ignored`.
- **No stuck keys while ticks continue.**
  - Every held group is written once `u` reaches its cap. The cap is at most the last step's onset plus 2 straight
    steps, so TAIL always ends.
  - `finish` closes the group only when no group is used, and clears the NO_GROUP keys from the count-in and tail.
  - `md_record_stop` writes held groups at `now`.
  - Stop during the count-in or in entry opens no group.
- **Mono and chord limits.** A later onset limits the earlier groups' ties (`limit`). A new wrapped note does not
  touch them. A repeated key ends the first press. `md_record_release_source` is safe even though `finish`
  clears the key table mid-loop.
- **Counting.** Every refusal I traced increments a counter or sets `last_error`: `ignored`, `rejected` with its
  keys, `unmapped`, `unmatched`, `overflow`, `truncated`. Write failures set `last_error`.
- **Editor changes.**
  - `md_edit_steps` bounds `first + count ≤ 64`.
  - `commit_as` uses the group key while a group is open.
  - `md_edit_seal` does not split an open group.
  - Opening or closing a group seals.
  - A pass that changes nothing leaves the undo as it was.
  - `test_pass_undo` (overdub and replace back to the exact pattern with one undo) passes.
- **Chord naming.** Inversions, five keys, two-key non-chords and two-octave tones are refused. Triads are named
  as the four-tone quality. Every accepted four-distinct-key voicing names back to the exact payload. The only
  exceptions are S1's two refusals.

## Commands run

```
python3 tests/run_native.py                      # PASS: 21 native suite(s), exit 0 (ASan/UBSan)
# scratch, /private/tmp/claude-501/s/647715523957/scratchpad/review/
cc ... chord_check.c core/record.c ... && ./chord_check
    # q6 raise 5: keys 48 67 60 79 (4 distinct) refused; q6 raise 7: keys 48 67 72 79 refused
    # refused 2, four-distinct 70, renamed 0
cc -fsanitize=address,undefined ... rec_play.c <record_test's sources> && ./rec_play demo
    # demo: steps 0:60/150 4:62/100 5:62/100T 6:62/150T ; heard [60 0..2400] [62 9600..16800]
    # wrap: steps 0:64/50 1:60/200T ; heard [64 0..4799]
./rec_play 5000
    # ending inside the loop 2193, of them cut short 2192 (held at most 2 straight steps: 718);
    # onset not heard where expected: 0
```

---

# Re-review (2026-12-22)

**Verdict: accept.** B1, B2, S1 and S2 are fixed and the nits are addressed. I checked each one by playing the
result back through `module/seq.c`. Two smaller timing defects remain, in paths the new tests do not reach:
- N1: notes pressed late and still held when ticks reach their cap;
- N2: a tie chain broken by a later note.

Both are bounded by the quantize offset (less than half a step) and occur only at a cap or an overlap. I rate them
should-fix, not blocking.

## The fixes, checked

- **B1, fixed.** `write_group` ties whenever the end passes the next step's onset by at least 1 %. Caps come from
  `cap_of`/`last_of`: the pass end, the next mono note's start, overlapping chords, and the wrapped step 0's span.
  - `rec_play demo`: the hold 0..3600 is written `0:60/100 1:60/50T` and heard as 0..3600. The 3.5-step hold is
    heard as 9600..18000.
  - `rec_play 3000`, random single holds (harness updated to the new caps): 2 "fails" of 3000. Both are holds of
    4 and 12 units that sound at the documented 1 % floor (gate 1). Onset mismatches: 0.
- **B2, fixed.** The replace-then-wrap case is now `0:64/50 1:60/100 2:60/100T`: 64 is heard 0..1200 and the old
  note restarts at step 1. Clearing the following tie runs in the same group, so it shares the pass's undo point.
- **S1, fixed.** `chord_check` reports 0 refused of 70 four-key voicings and 0 renamed. A mask is now accepted
  when the notes it sounds include every key played. As a result, a two-octave root or octave tone, such as 60 64
  67 84 (tone 3 raised), is now named exactly. That is correct because it is playable. 60 64 67 91 is still
  refused.
- **S2, fixed.** `md_record_stop` writes every group and calls `finish` before it returns a range error.
  Decision 010 item 12 names when the caller must stop.
- **Nits, fixed.** Drum entry checks the key table before keeping a hit. Chord joining uses the absolute distance.
- `python3 tests/run_native.py`: PASS, 21 native suites, exit 0, including `test_playback` and
  `test_stop_closes`.

## Should-fix

### N1. The tick compares real time with a cap in quantized time
`core/record.c:215-217`.

A held group is written at its cap once `u ≥ cap`. The note's written end, though, is
`onset(visit) + (u − on)`: its length is kept from the quantized start. For a note pressed late
(`on > onset(visit)`), the tick fires while its quantized end is still `on − onset(visit)` short of the cap.
The note is then written up to that much longer than it was held. It also counts in `truncated` when its cap is a
counted one, and its real release is then ignored (NO_GROUP).

The new `test_playback` misses this because it calls note-off with no ticks in between. In use, ticks run every
block. Reproduced with a tick every 64 units (`rec_play tick`), straight sixteenths:

| case | written | heard | expected |
|---|---|---|---|
| pass end: 67 pressed at 36600 (step 15, 600 late), let go at 38800; quantized end 38200 | `15:67/100`, truncated 1 | to 38400 | gate 91, not truncated |
| mono legato: 60 pressed at 1000 (step 0), let go at 3000; 62 pressed at 2000 (step 1) | `0:60/100` | 0..2400 | 0..2000 |

In the random phrase run, this accounts for most of the 166 notes heard longer than held.

Fix (one line, checked in a scratch copy `patched/core/record.c`): compare the held duration with the cap's
distance from the quantized start, i.e. `(u > g->on ? u - g->on : 0) < cap - onset(&r->meta, g->visit)`.
With it, both cases above come out right (`15:67/91`, truncated 0; `0:60/83`), and the phrase mismatches fall
from 198 to 49 (17 longer than held). The remaining 49 are N2 and the 1 % floor.

### N2. A tie chain's head and middle steps get gate 100; if a later note replaces the continuation, the head plays only one straight step
`core/record.c:159`.

Under swing, an even step's span is longer than a straight step: up to 150 %. A chain's non-last steps are
written with gate 100 and rely on the following TIE to stretch the note to the next step's start
(`module/seq.c:226-230`). Sometimes a later note overwrites that continuation: a mono note that is pressed after
this one's release but quantizes inside its chain (a late press). The head then sounds only 100 % of a straight
step, not up to the replacing note's start.

Examples from the phrase run:
- 32nd notes, swing 72: written `4:61/100 5:62/3`; 61 heard 4799..6000, expected to 6528.
- 8th triplets, swing 54: written `2:61/100 3:62/15`; 61 heard to 9600, expected to 9856.
- 8ths, swing 56: written `2:60/100 3:61/56`; heard to 14399, expected to 14976.

Fix: write non-last chain steps with the step's own span in percent, i.e.
`md_step_span_units(div, swing, parity) * 100 / s`, at most 150. Each step then reaches the next step's start
whether or not its tie survives.

## Not defects

- Two mono notes on the same step: the one written last wins, and writes happen on release, not on press. This is
  as decision 010.9 says ("a later write to a step replaces it").
- After `finish`, the releases of keys still down come back `MD_ERR_STATE` because the recorder is off. That is
  harmless.

## Commands run (re-review)

```
python3 tests/run_native.py              # PASS: 21 native suite(s), exit 0
./chord_check                            # refused 0, four-distinct 70, renamed 0
./rec_play demo                          # 0..3600 heard 0..3600; 9600..18000; wrap 64 heard 0..1200
./rec_play 3000                          # single holds: 2 at the 1 % floor, onsets 0 mismatches
NOSHARE=1 ./rec_play 3000                # phrases: 198 mismatching of 5471 notes (166 longer than held)
NOSHARE=1 ./rec_play_fix 3000            # with N1's one-line fix: 49 (17 longer), the rest N2 and the floor
./rec_play tick / ./rec_play_fix tick    # N1's two cases, before and after
```
