# ARGO: handoff

A Vangelis-style band module led by a CS-80, sibling of ORRERY (branch `argo-spike`, from 7599ac7). Nothing committed yet.

The first spike came as a patch that was lost; stage 1 was built again on 2026-12-23, so figures quoted from the spike
(23 / 31 / 40 % for 4 / 6 / 8 voices) are of other code.

## Done

1. The voice (`instruments/cs80.c`), 69 sounds, `argo/` with the ENSEMBLE pad and the hall, `argo/prof`.
2. Expression: poly after-touch (panel keys that sense, MIDI An), channel pressure (Dn, mod wheel), CS-1's automatic
   after-touch for notes no hand has pressed, the ribbon on SELECT, glide.
   - core: `MD_CAP_POLY_PRESSURE`; a token on `MD_EVENT_PRESSURE` is accepted only by an instrument with it, and the
     router sends it to the voice that sounds the note's pitch. Every other instrument is answered as before.
   - "a hand is on it" is the first pressure with the note's token, 0 too: argo.c sends that 0 for a sensing key.

   - BLADE LEAD (`instruments/cs80_own.h`, sound 69, what ARGO starts with): Joakim asked for the Blade Runner lead whose
     filter opens with after-touch, played from a Hydrasynth. Pressure moves both of CS-1's filters and a 2.4 kHz
     roll-off caps them: BODY (0 = CS-1) holds the high-pass, `air` lifts the roll-off. `reach` opens it
     further than CS-1's three octaves. Its open sound is measured from the Blade Runner main theme (Joakim's own copy,
     1:27 to 2:10: harmonics at 2.8 / 5.6 / 8 / 11 kHz are -6 / -10 / -13 / -20 dB against 1 kHz; a lean opens in
     0.3 s, stays 1.1 to 1.4 s, closes in 1.3 s with its hall). No note of it is in the repository, and none goes in.
     Rest to a full lean above 3 kHz: +44 dB at A3, +31 at A4. The pad starts at 0: its strings hid the opening.
   - CS BRASS 2, CS BRASS 3, CS STRING 1 (70 to 72): fitted by `tools/cs80_match.py` to a real CS-80, mogigrumbles' packs
     on Freesound (CC BY-NC: measured, never shipped; in Joakim's Downloads; robots.txt keeps Claude's crawler out, so
     Joakim downloads). ../specscope judges. BASS (29628) is still 5 to 6 dB off and is not a sound yet. The packs are
     velocity 127 without pressure: how far touch opens a real one is not known from them.
   - The GX-80 plugin on this Mac renders offline with pedalboard: a second opinion on touch.

