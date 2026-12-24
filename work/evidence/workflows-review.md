# M4-05 review: the SONG/REC workflow and the scenarios

Reviewer: reviewer-claude-m4. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch
m4-01-project-model, uncommitted. All 28 SHA-1s in work/evidence/workflows.md match the files reviewed.

**Verdict: revise.** There are two blocking findings, both in STUDIO's pass handling (module/studio.c), and both small
to fix. The core retable timing is correct under every boundary case I could construct.

## Blocking

### B1. Arming a pass on the pattern that plays relaunches it whenever `requested` is stale

**Where:** module/studio.c:678 (`rec_arm`).

```c
if (st->snap.pattern[t] == n && !(st->snap.requested[t] < 4u && st->snap.requested[t] != n)) origin = origin_of(st, t);
```

The condition reads `snap.requested[t]` without `snap.queued[t]`. The sequencer updates `requested` only in
`md_seq_launch` while running (module/seq.c:89). Three paths change the pattern and leave `requested` stale:

- a launch while stopped (seq.c:83);
- a song's change (seq.c:325);
- `md_seq_place` at a song start (seq.c:107).

The common case looks like this. A song plays the bass's B in a section, `requested` is still 0, and the player arms
a pass on B. `rec_arm` takes the `else` branch and calls `md_edit_launch(bass, B)` at the next bar line. The
sequencer then:

- **overrides the song.** At a section boundary the queued launch is applied after the song's change (seq.c:322-331),
  so the next section plays the wrong pattern. Probe `song_rec.py` used sections [bass B, 2 bars][bass A, 2 bars]
  and armed REC on STEPS (bass, B) in section 1's second bar. Section 2 then played the bass's **B**. The same run
  without REC plays A there.
- **restarts the playing pattern.** Outside a song, the probe `stale_req2.py` chose the bass's B (32 steps, two bars)
  with SEL+key while stopped (the manual's launch), pressed PLAY, and armed a pass in B's first bar. At the next bar
  line B jumped back to step 1: its cursor was 5 where the run without REC has 21. The pass's origin matches the
  restart, so the recording lines up, but the player hears the second half of B replaced by its first half.

This is the "REC arming during a song" collision that the acceptance criterion ("interactions do not collide") rules
out.

**Fix:** `!(st->snap.queued[t] && st->snap.requested[t] != n)`. Note that `st_pattern_of` (studio.c:767) already
checks `queued`.

Separately, as designed and documented: arming on a pattern that is *not* playing during a song launches it too. If
the next bar line is a section boundary, that launch also beats the song's change. Consider saying so in MANUAL.md,
or refusing the launch while a song plays.

### B2. When a song ends by itself, a pass or count-in stays armed and records into the stopped band

**Where:** module/studio.c:1522-1528 (`st_draw`); new in M4-05 because of core/session.c:880-887 (ENDED stops the
transport).

M4-05 adds a way for the transport to stop without PLAY: a non-looping song's end. STUDIO ends a pass only on PLAY
(`play()`), page or track changes, and `st_leave`. When the session stops the transport, `st->running` follows the
snapshot, but `st->rec` stays 1. Probe `song_end_pass.py`:

1. Make one section of 2 bars that ends, and PLAY it.
2. On the lead's STEPS, press REC in the last bar (armed from the next line, which is the song's end).
3. The band stops. The studio line still says `rec 1`, and the header still shows REC.
4. Press keys 8 and 10 a second later, with nothing playing. They are written into the lead's A: step 0 = MIDI 62,
   gate 1 %.

The record state is not clear and a phantom note is written. It can be undone, but nothing tells the player that the
pass is still running.

**Fix:** in `st_draw`, when `st->snap.running` drops while `st->rec` (or a count-in) is on, call
`rec_end(st, "STOPPED: THE PASS WRITTEN")`.

## Should-fix

### S1. Inserting or deleting a section while the song plays shifts what plays next

**Where:** core/song.c:243-259 (`md_song_retable`).

`md_song_retable` keeps `g->current` as an index into the new table. When a section before the one playing is
inserted or deleted, that index now names a different section.

Probe `song_delete.py` used sections [A 2][B 2][C 2], not looping. While B played, the player deleted section 1 on
the EDIT row. The song ended at B's end and C never played. The snapshot also said `current 1`, so the header showed
SECTION 2 (now C) and key 2 was lit while B played. Inserting before the section playing makes it play twice.

MANUAL.md says "A section you edit while the song plays is heard the next time it comes round", and nothing warns
about insert or delete.

**Fix:** have the editor stage the shift with the table (for example a signed delta for `current` passed through
`stage_song`, applied by the retable), or refuse insert and delete before the playing section while the song runs.

