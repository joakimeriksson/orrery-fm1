# 007 — The editable project model and its undo (M4-01)

Task: M4-01. Owner: claude. Status: proposed for review. Date: 2026-12-22.

Files: `core/project.h`, `core/project.c`, `core/edit.h`, `core/edit.c`, `tests/native/edit_test.c`. Nothing
in `module/` uses them yet: binding them to the panel is M4-02.

## What was decided

1. **The model is logical, not a byte image.** `md_project_t` holds what decision 002's wire regions hold
   (header fields, track records, patterns and steps as `md_seq_bank_t`, sections, locks, the sound pool and
   the effect directory and pool). M5-01 encodes it field by field. Pool offsets are not stored: each track's
   sound and each effect slot's settings sit packed in index order, so payloads are disjoint by construction.
2. **Five tracks in the model, four in the wire.** The runtime has `MD_TRACKS` = 5 (the effects box). The model
   follows the runtime; sections address the first four as the wire does. How the fifth track is stored is
   M5-01's decision (already flagged in `core/param.h`). The effect directory is `MD_TRACKS * 2 + 3` slots in
   the model (13), not the wire's eleven, for the same reason.
3. **Admission is one validator.** `md_project_validate` is decision 002's load rules plus what the
   descriptors allow: pattern modes and SLIDE against the track's capabilities, drum hits against its kit,
   sounds and effect settings through their descriptors' validate, the pools' sizes with zeroed tails, every
   lock target a declared automatable, writable parameter with an int16 range, its value in range and its
   shared destination owned by its track. Every edit runs it on the finished result before accepting it, so
   capacity is refused at edit time, never at SAVE.
4. **Atomic edits through three buffers.** An edit copies the project to a scratch buffer, changes it, and
   validates it. If that passes, the buffer indices rotate: scratch becomes current, current becomes the undo.
   A refused edit changes nothing, the undo included. There is no partial write on any error path.
5. **One-level undo, with gestures.** `md_edit_undo` swaps current and undo, so a second call redoes. Edits
   with the same key in a row (one step, one pattern field, one lock step, one track's sound, one mixer
   parameter, the tempo, the name) are one undo point until `md_edit_seal`. The panel seals on knob release,
   cursor moves and page changes. Clear, paste, half, double, mode, instrument, effect, bypass and insert swap
   are always their own undo point.
6. **Performance state is not undone.** Mute, solo and the selected pattern are written to both the current
   project and its undo, so an undo never unmutes a track or changes what is playing.
7. **Shared destinations are owned implicitly.** Echo, reverb and master filter locks claim their destination
   for the locking track. Another track's lock (or a paste that would add one) is refused with
   `MD_ERR_STATE`. When the owning track's last lock on it goes, the destination is free again (owner 255).
   There is no separate owner-setting call: the header's owner field always matches the locks.
8. **Stable automation targets.** A lock stores namespace | parameter ID. Swapping a track's two inserts
   retargets its 0x1/0x2 locks so they follow their effect. Replacing an instrument drops that track's
   instrument-namespace locks (mixer locks stay). Replacing an effect drops the locks on its slot. Both happen
   in the same undoable edit, as decision 002 requires.
9. **Copy/paste carries locks.** A paste replaces the destination pattern and its locks. A pasted lock the
   destination track cannot have (no such parameter, or a shared destination another track owns) refuses the
   paste, unless `MD_PASTE_DROP_LOCKS` is given; then it is left out and counted in `dropped`. A pattern whose
   mode the destination instrument cannot play is always refused.
10. **Half and double.** Half keeps the steps (and locks) past the new end. Double copies the first half onto
    the second, locks included, after dropping the second half's own. A double past 64 steps, or one that would
    need more than 48 locks, is refused whole.
11. **Pattern boundaries.** Length, division, half, double, paste, clear and mode reach a running sequencer at
    the next bar line (`md_session_publish_bank_at_bar`). Steps, locks, swing and transpose are published at
    once. An edit made while a bar-line swap waits stays pending (`MD_PENDING_BANK`) until the swap is taken,
    then goes at once.
12. **Publication is a pump.** `md_edit_pump` compares what changed (generation counters for the bank, each
    track's sound and binding, each effect slot) and what audio was last given (tempo, mute, solo, pattern,
    bypass and mixer values) and hands the difference to a sink. For a session the sink is its bank staging,
    sound staging, command ring and parameter call. A busy refusal (`MD_ERR_STATE`, `MD_ERR_CAPACITY`) is
    retried on the next pump. Any other refusal is counted in `refused`. The editor never writes audio state.
    The session sink has no `bind` or `effect`, because a session's instruments and chain are fixed at its
    init. Those changes count as published, and M4-02 must bind them (`MD_CMD_BIND`) or refuse them.

13. **One parameter at a time** (decision 008). `md_edit_param` turns one knob of an instrument, an insert, the
    mixer, the echo, the reverb or the master filter. It rewrites the stored payload through the descriptor's
    settings access, and audio gets the parameter, not a reloaded sound.

14. **Admission by audio (after review, S1).** The sink may refuse a project it cannot play (`admit`), checked
    with validation on every edit and at init: an edit that cannot be heard is refused before it is made. A
    session admits a track's instrument only from its three choices (bound with MD_CMD_BIND), and an effect slot
    only as the session has it (no insert swap, adding or removing on a fixed chain). An admitted effect gets
    every stored parameter sent to the instance that plays it.
15. **Refusals (after review, S2).** Busy (MD_ERR_STATE, MD_ERR_CAPACITY) waits for the next pump; anything else
    is counted in `refused` and dropped, the same for every hand-over.
16. **Order (after review, S3).** A new instrument, its sound and the bank go out in one pump, in that order, so
    audio takes them at one block start. An instrument waits while the bank cannot follow it, and a bank that
    goes with an instrument goes at once, not at the bar line.
18. **A sound goes to the instrument it was bound for (after re-review, R1).** MD_CMD_BIND runs when audio
    drains the ring, so the session's main side keeps `main_choice[track]`, set when a bind naming one of the
    track's choices is submitted, and `md_session_stage_sound` validates against that choice. The main loop no
    longer reads `instrument[]` (audio's). Commands run in order, so the sound reaches what it was checked for.
    A bind the editor's sink refuses for good drops that track's sound and parameters with it.
17. **No-op edits** make no undo point. A shared destination's parameter is one gesture whichever track's page
    turns it. An owner without a lock on its destination is invalid. md_project_init builds in place (no static
    copy), and md_edit_init refuses a project that lives inside the editor.

## Costs

`md_project_t` is 9588 bytes and `md_editor_t` about 30 KiB (64-bit host, with no pointers in the projects). The device
build has not compiled these files yet: they first enter it with M4-02.

## Open for review

- Whether instrument replacement should keep instrument locks whose parameter IDs still exist on the new
  instrument. They are dropped now, which is simpler and cannot surprise.
- Whether a mixer fader gesture should be undoable at all. It is now; one undo returns the whole move.
