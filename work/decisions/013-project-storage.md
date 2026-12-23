# 013 — STUDIO's project in flash: stopped save and load (M5-02)

Status: implemented (claude, 2026-12-23), for review. Builds on decision 003 (the wire format) and 011 (STUDIO).

1. **Where.** One project, in the module's primary bank (`hb_host_t.bank_save` / `bank_load`, 8 KiB found by the
   module's name; MD_PROJECT_BYTES = 8096 of it). ORRERY has never written that bank (its scenes are in banks 1 and
   2, its place in the 240-byte record), so nothing is migrated: the scenes, their banks and the record are
   unchanged, and a bank from an older module name (SEVENTIES) is another module's and never read. Indexed banks
   are not used: one project needs none, and a host with the primary bank but without `bank_load_n` works. A host
   whose table ends before `bank_load` / `bank_save` gets "NO PROJECT STORAGE HERE" (`HB_HOST_HAS`).
2. **No RAM of its own.** The editor's three project buffers are 9,620 bytes each. `md_edit_image` encodes the
   project into the scratch buffer (free between edits). `md_edit_load_buffer` lends the undo buffer for the
   bank's bytes, `md_edit_load` decodes them into scratch, has the sink admit the result (the graph, the audio
   budget), and commits it as one edit: the undo is then the project before the load, copied into the buffer the
   image was in. A refused load leaves the project untouched but has lost the undo (the manual says so).
3. **Stopped only.** SAVE while the band plays (or during a pass or step entry) never stops it: running it says
   STOP TO SAVE and saves when the transport stops (st_draw sees the stop); in a pass, END THE PASS, THEN SAVE.
   Loading while running is refused (STOP TO LOAD). The save holds the main loop for the erase and write (about
   0.1 s, the host's), so the frame that says SAVING / LOADING is painted first and the next frame does it. The
   save and the load check again, from a fresh snapshot, that the band is stopped with no pass, step entry or song
   start waiting, and PLAY pressed in between turns a waiting save into STOP TO SAVE and drops a waiting load (the
   review's B1: the dock's erase turns the interrupts off, so a save while playing would stall the audio).
4. **Dirty.** `md_edit_revision` counts every change (edits, undo, load, mute, solo, launch). STUDIO keeps the
   revision it last saved, loaded or was made with; while they differ the header shows a `*` before the tempo. A
   failed save keeps it. A STUDIO made from a scene is not "unsaved" until it is edited (the scene still has it).
5. **Load over changes asks.** SEL + SAVE with unsaved changes says UNSAVED: SEL+SAVE AGAIN; a second SEL + SAVE
   within four seconds loads. Any other button cancels the question (found by the panel test: a question left
   armed made a later SEL + SAVE load without asking).
6. **Refusals, said.** The host's bank_load gives -1 for no bank and for a bad host CRC (it zeroes the buffer): NONE
   SAVED (OR DAMAGED). The codec's refusals: MD_ERR_VERSION says SAVED BY A NEWER ORRERY; the budget's says its own
   reason; any other SAVED ONE DAMAGED: KEPT. A refused bank_save says NOT SAVED: SAVE AGAIN (the dock shows NOT
   SAVED itself).
7. **No autoload, no autoplay.** Boot and STUDIO's opening are as before (the scene's project). The emulator run
   checks that a boot from a flash with a saved project stays silent until PLAY, after the load too.
8. **Erase in place, no last-good copy.** The dock erases the bank, writes the bytes, then the header last
   (firmware/src/dock.c `bank_put`), and reads it back. A power loss in between leaves no valid header: the next
   load finds nothing (NONE SAVED). The previous project is not kept. The manual says this, and no recovery is
   claimed; M5-04 tests interrupted writes.
9. **Budget across scenes.** A project is admitted against the audio budget of the STUDIO it is loaded into (made
   from the scene there). A project saved from a scene whose drum pattern is denser than six sounds can be
   refused when loaded on a scene whose patterns are lighter. The refusal says why.

10. **Review nits.** The dock loads the primary bank only at the length it was saved with, so a future schema of
    another length reads as NONE SAVED, not SAVED BY A NEWER ORRERY: a later schema keeps 8096 bytes or moves to a
    bank whose length can be asked (`bank_load_n` with n 0). On an SMK-37 the screen is held while the band plays,
    so STOP TO SAVE shows only when it stops (STOPPED: SAVING); the manual says so.

Not here: computer backup and restore (M5-03), interrupted-write tests (M5-04), more than one project.
