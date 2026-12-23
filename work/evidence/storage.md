# M5-02 evidence: stopped save and load of the STUDIO project

claude, 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4 (branch m4-01-project-model, uncommitted). Decision 013.

## Files (SHA-1)

| File | SHA-1 |
| --- | --- |
| core/edit.c | 1cea033f17742374675e8940dbfee075dc96b57a |
| core/edit.h | 8b09413029dd9e1a51c4b5f8e6d932447d0052f1 |
| module/studio.c | e96e06c91c33a057ad70fe269fcd8b65c1155b8f |
| module/studio.h | bbf9d88fcafe8603bc7086dd588ed94187416b5f |
| module/orrery.c | 806c98c940d08807964bc6cba0f3f6c7abe6b903 |
| module/module.cfg | 22685380e2d57920e4ed0d1e1cb6ae5f82da9e0c |
| tests/native/edit_test.c | 8ca84f977255f674f160c11756e552c8bee898a8 |
| tests/native/studio_test.c | 042a36be362514c4b2120194dfe21e398401a273 |
| tests/integration/orrery_emu.py | a2de50a25ef2b73173b26a99216b989eacc4ae85 |
| MANUAL.md | 115a7b273ad7e74caa9ecb3a4f7fa30113dbe77c |
| work/decisions/013-project-storage.md | 2c8fbf9217f2c26ed5d5373f2288c1b372e8a96b |
| docs/manual/studio-song.png | f9022675261b7117e1cdfba2178ce1a7f8f9e9f5 |
| docs/manual/studio-sound.png | a9876834d519efc97eb94708d5d79d79999690bb |
| docs/manual/studio-steps.png | 88cee613d007703e9e7c100a132cee1dd3fb581f |

## Commands and results

- `python3 tests/run_native.py`: 23 native suites PASS (ASan + UBSan).
  - `edit_test test_storage`: the revision counts edits and mute; the image decodes to the project; the next edit
    after an image is unaffected; a damaged image (one bit) is refused with MD_ERR_FORMAT, the project byte for byte
    unchanged and the undo gone; an oversize length is MD_ERR_ARGUMENT; a good image loads whole (bank handed over,
    tempo sent), undo goes back and forward; an open group refuses both the buffer and the load.
  - `studio_test test_storage` (a fake bank: exact length, as the dock's): nothing saved, SEL + SAVE says NONE
    SAVED and changes nothing, SEL's release does not move the row; an edit marks `*`; SAVE while running says
    STOP TO SAVE, waits 20 frames without saving or stopping, saves on the stop (8096 bytes that decode to the
    project), `*` gone; SEL + SAVE over a change asks, the second loads the saved tempo, undo returns the change;
    the question lapses after four seconds; PLAY cancels it; running, STOP TO LOAD; a byte damaged past the host's
    CRC is refused by the codec with the project unchanged; a refused flash write says NOT SAVED and keeps `*`; a
    host without banks says NO PROJECT STORAGE HERE for both.
- Module checks after `backing_native` rebuilt the module: `backing_native` 79 ok, `workflows_native` 27 ok,
  `studio_native` 14 ok, `part_iv_native` 31 ok.
- Device build (fm1-harbor-proc, `--only --modules cs1,.../module`): passes; ORRERY code 255,660 B (+3,384 B for
  the codec and storage, the codec at `-Os`), bss 264,456 B, ram_text 16,340 B, crc a8bb6559. The emulator image's
  slot ends at 0x020835B8: about 2.6 KiB below 0x2084000. On an FM-1 the deploy area (288 KiB) leaves about 14.6 KiB.
- `python3 tests/integration/orrery_emu.py`: all passed. New, with fm1-emu's flash kept in a file between runs:
  - save: STUDIO on PULSE, ALGORITHM +30 on LIVE (150 BPM), SAVE: the dock's log says "bank saved".
  - power cycle: a new boot from that flash, STUDIO, SEL + SAVE: "bank loaded"; nothing plays until PLAY (RMS 224
    before it, 243 in the same boot without the load: the stopped band's tail; 1205 playing); after PLAY the hat
    repeats every 200 ms (correlation 0.78; 250 ms: -0.10), the saved 150 BPM; the same boot without the load plays
    120 (250 ms 0.80, 200 ms -0.05); 0 overruns.
  - The earlier cases unchanged: PERFORM, STUDIO and song worst blocks 53.6 .. 53.9 %, 0 overruns.
- Manual pictures retaken (`tools/manual_shots.py studio-*`): studio-sound, -steps and -song changed (the `*` in the
  header after their edits); -live, -mix, -inserts are byte for byte the same.

## Acceptance (EXECUTION.md M5-02)

| Item | Where |
| --- | --- |
| SAVE pending while running, never stopping a take | decision 013 (3); studio_test; MANUAL "Saving a STUDIO project" |
| Coherent snapshot | the editor's current project, encoded on the main loop when stopped (013 (2), (3)) |
| Stopped erase | the dock's bank_put, from a stopped transport only |
| Failure / dirty UI | 013 (4), (6); studio_test (NOT SAVED keeps `*`) |
| Factory fallback | no autoload: a missing or damaged save leaves the scene's project (013 (6), (7)) |
| Old settings migration | none needed: the primary bank was never written by ORRERY; the record and banks 1, 2 unchanged (013 (1)) |
| Optional indexed-bank capability checks | not used; host capability checked with HB_HOST_HAS (013 (1)) |
| Error, corrupt load, power-cycle paths | studio_test, edit_test; orrery_emu save / power cycle / load |
| No autosave or autoplay | 013 (7); orrery_emu "no autoplay" |
| Erase-in-place limit visible, no last-good claim | 013 (8); MANUAL "One project, and no older copy" |

## Limits

- Emulator and native only; nothing was sent to a device. The dock's real flash timing (the ~0.1 s stall) was not
  measured here.
- An interrupted write is reasoned from the dock's write order (header last), not tested: that is M5-04.
- Flash in the emulator image is now the tightest resource (about 2.6 KiB).

## After the review (work/evidence/storage-review.md)

- **B1 fixed.** `save_do` / `load_do` check a fresh snapshot (`stopped_now`: not running, no pass, no step entry, no
  song start waiting) and otherwise wait (save: STOP TO SAVE, saved at the stop) or refuse (STOP TO LOAD); `play()`
  starting the band turns a save asked for this frame into a waiting one and drops a load. `studio_test
  test_storage` has the review's three cases: SAVE then PLAY before the next frame; SAVE running, PLAY to stop, PLAY
  again before the deferred save; SEL + SAVE (asked twice) then PLAY. With the fix removed the first fails
  (studio_test.c:796); with it all pass.
- **N1, N2** documented (decision 013 item 10; MANUAL, SMK-37 note).
- After the fix: 23 native suites PASS; backing 79, workflows 27, studio 14, part_iv 31 ok; device build code
  255,836 B, crc 46cd7934 (slot ends 0x02083668: about 2.4 KiB below 0x2084000); orrery_emu all passed (save,
  power cycle, load at 150 BPM, no autoplay, 0 overruns). module/studio.c is now
  SHA-1 a097f060906be775da2f67367a0bcac228ee82cb; tests/native/studio_test.c 983bb23804ed4ccd9483c397775a08ddf72d75b0; MANUAL.md 58d50a62245ccc43446db212c202147e56a44be3.
