# 016: the sound library and the sound page (M4-06)

Date: 2026-12-24. Owner: claude. Status: implemented, for review.

1. **Twenty 2600 sounds in the descriptor**, for both panels and both parts: 0..9 the engine's patch book unchanged,
   10..18 nine new ones (PLAN.md's candidates), 19 SOFT LEAD, which was a list of overrides in PERFORM and is now a
   sound STUDIO has too. The book in `engines/` is not touched (it is a copy).
2. **Numbers stay.** The lead's places 0..100 are MIDI programs and are in the published manual; the nine are 101..109.
   A film published for Part IV says "one click left from SOFT LEAD to SWELL LEAD", so ALGORITHM passes 101..109
   before 100. The bass is P1..P20. `lead_patch` / `bass_patch` take 0..19 in the same bytes: no layout or magic
   change. An older ORRERY reading such a record falls back to ARP LEAD / SEQ BASS (its own sanitize).
3. **Named rows are the descriptor's** (`md_param_row_t`, API 4, optional): a name, four parameter IDs, how many
   letters of their names repeat the row's. An instrument without them is shown as before. The filter is first, not
   the oscillators: it is what a sound is shaped on most often, and CUTOFF stays the page's first knob.
4. **The page names the sound it has**: the nearest preset by bytes, `*` when changed. It named the preset last turned
   to, wrong on opening and after an undo or a load.
5. **REC on a sound's page swaps the sound with the one the page found.** This is PLAN.md's "undo restores the sound
   before editing began"; the editor's undo (decision 007) still takes back one knob's move. It is an ordinary edit.
   The found sound is kept a track, unchanged until its page is opened again, another instrument is edited there, a project is
   loaded or STUDIO is entered.
6. **SEL + REC copies the sound** to another track with the same instrument (bass and lead). User sounds live in
   projects: PLAN.md's option (a). (b) and (c) are the owner's to choose and nothing here is in their way.
7. **Flash.** The sounds and the page put the FM-1 test image 860 B over. PERFORM's second copy of the patch table and
   SOFT LEAD's override list are gone, the bass sequences are linked once (`md_band_seq`), and ten more of
   `orrery.c`'s main-loop functions are MD_COLD (decision 012, item 8). The slot is 278,252 B, 3,648 B less than before M4-06.
   Next to reclaim if needed: MP_HITS (2,080 B) is linked twice, by `mp_engine.c` and `band.c`.
