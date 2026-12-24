# M4-03 review: song sections and deterministic seeking

Reviewer: reviewer-claude-m4. Date: 2026-12-22. Worktree `/Users/joakimeriksson/work/orrery-fm1-m4`, uncommitted,
on top of M4-01. Judged from the code against PLAN.md ("Clock and transport", "Sequencer specification", "Songs,
recording and performance") and EXECUTION.md M4-03, not from decision 009.

**Verdict: revise.** One blocking defect (B1): a section change is lost when its bar line falls exactly on a block
start. There are also three should-fix findings and two nits. The closed-form phase is exact, and the module's
behaviour is unchanged.

## Blocking

### B1. A section boundary exactly at a block start loses the section change

`core/song.c:40-44` (`reached`), `:169-185` (`md_song_block`), with `module/seq.c:89-96` (`md_seq_change` replaces a
waiting change).

`md_song_block` runs before `md_seq_begin` and advances when `reached(clock->position, boundary)`. That includes
equality. When a bar line B is exactly the clock position at a block's start, the change at B has not yet been
applied: it would be applied at offset 0 of the block about to run. `md_song_block` advances anyway, and `ask()`
calls `md_seq_change` for the next boundary, which overwrites the waiting change at B. The sequencer never makes
B's change. The tracks go on with the old patterns, mute and transpose until the next boundary, and the books (`current`,
`rest`) no longer match what plays.

`md_song_launch(at_bar 1)` made at that moment does the same: it counts the bar line *after* the clock, so it also
replaces the waiting change at B.

Reproduced with the author's own `song_test.c`, run with fixed block lengths that put a bar line on a block start
(scratch `song_fixed.c`, identical except for `n = FIXED`):

```
block 0 (random, as in the suite): all PASS, 1128 onsets
block 252: onset 176: 76800 t0 k42 against 76800 t0 k55   (bar 2: section 1's bass pattern 1, +5, never came)
block 200, 105: the same
block 256: onset 848: 460800 t0 k57 against 460800 t0 k49 (bar 12, the first bar line on a 256-block start)
```

On the device every block is one length, so roughly one bar line in N (N = block frames) lands on a block start,
depending on the tempo. Section changes would drop out audibly from time to time. The suite passes only because
its random block lengths happen not to put any of its bar lines on a block start.

Fix: advance only after the sequencer has taken the change. Either use a strict test (clock past B, so the block
that starts at B has run), or advance only when no track still has `changing` for B. Then add a test with a block
length that divides the bar (for example 252 frames at 105 BPM), for natural boundaries, for a launch, and for the
end.

## Should-fix

### S1. Seek's "HOLD with nothing before" depends on what the sequencer was last left on

`core/song.c:128`: `md_song_start` takes `initial[t]` from `seq->track[t].pattern`. A song that has played leaves
those at its last sections' patterns, and `md_song_stop` does not restore them.

Scenario: the test's `two[]` song (section 0: track 0 HOLD; section 1: track 0 pattern 1). Play into section 1,
stop, then `md_song_start(section 0)`. Track 0 now plays pattern 1 in section 0, where a fresh start played
pattern 0. The fifth track always holds its "initial" pattern, so it changes the same way.

