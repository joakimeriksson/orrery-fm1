# ORRERY

**[GLIMT's page](https://joakimeriksson.github.io/orrery-fm1/glimt/)** · [GLIMT's film](https://www.youtube.com/watch?v=D9HQgXf5Zx4)

[ORRERY site](https://joakimeriksson.github.io/orrery-fm1/) ·
[Announcement](https://www.youtube.com/watch?v=o0If9RiL3A4) ·
[Build a backing track](https://www.youtube.com/watch?v=9HcuXG0jKj8) ·
[Shape an ambient scene](https://www.youtube.com/watch?v=0Dn1P_5uPTU) ·
[Part IV FM-1 play-along](https://www.youtube.com/watch?v=efjAdAR-n0Y) ·
[Part IV SMK-37 live controls](https://www.youtube.com/watch?v=j-tYDcP8hM0)

Oxygène Part IV (1976), composed by Jean-Michel Jarre. Independent play-along arrangement.

Independent project. Not affiliated with or endorsed by Jean-Michel Jarre. Product and artist names belong to their
owners.

**GLIMT**, the other module here: a CS-80 to play by touch, with strings, basses, timpani and rain behind it. It is a module of its own, with
its own releases (0.1.0 was called ARGO). [Its page](https://joakimeriksson.github.io/orrery-fm1/glimt/) · [its manual](glimt/MANUAL.md) · [source](glimt/)

**[The manual](MANUAL.md)**: every page with its picture, and where to change each sound and effect.

An orrery is a clockwork model of the planets, each turning at its own rate: here, the seventies' synths of a
Jarre record, each on its own pattern, in one module (ORRERY in the dock's list; this repository is
`orrery-fm1`) for the Hügelton FM-1 under
[fm1-dock](https://github.com/joakimeriksson/fm1-dock), so that they play together: the dock runs one module
at a time, and a band needs its strings, lead, bass and drums at once.

| part | engine | after |
| --- | --- | --- |
| **strings** | `engines/em_engine.c` | the Eminent 310 string ensemble through the Electro-Harmonix Small Stone: the bed under Oxygène and Equinoxe |
| **lead** | `engines/arp_engine.c` | an ARP 2600, mono, on the keys, with ten patches in the manner of the records (LASER SYNC, ARP LEAD, ...) |
| **bass** | the same engine again | a second 2600 with its 1601 sequencer: eight sixteen-step sequences with their patterns (two bars as written, one a step up, ...) and a filter sweep |
| **drums** | `engines/mp_engine.c` | the Korg Mini Pops 7, from its service manual |
| **echo** | `effects/echo.c` | a tape echo at a division of the tempo, fed by the strings and the lead; the bass and the drums stay dry, as on the records |
| **effects box** | `instruments/electronic_fx.c` | thirteen background sounds in stereo (droplets, glass, shots, gulls, sweeps, surf, thunder), a wind, and a sequence of its own (FX SEQ below): the part the EMS VCS 3 and Synthi AKS had on those records, made for it and not a model of either |
| **harmonic voice** | `instruments/harmonic.c` | a third instrument for the lead, on the RMI Harmonic Synthesizer's principle: two generators of sixteen harmonics at set levels, each with an envelope of its own, the second tuned against the first. Nine sounds (HARMONIC PLUCK, HOLLOW PLUCK, GLASS BELLS, PIPES, BRIGHT REED, SOFT FLUTE, OCTAVE CHIME, NASAL LEAD, and COMBO ORGAN: a reedy eight-foot and a four-foot locked over it, with its vibrato, for the organ those records ran through a phaser), six keys at once so a run rings over itself; ALGORITHM on the LEAD page, the last nine of its list (after the Synthex's). Its waves come from `tools/gen_harmonic_tables.py` |
| **phasers** | `effects/phaser.c` | one on the lead and one on the effects box, beside the strings' own Small Stone: the records ran the organ and the VCS 3 through a phaser too. Slow and deep, each at a rate of its own; FX held, KNOB3 and KNOB4 are how much of each (0 off .. 10) |
| **pads** | `engines/ens_engine.c` | the strings' other voice: Caravel's ENSEMBLE, fourteen string / choir / dark pads in a stereo three-tap ensemble (ALGORITHM on the STRINGS page past the Eminent's four registrations) |
| **chords** | `module/orrery.c` | a chord a link of the bass pattern: the strings move with the bass, nothing to keep in time |

The reverb is the module's own (`effects/reverb.c`), on a send from every part: four lines in a loop at half the
sample rate (268 ms of line), two of them read at a place that drifts slowly, the input through allpasses, a lowpass
in the loop; eight halls to choose from, ROOM to ENDLESS (nine seconds). As it was first ported it rang on some
sixty fixed pitches under a long decay; measured the same way, the tail is now within 9 dB of even where it was 19.
The ARP 2600, Eminent and Mini Pops engines are copies: they are written as modules of their own for fm1-dock
(ARP 2600, EMINENT, MINIPOPS, on its `orrery-engines` branch until they are in its catalogue), where their checks
against measurements are; `./take.py` copies them in again, and the Synthex with them (Scintilla's engine: the laser
harp). The exception is `engines/ens_engine.c`, ported from [Caravel](https://github.com/bonszaimusic/caravel) 0.11.0's
ENSEMBLE by bonszaimusic (GPL-3.0-only), with the DSP blocks it uses from
[Felucca-Engines](https://github.com/hugelton/Felucca-Engines) by Leo Kuroshita / Hugelton Instruments (MIT); its
tables come from `tools/gen_ens_tables.py`. It lives here, take.py does not copy it.

The next-stage workstation design is in [PLAN.md](PLAN.md): a reusable instrument API, shared multitrack
sequencer, recording, songs and projects, with a Melodee reuse decision before implementation. The behavior
below describes the current module.

Implementation tasks and the two-agent workflow are in [EXECUTION.md](EXECUTION.md). Run
`python3 tools/work.py status` to see current work, owners and the next ready tasks; read [AGENTS.md](AGENTS.md)
before claiming work. Progress and handoffs live in `WORK.json` and `work/agents/`, not only in chat.

## The panel

| | |
| --- | --- |
| **EDIT** | STRINGS: KNOB1..4 attack, release, chorus, phaser; ALGORITHM the registration (the phaser's colour is on, and not on the panel yet) |
| **PRESETS** | on every page: the setup, round the sixteen (below); a banner names it for two seconds (the header says PRESETS: SETUP) |
| **GLO** | LEAD: ALGORITHM the patch; KNOB1..4 cutoff, resonance, glide, level; SELECT the run: OFF, PENTA / SCALE / CHORD, each FAST (70 ms a note) or 1/16 of the tempo; glide off and, on the soft lead, a short attack while a run plays. With a run on, a key (or a MIDI note) plays a rise from itself through the chord's scale, two octaves up, and holds the top while held |
| **ENV** | BASS: ALGORITHM the patch, SELECT the sequence (its pattern and tempo with it); KNOB1..4 cutoff, sweep (not in this version: shown as --), tempo, level |
| **LFO** | DRUMS: the white keys from the lowest F are the rhythm keys (one by itself; hold one and press another and they play together, their hits on the one machine's voices), F#3 G#3 A#3 the tambourine, guiro and quijada, OCT−/OCT+ the lever; ALGORITHM one rhythm; KNOB1..4 tempo, level, balance, the extras' level |
| **SEQ** | Round: CHORDS, STEPS, SONG. CHORDS: SELECT the link, KNOB1 its root, KNOB2 its kind (−, MIN, MAJ, MIN7, MAJ7, SUS2, SUS4, 5TH), KNOB3 the strings' octave, KNOB4 their level. **REC**: LATCH, the keys set the chord under the cursor instead of playing the lead |
| **SEQ** twice, three times | STEPS: four sequences of sixteen steps (A..D, ALGORITHM) on the lead's sound: the keys write a note at the cursor and move on, ARP a rest, SELECT the step, KNOB1 its note, KNOB2 a tie, KNOB3 the step's length (1/16, 1/8, 1/4), KNOB4 the song on. SONG: up to sixteen slots, each one sequence played through (SELECT the slot, KNOB1 its sequence, the first "-" the end), round |
| **FX** | MIX: KNOB1..4 strings, lead, bass, drums; ALGORITHM the reverb. FX again: PARTS: KNOB1..4 wind, its colour, the effects box, the lead's echo; the keys play the effects box: the white keys from the lowest F are gestures through the chord's pentatonic, two octaves from the key: RISE, FALL, ARC (up and back), SPARKLE (glass pings), DROPS UP, DROPS DOWN, METAL FALL, BUBBLE RISE, then round again an octave up; SELECT their speed, −4 (four times slower) .. +4 (three times faster), live on a gesture already playing; SEL the background parts in AMBIENT (none, the box's run, then each of the lead's four phrases without and with the run: HARP, LONG TONES, BELLS, CALLS); the first F# a wind gust while held, the other black keys single hits (DROP, PING, BUBBLE, CHIRP, METAL, ZAP, WHISTLE, GULL, TWITTER, BLEEPS, WHOOSH, SURF, THUNDER round). FX again: FX SEQ, the effect sequence (below). FX again: ECHO: ALGORITHM the time, KNOB1..4 feedback, tone, the strings' send, the lead's send; SELECT the hall (ROOM, PLATE, HALL, BIG HALL, DARK HALL, CATHEDRAL, VAST, ENDLESS) |
| **FX held** | KNOB1 sweeps a filter over everything, KNOB2 its resonance; KNOB3 the lead's phaser, KNOB4 the effects box's (the PARTS page shows both). Let go without a turn, FX changes the page |
| **PLAY** | the band: the bass and the drums start together and stop; the chords follow the bass's pattern |
| **ARP** | all notes off (on FX SEQ: how the event is played). **SAVE**: the settings now (else two seconds after a change). **HOME** held 1.5 s: fm1-dock's list |
| **keys** | the lead; OCT−/OCT+ its octave. MIDI notes play the lead too, PC picks its patch, CC 74 its cutoff |

**On an SMK-37** (or any controller: the pads, faders and wheels are MIDI). All 37 keys play in one range. The pads,
channel 10 notes 36..51: 1..5 mute the bass, the lead, the strings, the drums and the effects box; 6 unmutes them
all; 7 the next setup; 8 starts and stops the band; 9..12 the section (INTRO, MAIN, LIFT, OUTRO) from the next bar
line; 13 and 14 the key a semitone down and up; 15 a wind gust while held; 16 a glass bell. The faders (CC 70..73) are
the levels of the strings, the bass, the drums and the effects box, or with FADER BANK lit the PLAY page's four knobs
(INTENSITY, MOVEMENT, BRIGHTNESS, SPACE). `<` and `>` step the section, KNOB BANK is the PLAY page and back. The pitch
wheel bends the lead two semitones either way (not the harmonic voice's sounds), CC 1 (the mod wheel) closes a
low-pass over everything, CC 7 is the lead's level, CC 64 holds the lead. `MANUAL.md` has the whole table.

## The setups

Sixteen scenes to play a lead over (none copied, and no name a title): PRESETS steps through them, SAVE keeps
them all as edited. **1 to 10** are in the manner of the French electronic records of 1976-82: the string ensemble
through its phaser, the rhythm machine with two keys held, the 2600's bass lines and its lead in a dotted echo, the
box's drops, sweeps and waves. **11 to 15** are in the manner of the Greek ones of the same years: no rhythm
machine, slow harmony in a long hall, a voice that swells or rings. **16** is empty, to write a backing in. Until
2026-12-11 there were twenty-six; the eleven taken out (HELIX, OCTAVES, TIDES, RAIN, CAVERN, BREATH, STORM, ORBIT,
COMET, PRISM, VESPER) are in the history, and their sounds, rhythms and effect patterns are all still on the
pages. A scene saved by an earlier build is not read (a scene's number meant another scene).

| | | |
| --- | --- | --- |
| 1 **DRIFT** | ambient, C minor, 75 | the string ensemble through its slow phaser over a far Bossa Nova, droplets (through the box's phaser), a run up each chord |
| 2 **PULSE** | band, E minor, 120 | the Eminent through its slow phaser, the root-and-octave bass, Rock 1, the 2600 lead |
| 3 **AIRGLOW** | ambient, C minor, 126 | the string ensemble through its phaser, the bass holding each root, the Beguine's bass drum, conga and long bongo up front under its hi-hat (the high percussion left out), wind, noise sweeps through the box's phaser; the soft lead under the strings, deep in a dotted echo |
| 4 **MAGNET** | band, C minor, 138 | the fast pulse under low cellos, a quiet Rumba, the sample-and-hold lead |
| 5 **LASER** | ambient, E minor, 70 | the laser harp plays a slow phrase of its own on a dusk orchestra, rising to the relative major, a vast hall |
| 6 **HIGH CLOUDS** | backing, A minor, 120 | the string ensemble through its phaser over Am9 Fmaj7 Dm9 Em7, two bars each; a bass that bounces root, fifth and seventh in sixteenths; Slow Rock and Rock 2 held together; the 2600's lead in a dotted echo |
| 7 **OPEN WATER** | backing, D minor, 85 | the full ensemble deep in its phaser and a big hall over Dm9 Bbmaj7 Gm7 Cadd9; a bass of few notes; Rumba and Bossa Nova together, far back; waves and gulls; the soft lead |
| 8 **EVENING HORIZON** | backing, A minor, 85 | low cellos over Am9 Cmaj7 Fmaj7 Em7; a plucked pulse that never stops; the Bossa Nova barely there; pan flutes |
| 9 **NIGHT TRANSIT** | backing, E minor, 125 | a chord a bar (Em7 Cmaj7 Gadd9 Dsus4); bright violins; a bass that hammers its root and jumps the octave; Rock 3; shots and sweeps; the twin-saw lead |
| 10 **BLUE ATMOSPHERE** | backing, C minor, 65 | no pulse: a dusk orchestra in a vast hall over Cm9 Abmaj7 Fm9 Gm7, wind, far sweeps; no bass until the LIFT section holds each root |
| 11 **NEON** | ambient, D harmonic minor, 60 | a city at night: an abyss pad, a brass that swells into each long note of its own slow line, thin rain, a siren far off, thunder; the longest hall |
| 12 **DAWN** | ambient, F major, 76 | a hymn on warm strings, vibes ringing a few notes of their own, birds |
| 13 **TEMPLE** | ambient, D minor's five notes, 64 | fifths and suspensions, a pan flute calling three notes and waiting, a gong, a slow bell line, a cathedral |
| 14 **ICE** | ambient, A (no third), 56 | a glass choir on bare fifths and suspended seconds, chimes, glass far up, a gust, the ice cracking low, a thin high wind |
| 15 **WIDE SKY** | backing, D major, 68 | a steady pulse on each root in sixteenths under Dadd9 Gmaj7 Bm7 Asus4, a dusk orchestra, a slow bell line, no rhythm machine, a cathedral; the keys play a brass that swells into each note |
| 16 **BLANK** | backing, no key yet, 100 | nothing: no chords, no bass line, no rhythm. A backing to write on the device: chords from held keys, a bass pattern by the keys or played in, sections and their order |

In NEON, DAWN, ICE and TEMPLE the lead is one of the Synthex's own sounds (a brass that swells, vibes, chimes, pan
flutes), in PRISM the harmonic voice's pluck, in VESPER its organ, and it plays a phrase by itself; the keys play the same sound over it, and SEL on PARTS turns the phrase off.

In each, one part is in front (the strings; the lead when it is played), the bass 5 to 8 dB under it, the effects
box and the wind under that, and every setup plays at the same loudness, so stepping through them does not jump.
The strings' pads and the 2600's lead patches are trimmed to one level each, so the STRINGS and LEAD faders mean the
same whatever the voice.

**Editing a setup.** On the device, every page edits the setup that plays (chords on CHORDS, voices on STRINGS /
LEAD / BASS, levels on MIX and PARTS, the echo on ECHO). The factory setups are one table in
[`module/setups.h`](module/setups.h): a block of named fields each (key, chords, voices, rhythm, levels, echo, hall,
effect pattern), and the effect patterns above them. A bank saved on the device is used instead of the table, until
the record's layout changes (as it did with the effect sequence, and with the name ORRERY and the halls: older saved setups are replaced by the factory's).

**FX SEQ, the effect sequence.** What the effects box plays by itself is sixteen events on a line of the setup's
sixteen bars (BAND: eight), each a hit of one of the box's thirteen sounds, ringing out as that sound's own recipe.
Struck: DROP (a falling droplet), PING (a glass bell), BUBBLE, CHIRP (a rising call), METAL (a clang), ZAP (a shot
falling three octaves). Long ones that swell and fall away: WHISTLE (a tone gliding down for two and a half seconds),
GULL (a cry), TWITTER (an electronic bird), BLEEPS (sample-and-hold steps). Of noise, where the note is the colour:
WHOOSH (a resonant sweep upwards), SURF (a wave in and out, four seconds), THUNDER (a crack falling into a long roll).
The box is stereo: each sound takes a place of its own, and the shots, whistles, sweeps and waves travel across. SELECT moves to an event (and plays it); KNOB1 is when (bar.eighth), KNOB2 the sound
(or none: a free slot), KNOB3 the note, KNOB4 its chance; a key sets the note. **ARP is how the event is played**:
ONCE (a single hit), or a gesture of that sound starting from its note: UP the scale, DOWN, ARC (up and back) or
SPARKLE (its notes at random). A struck sound's gesture is a scale of eleven hits over two octaves in sixteenths (an
arc is back within the bar); a long sound's is a few, well apart: three whistles, four gulls, two waves. So scales
running up and down in the background are events like any other: a sound, and how it is played. A gesture shows as
a taller mark on the line. Notes are steps of the setup's
pentatonic (the first chord's: major on a major chord), so a sequence is in key whatever is done to it, and follows
the chords when they are changed. ALGORITHM puts a whole pattern there: EMPTY, DROPLETS, SPARSE, RAIN, BELLS,
BUBBLES, SIGNALS, CAVERN, SHORE (waves and gulls), STORM (thunder and rain), BIRDS (bells and twitter), COMPUTER
(bleeps, sweeps, a whistle), LASERS (shots and sweeps, nothing that holds a pitch), SPACE (sweeps and whistles), SCALES (glass scales up and down
in every second bar), CASCADES (gestures of droplets, glass, shots, gulls and bubbles), CITY (thin rain, a siren's tone falling, thunder once), FROST (glass far up, a gust, the ice cracking), GONGS (a gong on the first and ninth bar, a bell line), SWEEPS (a noise sweep every four bars, an electronic bird, two bubbles), and YOURS, the sequence as it was last edited (kept while the others are tried, until the
power goes). SEL solos the box. The line shows each event at its time, higher for a higher note, in its sound's
colour, with the cursor and the bar that plays.

**Listening on the Mac.** `uv run --with numpy --with pillow tools/listen.py [SETUP ...] [--png]` builds the module
itself against a host of its own (`tools/render_setups.c`: no Docker, no emulator; a second a setup), plays each
setup and each of its parts alone, and prints every part's level, its loudest 50 ms, its pitch classes and where
the mix's energy sits. It is how the setups were balanced, and how a wrong note shows.

## State

Release 2.0 (2026-12-11; the module's version in fm1-dock's list is 3). It builds against fm1-dock's main, and in
fm1-emu every setup plays without an overrun (worst block 48 .. 67 % of the time it has: `docs/orrery-studio.md`).
This release has not been on a device yet. The build before it (the same day's, with the Studio and the SMK-37's
controls but the twenty-six scenes) ran on an FM-1 with fm1-dock 1.1.0, both cores, with no overrun counted; what a
block costs there while it plays has not been measured. What follows is the record of the earlier states. On hardware (an SMK-37 Pro with fm1-dock 0.9, 2026-11-15) three
minutes through all fifteen setups with a lead line give no overrun and a worst block of 79 % (MAGNET; most setups
45 .. 65 %), and ten minutes of PULSE none either. The day before the same run gave 42 overruns and 114 %. What
changed, and what a block costs now, in percent of a block on that device:

- **Both cores from the block's first frame.** The session routes a block first (the sequencer and the note
  router, nothing rendered) and plays it afterwards: the strings and the effects box on the second core, the bass,
  the lead and the drums on the first, each core mixing its own tracks. Before, the first core rendered its parts
  up to each of their events before the second started, so the two mostly ran one after the other.
- **The Eminent opens a ringing key again** instead of starting a second voice for it: a band's repeated chords
  kept all sixteen voices running (48 %), now seven to eleven (30 .. 38 %), with the mix within 0.4 dB.
- **The inner loops run from RAM** (the renders of the 2600, the Eminent, the Mini Pops and the effects box, the
  mixer's loops, the echo and the reverb: 16 KiB, all a module has), out of the way of the flash cache.
- What is left in a row after both cores: the buses, the sum and the routing, 13. The parts: an ENSEMBLE pad
  20 .. 28, the bass 9.5, a 2600 lead 9 (the Synthex 26 .. 30), the drums 6 .. 12, the effects box 3 .. 14 (33 at
  a wave with gulls).

Since that run (not on the device yet: counted in fm1-emu, a timing build on one core, where every instruction is
a cycle): the session shares the parts between the cores itself, block by block, by what each took lately, so a
setup's dear part does not find the other core idle; the Eminent and the ENSEMBLE render in passes (a footage, an
oscillator, a tap at a time, the saws in runs between their steps) and the Mini Pops strikes nothing at no level.
The same samples came out, and a block of all five parts on one core went from 50 .. 58 % of fm1-emu's budget to
44 .. 53 %. Then the scenes were rewritten and the reverb rebuilt (above): it takes 4.5 % of a block where the old
one took 3.7, and NEON's abyss pad with a Synthex brass over it is as dear as MAGNET's band (both about 54 % on one
core, 63 at their peaks). All twenty setups run a minute each in fm1-emu with six lead keys held and no overrun (worst block 47 .. 56 %;
VESPER, with the organ through its phaser, 47 %; a phaser adds about three). By these counts the
device's worst block should be 50 .. 55 %; the next run on it will say.

## Build

In an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) checkout, with its toolchain (Docker on a Mac), and
this repository beside it:

    HB_MOUNT=$HOME/work/orrery-fm1 ./build.sh --no-package --only \
        --modules cs1,$HOME/work/orrery-fm1/module

gives `build/modules/module.dock`, the module to deploy (`tools/dock.py deploy build/modules/module.dock`, or
fm1-dock's page: your own module over USB), and `build/fm1-dock_xip.bin` for fm1-emu with the module in its list.
The module is written for fm1-dock 0.8 or later on an FM-1 or an SMK-37 (the second core, indexed banks).

Checks, none of which needs the toolchain: `python3 tests/run_native.py` (the units, with the sanitizers) and
`tools/listen.py` above, and `python3 tests/integration/backing_native.py` (the backings, the sections on the bar
line, the key, the bass patterns, the sections and their order, chords from held keys, an SMK-37's controls, what
is saved, on the module played natively). With the image built: `python3 tests/integration/orrery_emu.py` (the module in fm1-emu:
no overruns, its worst block under 70 % of the time it has).

## Demo

`demo.py` plays a minute of it in fm1-emu and records it (`build/demo/demo.wav`): the band of the PULSE setup, the
chords with it, the lead over it.

`tools/tutorial_video.py` makes a two-minute film in fm1-emu (`build/tutorial/orrery-tutorial.mp4`): the whole panel
with its sound and a line of text under it. A factory backing played, then a backing written from the empty scene:
chords from held keys, a bass line, two rhythm keys, PLAY, the lead, the LIFT, SAVE. It needs fm1-emu's `fm1-live`
and ffmpeg; the film itself is not in the repository. With `--view 3d` (`uv run --with numpy --with playwright
tools/tutorial_video.py --view 3d`, and Google Chrome) the same run is drawn on fm1-emu's 3D model of the FM-1.
`--film ambient` is a second film, an ambient scene shaped and played over; `--film short --view 3d` a 45-second
upright one (`build/tutorial/orrery-short.mp4`): scene 3 from its strings alone to its filter closing. `--wide` lays the same
45 seconds down, 1920x1080 (`orrery-short-wide.mp4`), for where an ordinary video is wanted.

`tools/site.py` builds the page (`site/`, the manual and the YouTube embeds) into `build/site`, which is what the `gh-pages`
branch holds.

## Licence

GPL-3.0-only (`LICENSE`); who made what, and the MIT notice for the DSP blocks in the pads' engine, are in
[LICENSING.md](LICENSING.md). The GPL covers this project's own code. Oxygène Part IV remains the property of its rights
holders and is not licensed under it.
