# M5-02 review: stopped save and load of the STUDIO project

Reviewer: reviewer-claude-m4. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, uncommitted.

What I checked against:
- EXECUTION.md's M5-02 acceptance;
- decision 013;
- work/evidence/storage.md (its 14 SHA-1s match the files);
- the dock's bank code, ~/work/fm1-harbor-c1 origin/main firmware/src/dock.c (`h_bank_load`, `bank_put`) and
  firmware/hal/fm1_flash.h (`fl_erase4k`).

**Verdict: revise.** There is one blocking defect, and it is small to fix.

## B1 (blocking): a save or load set up while stopped runs a frame later without checking that the band is still stopped

**Where:** module/studio.c, `save_ask` / `load_ask` and `st_draw`'s `save_now` / `load_now`.

1. `save_ask` or `load_ask` sets `save_now` / `load_now` while the band is stopped.
2. The next `st_draw` calls `save_do` / `load_do` at its end.
3. Neither of them checks `st->running` (or `rec` / `entry`) again, and PLAY does not clear the flags.

The `save_wait` path has the same gap. When `st_draw` sees the stop it sets `save_now = 1`, and the save runs one frame
later, whatever the transport is doing by then.

**Why it matters:** the dock's `bank_put` erases two 4 KiB sectors and writes 8096 bytes. `fl_erase4k` does this with
interrupts off (`irq_save` … `irq_restore`). So a save while the band plays stalls the audio and the MIDI for the
erase, which is the thing the acceptance's "stopped erase" and decision 013 (3) ("never stops it") rule out.