PLAN asks that seek "reconstructs phase/automation deterministically". Have md_song_start take the initial
patterns explicitly (the project's selected patterns, track settings `pattern`), or record them once per song
rather than once per start.

### S2. Switching the song off while running leaves its silence and transpose in the sequencer

`core/song.c:207-216`: `md_song_stop` only withdraws waiting changes. A track silenced by a REST, by the mute mask
or by the song's end keeps `silent = 1`, and every track keeps the section's `transpose`. Only `md_seq_start` and
`md_seq_place` reset them (`module/seq.c:55`, `:107-108`); `md_seq_stop` and `md_seq_continue` do not.

So a song switched off mid-play (pattern mode, transport running, or stop then continue) leaves resting tracks
mute and the others transposed, with no API to clear it. Have md_song_stop also reset `silent` and `transpose`,
for example with a HOLD change at the next block start (silent 0, transpose 0), or clear them directly.

### S3. At one timestamp, a transition's source release is emitted after that timestamp's locks

PLAN.md:133 orders equal timestamps as: source release, then section/pattern transition, then restore/apply
locks, then note-offs, then note-ons.

`build_batch` does apply the change in the right place: after the timestamp's flushes, before the manual launch,
the new step's lock, the offs and the ons (`module/seq.c:313-325`). But the batch is then sorted by priority
`MD_SEQ_RESTORE < MD_SEQ_LOCK < MD_SEQ_RELEASE < MD_SEQ_TRIGGER`. The transition's `SOURCE_RELEASE` therefore comes
after the new pattern's first-step lock (`apply_lock` in `prepare`).

Scenario: a section change into a pattern whose step 0 locks cutoff. The old pattern's notes get the new cutoff
before they are released, so it shapes their release. `test_change_during_held_notes` checks only that the release
comes before the note-on.

The priority scheme predates this task (manual launches do the same), but M4-03 now puts every section change
through it. Either give source release its own priority before RESTORE, or record the deviation from PLAN in a
decision.

## Nits

- `core/song.c:116-156`: seek always reconstructs pass 0. On a looping song, a HOLD in an early section in pass 2
  carries the phase over from the end of pass 1. Seeking there gives the pass-0 phase instead, so the two differ
  when the song's length is not a multiple of the pattern's cycle. song.h says "pass 0"; the PLAN.md wording
  ("deterministic") deserves a sentence in the manual.
- A step that started while the track was silent (mute mask) and goes on into an unmuted HOLD section never gets
  its lock while playing (`prepare` skips locks when quiet). A seek into the rest of that step applies the lock
  (`relock`). Only the whole-bar division with swing above 50 has steps that cross a bar line, so this is rare.
- Seek inside a tied or long step reconstructs no sounding note; the next tie continues nothing. That follows from
  "nothing is replayed", but it is worth stating, because the onset comparisons cannot see it.

## What I checked and found correct

- **The closed-form phase (`phase()`, song.c:94-114) against the sequencer's incremental `prepare()`.**
  `prepare()` advances the span by the parity of `visits`, increments `visits`, and wraps the cursor by length.
  Scratch `phase_check.c` `#include`s song.c and compares visits, cursor and the distance to the next step:
  - every division (32nd .. whole bar, 8th triplet), every swing 50..75, every length 1..64;
  - over 130 bars, at irregular moments (96,969,600) and at every step start and one unit either side
    (48,672,000).
  - Result: **0 mismatches**.

  Swing spans sum exactly to the straight pair for every division (all pairs are multiples of 100 units). The
  whole-bar division's two-bar pair is handled. Odd lengths are right because parity follows `visits`, not the
  cursor. `pairs_mod` is `pairs mod length` without overflow.
- **The module's behaviour is unchanged.** The module never calls the new functions, and the `seq.c` diff against
  origin/main:
  - initializes the new fields in `md_seq_start`;
  - applies locks the same way (`apply_lock` is the old code moved);
  - makes `quiet` reduce to `muted` while `silent` is 0;
  - leaves drum transpose at 0 (drum patterns validate with transpose 0), and pitched transpose as
    `meta.transpose + 0`;
  - does nothing in the `relock` and change blocks while those flags are 0;
  - adds nothing to `earliest` while `changing` is 0.

  `md_seq_track_t` grows by a few bytes (bss +16 B in the author's device build).
- **Change ordering inside `build_batch`.** The change comes after the flushes and before the launch and
  `prepare`, so a manual launch at the same bar line overrides the section's pattern for that track. A HOLD flushes
  only when it goes silent. A pattern change resets cursor, visits and `next` to the bar line.
- **REST.** It is sent as HOLD + silent, so the track's phase runs on unheard and is never observable: only an
  explicit pattern ends a rest, and that resets the phase. HOLD after REST rests on (`rests()`).
- **Origin arithmetic.** `md_song_start`'s origin is checked to be a bar line, with no overflow up to 2048 bars.
  Past change positions are offset 0 (`md_transport_offset`), so a late change never stalls a track.
- **1-bar sections.** No block (at most 256 frames) spans two bar lines at 240 BPM, so each block reaches at most
  one boundary. The B1 hazard applies to them as to any other.

## Commands and results

- `python3 tests/run_native.py` (ASan + UBSan): **PASS: 20 native suites** (song_test: 1128 onsets, 12 seek
  points).
- Scratch checks, not in the repo (`/private/tmp/claude-501/s/647715523957/scratchpad/review/`):
  - `song_fixed.c <frames>`: the suite's `song_test.c` with fixed block lengths. 0 (random) passes; 252, 200, 105
    and 256 all fail `test_polymetric_trace` (B1, output above).
  - `phase_check.c`, `phase_check2.c`: 0 mismatches, as above.
- Device build not rerun (the author reports exit 0, crc 31797431). Nothing here is device-only.

---

# Re-review (2026-12-22, after the fixes at the end of work/evidence/song.md)

**Verdict: accept.** B1, S1, S2, S3 and nit 2 are fixed, and nits 1 and 3 are documented in decision 009. I found
no new defect in the code. One test-robustness nit is below.

## The findings

| Finding | Status | How it was checked |
| --- | --- | --- |
| B1 boundary at a block start | **Fixed** | See below. |
| S1 restart depends on sequencer state | **Fixed** | `md_song_start` takes `selected[MD_TRACKS]`, range-checked (`core/song.c:129-143`); test_restart. |
| S2 song off leaves silence and transpose | **Fixed** | `md_seq_song_off` (`module/seq.c`) withdraws the change and clears `silent` and `transpose`; `md_song_stop` calls it and drops a waiting request. |
| S3 transition release after locks | **Fixed** | `MD_SEQ_FLUSH` sorts before RESTORE and is used only by `flush()` (stop, mute, launch, section change). Mono-step and rest releases stay at RELEASE. No code outside seq.c reads the priority values; seq_test was updated for the module's new stop order, which now follows PLAN.md:133. |
| Nit 2 lock on a step begun under mute | **Fixed** | `phase()`'s new `since` and `silent_at()`; the 13th seek point covers it. |

### B1 in detail

`md_song_block` advances only when the clock is strictly past the boundary (`compare(...) <= 0` returns 0,
`:193`). The change at a line on a block start is therefore made by the sequencer in that block, and the books
turn at the next one.

`md_song_launch` asked at or past an unmade boundary now stores a request. Its line comes from the clock at the
ask, and `md_song_block` applies it after advancing (`take()`, `:205-226`). Otherwise the launch goes through
`take()` directly.

## Commands and results

- `python3 tests/run_native.py` (ASan + UBSan): **PASS: 20 native suites** (song: 1128 onsets, 13 seek points).
- Scratch checks, not in the repo (`/private/tmp/claude-501/s/647715523957/scratchpad/review/`):
  - `song_fixed2.c <frames>`: the current song_test.c with every run forced to a fixed block length. For 0
    (random), 1, 7, 105, 160, 200 and 252 frames, every test passes. That includes the polymetric trace (1128
    onsets), all 13 seek points, the aligned-line launch and the end.
  - `phase_check_v2.c`, `phase_check2_v2.c`: `phase()` with its new `since` output against incremental stepping,
    every division, swing and length. 96,969,600 and 48,672,000 moments: **0 mismatches** in visits, cursor,
    `ahead` and `since`.

## Nit (tests only)

Forcing 256 or 128 frames fails `test_rest_releases` (`CHECK(state[2].voice_count == 4u)`); forcing 64 fails
`test_song_off` (`chords == 0`). Neither is a code defect.
- `run()` stops at the first block end at or past `until`, so a long last block overshoots the instant the test
  means to look at. With 256 frames the run stopped at unit 115272 against the REST line at 115200, so the release
  had already happened.
- In `test_song_off`, the chord step at the stop point was processed while still silent. The next chord step falls
  at the second run's end.

The assertions hold only for the seeded partitions. Make `run()` end exactly at `until` (clip the last block), so
these tests don't depend on how the blocks fall.

## Tracker

`accept M4-03`, below.