3 (begun, 2026-12-23). The background (no core/session.c, bass line or sequence yet): keys under SPLIT (C4) are a chord
   that stays until the next one; both OCT end it. Strings (BACK page: ENSEMBLE's machines and choirs, or a second CS-80:
   CS STRING 1 and others), a drone on the chord's lowest note (a third CS-80), weather (SKY: electronic_fx), and
   `argo/city.h` (CITY: rumble, slides, kettledrum with cymbal on the drone's note; ARP strikes it, REC starts a slide),
   an echo for the lead, a cathedral. The background renders on the second core.
   - Joakim: only the CS-80 as synth, so no Scintilla/Synthex, ARP or HARMONIC here; then: the Jarre string machines may
     do as strings. Music-related effects are wanted, spaceships are not.
   - Moods for stage 4, music always our own: slow minor pads, rain and a lonely lead; a muted pulse with echoing snare
     and brass swells; an echoing bass sequence with a snare march; a fast bubbling sequence; soft arpeggios over warm
     strings. Sounds Joakim listed: choir (VP-330), bells and electric piano (GS-1, Rhodes), timpani and cymbals.

   Backings (2026-12-23): `argo/scenes.h`, nine and an EMPTY one, all our own (TEARS: Joakim asked for
   the farewell-in-the-rain mood; made from the mood, not measured from a record): NIGHT RAIN, VICTORY, LONG MARCH, STAR FIELD,
   CONQUEST, QUIET SEA, TEARS, LAST FLIGHT, LONG NIGHT. ALGORITHM picks one (it loads every page's values, the lead and the bass sound). FAT layers the
   string machine and the CS-80's strings. While a chord is held a scene plays two bars of sixteenths: a bass or sequence made
   of the chord's notes (`play_scene`), kettledrum, snare, cymbal (`argo/city.h`). BEAT page on ARP: TEMPO DRUM SNARE SPLIT;
   REC strikes the kettledrum. The strings (4 CS-80 voices + the machine) and the bass are the second core's; lead, weather, drums
   and room the first's.
   Pieces to order: ACE Music V1 Flash on the Spark (`acemusic run "..." --abc`) writes a song and its score;
   `tools/argo_play_abc.py` turns such a score into fm1-emu keys, so ARGO plays it. Heard against it, ARGO lacks fills
   (falling tom rolls), breaks and rises between sections: its scenes went on the same from bar to bar (hence the parts, below).
   Parts (SEQ steps through them, on the bar): QUIET, BUILD, FULL, with a bar of toms (`fill_step`, `city_tom`; a
   scene without the beat `K`: a kettledrum roll and the big hit) into FULL;
   `part_move` moves the strings', the line's and the bass's gains and filters. A scene with `held` has a bass that holds root
   and octave (from Joakim: a buzzing bass and a flat mix were wrong, dynamics wanted) and its line plays only beside it.
   The bass does not go to the hall and gives way under the big beat. The automatic after-touch: LFO again on TOUCH.
   The big hit (`city_hit`, REC, and by itself in NIGHT RAIN after a swell of the rumble) is measured from the main theme at
   1:10 (the one clear drum hit in Joakim's file): two strokes 0.53 s apart, rough boom near 110 Hz, crash 5 to 12 kHz about
   4 dB under the boom, sinking 20 dB a second, 3 to 5 kHz slower. The scenes' drums use the same drum and crash.
   The five ORRERY scenes (NEON, DAWN, TEMPLE, ICE, WIDE SKY) and core/session.c are not in ARGO yet.

## Measured (fm1-emu at 240 MHz, percent of a block, one core)

(Before BLADE LEAD.) BLADE BRASS, 4 / 6 / 8 voices: 20 / 29 / 37. Pad 11 (4 notes), 15 (6, its most). Hall 4.5. All with 8 voices 58.
Heaviest of the 69 sounds on 8 voices: 41.5 mean, 44.3 the worst block. RAM 40.5 KiB, RAM code 3.7 KiB of 16.

Estimated, not measured: a device at 1.5 times that. All of it at once with 8 voices would then be about 86 % of one
core, before a bass or drums: hence six voices with the band and the split over two cores (stage 3).

## Not tested

A real FM-1 or SMK-37: load, how the pressure feels, listening. fm1-emu's pressure is a model of the key's pill.

## Next

3. The band on core/session.c: bass, drums, echo, balance, two cores; measure again. A key's pressure comes 100 times a
   second: keep it out of the session's 128-command ring (argo.c's byte a note and a bit is the pattern).
4. Scenes. 5. The demo. 6. A device, when Joakim says so.

## 2026-12-24: the SMK-37 patches and main merged

- Merged argo-ribbon's three patches (A0-01, A0-04, A0-05): `argo/smk_ribbon.h` (pads and wheel slide the lead),
  `argo/night_fall.h` (scene 11, its own chord loop; the chords here are original, in E minor), `argo/pad_kit.h` (drums
  on the lower pads, KNOB BANK switches). The routing mask is sixteen bits.
- Checks: `tests/integration/argo_native.py` (ARGO natively under the sanitizers), `argo_emu.py --dock DIR`,
  `argo_smk.py DOCK OUT` after a `--board smk37` build, `tests/native/{cs80,smk_ribbon}_test.c`.
- Merged origin/main with STUDIO; ARGO does not use STUDIO's project, recorder or song.
- `orrery_emu.py` reads the slot table at 0x30000; fm1-dock 999d5fa has it at 0x14000: run with that until it is fixed.

## 2026-12-24: every scene keeps its changes (branch argo-scene-memory)

- `argo/memory.h`: a scene as the player has it is a `take_t` (the pages' values, the lead's sound and the values moved from
  what the sound sets). Choosing another scene keeps it in RAM; the one that plays goes to the settings record by itself after
  two seconds; SAVE writes all to ARGO's bank 1 (382 B). `ARGO *`: something is not saved. SEL held + SAVE: this scene as saved,
  again: as it was made. TOUCH, VOICES and the automatic after-touch are the player's, in no scene.
- New values go at the end of `take_t`: an older bank then loads, the new ones as the scene was made. The record's magic
  is new (0xA605): the older record is not read.
- LEVEL and OPEN used to stay from the scene before (NIGHT FALL's 98 did); they are each scene's own now.
- Checked: `argo_native.py` (memory_test: restart, failed save, shorter and damaged bank), fm1-emu with `--flash` over a restart.
- Next: a STEPS page for the bass, drums and snare, with undo.

## 2026-12-24: STEPS, CHORDS, scenes that play by themselves, HER SONG (branch argo-scene-memory)

- `argo/loop.h`: PLAY goes round a scene's chords (`ch` in scenes.h, ours) on play_scene()'s sixteenths; HOLD is SEL + PLAY now.
  `argo/edit.h`: STEPS and CHORDS pages (ARP), eight undos (SEL + REC), clear (SEL + ARP). `argo/MANUAL.md` has the panel.
- `take_t` ends with `pat_t p`, the scene's lines and chords: 170 B a scene, the bank 2048 B, the record 176 B (magic 0xA606).
  A bank from before (34 B a scene) loads. The audio plays `live`, a copy.
- Scene 11 HER SONG and the sound HER VOICE (73): Rachel's Song's mood (a wordless voice, a glassy ripple). NIGHT FALL is two
  clicks back from NIGHT RAIN now. TEARS and LAST FLIGHT are the rain farewell and the end credits.
- Joakim asked for "the same backing as in the movie": the sounds, instruments and shape are ours to match; the film's chords and
  tunes stay out of this public repo. A player can write any chords in on CHORDS, on their own unit.
- Checked: argo_native.py (edit_test: every scene's loop, editing, undo, restart, 6000 random turns with the screen), all
  scenes played by hand identical to a0173c2 with the same clock. NIGHT FALL is not editable.
- LEAD CH (EDIT twice, SETUP): a MIDI channel whose every note is the lead's (`AT_LEAD` places, so the same note can be a chord's
  too); the player's, not a scene's (`kept.lead_ch`, in the bits beside `automatic`: the record's size and magic are as they
  were). Not channel 1 on an SMK-37: its outer keys come on it. Checked: `channel_test` in argo_native.c, once in fm1-emu.
- 2026-12-24, "why is the lead not opening with AT": the automatic curve opened every MIDI note within 2 dB of a full lean, and
  channel pressure or MPE never stopped it, so a lean was not heard. Now a channel that has sent any pressure (`feels`) gets no
  curve; the first note after power-on still has it until its first pressure. The sounds differ much too: BLADE LEAD gains some
  25 dB above 3 kHz, CS-1's BLADE BRASS 1 to 6: CS-1 has a fixed roll-off at 2.4 kHz that only our own sounds lift (`air`), so OPEN adds nothing to it.

## The lean opens further (2026-12-25)
- BLADE LEAD rests about ten semitones darker and quieter (`reach` 14; a sound with reach goes below CS-1's -6 dB); the full lean is as
  it was fitted. The second voice comes with pressure: two equal ones beat, and a dark note went away at each beat.
- OPEN (TOUCH_BRILL) now closes the low-pass at rest (up to 48 semitones) and opens it (up to 12), and lifts the tone roll-off. At 0
  every CS-1 sound is still CS-1's sample for sample. `lead_open()` in argo.c: what each lead starts with.
- Emulator, above 1.5 kHz, rest to lean: BLADE LEAD 11/9/15 dB before, 25/18/32 now (A4, D5, E4); VICTORY 4/3/5, now 18/10/21.
- argo_emu.py's "beside" compares with `rest`: `top_off` caught the two voices at another moment of their beat.
- SMOOTH (parameter 13, not saved; ARGO turns it on for the lead and the drone): two lags of four blocks on the hands' pressure, one on
  BRILL and RESO. Off, every CS-1 sound is still exact. The cutoff's distance from a smooth line: 0.30 -> 0.04 semitones (a message
  each 10 ms, a lean of 0.4 s), 35 ms later. The FM-1's own keys report 100 times a second.

## The night behind the lead (2026-12-25)
- argo/night.h: ARGO's own rain, thunder and glass; ORRERY's effects box only plays the wind now. Glass and its cascades go with SLIDES.
- NIGHT RAIN's bands were fitted to the theme's own background (1:14 to 2:30): the deep bed +10 dB, strings darker (`dark` in scenes.h),
  nothing over 6 kHz but the cymbal. RUMBLE is twice as loud for the same number. TEARS, LONG NIGHT, NIGHT FALL, HER SONG follow by ear of
  the numbers only: we have no record of those.
- NIGHT CITY (scene 12, `start` 2): the titles' order of things with our own chords: deep tones (night_breath, on the second core), strings, a bar's
  surge, the hit, all of it. night.h's moves (peel, rise, swoop, cascade) are the shapes measured at 2:10, 2:58, 3:18 and 3:02.
- The great drum (city_vast_t): two more players late and detuned left and right, a skin an octave under, two room taps (61, 83 ms) with feedback;
  strings and bass duck up to 6 dB; city_round() on the drums' sum. The big hit's note is kept in 87..127 Hz (the record's is about 110).
- LAST FLIGHT (`drive`): eighths on the root as the bass, dark (line_open 860), kettledrums tuned above it (kettle_hz), a roll and a cymbal each
  round. Balanced so that bass and drums measure alike (-15.4 / -15.3 dB). No recording of End Titles measured yet.

2026-12-25, VICTORY's first round: STAGE PIANO is sound 74 (ours, two layers, no pressure); `layer` names the CS-80
sound FAT brings under the string machine (VICTORY: CS BRASS 2, one channel a note: SOFT BRASS, two, took the worst block to
62 %); `drive` 2 has the line in QUIET too. The snare was -46 dB alone, now about -31. No recording of Titles was at hand.

2026-12-25, LAST FLIGHT's backing after a listener's microphone recording of the credits (98 s, mono, nothing usable under 60 Hz; not
in the repository, none of its notes used). Measured there: 113.1 BPM; a bass in sixteenths, 86 to 226 Hz, that climbs; a tick on
every sixteenth, hardest on two and four; a one-bar roll each fourth bar, +5.6 dB at 250 to 800 Hz; long falls after some of the rolls.
Ours: `drive` 1 has all four (tick_step, roll_step, city_tic_add's tick and roar); the roll is +1.4 dB there, the ticks softer.

2026-12-25, a round through all scenes: VICTORY is now called CHARIOTS (same number). LONG MARCH, STAR FIELD, CONQUEST, QUIET SEA and TEARS
begin QUIET and grow (5 to 12 dB); `drive` 3 with `bright` and `loud` is a figure that opens. Levels were set on each part alone:
drums down, LONG MARCH's snare up from -38 to -26 dB, LONG NIGHT's bass under its strings. LONG MARCH leads with UNKNOWN MAN.
PHASE STRINGS as STAR FIELD's layer took the worst block to 62 %: not used. NIGHT RAIN, NIGHT CITY, NIGHT FALL as they were.

2026-12-25: first time on a real FM-1 (fm1-dock 98f7856, module crc 39a8bda3): runs, two cores, 0 overruns, worst 32 % with no busy scene played yet.

## The mixer, PLAY-ALONG and songs (A0-09, 2026-12-27)

Branch `claude/argo-integrated-playalong`, from 4727cbd. Panel: argo/MANUAL.md. STAGE (PR #27) is not in it and still stands alone.

- **UPLOAD** (4727cbd): a piece, "ARG1", 178 bytes (argo/upload.h, tools/argo_piece.py). First received on a real SMK-37 on 2026-12-27.
- **The fault that was there:** LAST FLIGHT has two basses and BASS moved neither right. BASS 0: line 0, held 0. 25: line 31594917, held
  75744. 100: line 32076233, held 819639 (power): the line was on or off. Now SEQ and HELD each go 0, 1/16, 1.
- **argo/mixer.h**: `take_t.mix`, six levels more; fades a block long, untouched at full, so that a scene is bit for bit what it was: 84 checksums
  over 14 scenes, 75 s each, none differs. The master is before both effects, so tails ring out and the lead goes past it.
- **argo/song.h** (audio, the file's description and check), **song_ui.h** (panel), **deck.h** (16 ringing partials, a sweep, a reed). Two slots: a file comes
  into the one that does not play, is checked whole, and the audio changes over between blocks. The clock is in samples, the rest of
  a sixteenth carried: two hours of a repeat at 57, 113 and 177 BPM end on the sample they should.
- **Kept**: the song is behind the scenes in ARGO's bank: 2660 + up to 5400 of 8176 bytes. All nine of the SMK-37's banks are taken, so it could not
  have one of its own. Banks and records from before load with the balance they had. An older ARGO refuses the new bank.
- **A long private arrangement** (not in the repository; 717 sixteenths, 656 bass notes, 492 partials) is 4676 bytes: it fits, all events counted. Against its
  Mac version, by eight bands and four sections, 2.3 dB apart on average; the bass is 5 to 8 dB heavier under 120 Hz in its first section, the
  strings 3 to 4 dB darker over 2 kHz. Bells are single partials without the Mac's room; sweeps are drawn at one point each 46 ms or so.

| Measured in fm1-emu, worst block | |
| --- | --- |
| HARBOUR, whole, three-note lead with after-touch (FM-1, 240 MHz) | 56.1 %, second core 47.8 % |
| the private one, its lead section round and round, the same lead (SMK-37, 360 MHz; timing build) | 37.4 %, second core 18.0 % |
| overruns, all runs | 0 |

Code 113796 B, module RAM 140988 B of 272 KiB, RAM code 13052 of 16324 B, the file 129984 B: 17.2 KB more than the ARGO before it, so look for room in
the unit's flash before deleting the old one. By what ORRERY and ARGO took on hardware (1.3 to 1.5 times the 240 MHz figure), expect 73 to 84 %: an
estimate. **Not on hardware yet**: none of the mixer, SONG or its transfer over USB.

A review of the first version (ce19f80) found seven faults, each with a test now (argo_song.h's song_odd_test, argo_songs.py): the count was
off the beat in a song or section that does not start on one, and bar numbers were not the music's; SEL + SAVE on a song not saved gave
other levels, and emptied a piece not saved; a section that starts inside a held note of the line had no bass; STEPS and CHORDS stayed open in SONG;
argo_piece.py dropped unknown names and cut texts; a song of 178 bytes was taken for a piece; a repeat looked back through the whole song
in one block (what sounds at each section's start is now found once, when the song arrives).

Checks: tests/integration/argo_native.py (argo_mix.h, argo_song.h; ASan and UBSan), argo_emu.py, argo_smk.py, argo_play_along.py, argo_song_emu.py (a transfer over MIDI, damaged
ones, SAVE, a power cycle; FM-1 image, for the SMK-37 has no MIDI jack).

## PATCH and the wave bass (2026-12-27, branch claude/argo-patch-editor)

- **argo/patch.h**: the table of fields (the panel, a song's names and the checks all come from it) and a sound's compact form: its base and what differs from it.
  **patch_send.h**: a part's sound to its instrument: staged whole by the main loop, taken by `stage_take` between two blocks. **patch_ui.h**: the page, after
  STUDIO's: rows on SELECT, compare on REC, undo. `md_cs80_sound_set` is the engine's one addition; sounds not edited are bit for bit as before.
- **Kept** behind the song in the bank ("ACP1"), scene by scene; four parts with one edit each are 34 bytes. A song's own sounds stay in the song. If all does not fit in
  8176 bytes, SAVE says so and writes nothing.
- **instruments/wave_bass.c**: STAGE's bass (PR #27, d76c363). There its tables were placeholders; `tools/gen_wave_bass.py` makes the real ones from a list of partials and two
  envelopes: nothing recorded, no notes, no equalizer. A table for each octave and reading between points: without them a high note had partials folded
  back at -32 dB, now under -35 dB, the test's limit. K_LOW 120, so that new CS-80 sounds can still be added.
  Against STAGE's own loop with its tables: 4.5 to 4.8 dB lower in every band to 8 kHz for keys 41 to 60 (its level, not its colour); STAGE also has noise over 16 kHz that is gone here.
  In the scenes, instead of the bass they have: -1.5 to +1.0 dB (LONG MARCH, STAR FIELD, QUIET SEA, LAST FLIGHT); HER SONG's music box is 12.7 dB softer.
- `take_ok`, `ui` and `init` are built for size (PATCH_FN): the compiler had unrolled `take_ok` to 12.5 KB.

| Measured in fm1-emu, worst block | |
| --- | --- |
| HARBOUR, FM-1, 240 MHz | 56.1 %, second core 47.8 % (as before) |
| the same with noise, sine, both waves, ring and flanger on all four parts | 65.3 %, second core 57.1 % |
| editing under a held key, then LAST FLIGHT in FULL with the wave bass (SMK-37, 360 MHz) | 36.7 %, second core 31.5 % |
| overruns, all runs | 0 |

Module file 144444 B (15 KB more, 16 KB of it tables less what was saved), module RAM 158944 B of 272 KiB, RAM code 13332 of 16324 B. By the 1.3 to 1.5 of
before, expect up to 98 % on hardware for that heaviest song: an estimate. **Not on hardware.**

After the review of PR #30 (tests/integration/argo_patch_hand.h; each failed on ea42461):
- An edited sound's filters, BRILL and RESO glide in the engine (`panel_now`, 1/16 of the way a block): a click of LP or HP was 1.88 semitones at once, now 0.13. Only after
  `md_cs80_sound_set`; a sound as made jumps as ever, sample for sample. SOUND and the edits in one block go on from what was heard (`panel_was`).
- HELD's first edit pins its sound (`pick`) where the scene gives it SEQ's. REC only listens: `patch_yours()` puts the player's own back before SAVE, a part, a page, a scene or an
  upload; call it before anything new that changes `kept.now` or `now_p`. "As you found it" is kept for each part. LEVEL and OPEN are not in the lead's undo.
- An ARGO without PATCH makes a scene with WAVE BASS (K_LOW 120) new again, all of it: `take_ok` there refuses the number.

After the merge, from an independent review (each but the last has a test that fails on c93486d):
- `glides_move` sends SEQ's level to the wave bass too: under a hand only 0 had been heard. A second instrument on a track needs this and `give()`.
- `cs_param` stages the lead again where a staged sound may still wait: the ring is read before it, so the newer value was overwritten.
- `held_pin()` also after PRESETS; `lead_fold()` keeps BRILL, RESO, GLIDE, vibrato and BODY with the edits when another sound is picked (a sound only PLAY has turned is as made again).
- The chorus' DEPTH glides (`swing_now`) in an edited sound: a click moved the delay 5 frames at once, up to 91 % of the note; now 0.3 %. CHORUS and WAVE are switches and still switch at once.
- A program change ends REC's listening; the settings are not written during it; a pick for STR stays under another string machine; a song's held sound 0 with edits is picked.
- `lead_send` clears `cs_away` first (by reading: no test).
Worst block 56.3 % (HARBOUR), 65.7 % (heavy patches), 0 overruns; module file 144740 B, RAM code 13452 B.

Checks: argo_native.py (argo_patch.h, argo_patch_hand.h), tests/native/wave_bass_test.c, argo_patch_emu.py (SMK-37: the page, SAVE, a power cycle), and those above.

## 0.1.0: the page and the release (2026-12-28)

- `site/argo/` + `tools/site.py` make the page (build/site/argo) with the manual, the songs and the module. Two numbers: module.cfg's `version` (an integer the page's
  Update looks at; raise it for each release) and `ARGO` in tools/site.py (0.1.0). Set `FILM` there to the film's YouTube id before publishing; until then it says NOT TO PUBLISH.
- The release file is `build/argo/release/argo-0.1.0.dock`, 144740 B, sha256 10a49a2a...; the FM-1's and the SMK-37's builds are the same bytes. Tag: `argo-v0.1.0`.
- LONG DAWN: worst block 52.3 % in fm1-emu, HARBOUR 56.3 %, 0 overruns.
- On an SMK-37 Pro (fm1-dock 98f7856, 2 cores): installed beside the others, the banks kept, LONG DAWN taken. Worst 44 % and 0 overruns before any song had been played:
  the load with a song, PATCH, WAVE BASS and the page's Connect are **not yet checked on hardware**.

## ARGO is GLIMT (2026-12-28, branch glimt)

- Renamed because echoe/argo_fm1 is a firmware for the same FM-1, there first. 0.1.1, module.cfg version 3; nothing in the sound or the song format changed (ARG1, ARG2 and
  the bank's magics stay; .argo files are read as they are). The three songs come out byte for byte the same. Above this line the old name and paths stand.
- The dock keeps banks and settings by the module's name: what ARGO saved is not GLIMT's until its bank is written again under the new name.
- Checked: 27 native suites, glimt_native, glimt_emu, glimt_song_emu (fm1), glimt_patch_emu, glimt_play_along, glimt_smk (smk37), on fm1-dock 98f7856: PASS, 0 overruns. Both boards give
  the same glimt.dock, 144740 B, sha256 8b02ed5d. Not on hardware under this name.
- The film: build/glimt/film (load.py, capture.py, film3.py). This dock saves settings 5 s after a change, not 2: a flash made for a capture needs that long, or the unit starts in NIGHT RAIN.
