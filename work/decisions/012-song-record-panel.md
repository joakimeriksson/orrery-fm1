# 012: the song and recording on the panel (M4-05)

Date: 2026-12-23. Owner: claude. Paths: `core/song.h`, `core/song.c` (md_song_retable), `core/session.h`,
`core/session.c` (the song in the session), `core/commands.h` (MD_CMD_SONG), `core/edit.h`, `core/edit.c` (section
edits, the song's sink hook), `module/studio.h`, `module/studio.c` (SONG, RECORD, ARP, REC), `module/orrery.c`,
`module/module.cfg`, `core/hot.h` (MD_COLD), `tools/render_setups.c` (the project dump),
`tests/integration/workflows_native.py`.

## Decisions

1. **The song's table goes with the bank.** The session keeps a table beside each of its two banks
   (`md_song_table_t song_table[2]`); opening the staging bank copies the live table, the editor's sink stages the
   project's sections there (`stage_song`, optional) and the bank's publish carries both, taken in one block. A
   change to the sections is a bank change for the editor (sent at once, not at the bar line). No second staging
   protocol, and the song and the patterns it names are never out of step.
2. **A song playing takes a new table for what follows the section playing** (`md_song_retable`, called after
   `md_song_block` so the line in hand is not yet made): the section playing goes on to the end it was given; the
   next is the new table's (a launch asked for stays if its section is still there); a table without sections
   switches the song off. An edit to the section playing is heard the next time it comes round. Restarting the
   song on every edit, or holding edits until a stop, were the alternatives: the first breaks the music, the second
   hides the edit.
3. **MD_CMD_SONG**: START from a section (the transport from 0, the patterns each track plays as the HOLD-before-
   anything ones), LAUNCH (a section from the next bar line, or at the section's end), OFF. A plain START switches
   the song off (the patterns without it). A song not looping stops the transport at its end (counted in
   `song_ends`). The snapshot carries the song's section, next, bar in the section, its bars and whether the next
   was asked for.
4. **SONG is ARP.** ARP's press is taken on its release (as FX's), so ARP held with PLAY starts the song from the
   section edited from any page; in step entry ARP is still the rest. The page's rows: SECTION (KNOB1..4 the four
   parts' A..D, HOLD, REST; ALGORITHM bars; PRESETS transpose), MUTES (KNOB1..4; ALGORITHM loop or end), EDIT (add,
   insert, delete, undo with REC). REC on any other row adds a section (a copy of the one edited, after it): the
   first section is one press. Keys 1..16 are the sections: stopped they choose one, running they launch it at the
   next bar line (performance: not undone). ARP's old "live notes off" is HOME held with PLAY (the panic).
5. **PLAY on SONG plays the song; PLAY elsewhere plays the patterns.** A song with sections does not take over
   PLAY on the other pages: composing a pattern loops it. A song start waits in STUDIO until the editor's last bank
   (with the sections) is in audio (`song_go`), so PLAY right after an edit plays the edit.
6. **A pass is REC on the steps while the band plays** (stopped, REC is step entry, as in M4-02). The RECORD row
   sets OVERDUB or REPLACE, a count-in of 0..2 bars and step entry's gate. The recorder's origin (the transport
   position of the pattern's visit 0) is reconstructed from the snapshot: the next step's position (`next[t]`, new
   in the snapshot), back by the visits to it (its index, of the parity its visits have, `odd[t]`: so the swing's
   short and long steps fall where playback has them). If another pattern of the track plays, the one edited is
   launched at the next bar line and its origin is that line. An input's position is the snapshot read afresh at
   the input (not the frame's), so a key is placed within a block of when it was played. The count-in is shown
   (REC blinks with the beats; the top line COUNT, then REC), not clicked: a click from the main loop would wander
   by a frame.
7. **Undo of a pass is the EDIT row's UNDO** (the recorder's whole pass is one undo point, M4-04); OCT- keeps its
   step-entry meaning. Leaving STEPS, changing track or stopping ends a pass (what was played is written).
8. **Flash.** The song and recording add about 8 KB; PERFORM's six largest main-loop functions (`draw_body`, `ui`,
   `draw`, `init`, `pump`, `midi`, 47 KB at -O2) are `MD_COLD` (clang's `minsize`, core/hot.h): 10.7 KB less.
   ORRERY is 275,600 B, below what it was before M4-05; the emulator image (CS-1 and ORRERY below BLE-MIDI) has
   about 7 KiB to spare, a deployed module about 19 KiB in the 288 KiB deploy area. `core/song.c` is `-Os`
   (`md_song_block` is a few comparisons a block).

9. **A section is found by its tag, not its place or its contents** (after the re-review, R1 and R2). The project
   keeps a tag per section (`md_project_t.section_tag`, runtime only, not saved: a decoded project numbers them
   0..). An insert gives the new section the smallest tag not in use and moves the others' tags with them; a
   delete moves them back; undo restores the project with its tags. The editor stages the tags with the table
   (`stage_song`, `md_session_stage_song`: distinct, or refused); `md_song_retable` finds the section playing, a
   launched next and a request by tag. The section playing, if deleted, is followed by the first section after it
   that is left. Copies (REC adds one) are told apart; an edit to the one playing is heard the next time round
   and does not move the song. Without tags (NULL) a section is found by its place.

10. **A section plays to the end it had when it started** (`md_song_t.end_bar`, set when the section starts). An edit
    to its bars, or its deletion, while it plays is heard the next time round; a launch "at the next bar line"
    takes the next line after the clock, and one "at the section's end" that end, never a line from the table
    edited since (which could be in the past: B3 of the second re-review). The header's bars are the same.
    `md_edit_init` numbers a project's section tags 0.. when they are not distinct (a project not from the editor).

## Not in this task

- A count-in click.
- Recording across a section change of a playing song (a pass is one pattern pass; a section that changes the
  track's pattern during it ends what the recorder expects).
- Editing a section's position in the list other than by insert and delete (no move).
- Saving: the song, like the rest of STUDIO, is lost at power-off until M5.