### S2. ARP's release opens SONG after any chord, which ends a pass or step entry

**Where:** module/studio.c:1083-1086 and 1117-1119.

Only PLAY sets `arp_used`. Two probes in `collide.py`:

- **ARP held + REC (running):** the pass is armed, then ARP's release calls `go(ST_SONG)`, which ends it ("PASS
  ENDED"; the page is SONG and `rec` is 0).
- **ARP held + key 4 on STEPS (stopped):** the step is toggled and SONG opens on release.

ARP held + PLAY while running stops the band and then opens SONG, although the manual promises the song.

**Fix:** set `arp_used` on any key, encoder or other button while `arp_down`.

## Nits

- **N1.** core/session.c:479 sets `bank_ack` before this block's `md_song_block` (session.c:880-887) has stopped
  reading the old table through `g->section`. The retable at :889 retargets it later. Under the fenced main/audio
  contract (the `threaded_handoff` test runs main concurrently), the main side may reopen staging as soon as it sees
  the ack: `md_session_edit_bank` copies over `song_table[old]` and `md_session_stage_song` memsets it. A section
  read there with `bars == 0` gives a past boundary that the retable keeps. This is probably unreachable on the FM-1,
  where the UI cannot preempt render, but setting the ack after the retable costs nothing.
- **N2.** studio.c:1533-1535: SEL held over 0.5 s during a pass opens LIVE, and `go()` ends the pass. A player who
  holds SEL to reach the shortcuts and waits before the key loses the pass. This matches the documented SEL-hold, but
  MANUAL.md's recording paragraph does not say that leaving STEPS, changing track or stopping ends a pass (decision
  012 does).
- **N3.** studio.c:887: SEL+key launching the recorded track's other pattern during a pass of more than a bar leaves
  the pass writing into the pattern that no longer plays. PRESETS during a pass (studio.c:981-984) changes the pattern
  shown but not the one recorded.
- **N4.** core/edit.c:373: `stage_song`'s status is ignored. That is harmless today because the editor keeps sections
  valid and staging was just opened, but a refusal would publish the bank with the previous table and count the song
  sent.
- **N5.** Reproducing from MANUAL.md alone: scenarios 1, 2 and 4 to 7 follow from the manual's tables. Scenario 3
  depends on the row being kept across SEQ, and the first section's default (A A A A, 4 bars) is not stated. Both are
  visible on the screen, so the screen supplies them.

## Checked and found correct

- **Retable timing.** This was a scratch copy of session_test with `boundary_case`. It ran
  `md_session_publish_bank_at_bar` during section 0 of a looping [P0 1 bar][P1 1 bar] song, with:
  - blocks of 256 frames (the line inside a block) and 200 frames (a block starting exactly on the line);
  - publish times of 100, 44100, 87944, 88000 and 88199 frames;
  - a bank-only change and a bank-plus-table change.

  In every case, bar 1 played the new bank (74) or the new table's section (80) from the line, and nothing old leaked
  in. When the publish missed the line, the swap fell at the next bar. There were no command errors. The rule that
  `md_song_block` acts only strictly past the boundary composes correctly with `bank_at_bar` and the retable on a
  boundary block.
- **Song START while a bank is pending.** In the session, START uses the live table. With a bar-line bank waiting, the
  restart to 0 makes `bank_at_bar` swap in the same block, and the retable only changes what follows. STUDIO's
  `song_go` waits for both the editor's bank and the session's (studio.c:1529), so the panel never starts the song
  on a stale table.
- **REC arming with a launch already queued.** The `else` path relaunches the edited pattern at the next bar, where
  the launch resets cursor and visits (seq.c:330). The origin, the next bar line, is right. Only the stale-`requested`
  case is wrong (B1).
- **SEL held during a short pass.** Mutes, solos and launches act, keys are not recorded, and the notes of the pass
  land on their steps (probe control run: {4:60, 8:62, 12:64} with and without the SEL launch).
- **`md_song_retable` bounds.** `request` and `launched` are preserved only when they are still in range; `current`
  is clamped. An empty table stops the song. ENDED stops both the sequencer and the transport. A plain START switches
  the song off.
- **`md_edit_section`.** It validates before writing and commits through the normal path. `stage_song` is called with
  the bank in the same pump.

## Commands run

