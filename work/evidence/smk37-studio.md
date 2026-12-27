# M4-07 evidence: STUDIO on the SMK-37

Decision: work/decisions/015-smk37-studio.md. Manual: MANUAL.md "STUDIO on an SMK-37" (picture docs/manual/studio-smk37.png,
taken from the emulator check below on fm1-dock main).

## Files (sha256 after the review's fixes)

- `module/studio.c` 7f750f3a20bdfa3e3a1a4a0e2f981c3a5f14e60026f36bb84b05c9ea93fa1e6b
- `module/studio.h` 462fb217fb1648fb2b3422674fb3bae947770abf7073da898cefc7b323e97e0f
- `module/orrery.c` 2786559bf6c61dbcdc88ceb6e9a9576d34aedc6259441c5ad36af0c1935753f5
- `tests/native/studio_test.c` c51ebf845c643aef78a5b437aaa7378ac5af030c4c077b07c60644880aeba9bf
- `tests/integration/smk_emu.py` 0dc9aa9d34dbf26ed5fcddf276565481107db47807471e6a9710a068e7b0c624

## Native (tests/native/studio_test.c, test_smk_controls)

`python3 tests/run_native.py`: 23 suites PASS. test_smk_controls drives every SMK-37 control through st_pad, st_fader
and st_ui: pads on STEPS write steps 1 and 10 and the top row's eight lights follow steps 9..16; on MIX pads 1..5 mute
all five, 13 solos (its light amber), 6 lets every mute and solo go, 9 launches the bass's B (lights), 14 / 13 move the
track round; faders set the strings' level (two moves of one fader: one value), the box's, and pad 7 undoes the box's
move alone; < > turn SELECT; KNOB BANK opens LIVE and goes back, its lamp lit on LIVE; while the band plays the five
mutes hold over 480 blocks in the project and in audio's snapshot, and pad 6 clears them; pad 8 plays and stops; pad
16 off STEPS says "REC: ON STEPS OR SONG"; leaving sets the pads idle; an FM-1 (smk 0) is sent no SMK-37 lamp.

## Emulator (tests/integration/smk_emu.py)

The SMK-37 package with ORRERY alone (CS-1 does not fit beside it in the SMK-37's module area: "the modules end at
0x2068000, in HX at 0x2061000"), run with `--fwsc` (fm1-emu is an SMK-37 only for a package).

On fm1-dock main 2358f4f (pad lights), exported with `git archive` to a scratch folder (the fm1-harbor-c1 checkout
is another branch with local changes: untouched), built `./build.sh --board smk37 --only --modules ORRERY/module`:

    ok   studio: PATCH opened STUDIO
    ok   mutes: RMS playing 795, pads 1..5 18, pad 6 847
    ok   faders: RMS with the four faders down 5 (before 847)
    ok   studio load: 0 overruns, worst block 51.5 % (budget 70 %)
    ok   smk-steps-0 load: 0 overruns, worst block 54.8 % (budget 70 %)
    ok   smk-steps load: 0 overruns, worst block 54.8 % (budget 70 %)
    ok   steps: a pad on STEPS changed the steps on the screen
    ok   pad lights: the first top-row pad (27, 78, 86) -> (28, 29, 33) as step 9 changed
    all passed

On fm1-harbor-proc dd948cd (no HB_LED_PAD): the same, pad lights skipped (both dark), worst block 55.7 %.

Found on the way (not ORRERY's): fm1-emu loses the first knob click after the Dock's list opens and after a page
change (the scripts turn one more); pads hit 100 ms apart with 50 ms holds are not all told apart by the Dock's force
scan (the check hits them 300 ms apart); the audio runs about 0.5 s ahead of the script's clock. A muted track's held
chord returns at its next step (decision 015 (6)): PULSE's strings two bars after pad 6, so "back" is measured late.

## FM-1 unchanged

fm1-harbor-proc FM-1 image (CS-1 + ORRERY): tests/integration/orrery_emu.py all passed (worst ≈ 54 %, 0 overruns);
backing_native, workflows_native, studio_native, part_iv_native, project_tool, storage_faults all passed.

## Limits

- Not tried on an SMK-37 keyboard. fm1-emu's LCD and input timing are its model's, not a unit's.
- The bottom row of pads cannot be lit (the Dock's HB_LED_PAD is the top row only).
- The FM-1 emulator image has 724 B of flash left before the Dock's BLE-MIDI unit (decision 015, Cost).

## After review (work/evidence/smk37-studio-review.md: revise, B1 B2, N1..N8)

- B1: on STEPS in step entry or a pass the pads do nothing ("PADS WAIT FOR THE PASS"); B2: the faders wait there too
  ("FADERS WAIT FOR THE PASS"). test_smk_controls: in entry pads 1, 7, 11 and a fader change nothing and entry goes on;
  in a pass pad 7, pad 2 and a fader change nothing and the pass goes on. With the two guards removed the suite fails at
  studio_test.c:715.
- N1, N2: pad 16 is the edited track's steps (REC from a pad worked nowhere); no REC light.
- N3: on STEPS the lights are the steps with SEL held too. N4: the pattern lights are amber the one playing (running
  only), blue the one queued (snapshot queued/requested), stopped blue the project's selected one; tested (stopped:
  pad 10 blue after launching B).
- N6: a fader move is sealed when another fader moves or one has been still 0.6 s; tested (two moves of the drums'
  fader a second apart: two undos).
- N7: the static assert checks FADER BANK and LEFT too. N8: EXECUTION.md names smk_emu.py.
- N5: kept (PERFORM takes CC 70..73 and the pad notes from any controller too); MANUAL.md says the pads and faders
  are plain MIDI and that note 43 is a step or a section on STEPS and SONG.

Rerun after the fixes: run_native 23 PASS; smk_emu.py on fm1-dock main 2358f4f all passed (pad lights ok, worst
55.0 %); orrery_emu.py all passed; backing/workflows/studio/part_iv native, project_tool, storage_faults all passed.