**Probe** (`storage_probe.c`, built from studio_test's own harness, ASan/UBSan):

| Sequence | Result |
| --- | --- |
| Stopped: SAVE, then PLAY before the next frame; audio takes the START, as it does on its own on the device | the flash is written with the snapshot saying **running** (`saved_running 1`) |
| Running: SAVE ("STOP TO SAVE"); PLAY to stop; the stop is seen (STOPPED: SAVING); PLAY again at once | the deferred save writes the flash with the band **running** |

On the SMK-37 path (`lcd_idle_running`), `st_draw` returns before `save_do` while the band runs. So there the save
waits for the next stop, and only then writes, with the band stopped. That behaviour is right, though the message is
not seen until then.

A load in the same window would publish a whole new project into a playing band. `md_edit_load` is documented as
"MAIN, stopped".

**Fix:**
- in `save_do` / `load_do`, refuse (or defer back to `save_wait`) when a fresh snapshot is running, or `rec` /
  `entry` is on;
- let PLAY clear `save_now` / `load_now`.

A START already queued but not yet rendered when the erase begins only starts the band about 0.1 s late. That is
acceptable.

## Checked and found correct

- **Buffer aliasing.** `load_do` is synchronous on the main loop: `md_edit_load_buffer` → host `bank_load` →
  `md_edit_load`. No event, pump or `both()` can run between them; `both()` would write into the undo buffer, but
  only from a UI call or a pump. `save_do` encodes into scratch and hands it to `bank_save` in the same call.
  - The buffers are in module RAM, as `in_mod_ram` requires; the emulator run's "bank saved" / "bank loaded" shows it.
  - On a refused load, the undo buffer holds raw bytes (zeroed by the dock on a CRC failure) with `has_undo` 0, so
    nothing reads it as a project.
  - After a good load, the three indices stay distinct: cur = old scratch, scratch = old cur, undo kept.
- **What a load publishes.** The probe saved with the lead on the 2600, switched the lead to the Synthex, then loaded.
  - The lead was bound back to the 2600 (`changed()`: bind and sound both bumped).
  - A capture afterwards had the same instrument bases, mix and bypasses as at the save, and the project was equal to
    the saved one.
  - Undo bound the Synthex again.
  - Tempo is covered by studio_test; bank, sections, effects (generation or param diff) and mute/solo/pattern (the
    pump's `sent` state) go through the editor's normal paths.
- **The `*` mark.** Every change bumps the revision: commit, undo, load, mute, solo, launch. Save and load set the
  saved revision; a failed save keeps the mark.
  - Undo or redo back to the saved contents still shows `*` (probe: redo to the loaded project, mark 1). That errs
    on the safe side and is acceptable: it never hides unsaved work.
  - STUDIO re-made for another scene starts clean because `st_init` and `md_edit_init` are paired in orrery.c.
- **No autoload or autoplay.** Neither boot nor `st_enter` loads; the evidence's emulator power-cycle case holds this.
- **Erase in place, and the manual's claim.** `bank_put` erases, writes the data, then writes the header last and
  reads it back. A power loss before the header leaves no header, so `bank_find` fails and the next load says NONE
  SAVED. That matches MANUAL.md's "If the power goes during a save … the next load says NONE SAVED". No last-good
  copy is claimed.
- **Load errors.** `h_bank_load` gives −1 for no bank, a length other than 8096, or a CRC failure (and zeroes the
  buffer), which maps to NONE SAVED (OR DAMAGED). The codec's refusals and the budget's reason are passed on.
- **The question.** Any button other than SAVE or SEL cancels it, and it lapses after four seconds, as the manual
  says.
- **Checks run:** native, 23 suites PASS; workflows 27, studio 14, backing 79 and part_iv 31 ok, after
  `backing_native.build()`.

## Nits

- **N1.** A saved bank of another length (a future format) reads as NONE SAVED, because `h_bank_load` wants the exact
  length. It never reaches the codec's SAVED BY A NEWER ORRERY. That is acceptable until the length changes; worth a
  line in decision 013.
- **N2.** On the SMK-37, SAVE pressed while the band runs gives no visible STOP TO SAVE until the band stops, because
  the LCD is held. The save then happens on the stop, as intended.

## Commands

| Command | Result |
| --- | --- |
| `python3 tests/run_native.py` | PASS, 23 suites (ASan/UBSan) |
| `backing_native.build()`; workflows, studio, backing, part_iv | 27, 14, 79 and 31 ok |
| SHA-1 check of storage.md | 14 of 14 match |
| `storage_probe.c` (scratch) | load_binds PASS; B1 race on the FM-1 path; the SMK-37 path defers correctly |

I did not rerun the device build or orrery_emu. I sent nothing to a device.

The probe is at /private/tmp/claude-501/s/647715523957/scratchpad/review/storage_probe.c.

## Re-review (after "After the review" in storage.md)

**Verdict: accept.** B1 is fixed, and N1 and N2 are documented.

The three SHA-1s that storage.md lists after the fix match these files:
- module/studio.c a097f060…
- tests/native/studio_test.c 983bb238…
- MANUAL.md 58d50a62…

### The fix

- **The check before writing or reading.** `save_do` and `load_do` first call `stopped_now()`, at studio.c:872-879.
  It takes a fresh snapshot and requires that the band is not running, there is no pass and no step entry, and no
  song start is waiting (`song_go`). If that fails:
  - a save goes back to waiting (STOP TO SAVE) and happens at the next stop;
  - a load is refused (STOP TO LOAD).
- **PLAY.** When PLAY starts the band (studio.c:582-586), a save asked for this frame becomes a waiting one, and a
  load asked for is dropped.

### What remains

A START submitted but not yet rendered when the check runs still sees a stopped snapshot, so the band then starts
about 0.1 s late, after the erase. It never plays through one, so that is acceptable.

### Probe results

I rebuilt `storage_probe.c` on the current studio.c and studio_test.c harness, after `backing_native.build()`.

| Case | FM-1 path | SMK-37 path |
| --- | --- | --- |
| SAVE, then PLAY before the next frame, with audio taking the START | 0 saves while running; the save happens at the next stop, with the band stopped | the same |
| SAVE while running, PLAY to stop, PLAY again at once | 0 saves; the snapshot was not running at any write | the same |
| load_binds: lead switched to the Synthex, then a load | still passes: the lead is bound back to the 2600, and bases, mix and bypasses match the save | — |

### Commands (re-review)

| Command | Result |
| --- | --- |
| `python3 tests/run_native.py` | PASS, 23 suites; `test_storage` now has the three race cases |
| workflows, studio, backing, part_iv | 27, 14, 79 and 31 ok |
| `storage_probe.c` | no flash write with the band running, on either path |

I did not rerun the device build or orrery_emu. The author reports crc 46cd7934 and that all passed. I sent nothing to
a device.
