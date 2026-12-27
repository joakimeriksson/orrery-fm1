# M4-06 evidence: the sound library and the sound page

Decision: work/decisions/016-sound-library.md. Branch `studio-sounds`, from `smk-studio` (PR #23).

## Nothing that was there sounds different

The module rendered natively (tools/render_setups.c) before (03b92f1) and after, WAVs compared by hash: the 16 scenes
(8 s), the lead's sounds 0..100 (a held key) and the bass's ten in scenes 0, 1, 3, 6: all identical. The twenty bass
sounds are twenty different renders in each. (Scene 0 needs 8 s: its first bass note outlasts a 4 s render.)

## The nine

Held C5 against SOFT LEAD, engine alone (sounds_test.c): -2.5 .. +1.1 dB. Through PERFORM (C4, C5, C6): 67.1 .. 69.8 dB
where SOFT LEAD is 67.1 .. 69.1. RESO WHISTLE sounds an octave up; the others at the key. Tuned by these numbers:
**nobody has listened to them.**

CPU: fm1-emu, PULSE playing, the nine leads held in turn: worst block 56.2 %, 0 overruns (the band's own run: 56.1 %).

## Checks

- Native: 24 suites, address and undefined sanitizers. New `sounds_test.c` (library, rows, edits under a held note, sounds
  changed under a held note) and `studio_test.c: test_sound_library` (each preset by name, every row's knob, REC both ways,
  undo, what audio holds, save and load byte for byte, copy, refusals).
- `backing_native` 79, `workflows_native` 27, `studio_native` 14, `part_iv_native` 31 ok (its text is now 100/109).
- `orrery_emu.py` all passed: worst 56.1 %, STUDIO 54.5 %, 0 overruns. `smk_emu.py` all passed: worst 55.2 %, 0 overruns; its
  pad-light check was skipped (this Dock checkout has no HB_LED_PAD).
- FM-1 image: code 253,580 B, bss 264,528 B, ram_text 16,340 B, slot 278,172 B, crc 21537887; about 4.4 KiB to HX.

## Limits

- **A knob's step can tick.** (One step; a fast turn sends several at once and jumps by as many. Not measured.) The engine takes LEVEL and AMP SUSTAIN up at once: one step is a jump of up to 2.4 % of the
  note's peak (LEVEL) and 5.5 % (AMP SUSTAIN, SEQ BASS at 15); every other parameter is under 1.4 %. It was so before
  M4-06. The fix is the engine's: stage 3 of `env_run` gliding to `sus` instead of taking it, in fm1-harbor, then
  take.py. sounds_test.c holds the sizes. Waves, octaves and sync change the sound at once and are not in the figure.
- Not on a device. (LEVEL and AMP SUSTAIN: see the last section.)

## After the review (reviewer-claude-m406: revise)

1. REC lost the found sound after a comparison and another edit, or an undo: the found sound is now never written by REC,
   the player's is kept beside it, and what the track has decides which comes. 2. Each track keeps its own; another
   instrument, once edited, starts from its own sound (MANUAL.md says so). 3. SEL + REC copies on LIVE only when that hold of SEL
   opened LIVE from a sound's page. 4. A record's lead_patch stops at 18. 5. The nine and SOFT LEAD play the bass at half
   way between their own level and full: GLASSY SINE was 3 dB over the book's loudest. 6. The notes above corrected.
   `studio_test.c: test_sound_found` has the reviewer's sequences.

Rebuilt with these fixes: code 253,660 B, bss 264,992 B, slot 278,252 B, crc 79bba6ee (the figures above are the build
before). `orrery_emu.py` all passed: worst 56.0 %; the nine leads over PULSE 56.5 %; `smk_emu.py` all passed: worst 55.8 %
(pad lights skipped again); 0 overruns. 24 native suites and the four native integration scripts pass.

Re-review (reviewer-claude-m406): the revision accepted, findings 1 to 5 fixed, 320 old bass renders (ten sounds, 16 scenes, solo
and mix) identical. The task stays in review: "edits never click" needs the engine's fix or the owner's waiver.
Known limit (read, not reproduced): load a project, REC, undo the load, REC: the found sound can be the loaded project's.

## The tick fixed (the owner allowed the engine change, 2026-12-24)

`arp_engine.c` in fm1-harbor-proc (branch `orrery-engines`, not committed), taken here with `take.py`: the held sustain
(both envelopes) and the volume go to a new value over about 3 ms (1/128 of the way a sample) and end exactly on it.

A first version glided LEVEL in units so coarse that a step snapped after a few dozen samples; its check looked at the
edit's first sample only. The reviewer found both. Now the checks follow the whole glide, sample to sample:

- `tests/arp_check.py` there (`edit`), a smooth wave, share of the note's peak: LEVEL 60 to 61 was 1.6 %, now 0.07 %;
  5 to 6 was 16 %, now 0.4 %; the whole turn at once was 100 %, now 1.4 %. AMP SUSTAIN the same within 0.1 %.
- `sounds_test.c`, all twenty sounds: the gain's largest step 0.29 % (limit 1 %); the old engine 10 %, the first
  version 2.1 %: both fail it.
- 136 renders (scenes, leads 0..100) and the ten old basses in scenes 0 and 1: identical. 24 native suites, four native
  integration scripts pass.
- crc 53810efb, slot 278,288 B, ram_text 16,376 of 16,384 B (8 left). `orrery_emu.py` passed, worst 56.5 %; the nine
  leads 56.2 %; `smk_emu.py` passed, worst 56.2 % (pad lights skipped); 0 overruns.
- The other controls, one step: at most 1.3 % (CUTOFF in LASER SYNC); switches of WAVE 5.7 %, LFO WAVE 1.1 %. Many
  steps landing in one block are not glided for the filter's controls; a fast hand's turn was not measured.
- A note struck over a sounding tail with LEVEL raised at the same moment comes up over the same 3 ms: a softer attack.

Reviewed (reviewer-claude-m406): accepted, after two rounds. "Edits never click" is met for single steps of continuous controls;
before M4-06 closes the owner is to accept that WAVE switches (5.7 %) and fast filter turns are outside it. Not checked by
the reviewer: firmware, CPU, emulator, device, LEVEL locks in STUDIO.

2026-12-25: the owner accepted that WAVE switches and fast filter turns are outside "edits never click".

The engines' `tanh` now divides in 32 bits here too (PR #21 on main, from the ESP32-S3 port; cherry-picked from fm1-dock's
main to `orrery-engines` and taken, after the review). Same samples: 136 renders and the old basses identical, all suites
pass. No gain on the FM-1: its CPU has 64 / 32 division and 32 x 32 = 64 multiplication as single instructions (the
disassembly), and the worst block is as before (56.6 %, was 56.5 %; device cycles not measured). Final build: crc
a34e104b, slot 278,296 B, ram_text 16,384 of 16,384 B: full. SMK-37 worst 54.0 %, 0 overruns.

Per part, the timing build on one core in fm1-emu (tools/prof, instructions; average / worst block, thousandths of the
log's unit), a lead key held: OPEN WATER is the dearest scene, 689 / 933, and its Mini Pops the largest peak anywhere,
122 / 304 (Rumba and Bossa). The other scenes 505 to 621 / 567 to 677, BLANK 340. Each ARP costs 63 to 72 whether it sounds or
not. Reverb 47, echo 14.
