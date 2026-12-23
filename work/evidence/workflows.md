# M4-05 evidence: the song and recording on the panel, and the workflows

Owner: claude. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch m4-01-project-model on
origin/main 7599ac7 (M4-01, M4-02, M4-03, M4-04 accepted), uncommitted. Decision: work/decisions/012-song-record-panel.md.

| File | SHA-1 |
| --- | --- |
| core/song.h | bcddeffa8567158ca6f78802ea61f9cfa72d444d |
| core/song.c | 14473001fd7cc77dd55639226a1a77604a3fa326 |
| core/commands.h | 989e95a15706dd97bedc10c686be68e5d71e97b3 |
| core/session.h | e374aeb583b90847c37e3e6d7a9243b8a10d1dbe |
| core/session.c | e80e9bae01875e4ebbbb3e047da8d0759fc5ff57 |
| core/edit.h | 57c60675e1d06f7e9b0798c8c195dfcc728e1633 |
| core/edit.c | e3b3ba214437aa3220a553708a6b31706ae7fb7f |
| core/hot.h | bc6ce6e1c7346c2b3083569fb234b5eb3016e2b5 |
| module/studio.h | e732e0cafa4b05ae9990ef9be98a5d31bdfbf8fd |
| module/studio.c | 99a6db589a17d9f9e35b464aba9657a2e04052cf |
| module/orrery.c | 8194714bd86d9445d4566036fd837d63134fa1ed |
| module/module.cfg | f856e90ccfe6bd18ddd866af52425b5fa44c8f95 |
| tools/render_setups.c | 5a9ef1e4b455cb90856dce1917d99e8235f709e8 |
| tools/manual_shots.py | d5841f5b4cffbfd8f35fd85f3d9715c383d71cbd |
| tools/listen.py | 459e79596fa287343f542266417724005e5687bb |
| tools/prof/module.cfg | 7f2491fd3073f7d3aaac225289434de4688ad320 |
| tools/render_ambient.c | 45517de97e4daa5692e9ec752d92046ec2583007 |
| tests/native/session_test.c | 339b36d0032e5b9afd2e43d5f6487b0d0dc4f5ee |
| tests/native/edit_test.c | 7492fd318f118249624fd353017c5b00304f81ad |
| tests/native/studio_test.c | 278921765173f647e620ef12a67f1c9e0bd7fa5d |
| tests/native/record_test.c | 10b81f7e675e74f0ef9bdd390905d3606b5b265a |
| tests/native/band_test.c | af7ebc01857e3bb669a0261e5c151acf41c4ae94 |
| tests/integration/workflows_native.py | 9120f9e4f5e9aa1f29721e142813db8c5bfb6348 |
| tests/integration/orrery_emu.py | 828940058c32f202a5a92de3d56d27effe095a4a |
| tests/stress/stress18/module.cfg | 0d994fe10de292c12dc4846442770ea1dbe96bd0 |
| MANUAL.md | 7e1d7e23f04faed9582790bfbef019b6b1d65436 |
| docs/manual/studio-song.png | 477b9ce80e00b0e2d5577115e528e3f494bcd6af |
| work/decisions/012-song-record-panel.md | 744f7fe7625d2f6ba659e6649c8d205c3e601ddb |

## The scenarios, with the panel's controls only

Each is in `tests/integration/workflows_native.py` as the presses, turns and keys below, run on the module itself
(tools/render_setups.c over module/orrery.c, the BLANK setup) and checked from what plays and STUDIO's project
(`ORRERY_DUMP`, now with the project's song, sections and every pattern's steps). The controls are MANUAL.md's
(STUDIO); keys are numbered from 1 here as on the panel (key 1 is the lowest), and at STUDIO's octave key n plays
MIDI note 52 + n.

