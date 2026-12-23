# 010: step entry and quantized recording (M4-04)

Date: 2026-12-22. Owner: claude. Paths: `core/record.h`, `core/record.c`, `core/edit.h`, `core/edit.c`
(md_edit_group, md_edit_steps), `tests/native/record_test.c`.

## Decisions

1. **The recorder is MAIN-context and writes through the editor.** It sounds nothing (live input is routed as
   ever) and keeps no project of its own: every write is an editor edit, so validation, publication to audio and
   undo are the editor's. Positions are the caller's: each input comes with the transport position it happened
   at, and `origin`, the position of the pattern's visit 0 (its launch, a section's start, the transport's start;
   re-arm when the pattern restarts).
2. **One undo for a pass: editor groups.** `md_edit_group(1)` makes every edit until `md_edit_group(0)` one
   gesture and one undo point; `md_edit_seal` does not split an open group. A pass opens one when it starts and
   closes it when its last note is written, so anything else edited during the pass goes with it. Step entry seals
   after every step: one undo a step.
3. **Count-in and the pass.** The count-in is whole bars from the next bar line (the one the clock is on if it is
   on one; none: the pass starts from that line). The pass is one pass of the pattern from its first visit of
   step 0 at or after the count-in's end, so a polymetric pattern's pass starts on its own step 0, not the bar.
4. **Quantize to the swung grid, store the index.** A note goes to the step whose start, as playback plays it,
   is nearest; exactly halfway goes to the later. The step index is stored and playback swings it once. The pass
   begins at its window, halfway between the step before it and its step 0, so an early note lands on step 0; a
   note nearer the next loop's step 0 than the pass's last step wraps to step 0 without ties.
5. **Gate from the hold, ties as playback plays them.** Duration is kept from the quantized start. module/seq.c
   ends a step's gate at the next step's start unless that step is a tie (a rest releases, a mono note replaces),
   so a note held into the next step by at least a gate's percent ties it (gate 100, the last step the remainder,
   1..200 % of a straight step; less is rounded away). Ties stop at the pass's last step and, in mono, where the
   track's next note starts: that note cuts it, as it did when played, and it is not counted. A chord may overlap
   the next chord to 200 % of its last step. A tie left on the step after a new note (an older note's) is cleared,
   so that step starts afresh rather than carrying the new note on. The shortest gate, 1 %, is the floor.
6. **End of the pass.** A note held over the pass's end is written as far as the end (the loop's step 0 is not
   this note) and counted (`truncated`); a note wrapped to step 0 is held at most step 0's length in this pass
   (counted past it). Notes pressed after the end, or in the count-in, are counted (`ignored`) and their releases
   expected silently. With nothing held the undo point closes and the recorder is off.
7. **Chords.** Keys pressed within half a straight step of a chord's first key join it (up to four), quantized
   from the first, written at the last release, with the loudest velocity. The name: root the lowest key; the
   played pitch classes must be exactly one quality's; the first quality and the fewest raised tones (lowest
   MD_CHORD_RAISE mask) whose sounded notes hold every key played names it. Inversions (a tone under the root), five keys, two keys that
   are no quality, or a tone two octaves up are refused: counted (`rejected`), the keys kept for the screen
   (`rejected_keys`), nothing written. A triad sounds its quality's fourth tone (the octave) on playback.
   The recorder's tone table is the sequencer's; record_test checks every quality and raise against the
   sequencer's own playback.
8. **Drums.** A key is the kit voice with that MIDI note (`unmapped` if none). In a pass a hit is written at
   once, merged into the step's hits with the loudest velocity; in step entry the hits held together are one
   step. Drum releases are not needed and not counted.
9. **Mono.** One note a step: in step entry two keys held together are refused (counted); in a pass every note
   is its own, and a later write to a step replaces it.
10. **Sources.** A key is its source and its note: the same note from two sources is two notes; pressed again
   before release ends the first there; `md_record_release_source` lets go of a source's keys (a device
   unplugged); a release nothing matches is counted (`unmatched`). Fixed tables (16 keys, 8 waiting notes, 4
   chord tones) refuse past capacity with MD_ERR_CAPACITY and count it (`overflow`).
11. **Replace** clears the pattern's steps (not its locks) when the pass starts, in the pass's undo point.

12. **Stop always closes.** `md_record_stop` ends the pass and closes its undo point whatever position it is
   given (a bad one extends no note and is reported). The caller must stop the recorder whenever recording ends:
   disarm, transport stop, a pattern, mode or project change (M4-05). An undo during a pass takes back what the pass
   wrote so far; the rest of the pass is a new undo point, and in REPLACE it adds to the restored steps.

## Not in this task

The panel's REC flow, the count-in's click and the screen (M4-05); where the session gives the main loop a
pattern's origin and an input's position.
