# M4-09 STUDIO named projects: evidence

Decision: work/decisions/018-studio-projects.md. Branch studio-macros (on M4-08), uncommitted, in
~/work/orrery-fm1-macros.

## What was built

- PROJECTS (module/studio.c, `projects_open` .. `name_turn`, the ST_PROJECTS cases in `encoder`, `st_ui`, `body`):
  six slots (1 the primary bank, 2..6 the dock's numbered banks 3..7), save as, load, erase, the project's name on
  KNOB1/KNOB2, the dock's free banks; SAVE elsewhere saves to the project's slot.
- `md_project_peek` (core/project_codec.c): an image's name after its frame, schema and CRC; `md_edit_spare`
  (core/edit.c): the scratch buffer to read into.
- st_host_t's numbered banks (module/orrery.c passes the dock's when it has them).
- MD_COLD on md_band_build, md_session_init, md_session_restore, md_mixer_init (decision 018, 6).

## Files (sha256, after the review's fixes)

- `core/edit.c` c1a1409d9ec2dda985825bd70495e486d62cf9d1781605c2f8390aa548a3acf2
- `core/edit.h` c897a57b19f66c66c7b18ad01fe6b37c79c22164d1e8ea7c1d27f8bd734a475f
- `core/project_codec.c` cc6d4e5026636c93a078a01f9c7764b39701ca58eb3826150eef1f14dcb2d292
- `core/project_codec.h` 679dc5565ca1b6854255e8cc4e19c5efbd571b84969f595e0c1a68992a319344
- `core/session.c` b0fa386a6c00bef04706df0bac011f3a7645a9ed3a8a8022ad61c6b20b434f6a
- `core/mixer.c` f5120cbc3f9d74fd5db9ed4a5c328919579f4a4ca8b3f70e164f1ce9e80565b3
- `module/band.c` 8cfd04a0507891a7ffda0d8805f92b4565159c2c3c25e7d2a9777468cb3f51d7
- `module/studio.c` 25f880fe01ac564745d7abb68a0544e8c5d149e3d79fa65624bec85bb0de2344
- `module/studio.h` 078da16a04071f2ad4b554aabbfda4ef70d23d0da6aaf19f7a4844f0498bdcdd
- `module/orrery.c` 458bb76ebcce48ea29c19b7868195ed0ca5e8adfcff7c0130edc1c657b7c055c
- `tests/native/studio_test.c` 81e76f7bf066dc66c89fd11c614d2497c7292af50dd4c2e698ffa22f7bd26884
- `tests/native/codec_test.c` f0ce2e16b6ee60b929192051d03ee918c985dedaceac743e80af7047b90270a6
- `tests/integration/orrery_emu.py` e38b9eb023559b5822040fbe50f2812ba664a241490027344da54559238e1d63
- `tests/integration/storage_faults.py` ca5b75c4c8bcba764902359d319bcd28bb0534772ea97cb31ac6fe0edb5f91f4
- `tools/manual_shots.py` c22f0e4ddaa613a036fbd756ca302af3b8b886130924bd0d5042bdd5c8937842
- `MANUAL.md` 8fa1e14ede77f8a40efa212a07bf5565778566a4c33eb87bce654816e6fbedf3
- `docs/manual/studio-projects.png` df853c7f7a3511fe20402a3270e8832d739ecc6ed6705e703f3cc8581af17403

## Native

`python3 tests/run_native.py`: 24 PASS. New: studio_test test_projects (a fake dock of nine shared banks): naming
by the knobs (OXY, the bracket on screen, no trailing spaces, undoable), SAVE on slot 1, SAVE AS to an empty slot 3
(no question, the project's slot becomes 3), SAVE elsewhere to slot 3, SAVE over slot 1 asked (a SELECT move drops
the question), loads with and without the unsaved question, an empty slot refused, the dock full (refused, said,
still unsaved, FREE 0), erase asked and done (bank given back), slot 1 not erased, erase refused while playing, a
damaged and a newer slot listed and refused, a host with only the primary bank (one slot). codec_test:
md_project_peek on a whole, a newer, a damaged, a short and a foreign image. test_storage and the sound test load
through PROJECTS now.

## Module checks

backing_native, workflows_native, studio_native, part_iv_native, project_tool: pass. storage_faults (power cuts,
on the proc image): all passed, its key script with REC on PROJECTS.

## Emulator (orrery_emu.py --harbor <fm1-harbor-proc export>)

all passed, worst block 56.6 %, 0 overruns. New case: 150 BPM saved on PROJECTS into the last slot (SELECT +10,
clamped: robust to a lost detent); after a power cycle the last slot loads and the hat's period is 200 ms (0.78 /
-0.10), slot 1 has nothing and the scene's 120 plays (-0.05 / 0.80); one bank saved. The storage case loads with
SEL + SAVE, REC.

## Sizes

ORRERY code 255,148 -> 256,620 B (PROJECTS +2,720, the four MD_COLD functions -1,248). FM-1 test image: slot 1
ends 1,112 B before HX (1,016 after the review's fixes) (without the MD_COLD change it ended 136 B into HX and the build refused it).

## Not done

- No device: a bank read while the band plays (PROJECTS opened running) is reasoned from dock.c/platform.c (256-B
  reads with the interrupts held), not measured.
- fm1-dock's backup copies slot 1 only (manual).
- The manual's picture: docs/manual/studio-projects.png (a name typed, saved in 1, slot 2 chosen).

## After review (work/evidence/studio-projects-review.md: revise, B1..B4, N1..N8)

- B1: `asked` matches the kind and the slot (`st_t.ask_slot`); opening and closing PROJECTS drop a question. Test:
  an erase asked on slot 4, PROJECTS closed and opened (on slot 2): SEL + REC asks again, nothing erased; the
  storage test's unsaved question closed between is asked again (load_yes answers on the page).
- B2: SEL held on PROJECTS does not open LIVE (st_draw). Test: SEL pressed again, held 1.5 s: still PROJECTS, and
  REC then erases (not MACROS AS SAVED).
- B3: `name_turn` turns each non-ASCII letter (UTF-8 lead byte) into one space, the continuation bytes dropped.
  Test: OXYGÈNE, its fifth letter turned: OXYGANE.
- B4: MANUAL's STUDIO table: SEL + SAVE is PROJECTS.
- N1, N4: the manual says slot 1 shows (EMPTY) when the dock's flash check fails, PRESETS picks too, (NO NAME).
  N2: erasing the project's own slot leaves it unsaved (tested: the * after the erase). N3: erase refused while
  playing before it asks. N6: md_band_build's comment. N5 (a waiting save's slot follows the last SAVE pressed:
  that is the slot the player asked for last) and N7 (no device) are left as they are.
- Each of B1, B2, B3 put back in module/studio.c makes studio_test fail (B1 at the storage test's question, B2 at
  the hold, B3 at the name).

Rerun: run_native 24 PASS; orrery_emu all passed (worst 56.4 %, the save-as power cycle as above); storage_faults,
backing, workflows, studio, part_iv native and project_tool pass. FM-1 image: slot 1 ends 1,016 B before HX.