1. **A bass line, step by step (stopped).** HOME briefly (STUDIO). SEQ (the bass's steps). REC (step entry). Keys
   8, ARP, 8, ARP, 11, ARP, 13, ARP, 6, ARP, 6, ARP, 4, ARP, 3, ARP. REC (off).
   Checked: notes on steps 1, 3, .. 15 at 0, 0, +3, +5, -2, -2, -4, -5 from the first; the screen says STEP ENTRY
   on and off.
2. **Chords.** SEQ twice (the strings: BLANK's is a chord pattern). SEL four times (PATTERN). KNOB1 four left (four
   steps of a bar). REC. Keys 5+8+12 together (A minor), 1+5+8 (F), 8+12+15 (C), 3+7+10 (G), each let go. REC.
   Checked: four steps, A minor, F, C and G major.
3. **A drum pattern.** SEQ (the drums; the PATTERN row is kept). SEL three times (NOTE). Keys 1, 5, 9, 13 (the
   first sound). KNOB1 right (the second sound): keys 5, 13. KNOB1 right (the third): keys 1, 3, .. 15.
   Checked: steps 1 and 9 the first and third sounds, 5 and 13 all three, the even eighths the third.
4. **A pattern copied and changed.** SEQ twice (the box, the bass). SEL four times (EDIT; the bass has no CHORD
   row). REC (COPY). PRESETS right (B). KNOB1 right (PASTE). REC. SEL five times (PATTERN). KNOB3 five right.
   Checked: B has A's steps, transposed +5; the screen says COPIED and PASTED.
5. **A lead recorded while the band plays, the pass undone and redone.** After 1..4: SEQ (the lead). SEL twice
   (RECORD). KNOB2 right (a bar's count-in). PLAY. A quarter of a bar later REC (armed: the count-in starts at the
   next bar line). On the pass's beats keys 8, 10, 12, 13, each held three quarters of a sixteenth. After the pass
   (PASS WRITTEN): SEL five times (EDIT), KNOB1 five right (UNDO), REC; REC again.
   Checked: the lead's steps 1, 5, 9, 13 are C, D, E and F (MIDI 60, 62, 64, 65) with gates 74..75 %; the count-in
   and the pass's end were shown; UNDO takes the whole pass, and again puts it back; the band played on.
6. **Performing.** After 1..4: PLAY. FX held: KNOB1 twelve left, KNOB2 six right, FX let go. FX (MIX, the bass):
   KNOB3 right. SEQ. SEL held: keys 1, 8, 12; let go. Two bars later SEL held: keys 1, 8.
   Checked: the master filter's cutoff down and resonance up, the page not changed by FX; the bass's echo send up;
   the bass muted and the strings soloed; the bass's B from the next bar line; the mute and the solo off again; LIVE
   not opened by SEL held for keys.
7. **A song.** After 1..4: ARP (SONG). REC (the first section: A A A A, 4 bars). ALGORITHM two left (2 bars). REC
   (a copy after it). KNOB1 right (the bass's B). REC (a copy). KNOB3 five right (the strings REST). ALGORITHM left
   (1 bar). SEL (MUTES). ALGORITHM left (the song ends). SELECT two left (the first section). PLAY. After the song:
   PLAY, and half a bar later key 3.
   Checked: sections [A A A A] 2 bars, [B A A A] 2, [B A - A] 1, not looping; the song from the first section (the
   bass's A), the second at its bar line (B), the third the last; at its end the band stops; a key while it plays:
   that section from the next bar line; the header shows the section, its bar and the next.

`python3 tests/integration/workflows_native.py`: 27 checks, all ok.

## Other results

- `python3 tests/run_native.py`: PASS, 22 native suites (ASan/UBSan). New cases: session_test
  `song_plays_and_retables` (the table staged with the bank, refused with none, a section's notes at its bar line,
  the end stops the transport, a table staged while it plays heard from the next section, a launch, OFF, a table
  without sections switches it off); edit_test `test_song_sections` (insert, set, delete, loop, undo and redo, the
  capacity of 32, the song sent with the bank and playing through the session); studio_test `test_song` (the SONG
  page's rows, keys and lights, PLAY and ARP held with PLAY, the end, leaving switches the song off) and
  `test_pass` (the RECORD row, a count-in, one pass written on the step nearest to the key, undone).
- `python3 tests/integration/studio_native.py` (14), `backing_native.py` (79), `part_iv_native.py` (31): all ok.
- Device build (fm1-harbor-proc, `--only --modules cs1,.../module`): passes; ORRERY code 251,268 B, bss 264,200 B,
  ram_text 16,340 B, crc 415ce3ed; slot 275,600 B (it was 278,432 before M4-05: decision 012, item 8).
- `python3 tests/integration/orrery_emu.py`: all passed. PERFORM worst block 55.4 %, STUDIO 52.0 %, and a new song
  run (STUDIO, ARP, two sections, PLAY to stop and PLAY: the song) worst 53.9 %, 0 overruns, the song RMS 1277
  against 213 for the same run stopped instead.
- `python3 tests/stress/run_stress.py 18` (the drum cap at 240 BPM, with the song code in the session): the run's
  worst block 60.7 % (start included, as before: 60.2 .. 60.6), the last 29.2 %, 0 overruns, band RMS 2116 as before.
- docs/manual/studio-song.png: the SONG page from fm1-emu, the song playing (section 1 bar 2/2, next 2).

## Limits

- No count-in click (shown, not heard).
- A pass across a section change of a playing song is not handled (decision 012).
- The scenarios run natively on the module; on fm1-emu only the song run and STUDIO's edits are (fm1-live's
  encoder loses a detent at times, so long scripted sequences are native).
- Nothing is saved: M5.

## After the review (work/evidence/workflows-review.md)

- **B1** (arming relaunched the pattern playing): `rec_arm` takes the pattern as launched only when the snapshot
  says a launch is queued (`queued[t]`), not from `requested[t]`, which is stale after a stopped launch or a song's
  change. studio_test `test_pass_review`: a pass armed on the bass's B in a song's first section; the second
  section plays its A.
- **B2** (a pass left armed after a song ended): STUDIO ends a pass whenever the snapshot is not running ("STOPPED:
  THE PASS WRITTEN"). The same test: the song ends, the recorder is off.
- **S1** (retable by index): `md_song_retable` finds the section playing, the one launched and the one asked for in
  the new table (the same place, one before after a delete, one after after an insert, comparing the section; an
  edited section keeps its place). session_test `song_retable_follows`: A deleted while B plays: B is section 0 and
  C plays next; one put in before it: B is section 2.
- **S2** (ARP's release after another control): any event but ARP's own and a key's release while ARP is held marks
  it used. The same studio test: ARP held with a key on STEPS toggles the step and stays on STEPS.
- **N1**: the session acknowledges a bank after the block's retable (`song_ack`), not before it.
- **N2, N3**: SEL held during a pass does not open LIVE; a launch on the track recorded and PRESETS end the pass
  first. MANUAL.md says what ends a pass.
- **N4**: a status from `stage_song` counts as a refusal in the editor (last_error).
- **N5**: MANUAL.md says the row is kept across SEQ and the first section's default.

After the fixes: 22 native suites PASS; workflows_native 27, studio_native 14, backing_native 79, part_iv_native 31,
all ok; device build crc c717c1a0, ORRERY slot 276,192 B; orrery_emu all passed (PERFORM 56.0 %, STUDIO 54.0 %,
song 55.5 %, 0 overruns).

| File | SHA-1 (after the review) |
| --- | --- |
| core/song.c | 874f84137977d74dbd164359deec4a296f8b8895 |
| core/session.h | 6a93a1f39c6935bc50e807f42e074fd54b9e9d07 |
| core/session.c | d5941dbb9830be63bafcbe40c17d91c9bc9cbb4e |
| core/edit.c | ff182dc19b226e688d216ee93523278cd7b184b5 |
| module/studio.c | dbf0ed60e448e0a3b27a33e432771e799f259be7 |
| tests/native/session_test.c | d6eee26bb54eaaf6d401d7eafa429b7e9ed8b0f8 |
| tests/native/studio_test.c | b054c28f4b006fab113f31823c5e1aa0158a8b49 |
| MANUAL.md | 96ba562b479d3337e020f698614e0459dfd3e1df |

## After the re-review

- **R1, R2** (a section found by its contents): sections are found by a tag (decision 012, item 9).
  session_test `song_retable_tags`: two copies, the one playing edited: it stays current and the other follows;
  the second of two edited while it plays: no extra pass; the sections reordered: found by tag; the first of three
  copies deleted while the second plays: it stays current and the third follows; the one playing deleted: the
  next left plays next; tags not distinct: refused. `song_retable_follows` (S1) now stages the editor's tags.
  The reviewer's `song_copy_edit.py`, after rebuilding the native module: edit-playing plays both sections to bar
  4 as the plain run does; delete-first-of-copies plays to bar 6 (three sections).
- **The last step written was shared by all tracks** (noted as outside M4-05): now one a track
  (`st_t.last[MD_TRACKS]`). studio_test `test_pass_review`: a drum step, then a step key on the bass: a pitch, not
  the drum's mask.
- `core/edit.c` `payload()`: the effect pool's pointer was formed past the array before the subtraction (undefined;
  UBSan saw it once the project gained a field after the pool): now `fx_payload + (at - pool)`.

After: 23 native suites PASS (with M5-01's codec_test); workflows_native 27, studio_native 14, backing_native 79,
part_iv_native 31 ok; device build crc 5bf601d5, ORRERY slot 276,592 B; orrery_emu all passed (PERFORM 56.1 %,
STUDIO 50.4 %, song 51.1 %, 0 overruns).

| File | SHA-1 (after the re-review) |
| --- | --- |
| core/song.h | 949ecf0fcc92872bcea92529a78619ac29e9126b |
| core/song.c | 45d2af9c3f5424836f2853f21f1745323f553c81 |
| core/session.h | 5d55d645b14e9aa73e175b01e2e66761f0bfbc38 |
| core/session.c | d7817350e78e84dc05fbe31c777959ae88e8002b |
| core/edit.h | 0d8bdb3bd816852db05d3f9647c1ff4b17a99d1d |
| core/edit.c | 642d5af4fec18f4f46f6c3a7960173c7ee8da76d |
| core/project.h | 534b52378d6758e8ca42a71ab2717e2569ccc7f2 |
| module/studio.h | 9ec5ee2bb7dcbac328b87835c2cfd28e2d1d593a |
| module/studio.c | db44ba337b0b4c0c414458fba1a625c905e6679e |
| tests/native/session_test.c | bba16c20bc60ab56d6dc66d66ab20423de97d644 |
| tests/native/studio_test.c | 30854c20e17f1b434646709a8015cbe5ecd5e520 |
| work/decisions/012-song-record-panel.md | a8e54f5386a41fa4a6b6a33f71b6385038434235 |

## After the second re-review (reported to me; not yet recorded in the review file or the tracker)

- **B3** (a launch after the section playing was cut or deleted: its end taken from the edited table, a line in
  the past, the song advanced at once and stopped): the section's end is kept from its start (decision 012, item
  10). session_test `song_cut_then_launch` (cut to a bar at bar 2.25, launch at 2.5: nothing changes before bar 3,
  the launched section plays from bar 3; the same with the section playing deleted) fails on the old `take()` and
  passes now. The reviewer's `song_cut_launch.py` after rebuilding: the cut alone plays to bar 5; cut and launch
  plays section 2 from bar 3 to 4, then ends.
- **N6:** the header's bars are the section's as it started (4 after the cut, not "3/1").
- **N7:** `md_edit_init` numbers tags 0.. when a project's are not distinct.

After: 23 native suites PASS; workflows_native 27, studio_native 14, backing_native 79, part_iv_native 31 ok; device
build crc 6d9eebd8, ORRERY slot 276,608 B; orrery_emu all passed (PERFORM, STUDIO and the song 55.6 % worst, 0
overruns).

| File | SHA-1 (after the second re-review) |
| --- | --- |
| core/song.h | 8728093916c2085b222ecfde4f7b9cf2ea4ea20d |
| core/song.c | e5ab5e532632c41252745e97eaaeaf1def9c17a4 |
| core/session.c | 41ed9d18d87b75a8a60efc05a79c623363ce252e |
| core/edit.c | 0df91ecf79420a067b1449737dc69b228588d649 |
| tests/native/session_test.c | cce6469f35bad831615161b9ad428991de396adf |
| work/decisions/012-song-record-panel.md | 078ca7d398c5dd12a5492062010aedf2f0e414ce |