| Command | Result |
| --- | --- |
| `python3 tests/run_native.py` | PASS, 22 native suites (ASan/UBSan) |
| `python3 tests/integration/workflows_native.py` | 27 ok, exit 0 |
| `python3 tests/integration/studio_native.py` | 14 ok |
| `python3 tests/integration/backing_native.py` | 79 ok |
| `python3 tests/integration/part_iv_native.py` | 31 ok |
| SHA-1 check of the evidence table | 28 files, 0 differ |
| `session_boundary` (scratch, ASan/UBSan) | 20 boundary cases, all correct |
| `song_rec.py` | B1 in a song: section 2's bass plays B, not A |
| `stale_req2.py` (scratch `render_cur` printing cursor, queued and requested) | B1 outside a song: B restarted (cursor 5 vs 21) |
| `song_end_pass.py` | B2: `rec 1` after the end; a note written while stopped |
| `song_delete.py` | S1: deleting section 1 while 2 plays ends the song before 3 |
| `collide.py` | S2: ARP+REC ends the pass; ARP+key toggles and opens SONG |

The scratch probes are in /private/tmp/claude-501/s/647715523957/scratchpad/review/. I did not rerun the device
build or orrery_emu: nothing here is device-only, and the author's figures (code 251,268 B, ram_text 16,340 B) are
consistent with M4-02's.

## Re-review (after "After the review" in workflows.md)

The 8 SHA-1s in the "After the review" table match the files reviewed.

**Verdict: revise.** The S1 fix brings in a new blocking regression, R1. Every other finding is fixed and verified.

### Fixed and verified

| Finding | Fix | Probe | Result |
| --- | --- | --- | --- |
| B1 | `rec_arm` checks `snap.queued` | `song_rec.py` | section 2 now plays the bass's A |
| B1 | (same) | `stale_req2.py` | a pass armed on a playing 32-step B leaves it alone: cursor 21, as without REC |
| B2 | studio.c:1530 | `song_end_pass.py` | when the song ends, `rec` goes to 0 with "STOPPED: THE PASS WRITTEN" |
| S1 | `moved()` | `song_delete.py` | deleting section 1 while 2 plays gives current 0, next 1, and C plays |
| S2 | studio.c:1058-1059 | `collide.py` | ARP+REC keeps the pass and STEPS (page 1, rec 1); ARP+key toggles the step and stays on STEPS |
| N3 | a launch on the recorded track ends the pass | `collide.py` | SEL+key ends it ("PASS ENDED: A LAUNCH") |
| N1 | `bank_ack` set from `song_ack` after the block's retable (session.c:889-898) | — | every swap sets `song_retable`, so the ack is never lost |
| N2 | no LIVE while a pass runs | — | — |
| N4 | `stage_song`'s status counted as a refusal | — | — |
| N5 | MANUAL.md | — | — |

After the fixes, the 20 boundary cases (`session_boundary2`, built from the current session_test and the current
session.c) give exactly the same results as before.

### R1 (blocking): `moved()` finds a section by its contents, so editing the playing section moves the song to its copy

**Where:** core/song.c:246-253, called at :266.

When the section at the playing index is no longer equal to the old one, `moved()` looks at the neighbours. If one of
them equals the *pre-edit* section, it takes that neighbour as the section playing. Neighbours like that are what the
panel produces: REC adds "a copy of the one edited, after it".

Probe `song_copy_edit.py`:

