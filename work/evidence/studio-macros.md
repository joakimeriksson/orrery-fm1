# M4-08 evidence: STUDIO's performance macros

Decision: work/decisions/017-studio-macros.md. Manual: MANUAL.md "LIVE: the four macros" (picture
docs/manual/studio-live.png, retaken with INTENSITY -15 and SPACE +20). Branch studio-macros from 0a2a8a4 (M4-06).

## Files (sha256 after the review's fixes)

- `core/edit.c` 203fdabb355829352e7e1481e53a021d24e17e64312cb05a1e510cb307f8b86e
- `core/edit.h` 3c3c4f6f0e9acbf78b24468ef29f649eb212a0674086fa1f3ffd54c88c232277
- `core/project.h` d59f42968d777f50f7a53ee4bec3b3165f29f8c479aca231f3f99eb7ed0a4859
- `core/project.c` 1a36a5f25a40d503c920f6343b7798309bf44f01f95412c2cca4f151856e6017
- `core/project_codec.c` fb3ce680a95c9da30c662305da0b7fceedac156562cf303d0cab6a45bc859d42
- `module/studio.c` 40cfec11337599b498aba863c77a811dde7ba0d8a35b5025c5c5124b8b599d5d
- `module/studio.h` 405e7a0b4ee9b5a39e67637a919b3022431249da3193b44022ee60540c100676
- `module/orrery.c` 12e47ef2186a9e6ac944395cf37e18146ad5caca3fa188f24f4acafe71a23fd8
- `tests/native/edit_test.c` b2b0cc29768ad60df9ecb16ba1cad472ffaca58e6e70bdbb116d3865cc556bbe
- `tests/native/studio_test.c` 0750a1723583febf5b124098d56f6141e65eabed0845189a7e42d4c9eb928a2b
- `tests/integration/orrery_emu.py` cdd64d931e31dafb2a1da7fe95ff27fe32f995ba9500e20f6c50baaf43b8100a

## Native

`python3 tests/run_native.py`: 24 suites PASS.
- edit_test test_macros (a fake rule on the bass's level and the lead's GAIN): at 0 the project's value is sent; a macro
  sends the moved value and leaves the project's; it is a change (revision) but not an undo point; the other lead is not
  moved; a sound staged whole is followed by its moved parameter, and its undo too; an edit of a moved value is sent
  moved, its undo too, and the macro stays; out of range refused; the image carries the macros and a load sends what
  they move again; an image with a macro byte of 60 is refused.
- studio_test test_macros (the real ARP 2600, Eminent, filter, phasers, echo, master filter): INTENSITY +50 on the
  drums, bass, strings and not the lead, the project's levels kept; MOVEMENT +40 on the lead's phaser depth and rate
  in audio; BRIGHTNESS -30 on the bass's cutoff and the strings' warm filter in audio, the master filter untouched;
  SPACE +20 on the strings' reverb send, the lead's echo send and the echo's feedback (cap); an edited cutoff sent
  moved; PRESETS the picked track's level; REC back to 0 and every value in audio the project's again; SAVE keeps the
  macros, REC then comes back to the saved values, SEL + SAVE twice loads them and sends them moved. With the rule left
  off the sink the test fails (studio_test.c: the strings' level).

## Emulator (tests/integration/orrery_emu.py, case "macros")

FM-1 image built from fm1-harbor-proc c165531 (exported to a scratch folder: the checkout has another session's
uncommitted work), CS-1 and ORRERY:

    ok   fm1-dock_xip.bin macros studio: STUDIO opened (no refusal in the log)
    ok   fm1-dock_xip.bin macros intensity: bass and drums RMS 709, with INTENSITY -50 517
    ok   fm1-dock_xip.bin macros rec: after REC (as saved) 537, without the macros 538
    ok   fm1-dock_xip.bin macros overruns: 0 overruns
    all passed   (worst block 56.6 % in the run, 0 overruns)

Module checks: backing_native, workflows_native, studio_native, part_iv_native, project_tool, storage_faults all
passed.

## Size

ORRERY code 253,708 -> 255,148 B (+1,440 after the review's fixes), bss +32 B, ram_text unchanged. FM-1 test
image: slot 1 ends 2,840 B before HX (4,328 before).

## Limits

- Not tried on an FM-1 or SMK-37.
- The SMK-37's faders stay the four levels in STUDIO (PERFORM's faders are its macros): K5..K8 turn the macros on LIVE.
- A step's lock plays its own value, not the macro's.
- MOVEMENT's change to the strings' ensemble depth is checked in audio's parameters, not measured by ear or
  spectrum; the scene's own sweeps wait in STUDIO.

## After review (work/evidence/studio-macros-review.md: revise, B1..B3, N1..N6)

- B1: MOVEMENT also moves the strings' ensemble depth (ENSEMBLE / ENS: the strings play in every scene) and the bass's
  LFO FILTER; the phaser it moves is the box's. B2: the lead's own sound (its instrument, its insert) is never moved;
  SPACE moves its sends as PERFORM's does. B3: COLOR (a switch) dropped; the manual names what moves.
- N1: decision 003 lists bytes 53..56. N2, N3: documented in the manual and decision 017 (UNDO right after a load,
  and the * after turning back). N4: md_edit_adopt sends moved what a project's macros move when they are not all 0
  (edit_test: adopted at INTENSITY 10, the level sent moved; at 0, nothing sent again). N5: decision 017 says an insert
  filter moves whatever its type. N6: studio_test drives all four to -50 and +50 together (every mixer value and the
  bass's cutoff, echo feedback and warm filter in range, REC back exactly) and turns a macro during a recorded pass
  (the pass ended and undone, the macro stays and is sent moved).
- studio_test test_macros now checks: MOVEMENT on the box's phaser, the strings' ENSEMBLE and the bass's LFO FILTER in
  audio, the lead's phaser not; BRIGHTNESS never the lead's cutoff.

Rerun: run_native 24 PASS; orrery_emu all passed (macros case as above, worst block 56.4 %); storage_faults, backing,
workflows, studio, part_iv native and project_tool passed.

Re-review: accepted (work/evidence/studio-macros-review.md). Its N7 and N8 (MOVEMENT up in the scenes without the
box's phaser moves only the bass's LFO FILTER; the Eminent's ensemble is full in the factory scenes) are documented in
MANUAL.md, not measured by ear.
