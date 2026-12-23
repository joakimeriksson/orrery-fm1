# M4-03 evidence: song sections and deterministic seeking

Owner: claude. Date: 2026-12-22. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch m4-01-project-model on
origin/main 7599ac7 (with M4-01, accepted), uncommitted. Decision: work/decisions/009-song-sections.md.

| File | SHA-1 |
| --- | --- |
| core/song.h | 58368cb11927f2fc2c62f8c544e085bd708e6ad5 |
| core/song.c | dd16e7c1459793864a4c66dd430438c3bf8e3e0d |
| module/seq.h | 5e2978ef404ed6f58afaee6051e47eb84a095929 |
| module/seq.c | c0187a6ade747479e34ca1632c28fbcf7f48eca8 |
| tests/native/song_test.c | bae34e20da980d82ab9d37829ca5e0d6a535c70a |
| tests/native/seq_test.c | 603448e895e6fa7e7111fa3cb44195bd9c55a3f3 |
| work/decisions/009-song-sections.md | 1a9a62f4829420c9cbe11213a3cf1d9601c78e1b |

## Commands and results

- `python3 tests/run_native.py`: PASS, 20 native suites (ASan/UBSan), seq_test unchanged and passing.
- `python3 tests/run_native.py song`: 8 cases pass; "1128 onsets of two passes match the model; 12 seek points
  match playing from the first bar".
- `tests/integration/backing_native.py`: exit 0, 79 ok. `tests/integration/part_iv_native.py`: exit 0, 31 ok
  (the module plays as before: the sequencer's new fields are zero for it).
- Device build (fm1-harbor-proc build.sh, HB_MOUNT this worktree): exit 0, ORRERY code 216,332 B, data 52,
  bss 205,628 of 278,528, ram_text 16,340 of 16,384, crc 31797431. Against M4-01's build: +536 B code, +96 B
  bss (the change slots), RAM code unchanged. seq.c's four -Wmissing-braces warnings are main's (moved lines).
  core/song.c is not in the module yet (module.cfg), so it is not in that build.

## Cases (tests/native/song_test.c)

105 BPM at 44.1 kHz: 21 samples every 8 units, every position on that grid, so runs are compared at exact song
positions whatever their block partitions.

| Case | Shows |
| --- | --- |
| polymetric_trace | Five tracks of lengths 3, 5, 7, 2, 3, 16, 6, 5 in 1/16 swung, 1/8T, 1/32, 1/4, 1/2, 1/8 swung, over five sections (patterns, HOLD, REST, HOLD of a REST, mute masks, transposes) and two passes of the loop: every note-on and hit (1128) equals an independent closed-form model, section by section; and another random partition gives the same |
| hold_phase | The lead holds through section 1: its first note there is step 64 mod 7 = 1, transposed by the section |
| rest_releases | With a router: the chords' sequenced notes are released at the REST line (one SOURCE_RELEASE), a live panel note on that track stays sounding, HOLD after REST stays silent, and the next pattern starts at its line from step 0 |
| change_during_held_notes | A pattern change releases the old notes before the new ones at the same sample; into HOLD a chord crossing the line is not released there: its four notes end at their gate |
| seek | Chance on every third step of two patterns and locks on two bass steps: from twelve positions (section starts, mid-bar, mid-step, swung off-steps, the last 8 units of a section, a muted section) the notes are the same as playing from the first bar, and the bass's parameter in force at each of its notes and at the seek moment is the same |
| loop_and_end | Looping with HOLD in the first section carries the last section's pattern and phase over the wrap (model); not looping: one MD_SONG_ENDED, every playing track released at the last line, nothing after |
| launch | At the next bar line; a second request replaces the first; "at section end" waits for the current section's own end; the section played (pattern, transpose) is the launched one; stopped refuses |
| refusals | Section and start ranges, start off a bar line, launch stopped, change and place ranges |

## Review (reviewer-claude-m4, work/evidence/song-review.md) and what was done

| Finding | Done |
| --- | --- |
| B1 a line on a block start loses its change | md_song_block turns the books only strictly past the line; a launch at an unmade line waits (song.request) and counts from the section there. test_block_aligned: block lengths 252, 200, 105, 256 and 7 against the model (two passes, 9 advances each), a launch asked on an aligned line, the end on an aligned line. With the old rule restored the test fails as the review found ("76800 t0 k42 against k55", 252) |
| S1 restart depends on what the song left playing | md_song_start takes the selected patterns; test_restart: a start after playing sections 0..4 equals the first |
| S2 song off leaves silence and transpose | md_seq_song_off; test_song_off: off in a REST/muted/-3 section, the tracks play again untransposed |
| S3 transition release after the new step's lock | MD_SEQ_FLUSH before RESTORE; test_transition_order; seq_test's stop case now asserts the releases before the restore (it read row 0 as the restore) |
| nit: seek only in pass 0 | documented (decision 009) |
| nit: a long step begun muted gets a lock on seek | silent_at: no relock unless the step began unsilenced; a 13th seek point tests it |
| nit: seek inside a long or tied step sounds nothing | documented (decision 009) |

After the fixes: 20 native suites PASS; song_test 12 cases, 1128 onsets match the model, 13 seek points match.
backing_native exit 0, 79 ok; part_iv_native exit 0, 31 ok (with the new release order). Device build exit 0:
code 216,440 B, bss 205,628, ram_text 16,340, crc 1ed827e9.

## After acceptance: the re-review's test nit

The re-review (accept) noted that `run()` could stop one block past the moment a check looks at, so
test_rest_releases and test_song_off failed when every block was forced to 256, 128 or 64 frames. `run()` now
ends its last block on the target sample exactly. Test file only; no implementation file changed.
tests/native/song_test.c is now 4fc1fef227dd342cea746842f36c1caa0cf9ca02. Checks: 20 native suites PASS; song_test built with
`-DSONG_TEST_BLOCK=N` for N = 1, 7, 64, 105, 128, 160, 200, 252, 256: 12 of 12 cases at each.
