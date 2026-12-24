# 009: song sections and deterministic seeking (M4-03)

Date: 2026-12-22. Owner: claude. Paths: `core/song.h`, `core/song.c`, `module/seq.h`, `module/seq.c`,
`tests/native/song_test.c`.

## Decisions

1. **A section is a change at an exact position.** The sequencer gains one change slot per track
   (`md_seq_change`): a pattern or HOLD, silent or not, the section's transpose, at a position. It is made in
   the block its position falls in, after that timestamp's flushes and before its manual launch, locks, offs and
   ons (PLAN.md's equal-timestamp order). The existing launch (`md_seq_launch`) quantizes to the next bar after
   the block start, so it can land a bar late when a line falls exactly on a block start; a song needs the line
   itself. The manual launch stays as it was, for the player: it fires after a song change at the same position.
2. **HOLD is "no change"**: pattern, phase, notes sounding to their ends, and a rest stays a rest (HOLD after
   REST is silent). A pattern starts from step 0 at the section's first bar and releases the track's sequenced
   notes there (a SOURCE_RELEASE of the track's sequencer source only: live notes on the track stay). REST
   releases them and silences the track. The mute mask silences while the phase goes on.
3. **The fifth track is not in a v1 section** (decision 002: four section tracks). It holds through the song:
   its pattern from the song's first bar, no transpose, no mute; the song's end silences it with the rest.
4. **HOLD with nothing before it** plays the track's selected pattern (the project's, passed to md_song_start:
   review S1) from the song's first bar, so every start is the same however often the song has played.
5. **Transpose** of a section moves every pitched step of the four tracks (added to the pattern's); drums
   ignore it; a pitch out of 0..127 is dropped and counted (the sequencer's rule).
6. **The end.** Looping: the first section follows the last (its HOLDs carry the last section's patterns and
   phases over the line). Not looping: every track is silenced at the last line, and `md_song_block` reports
   MD_SONG_ENDED once; the caller stops its transport.
7. **Launch.** `md_song_launch(section, at_bar)`: at the next bar line strictly after the clock, or at the
   current section's own end. A second request replaces the first (its section and its line). The song's books
   (current, next) turn at the first block that starts strictly past the line, after the sequencer has made the
   change there (a line on a block start is made in that block: review B1). A launch asked while the clock is
   on a line whose change is not made yet waits for md_song_block and counts from the section that line starts.
8. **Seek.** `md_song_start(section, bar, unit)` places every track where playing the song from its first bar
   (pass 0) would have it, in closed form: the section where its pattern started (back through HOLDs), visits
   before the moment (so probability and swing parity agree), the step it is inside, the next step's position,
   and that step's lock (`inside`: only strictly inside a step; at a step's start its predecessor's lock has
   ended). Swing keeps a pair's length and every division's pair divides a bar except the whole-bar step's (two
   bars), so the phase is integer arithmetic: 32-bit divisions and a 64-bit multiply, no 64-bit division, no
   replay. Notes that started before the moment are not sounded (nothing is replayed); a tie at the first step
   has no predecessor and so is silent until the next onset.
9. **Song position is transport position less the origin**, and the origin is a bar line of the transport, so
   section lines are the transport's bar lines (where manual launches quantize too).

10. **Equal-timestamp order (review S3).** A transition's source release (stop, mute, launch, section change)
    has its own priority, MD_SEQ_FLUSH, before restores and locks, as PLAN.md orders them; a mono step's and a
    rest's release stay note-offs after the locks. This also changes the module's own stops, mutes and launches:
    their releases now come before that timestamp's restore and locks (seq_test's stop case checks it).
11. **Switching the song off** (`md_song_stop`, review S2) withdraws its change and clears every track's song
    silence and transpose (`md_seq_song_off`). A transport stop and continue need nothing from the song.
12. **A lock on seek** is applied only if the step the moment is inside began unsilenced: a whole-bar step
    swung past a bar can begin in a muted section and run on into an unmuted HOLD (review nit 2).

## Not in this task

- Seeking into a later pass of a looping song (a start is in pass 0; a HOLD's phase in later passes can differ
  from a start there).
- Sounding a note that started before the seek moment (a long or tied step is silent until the next onset).
- The session's wiring (a song command, publishing a section table with the bank, display of section/bar and the
  pending launch): M4-05's SONG workflow, with the module-integration resource.
- Editing the section table while it plays: the table is immutable while the song uses it, like the bank.

## Evidence

`tests/native/song_test.c`, eight cases (work/evidence/song.md).