1. Make [A 2 bars] and REC a copy, giving [X][X], not looping.
2. PLAY.
3. While section 1 plays, turn KNOB3 (the strings' B in section 1).

The retable now maps `current` to 1 and `next` to END. **The band stops at bar 2**, and the second section never
plays: running 0 at bar 2.5, where the unedited run plays to bar 4. The header showed SECTION 2 while section 1
played.

Editing the second of two copies while it plays is the mirror case: it maps back to 0, and the section plays once more
than it should.

This breaks MANUAL.md's "A section you edit while the song plays is heard the next time it comes round" in the
panel's own normal flow.

**Fix:** move only when the count changed by one: none for an edit, i or i−1 for a delete, i or i+1 for an insert.
Better, have the editor say what it did; it knows the index of an insert or a delete, and of their undo.

### R2 (should-fix): an insert or delete among identical copies still maps by guess

`song_copy_edit.py`, delete case:

1. Make [X][X][X], not looping.
2. While section 2 plays, delete section 1.

`moved()` keeps index 1 because now[1] equals old[1]. `next` becomes END, and the song stops after the section
playing, so old section 3 never plays (running 0 at bar 4.5, where bar 6 is expected).

No rule based on content can tell this apart from a delete after the playing section. Only the edit's own index can,
so the R1 fix through the editor fixes R2 as well.

### Pre-existing (not M4-05)

studio.c:390-405: `st->last` is shared by every track. A step key on a melodic track after drum entry writes the
drum's sound bitmask as a pitch. `song_end_pass.py` shows this: lead steps 7 and 9 were written as payload 4 (MIDI 4)
after the drums' last hit. Worth a ticket.

### Commands (re-review)

| Command | Result |
| --- | --- |
| `python3 tests/run_native.py` | PASS, 22 suites (ASan/UBSan) |
| workflows_native, studio_native, backing_native, part_iv_native | 27, 14, 79 and 31 ok |
| `song_rec.py`, `stale_req2.py` (`render_cur` rebuilt on the current code), `song_end_pass.py`, `song_delete.py`, `collide.py` | all show the fixed behaviour |
| `song_copy_edit.py` | R1 (plain [X][X] to bar 4; edit-playing ends at bar 2) and R2 |
| `session_boundary2` | 20 cases unchanged |

I did not rerun the device build or orrery_emu (the author reports crc c717c1a0, all passed); nothing here is
device-only.

## Second and third re-review: R1/R2 tags, then B3, N6, N7 and their fixes

**Verdict: accept.**

The second re-review was reported to the coordinator but not recorded here at the time. It covered workflows.md's
"After the re-review": R1 and R2 were fixed by section tags, and one new blocking defect, B3, was found. This third
look covers "After the second re-review", whose 6 SHA-1s match the files reviewed. Every finding is now fixed and
verified.

### What the second re-review found

- **R1/R2 fixed by tags.**
  - `song_copy_edit.py` plays to bar 4 when the copy that is playing is edited.
  - It plays to bar 6 when the first of three copies is deleted while the second plays.
  - The tag-based `md_song_retable` reads correctly:
    - a deleted section that was playing is followed by the next one left after it, wrapping only when the song loops;
    - a launch of a deleted section is dropped, and a request follows its tag;
    - insert takes the smallest unused tag, and delete and undo move the tags with their sections;
    - tags that are not distinct are refused.
  - The last step written is now kept per track: step keys on the lead write MIDI 60, not the drum's mask.
- **B3 (blocking), core/song.c `take()`.** A launch recomputed the playing section's end from the edited table
  (`start_bar + section[current].bars`). Since M4-05, the section playing can be cut or deleted under the song, so the
  boundary could fall in the past.
  - On the panel (`song_cut_launch.py`): [A 4 bars][B 1 bar], not looping, PLAY. At bar 2.25 ALGORITHM cuts the section
    playing to 1 bar; at 2.5, key 2. The band stopped at about bar 2.5, mid-bar, and section 2 never played.
  - In the session (`session_launch.c`): both the cut and the deleted case advanced at 2.502 bars and ended at 2.505.
- **N6.** The header's `song_bars` came from the edited table ("BAR 3/1" after the cut).
- **N7.** Only the codec numbered `section_tag`. A project with sections and zero tags reaching `md_edit_init` would
  have had every `stage_song` refused.

### The fixes, checked

- **B3:** `md_song_t.end_bar` is set in `follow()` (song.c:85) when a section starts, and `take()` uses it
  (song.c:217). Neither the retable nor a launch changes it.
  - `song_cut_launch.py`: the cut alone plays to bar 5 as before. Cut and launch now plays section 2 from bar 3 to
    bar 4, then the song ends.
  - `session_launch.c`: the first note of the launched section comes at exactly 3.000 bars in both cases. The song
    ends at bar 4, with no errors.
  - session_test `song_cut_then_launch` passes.
- **N6:** `song_bars = end_bar - start_bar` (session.c:675), the section's bars as it started.
- **N7:** `md_edit_init` (edit.c:239-245) numbers the tags 0.. in the editor's own copy when they are not distinct.
  The caller's project is left alone, and the undo buffer gets the same tags.
- **The earlier probes** still give the fixed results: `song_copy_edit.py` (bars 4 and 6), `song_delete.py`,
  `song_end_pass.py` and `collide.py`.

### Commands (third look)

The native module was rebuilt first with `backing_native.build()`.

| Command | Result |
| --- | --- |
| `python3 tests/run_native.py` | PASS, 23 suites (ASan/UBSan); `song_cut_then_launch` PASS |
| workflows_native, studio_native, backing_native, part_iv_native | 27, 14, 79 and 31 ok |
| `song_cut_launch.py`, `session_launch.c` | B3 fixed, as above |
| `song_copy_edit.py`, `song_delete.py`, `song_end_pass.py`, `collide.py` | all as fixed |

I did not rerun the device build or orrery_emu; the author reports crc 6d9eebd8, all passed.

Open but not blocking: from the first review, N2 and N3 were addressed; the pre-existing shared `st->last` is fixed.
