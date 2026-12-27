# 018 — STUDIO's named projects (M4-09)

Status: implemented (claude, 2026-12-26), for review. Asked for by the owner ("can you build them?", after
ORRERY-STUDIO-PLAN.md's save plan: several projects, by name). Decision 013 kept one project in the primary bank.

1. **Six slots.** Slot 1 is the primary bank, as decision 013 has it (a project saved before this is slot 1's). Slots
   2..6 are the dock's numbered banks 3..7 (`bank_load_n` / `bank_save_n`; PERFORM has 1 and 2). The dock has nine
   banks for every module (dock.c: BANK_LO..BANK_HI, 72 KiB), the primary banks among them, so more than six would
   promise what is never there; a save into an empty slot that finds none says NOT SAVED: THE DOCK IS FULL, and
   PROJECTS shows `bank_free()` (FREE). A host without the numbered banks has slot 1 only.
2. **PROJECTS, a page off the cycle.** SEL + SAVE opens it (it loaded, before) and closes it; a short SEL closes it;
   both go back to the page and row it was opened from. SELECT picks a slot; SAVE saves there (save as), asking again
   over another project; REC loads, asking again over unsaved changes; SEL + REC erases (`bank_save_n(idx, p, 0)`),
   asked again, stopped only (an erase holds the flash as a save does); slot 1 is not erased. SAVE elsewhere saves to
   the slot the project is from (`st_t.slot`: slot 1 at boot; set by a save or a load). A question is answered by
   the same press on the same slot within four seconds; another button, SELECT, or opening or closing PROJECTS drops
   it (review B1: a question carried across a reopen answered for another slot). An erase is refused while the
   band plays before it is asked; erasing the project's own slot leaves it unsaved. SEL held on PROJECTS does not
   open LIVE (review B2: SEL is held there for its chords).
3. **The list is read when PROJECTS opens**, every slot into the editor's scratch buffer (`md_edit_spare`, free
   between edits) and `md_project_peek` (frame, schema, CRC: the name, without decoding). The dock reads a bank 256
   bytes at a time with the interrupts held (platform.c st_read), so a read while the band plays is safe; it is not
   measured on a device. The dock cannot read part of a bank, so the names are not cached in flash.
4. **The name is the project's** (`md_project_t.name`, saved in the header): KNOB1 the letter's place, KNOB2 the
   letter (space, A..Z, 0..9, - .), through the existing `md_edit_name` (an edit: undone, merged while turning). A
   name with letters outside that set (UTF-8, made on a computer) has each such letter turned into one space when
   KNOB2 changes it (review B3: a byte of a two-byte letter replaced made the name invalid, and refused). No trailing
   spaces are kept.
5. **Backups:** fm1-dock's `bank-get` copies the primary bank only, so a backup holds slot 1; the manual says so.
6. **Flash.** PROJECTS costs 2.7 KiB of code. The FM-1 test image (CS-1 + ORRERY) then ended 136 B inside HX, so
   four functions that run once (md_band_build, md_session_init, md_session_restore, md_mixer_init) are `MD_COLD`
   (minsize), as orrery.c's UI already is: 1.25 KiB back, none of it audio. The image ends 1,016 B before HX (after the review's fixes).
