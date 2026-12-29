# ORRERY: the manual

ORRERY is a small band in one module: strings, a lead, a bass, drums and a box of background effects, with an echo
and a reverb around them. You pick a scene, press PLAY, and play the lead over it. Everything in a scene can be
changed, and this manual says where.

Every picture here is the module's own screen, taken in the emulator.

- [Start in a minute](#start-in-a-minute)
- [The panel](#the-panel)
- [Where do I change it?](#where-do-i-change-it) (the quick answer to most questions)
- [Scenes](#scenes)
- [Playing](#playing)
- The sounds: [strings](#strings-edit), [lead](#lead-glo), [bass](#bass-env), [drums](#drums-lfo), [chords](#chords-seq)
- Your own notes: [the step sequencer](#steps-seq-twice) and [the song](#song-seq-three-times)
- A backing: [its bass](#the-bass-of-a-backing-seq-twice), [its sections](#sections-of-a-backing-seq-three-times),
  [one of your own from nothing](#a-backing-of-your-own)
- The effects: [mix](#mix-fx), [parts](#parts-fx-twice), [effect sequence](#effect-sequence-fx-three-times),
  [echo and hall](#echo-and-hall-fx-four-times), [sweep and phasers](#fx-held-the-sweep-and-the-phasers)
- [Saving](#saving)
- [On an SMK-37](#on-an-smk-37) and [MIDI](#midi)
- [Lists](#lists): every sound, rhythm, hall and pattern
- [What it cannot do](#what-it-cannot-do)

## Start in a minute

1. Open fm1-dock's list with **HOME** (from a module that has its own panel, hold it about two seconds), turn
   **PRESETS** to ORRERY and press **HOME** again.
2. Turn **PRESETS** to a scene. A banner names it for two seconds.
3. Press **PLAY**. The scene plays by itself.
4. Play the keys: on most pages they are the lead. **OCT−** and **OCT+** move them an octave.
5. Press **FX** for the mix: KNOB1..4 are the levels of the strings, the lead, the bass and the drums.

![The banner that names a scene](docs/manual/banner.png)

## The panel

![The whole panel, on the LEAD page](docs/manual/panel.png)

The screen's top line is the scene and its tempo (RUN while it plays). The second line is the page you are on. Under
that are the four knobs' names and values, and the bottom lines say what SELECT, ALGORITHM and the keys do on that
page: read them, they change with the page.

The lamps say the same. **Lit** is what is on: the button of the page you are on, PLAY while the scene runs, REC
while the latch is set, SEL while a part is heard alone, a key while you hold it. **A dim glow** is what you can
press. On the DRUMS page the rhythm's keys are lit, the other rhythm keys and the three extras glow, and OCT- or
OCT+ is lit for lever A or B. While a section or a key change waits for the bar line, PLAY blinks on the beat.

| Control | What it does |
| --- | --- |
| **EDIT**, **GLO**, **ENV**, **LFO** | open the STRINGS, LEAD, BASS and DRUMS pages. **GLO** again is the PLAY page |
| **SEQ** | CHORDS, then round: STEPS (your own sequences) and SONG (their order). In a BACKING scene: CHORDS, the bass's patterns, SECTIONS |
| **FX** | the effect pages, round: MIX, PARTS, FX SEQ, ECHO. Held, it is a shift key (see [FX held](#fx-held-the-sweep-and-the-phasers)) |
| **KNOB1..4** | the four values named on the screen |
| **ALGORITHM** | the page's main choice: usually which sound |
| **SELECT** | the page's second choice (a run, a sequence, a hall ...) |
| **PRESETS** | the scene, on every page |
| **PLAY** | start and stop |
| **SEL** | on a sound's page (and FX SEQ), solo that part; again brings everyone back. On PARTS it has another job |
| **ARP** | all notes off. On STEPS it writes a rest; on FX SEQ it has another job |
| **REC** | LATCH: the keys set chords instead of playing (see [chords](#chords-seq)). On a backing's bass page: play the bass in |
| **OCT−**, **OCT+** | the keys' octave. On DRUMS they are the rhythm lever. On a backing's bass and SECTIONS pages OCT− takes the last change back |
| **SAVE** | save every scene now (see [saving](#saving)) |
| **HOME** pressed briefly | STUDIO: every part's sound, steps, mix and effects (see [STUDIO](#studio-home)); briefly again, back here |
| **HOME** held (a second and a half) | back to fm1-dock's list |

## Where do I change it?

| I want to change ... | Go to | Turn |
| --- | --- | --- |
| which scene plays | any page | PRESETS |
| how loud a part is | FX (MIX) | KNOB1 strings, KNOB2 lead, KNOB3 bass, KNOB4 drums |
| how loud the effects box or the wind is | FX twice (PARTS) | KNOB3 box, KNOB1 wind |
| the tempo | ENV (BASS) or LFO (DRUMS) | KNOB3 on BASS, KNOB1 on DRUMS |
| the lead's sound | GLO (LEAD) | ALGORITHM |
| the strings' sound | EDIT (STRINGS) | ALGORITHM |
| the bass's sound, or its line | ENV (BASS) | ALGORITHM the sound, SELECT the line |
| the rhythm | LFO (DRUMS) | ALGORITHM, or press a white key (hold one, press another: both) |
| a chord | SEQ (CHORDS) | SELECT the chord, KNOB1 its root, KNOB2 its kind. Or REC, and hold the chord's keys |
| how much reverb | FX (MIX) | ALGORITHM. The lead's own: ALGORITHM on PARTS |
| which hall | FX four times (ECHO) | SELECT |
| the echo's time | FX four times (ECHO) | ALGORITHM (OFF to switch it off) |
| how much echo a part gets | FX four times (ECHO) | KNOB3 strings, KNOB4 lead |
| the strings' phaser | EDIT (STRINGS) | KNOB4 |
| a phaser on the lead or the effects box | any page | hold FX, KNOB3 the lead's, KNOB4 the box's |
| a filter sweep over everything | any page | hold FX, KNOB1 (KNOB2 its resonance) |
| what plays by itself in the background | FX twice (PARTS) | the SEL button, round |
| which background effects play, and when | FX three times (FX SEQ) | ALGORITHM a ready pattern, or edit events |
| a run of notes from each key | GLO (LEAD) | SELECT |
| a melody or riff of my own | SEQ twice (STEPS) | press the keys, one note a step; KNOB4 switches it on |
| the order my sequences play in | SEQ three times (SONG) | SELECT a slot, KNOB1 its sequence |
| the bass line of a backing | SEQ twice (BASS A), in a BACKING scene | press the keys, one note a step |
| which parts play in INTRO, MAIN, LIFT, OUTRO | SEQ three times (SECTIONS), in a BACKING scene | SELECT the section, the white keys its parts |
| a backing of my own from nothing | PRESETS to 16 BLANK | chords, then bass, rhythm, sections |

## Scenes

A scene is a whole setting: the key and chords, every sound, the rhythm, the levels, the echo and the hall. There are
sixteen. **PRESETS** goes round them on any page.

Scenes are of three kinds, and the kind is fixed for each:

- **AMBIENT** scenes play eight chords, two bars each, over a held bass. Nothing drives them, so they suit slow
  playing. The wind and the background parts belong to these.
- **BAND** scenes play a bass line from the ARP 2600's sequencer with a chord on each of its links, and a rhythm.
- **BACKING** scenes (6 to 10, 15 and the empty 16) are made to solo over. Four chords go round, one or two bars each. The strings hold
  each chord and keep the notes two chords share. The bass plays a line of its own that follows the chords: change
  a chord and the bass changes with it. You can write that line yourself, and say which parts each section plays
  (see [the bass](#the-bass-of-a-backing-seq-twice) and [sections](#sections-of-a-backing-seq-three-times)).
  The rhythm machine, the wind and the effects box play along.

| | Scene | Kind | What you hear |
| --- | --- | --- | --- |
| 1 | DRIFT | ambient | phased strings over a far Bossa Nova, droplets |
| 2 | PULSE | band | strings, the root-and-octave bass, Rock 1, a 2600 lead |
| 3 | AIRGLOW | ambient | C minor, 126: phased strings, the Beguine's low drums and hi-hat up front, wind and noise sweeps; the bass holds each root |
| 4 | MAGNET | band | a C minor pulse, Rumba, the sample-and-hold lead |
| 5 | LASER | ambient | the laser harp playing a phrase, a vast hall |
| 6 | HIGH CLOUDS | backing | A minor, 120: phased strings, a bouncing bass, Slow Rock and Rock 2 together |
| 7 | OPEN WATER | backing | D minor, 85: deep phased strings, a sparse bass, Rumba and Bossa Nova far back, waves and gulls |
| 8 | EVENING HORIZON | backing | A minor, 85: low cellos, a plucked pulse that never stops, a rhythm barely there |
| 9 | NIGHT TRANSIT | backing | E minor, 125: a chord a bar, a driving bass, Rock 3, bright violins |
| 10 | BLUE ATMOSPHERE | backing | C minor, 65: no pulse at all. A pad in a vast hall, wind; the bass comes only in the LIFT |
| 11 | NEON | ambient | a brass that swells, night rain, thunder |
| 12 | DAWN | ambient | a major key, vibes, birds |
| 13 | TEMPLE | ambient | five notes, a pan flute, a gong |
| 14 | ICE | ambient | open fifths, chimes, wind |
| 15 | WIDE SKY | backing | D major, 68: a steady root pulse under slow major chords, a slow bell line, a cathedral. The keys play a brass that swells |
| 16 | BLANK | backing | nothing yet: no chords, no bass, no rhythm. Yours to write (see [a backing of your own](#a-backing-of-your-own)) |

**1 to 10** are in the manner of the French electronic records of the late seventies: the string ensemble through
its phaser, the rhythm machine (often with two keys held), the 2600's bass lines and its lead in a dotted echo, and
drops, sweeps and waves from the effects box. **11 to 15** are in the manner of the Greek ones of the same years:
no rhythm machine, slow harmony in a long hall, and a voice that swells or rings (brass, vibes, a flute, chimes).
**16** is empty. None is a copy of a record.

What you change in a scene stays with it while the unit is on. See [saving](#saving) for keeping it.

## Playing

What the keys play depends on the page:

| Page | The keys |
| --- | --- |
| LEAD, MIX, ECHO | the lead |
| STRINGS, CHORDS | the strings |
| BASS | the bass |
| DRUMS | not notes: the white keys choose a rhythm (see [drums](#drums-lfo)) |
| PARTS | the effects box: runs and single sounds (see [parts](#parts-fx-twice)) |
| FX SEQ | set the note of the event under the cursor |
| STEPS | write the note at the cursor (and play it) |
| SONG | the lead |

- **OCT−** and **OCT+** move the keys an octave; the LEAD page says where they start (KEYS FROM F4).
- **SEL** solos the part of the page you are on; the top of the screen says SOLO and its name. **SEL** again ends it.
- **ARP** stops every note.
- MIDI notes from outside always play the lead.

## Strings (EDIT)

![The STRINGS page](docs/manual/strings.png)

| Control | |
| --- | --- |
| ALGORITHM | the voice: four registrations of the string machine (STRINGS, CELLO, VIOLIN, FULL), then fourteen pads |
| KNOB1 | ATTACK: how slowly a chord comes in |
| KNOB2 | RELEASE: how long it rings after |
| KNOB3 | CHORUS: the ensemble effect's depth (0 is OFF) |
| KNOB4 | PHASER: the strings' own phaser (0 is OFF) |

The screen also shows COLOR ON. That is the phaser's colour switch; it cannot be changed from the panel in this
version (the screen's FX COLOR hint is left over).

With a pad chosen the knobs are the pad's own: ATTACK, RELEASE, DEPTH and TONE.

![The STRINGS page with a pad](docs/manual/strings-pad.png)

The strings' octave and level are on the [CHORDS](#chords-seq) page (KNOB3 and KNOB4), and the level is also KNOB1 on
MIX.

## Lead (GLO)

![The LEAD page](docs/manual/lead.png)

| Control | |
| --- | --- |
| ALGORITHM | the sound, numbered 0 to 109. The list wraps in both directions; SWELL LEAD (100) is one click left of SOFT LEAD, the nine from 101 before it |
| SELECT | the run: OFF, or a rise of notes from each key you press |
| KNOB1 | CUTOFF: darker or brighter than the sound's own |
| KNOB2 | RESO: the filter's resonance |
| KNOB3 | GLIDE: how slowly it slides from note to note |
| KNOB4 | LEVEL |

The sounds are grouped by instrument (all named in [the lists](#the-lead-sounds)):

- **0 SOFT LEAD**, **2 .. 11**, **100 SWELL LEAD** and **101 .. 109** (flute, whistle, brass, sync and more) use the ARP 2600. CUTOFF, RESO and GLIDE work on these.
- **1 LASER HARP** and **12 .. 90**: the Synthex's own sounds. They take only LEVEL: the other three knobs do nothing.
- **91 .. 99**: the harmonic voice (plucks, bells, pipes, a combo organ). Also LEVEL only.

**The run.** With SELECT off OFF, a key plays a rise from itself, two octaves up, and holds the top note while you
hold the key. PENTA uses the chord's five-note scale, SCALE its whole scale, CHORD only the chord's notes. FAST is a
quick sweep; 1/16 keeps time with the tempo.

A phaser for the lead is on [FX held](#fx-held-the-sweep-and-the-phasers), its echo on [ECHO](#echo-and-hall-fx-four-times)
(or KNOB4 on PARTS), its reverb on [PARTS](#parts-fx-twice) (ALGORITHM).

## Play (GLO twice)

![The PLAY page](docs/manual/play.png)

The page to perform from. The keys play the lead here, as on most pages. It works in every scene; the backings
are made for it.

| Control | |
| --- | --- |
| SELECT | the SECTION to go to: INTRO, MAIN, LIFT, OUTRO |
| ALGORITHM | the KEY, a semitone a click (not in BAND scenes, whose bass line has its own key) |
| KNOB1 | INTENSITY: the drums up or down, the bass half as far, the strings a little the other way |
| KNOB2 | MOVEMENT: how far the slow filter sweeps go, and in an AMBIENT scene how deep the strings swell (the same value as MOTION on the MIX page) |
| KNOB3 | BRIGHTNESS: how open the bass's filter and the strings' filter are |
| KNOB4 | SPACE: more or less reverb and echo on the strings and the lead |
| SEL | the four knobs back to where the scene has them |

**Sections.** A section is the same scene played with some of it left out:

| Section | What plays |
| --- | --- |
| INTRO | strings, wind and the effects box |
| MAIN | everything. PLAY always starts here unless you chose another first |
| LIFT | everything, harder: the tambourine joins and the bass opens |
| OUTRO | strings, wind and the effects box again |

BLUE ATMOSPHERE has its own: its MAIN has no bass, its LIFT brings one in, its OUTRO is the pad alone.

A section and a key change never cut in: they wait for **the next bar line**. Until then the screen shows what is
waiting (`MAIN > LIFT`, `KEY A MIN > B MIN`) and the PLAY light blinks on the beat. Turn back before the line and
nothing happens. A turn in the last beat of a bar lands a bar later. Bass and drums that were out come back on the
line's first note, and the strings keep sounding through the change. The row of names under the key shows which
layers the section plays; the number at the right is the bar of the loop and the beat.

The key moves the scene's chords, so it is kept with the scene like any other change. The keys you play are not
transposed. The section is not kept: a scene starts in MAIN.

INTENSITY, BRIGHTNESS and SPACE are offsets, from -50 to +50, on top of the scene's own settings. At 0 the scene
sounds as it was made. MOVEMENT is 0 to 100. All four are kept with the scene. From a quiet start: INTENSITY down
and INTRO; then MAIN, INTENSITY up, MOVEMENT and BRIGHTNESS over a few bars, SPACE last; **SEL** puts all four back.

In a BACKING scene you can change what each section plays, and have the sections follow one another by
themselves: see [sections](#sections-of-a-backing-seq-three-times).

## Bass (ENV)

![The BASS page](docs/manual/bass.png)

| Control | |
| --- | --- |
| ALGORITHM | the sound: twenty of the ARP 2600's (P1 .. P20) |
| SELECT | the line it plays: eight sequences (S1 .. S8). BAND scenes only. A sequence brings its own tempo |
| KNOB1 | CUTOFF |
| KNOB2 | SWEEP: shown as "--". It does nothing in this version |
| KNOB3 | TEMPO, 40 .. 240, for the whole scene |
| KNOB4 | LEVEL |

In an AMBIENT scene the bass holds the chord's root and there is no line to choose; the keys play it on this page.

In a BACKING scene the page shows what the bass plays, a letter a step: R the root, 3, 5 and 7 the chord's other
notes, 8 the octave, + a note that is not in the chord, - a rest. **SEQ** twice opens the page where you write it.
KNOB2 is **SWING** there: 50 is straight; up to 75 the second of each pair of the bass's steps comes later. The
drums stay as the rhythm machine plays them.

## Drums (LFO)

![The DRUMS page](docs/manual/drums.png)

| Control | |
| --- | --- |
| ALGORITHM | one of the twenty rhythms |
| the white keys | the first ten from the left each choose a rhythm; the lit key again means no rhythm. **Hold one and press another: both play together** |
| OCT−, OCT+ | the lever: A or B. Each white key has a rhythm for each |
| F#, G#, A# (the first three black keys) | tambourine, guiro and quijada on and off |
| C#, D#, F#, G#, A# (the next five black keys) | the machine's parts out and back: BASS (the bass drum), SNARE, HATS (hi-hat and cymbals), LOW (conga, long bongo), HIGH (short bongo, claves, cowbell). The screen names them: white plays, grey is out |
| KNOB1 | TEMPO |
| KNOB2 | LEVEL |
| KNOB3 | BALANCE: from the dark drums to the bright ones |
| KNOB4 | EXTRAS: the level of the tambourine, guiro and quijada |

**Parts out.** A busy rhythm is mostly its top: the Beguine has forty-seven hits a bar, and thirty-one of them are
the hi-hat, the short bongo and the claves. Take HATS and HIGH out and its bottom plays alone: the bass drum, the
conga and the long bongo. The machine this is after had no such switches (its own way to the bottom is BALANCE,
turned down); these are the module's. They are kept with the scene. Scene 3 starts with HIGH out.

**Two rhythms at once.** Hold a rhythm's key and press another: the two play together, their hits on the same drum
voices, as when two keys of the machine this is after are held down (the trick those records used). More keys add
the same way. A key pressed by itself goes back to one rhythm. Both keys take the lever's side, A or B. The rhythms
by key are in [the lists](#the-rhythms).

A rhythm in three (Slow Rock, March 6/8, the waltzes) sets the bar for everything held with it: twelve steps, as the
machine's counter does. A four-four rhythm held with one loses its last four steps. Scene 6 starts with Slow Rock
and Rock 2 held together this way (lever B, keys 6 and 7); lever A on the same two keys is Bossanova and Rock 1.

## Chords (SEQ)

![The CHORDS page](docs/manual/chords.png)

The row of boxes is the scene's chords. The one playing is lit while the scene runs.

| Control | |
| --- | --- |
| SELECT | move to a chord |
| ALGORITHM | move to a chord too. In a BACKING scene: BARS, one or two for every chord, from the next bar line |
| KNOB1 | ROOT: its note |
| KNOB2 | KIND: none, MIN, MAJ, MIN7, MAJ7, SUS2, SUS4, 5TH, MIN9, ADD9 |
| KNOB3 | OCTAVE: the strings' octave, 0 .. 4 |
| KNOB4 | STRINGS: their level. In a BACKING scene: BASS, the pattern this chord's bass plays, A to D (the strings' level is on FX's MIX page) |
| REC | LATCH: while it is lit, the keys set the chosen chord. One key is its root (a minor chord if there was none). Hold a chord's keys and it is read whole |

An AMBIENT scene plays all eight, two bars each. A BAND scene plays as many as its bass sequence has links (two or
four); the rest are grey. A BACKING scene plays the first four.

MIN9 and ADD9 are played with four notes: root, third, seventh and ninth; root, third, fifth and ninth.

**A chord from the keys.** With REC lit, hold the notes of a chord in any order and any inversion: C E G is C MAJ,
and so is E G C. The module knows the ten kinds in the list; a seventh or a ninth may be played without its fifth.
Keys that make none of them set the lowest key as the root and leave the kind. Stopped, you hear the chord on the
strings. Then SELECT to the next chord.

## Steps (SEQ twice)

![The STEPS page](docs/manual/steps.png)

This is a step sequencer for your own notes. Each AMBIENT and BAND scene has four sequences, **A to D**, of sixteen
steps each. They play on the lead's sound, in time with the scene, and you can still play the keys over them. (In a
BACKING scene SEQ twice is [the bass](#the-bass-of-a-backing-seq-twice) instead, and SEQ three times its sections.)

**To write one:** press the keys. Each key writes its note at the blue box and moves on to the next step; **ARP**
writes a rest. Then turn **KNOB4** to ON and press **PLAY**. The orange box is the step playing.

| Control | |
| --- | --- |
| the keys | write a note at the cursor and move on (you hear it) |
| ARP | write a rest and move on |
| SELECT | move the cursor to a step |
| ALGORITHM | which sequence: A, B, C or D |
| KNOB1 | NOTE: the step's note, a semitone a click |
| KNOB2 | TIE: joined to the step before. The same note is held on (shown as =); another note is slid to |
| KNOB3 | STEP: how long a step is, for this sequence: 1/16 (the sequence is one bar), 1/8 (two bars) or 1/4 (four) |
| KNOB4 | SONG: ON and the sequences play; OFF and the lead is yours alone |

Turning SONG on for the first time puts the sequence you are on into the song, so one sequence simply loops. In an
AMBIENT scene your sequences take the place of the lead's own phrase.

The sequence plays whatever the lead's sound is: choose it on the [LEAD](#lead-glo) page. A sound that plays one
note at a time (the ARP 2600's) is shared between the sequence and your keys; the Synthex's and the harmonic voice's
play both.

## The bass of a backing (SEQ twice)

![A backing's bass page](docs/manual/bassline.png)

A BACKING scene's bass plays a pattern of sixteen steps (a bar of sixteenths), twelve (a bar of eighth triplets:
12/8) or eight (half a bar), round and round, on whatever chord is sounding. There are four patterns, **A** to
**D**; the factory's line is A, and the others are empty until you write or copy into them. Each chord plays the
one its BASS on the CHORDS page names (A unless you say otherwise), so a figure can be written for one chord and
another for the next. A section can swap A and B (its fifth white key).

**To write one:** press the keys. Each key writes its note at the blue box and moves on to the next step; **ARP**
writes a rest. **Hold a key and press ARP**: the step after it is the same note held on (a tie, shown as =);
ARP again while the key is still down, another. You can do it while the scene plays: a step you write is heard the next time the pattern comes to
it, and nothing else stops. With the scene stopped, each key you press is heard on the bass.

**To play it in:** press **REC** (it lights), then PLAY. Now a key is written where the bar is at that moment, to
the nearest step, and the cursor stays where it was. What was on the other steps stays. REC again ends it.

**The notes follow the chords.** The screen names the notes as they sound on one chord: the one playing now or,
stopped, the one under the cursor of the CHORDS page. A note of that chord is kept by its place in it. Write an E
over A MIN9 and it is kept as the fifth, so it is a C when F MAJ7 plays. A note that is not in the chord (a B over
A MIN9) is kept as so many semitones over the root, and moves with the root. The line under the boxes says which:
`5TH OF A MIN9`, or `+2 OVER A MIN9`.

**Which key is which.** Counting from the left of the keyboard, the first key of the chord's root is the root, at
the bass's own pitch. The keys to its right go up two octaves from there. The keys to its left are under the root:
the B flat and the G left of C are the B flat and the G under it (`5TH UNDER C MIN`, `-2 UNDER C MIN`), and they
move with the chord as the notes over it do.

| Control | |
| --- | --- |
| the keys | write a note at the cursor and move on (with REC lit and the scene playing: where the bar is) |
| ARP | write a rest and move on |
| SELECT | move the cursor to a step |
| ALGORITHM | the pattern: A to D. The page's name says which; it shows a chord that plays it |
| KNOB1 | NOTE: the step's note, a semitone a click. One click under the root is a rest; further down, the octave under the root |
| KNOB2 | MARK: nothing, TIE (joined to the step before: the same note is held on, shown as =; another is slid to), ACCENT (played harder, shown in cream), or BOTH |
| KNOB3 | GATE: how long the bass's notes last, 10 to 100 percent of a step. One value for all four patterns |
| KNOB4 | STEPS: 8, 12 or 16. Twelve are eighth triplets, laid out on the page a beat (three) at a time; SWING is for sixteen. An eight-step pattern plays twice a bar; steps past the length are kept, dimmed |
| OCT− | take the last change back. Changes made within two seconds of each other go back together. Again: forward |
| OCT+ | copy A into this pattern (on A: B), with its length |
| REC | play it in (above) |
| SEL | solo the bass; again brings everyone back |

The orange box is the step playing, when the pattern on the page is the one that plays. The patterns are kept with
the scene (see [saving](#saving)). A BACKING scene has no sequences or song of the lead's: the lead is left to your
hands.

## Sections of a backing (SEQ three times)

![The SECTIONS page](docs/manual/sections.png)

Here you say what INTRO, MAIN, LIFT and OUTRO are in this scene, and whether they follow one another by
themselves.

**A section.** SELECT moves the blue frame to one of the four (the orange name is the one playing). The white
keys from the left switch its parts in and out:

| White key | |
| --- | --- |
| 1 .. 4 | STRINGS, BASS, DRUMS, AIR (the wind and the effects box): in or out |
| 5 | the bass's pattern: as the chords say, or A and B swapped |
| 6 | HOLD: the section stays on the first chord, with its pattern, instead of going round the four |
| 7 | the tambourine: on or off |

KNOB1 is the section's **ENERGY**, -60 to +60: the drums' and the bass's level and how open the bass is, on top of
the scene's. A section you have touched is yours from then on (its name turns white); the others stay the
factory's. What you change in the section that is playing is heard at once.

**The order.** A row of up to eight entries, each a section and how many times it goes round the chords:
`I1 M4 L2 M2 O1` is INTRO once, MAIN four times, LIFT twice, MAIN twice, OUTRO once, and then from the start
again. KNOB2 moves along the entries, KNOB3 sets an entry's section (or "-": the first "-" ends the order), KNOB4
how many times, 1 to 16. A held section counts in chords' lengths, not rounds: with two bars a chord, `I1 M3` holding
both is two bars of INTRO and six of MAIN, and the LIFT after them starts on the first chord. **ALGORITHM** switches the order on and off. On, PLAY starts with its first entry and the
sections change by themselves on the bar line; the orange box is the entry playing. Ask for a section by hand
(the PLAY page, an SMK-37's pads or < and >) and the order waits until the next PLAY.

| Control | |
| --- | --- |
| SELECT | the section to change |
| the white keys | its parts (above) |
| KNOB1 | its ENERGY |
| KNOB2, KNOB3, KNOB4 | the order: the entry, its section, how many times |
| ALGORITHM | the order on and off |
| OCT− | take the last change back; again: forward |
| SEL | the whole arrangement as the factory has it: both bass patterns, the sections, the order. OCT− brings yours back |

## A backing of your own

Scene 16, BLANK, has nothing in it. From there, without stopping to think about pages:

1. **SEQ**, then **REC**: hold the keys of your first chord. **SELECT** one click, the next chord; four in all.
   **REC** again when they are in. (ALGORITHM: one bar or two for each chord.)
2. **SEQ** again: the bass. Press keys, one a step; ARP for a rest. Or REC and PLAY, and play it in.
3. **LFO**: hold a white key for a rhythm, add a second while it is held.
4. **PLAY**. Everything can be changed while it runs.
5. **SEQ** a third time: take the bass and the drums out of INTRO and OUTRO (SELECT the section, the second and
   third white keys), and switch the order on if you want the sections to follow by themselves.
6. **GLO**: the lead is yours. **GLO** again: the four knobs to build it up and bring it down.
7. **SAVE**.

Any of the other backings (6 to 10, and 15) can be changed the same way: a factory scene is where you start from.

**An example in 12/8: the opening of Oxygène IV (1976).** The following steps recreate the opening from BLANK.
`tools/part_iv.py` contains the panel sequence used by the native playback test.

Oxygène Part IV (1976), composed by Jean-Michel Jarre. Independent play-along arrangement.

1. **SEQ**, **REC**: C minor (C, E flat, G), SELECT, C minor again, SELECT, G minor, SELECT, F. **REC**. KNOB3 one
   click up: the strings an octave higher.
2. Still on CHORDS: KNOB4 (BASS) of F to **C**, of G minor to **B**. The C minors keep A.
3. **SEQ**: the bass. KNOB4 one click down: **12** steps. Pattern A, over C minor: C held for two (C, then ARP with
   it still down), C, B flat held for two, C held for three, G, B flat held for two, G. The B flat and the G are
   the keys left of the first C. KNOB3 (GATE) to 75.
4. **ALGORITHM** to B, 12 steps: D held, D, C held, D held for three, D, C held, B flat: the G minor over its D.
   **ALGORITHM** to C, 12 steps, over F: the F an octave up held, F, E flat held, C held for three, F, E flat held, C.
5. **LFO**, **OCT+** (lever B), then **D** for **SLOW ROCK**. Switch off **HIGH** with the upper B flat to mute its cowbell. Turn on
   tambourine (**F sharp**) and quijada (**B flat**), set BALANCE to **60** and EXTRAS to **30**, and bring
   the drums' LEVEL to **75**. KNOB1: tempo **126** (a beat is the 12/8's dotted quarter). **ENV**: TWIN SAWS for the bass.
6. **EDIT** opens STRINGS. Turn up the phaser and set ATTACK to **91**. Press **FX** to open MIX and set
   STRINGS to **55**. Press **FX** again to open PARTS. Set WIND to **20**, COLOUR to **35**, and FX BOX
   to **40**. Hold **FX** and turn **KNOB4** to bring the box's phaser to **2**.
   Press **FX** again and select **TRIPLETS**. It repeats C4 in triplets with the bass in MAIN and follows the
   chord roots in LIFT. The opening two bars have only the wind.
7. **SEQ** to SECTIONS. INTRO: the strings out, **HOLD** (the sixth white key), leaving the effects layer. MAIN: the
   strings out, HOLD: the bass and drums. LIFT: turn the section's extra tambourine off and set ENERGY to 0.
   The order is `I1 M3 L16`, ALGORITHM on.
8. **GLO**. Turn ALGORITHM one click left from SOFT LEAD to **100 SWELL LEAD**. Its two slightly detuned saws swell
   as the filter and amplifier envelopes open. **OCT−**, **SAVE**. **PLAY**: two bars of wind, six of bass and drums, and at bar 9 the strings and the
   four chords. The tune is yours: C, G, E flat, G, C (twice), B flat, A, G, A, D, then A, G, F, C, twice.

**Upload the Part IV scene over USB MIDI.** Download [oxygene-iv.orrery](https://github.com/joakimeriksson/orrery-fm1/releases/download/v2.1.0/oxygene-iv.orrery)
for either the FM-1 or SMK-37. Connect the instrument over USB, select ORRERY 2.1 and stop playback.
From the fm1-dock checkout, send the file using the path to your download.
Oxygène Part IV (1976), composed by Jean-Michel Jarre. Independent play-along arrangement.

```sh
uv run --with python-rtmidi tools/dock.py send /path/to/oxygene-iv.orrery
```

The upload opens a preview in slot **16 BLANK** on the LEAD page with **100 SWELL LEAD**. On the SMK-37,
press **SEQ PLAY** between **SEQ** and **SEQ REC**. With **OPTIONS → PADS** set to **NOTES**, the far-right
pad in the bottom row (pad **8**) also starts and stops the backing.
The backing opens with two bars of wind. **SAVE** keeps the scene in slot 16 and replaces any previous saved
arrangement there. Selecting another setup discards the preview.

## Song (SEQ three times)

![The SONG page](docs/manual/song.png)

The song is the order your sequences play in: up to sixteen slots, each one sequence played through once, then round
again from the first.

| Control | |
| --- | --- |
| SELECT | move to a slot |
| KNOB1 (or ALGORITHM) | the slot's sequence: A, B, C, D, or "-" |
| KNOB4 | SONG on and off, as on STEPS |

The first "-" is the song's end: what comes after it is not played. The screen says how many bars the song is, and
the orange box is the slot playing. A slot lasts as long as its sequence (one, two or four bars), and a change of
sequence always lands on a bar line.

## Mix (FX)

![The MIX page](docs/manual/mix.png)

| Control | |
| --- | --- |
| KNOB1..4 | the levels of the strings, the lead, the bass and the drums |
| ALGORITHM | REVERB: how much of the strings (and a band's parts) goes to the hall |
| SELECT | MOTION: how far the slow filter sweeps move the sound by themselves. In an AMBIENT scene the strings' level also swells, down and back once every four bars: a little at 50, to a quarter of the fader at 100, not at all at 0 |

If the screen says CLIPPING, lower the levels.

## Parts (FX twice)

![The PARTS page](docs/manual/parts.png)

This page is the background: the wind and the effects box.

| Control | |
| --- | --- |
| KNOB1 | WIND: its level. It blows while an AMBIENT scene plays |
| KNOB2 | COLOUR: the wind from low to high |
| KNOB3 | FX BOX: the level of the box's sounds |
| KNOB4 | L.ECHO: how much of the lead goes to the echo |
| ALGORITHM | the lead's own reverb. (The screen does not show its value) |
| SELECT | FX SPEED: how fast the runs below go, −4 slow .. +4 fast |
| SEL button | the background, round: nothing, the box's run up each chord, the lead's own phrase (HARP, LONG TONES, BELLS, CALLS), or run and phrase together. AMBIENT scenes only. It stops the scene: press PLAY again |

The last line shows the two phasers (see [FX held](#fx-held-the-sweep-and-the-phasers)).

**The keys play the effects box here.**

- The white keys, from the lowest: RISE, FALL, ARC (up and back), SPARKLE, DROPS UP, DROPS DOWN, METAL FALL, BUBBLE
  RISE, then the same again higher. Each is a run through the chord's scale from that key.
- The first F#: a gust of wind while you hold it.
- The other black keys: one sound each, round: DROP, PING, BUBBLE, CHIRP, METAL, ZAP, WHISTLE, GULL, TWITTER, BLEEPS,
  WHOOSH, SURF, THUNDER.

## Effect sequence (FX three times)

![The FX SEQ page](docs/manual/fxseq.png)

This is what the effects box plays by itself: up to sixteen events over sixteen bars (eight in a BAND scene). The
line across the screen is the time; each mark is an event, higher for a higher note, in its sound's colour.

The quick way: **ALGORITHM** picks a ready pattern (DROPLETS, RAIN, BIRDS, STORM ... all in [the lists](#the-effect-patterns)).
It says YOURS once you change an event.

In BACKING scenes, **TRIPLETS** pulses on the chord's root in the C4 octave, emphasizing the octave above it on
triplet steps 3, 5, 7, 10 and 12. It enters with the bass layer and follows chord changes. Set its level on PARTS.

To edit an event:

| Control | |
| --- | --- |
| SELECT | move to an event (1 .. 16). You hear it as you land on it |
| KNOB1 | WHEN: bar and eighth (1.7 is bar 1, the seventh eighth) |
| KNOB2 | SOUND: none ("--", a free slot) or one of the thirteen |
| KNOB3 | NOTE. A key sets it too |
| KNOB4 | CHANCE: how often it plays, in percent |
| ARP | how it is played: ONCE, or as a run UP, DOWN, ARC or SPARKLE |
| SEL | solo the effects box, to hear only this |

If the page says FX BOX LEVEL IS 0, raise KNOB3 on PARTS.

## Echo and hall (FX four times)

![The ECHO page](docs/manual/echo.png)

| Control | |
| --- | --- |
| ALGORITHM | TIME: OFF, 1/16, 1/8, dotted 1/8, 1/4, dotted 1/4, 1/2 of the tempo |
| SELECT | HALL: the reverb's room, ROOM to ENDLESS |
| KNOB1 | FEEDBK: how many repeats |
| KNOB2 | TONE: dark repeats to bright |
| KNOB3 | STRINGS: how much of the strings goes to the echo |
| KNOB4 | LEAD: how much of the lead |

The bass and the drums never go to the echo.

## FX held: the sweep and the phasers

Hold **FX** and turn a knob, on any page. (If you turn nothing, letting go changes the page as usual.)

On the **SMK-37**, hold the physical **FX** button and turn **K5**, the fifth knob from the left, to darken or
open the entire mix. **K6** sets resonance. The LEAD and MIX screens show the shortcut.

| With FX held | |
| --- | --- |
| KNOB1 | a low-pass filter over everything: turn it down to close. The top of the screen says SWEEP |
| KNOB2 | that filter's resonance |
| KNOB3 | the lead's phaser, 0 (off) .. 10 |
| KNOB4 | the effects box's phaser, 0 (off) .. 10 |

The PARTS page shows the two phaser values on its last line. The strings have their own phaser on the STRINGS page.

## STUDIO (HOME)

Press **HOME** briefly and ORRERY opens STUDIO: the band as it plays now, every part of it editable from the
panel. Every sound's every parameter, the patterns of all five tracks step by step, the mix, the inserts, the echo
and the hall, the master filter. What you change is heard at once (a pattern's length or division at the next bar
line), and nearly all of it can be taken back. Press **HOME** briefly again to return: the scene is as you left
it, stopped, and what you changed in STUDIO stays in STUDIO for the next visit (on the same scene). Switching the
FM-1 off loses it unless you [save the project](#saving-a-studio-project).

While STUDIO is open, the scene's own movement waits: its chord changes, sections, sweeps and gestures. The band
plays the patterns that were playing, round and round, until you launch others.

![STUDIO's LIVE page, the band running](docs/manual/studio-live.png)

The top line is STUDIO and the page, then the tempo (with a **\*** before it while the project has changes that
are not saved) and what the transport does: BPM stopped, RUN playing, ENTRY
in step entry, ARMED, COUNT and REC through a recorded pass. The second line is the bar and beat and the pattern
the keys' track plays (A>B: B waits for the bar line), or while a song plays its section, the bar in it and the
section next (NEXT! when you asked for it, END at the last); then what the last control did: EDITED, UNDONE, or
why it was refused.

| Control | In STUDIO |
| --- | --- |
| **EDIT**, **GLO**, **ENV**, **LFO** | the STRINGS, LEAD, BASS and DRUMS sound; **LFO** again the effects box's |
| **SEQ** | the steps of the bass; **SEQ** again the next track's |
| **FX** | round: MIX, INSERTS, RETURNS, MASTER. Held, **KNOB1** and **KNOB2** are the master filter's cutoff and resonance on any page |
| **SEL** | the next row of knobs. **Held** (more than half a second): LIVE. While it is held the keys are the shortcuts below |
| **PLAY** | start and stop (on SONG: the song). **ARP** held with **PLAY**: the song from its section edited. **HOME** held with **PLAY**: every note off |
| **ARP** | the song (SONG). In step entry: a rest |
| **REC** | on the steps: step entry when stopped, a recorded pass while the band plays, or the EDIT row's operation; on SONG: a section added, or the EDIT row's operation; on a sound's page: the sound as you found it, and back |
| **SAVE** | save the project to its slot (stopped; while the band plays it is saved when you stop). **SEL** held with **SAVE**: PROJECTS (the saved projects: save as, load, erase, name) |
| **HOME** briefly | back to the scene |

**The keys while SEL is held** (the screen shows the map): keys 1 to 5 mute the bass, lead, strings, drums and
box, keys 6 to 10 play one of them alone, and keys 11 to 26 launch the patterns, four a track for the first four
tracks (11 to 14 the bass's A to D, and so on), at the next bar line. Let go of SEL and nothing else happens.

### LIVE: the four macros

LIVE is the page STUDIO opens on: for playing over the band while it loops. The keys play the track **SELECT**
picks (its name is lit; **PRESETS** is its level), **ALGORITHM** the tempo, and **KNOB1..4** are the four macros:
each moves several things at once from where the project has them, five steps a click from −50 to +50.

| Knob | Macro | What it moves |
| --- | --- | --- |
| KNOB1 | **INTENSITY** | the drums' level (half again at +50, half at −50), the bass's and the box's half as far, the strings' an eighth the other way |
| KNOB2 | **MOVEMENT** | the strings' ensemble (the Eminent's ENSEMBLE, the ensemble's ENS: a quarter of its range at ±50), the bass's LFO to its filter (an eighth), and the box's phaser: its depth (a quarter) and, half as far, its rate (the phaser is heard only where the scene has it switched in) |
| KNOB3 | **BRIGHTNESS** | the bass's cutoff (the 2600's CUTOFF), the strings' TONE when they are the ensemble (15 % of the range at ±50), and the inserts' filter cutoff: the strings' warm filter (20 %). Never a resonance |
| KNOB4 | **SPACE** | the lead's and the strings' sends to the hall (half of full at ±50) and, half as far, to the echo; the echo's feedback a quarter as far, never past 75 % by this |

The lead's own sound is never moved, its instrument nor its phaser: you play it (SPACE moves only how much of it
goes to the hall and the echo, as PERFORM's does).

MOVEMENT is strongest down: the factory scenes' strings already have the Eminent's ensemble full, so turning MOVEMENT up
cannot add to it. Up, it moves the box's phaser where the scene has one switched in (scenes 1, 3, 6, 7, 9 and 10) and
the bass's LFO to its filter, which is heard only if the bass's sound has its LFO running (BASS sound page, LFO row:
RATE above 0).

A macro never changes the project's own values: the knobs on the sound and MIX pages still show the project's, and
what you set there is what the macro moves from. At 0 a macro sends the project's values exactly. Turning a macro is
not an edit (UNDO does not take it back; but UNDO right after a load goes back to the project before it, macros and
all, as it does with the mutes), and it is kept with the project: **SAVE** saves the macros as they are, and loading
brings them back. A turn counts as a change: the **\*** shows until you save, even if you turn back. **REC** on LIVE
puts all four back to the values last saved (or 0, if the project was never saved); a value that differs from them
is lit. A step that locks a value (the LOCK row) plays that value, not the macro's.

INTENSITY down raises the strings a little while the rhythm falls back, so the whole may not sound quieter: the band
grows calm rather than thin. On the SMK-37, K5 to K8 are KNOB1..4.

### A part's sound (EDIT, GLO, ENV, LFO)

![The bass's sound in STUDIO](docs/manual/studio-sound.png)

All of the instrument's parameters, four at a time: **SELECT** (or SEL) chooses the row, **KNOB1..4** turn the
four. **ALGORITHM** changes the instrument: the lead's 2600, Synthex and HARMONIC, the strings' Eminent and
ENSEMBLE (the bass, drums and box have one, and say so). **PRESETS** loads one of the instrument's presets. A value
that is played rather than kept (the effects box's KIT SOUND) shows LIVE. The keys play the part.

Under the row is the sound's number and name: the preset it is, with a **\*** when you have changed it, or FROM and the
nearest one when it is far from them all.

**REC** puts back the sound as it was when you opened the page; **REC** again brings yours back, so you can compare the
two while the band plays. Opening the page again (its button) makes the sound you have now the one to come back to;
so does editing another instrument on that part.

**SEL** held with **REC** copies the sound to the other part that plays the same instrument: the bass's 2600 sound to
the lead, or the lead's to the bass. An edited sound is kept in the project ([SAVE](#saving-a-studio-project)); there
is no list of your own sounds to share between projects.

The ARP 2600's rows (the bass, and the lead's first instrument):

| Row | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- |
| FILTER | cutoff | resonance | KEYTRK: how far it follows the keys | drive |
| FILTER ENV | attack | decay | sustain | release |
| AMP ENV | attack | decay | sustain | release |
| OSC 1 | wave | octave | pulse width | level |
| OSC 2 | wave | octave | detune (50 is none) | level |
| MIXER | the sub's level | noise | ring modulator | sync: oscillator 2 to 1 |
| LFO | wave | rate | to pitch | to pulse width |
| MOD | ENV>F: filter envelope to cutoff | LFO>F: LFO to cutoff | S&H>F: sample and hold to cutoff | ENV>P: filter envelope to oscillator 2's pitch |
| PLAY | glide | accent | level | |

### Steps (SEQ)

![The bass's steps in STUDIO, running](docs/manual/studio-steps.png)

Sixteen steps of the pattern on the screen and on the first sixteen keys: a lit key has a note, and while the band
plays the step it is on goes dark (or glows, on a rest). Press a key to put a note on that step (the last one you wrote) or take it off; the step becomes the
cursor, which **SELECT** also moves. **OCT−** and **OCT+** show the next sixteen of a longer pattern. **PRESETS**
chooses the pattern (A to D), **ALGORITHM** its division (a 32nd to a bar, or eighth triplets). **SEL** goes
through the rows of knobs (the row stays when **SEQ** goes to the next track's steps):

| Row | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- |
| NOTE | pitch (on drums: the sound) | gate (on drums: that sound's hit) | velocity | chance |
| CHORD (chord patterns) | the chord's kind (major, minor, sevenths, sus, fifth, ninths) | its 2nd tone an octave up | its 3rd | its 4th |
| FLAGS | tie | slide | accent | |
| LOCK | a parameter | its value on this step | clear the lock | |
| PATTERN | length | swing | transpose | mode: notes, chords or drums (clears it) |
| EDIT | copy, paste, clear, half, double, undo: **REC** does it | | | |
| RECORD | a pass: OVERDUB (adds) or REPLACE (clears the pattern's steps first) | its count-in: none, one or two bars | the gate step entry writes | what runs |

**Step entry:** stopped, **REC** on the steps, then play: each key (or a chord, keys pressed together) goes into the
step under the cursor and the cursor moves on. **ARP** writes a rest, **OCT+** a tie, **OCT−** takes the last step
back. **REC** again ends it.

**Recording while the band plays:** **REC** on the steps arms the track's pattern (the RECORD row sets how). After
the count-in (from the next bar line; **REC** blinks with the beats, the top line says COUNT) the pattern plays once
from its first step and what you play is written into it: each note on the step nearest to where you played it,
as long as you held it (held past the next step, the steps after it are tied), a chord on a chord pattern, the
drum sounds on drums. The top line says REC; at the pass's end it says PASS WRITTEN, and **REC** ends it sooner, as do stopping
(or a song's end), leaving the steps or the track, another pattern (**PRESETS**) or a launch on that track. **SEL**
held during a pass is only the shortcuts (no LIVE).
If another pattern of that track plays, this one is launched at the next bar line first. The whole pass is one
step back: the EDIT row's UNDO with **REC** (again: redo).

### The song (ARP)

![The song in STUDIO, playing](docs/manual/studio-song.png)

A song is up to 32 sections played in order; each is 1 to 64 bars and says, for the bass, lead, strings and drums,
which pattern (A to D) starts at its first bar, HOLD (what played goes on) or REST (silent), with a transpose and
which of the four are muted. The effects box goes on through the whole song. The list shows four sections about the
one you edit: its patterns (H a HOLD, - a REST, a small letter a muted part), bars and transpose; while the song
plays > marks the section playing and * the next.

**SELECT** chooses the section, **SEL** the row; **REC** adds a section (a copy of the one edited, after it; the
first is A A A A, 4 bars), or on the EDIT row does its operation. A section deleted or put in before the one
playing does not change what plays: the song goes on from that section, in its new place.

| Row | KNOB1..4 | ALGORITHM | PRESETS |
| --- | --- | --- | --- |
| SECTION | the bass's, lead's, strings' and drums' pattern: A..D, HOLD, REST | bars | transpose |
| MUTES | the four parts muted or playing | the song loops or ends | |
| EDIT | KNOB1: add (after), insert (before), delete, undo: **REC** does it | | |

**PLAY** on SONG plays the song from the section you edit (**ARP** held with **PLAY** does it from any page); at
its end, if it does not loop, the band stops. While it plays, keys 1 to 16 are the sections: the one you press
plays next, from the next bar line (its key blinks until it does; the one playing is bright). A section you edit
while the song plays is heard the next time it comes round. **PLAY** elsewhere plays the patterns without the song.

### MIX, INSERTS, RETURNS and MASTER (FX)

![STUDIO's MIX page](docs/manual/studio-mix.png)

**MIX**: **SELECT** the track; its level, pan and sends to the echo and the hall. **INSERTS**: the effect in a
track's slot (**SELECT** the track, **ALGORITHM** the slot), all its parameters, and **PRESETS** switches it in or
out. The strings have the warm filter, the lead and the box a phaser each; the other slots are empty and stay so.
**RETURNS**: the echo's and the hall's parameters, then the four parts' sends to it. **MASTER**: the master filter.

![The lead's phaser on INSERTS](docs/manual/studio-inserts.png)

### What STUDIO keeps within

The FM-1 plays the whole band in real time, and STUDIO keeps to what has been measured to fit. When it refuses,
the second line says why:

- **DRUMS: 6 SOUNDS MAX (CPU)** and **DRUMS: 5 HITS A STEP (CPU)**: a drum pattern uses at most six of the kit's
  sounds and five on one step (the densest of the built-in rhythms). A pattern of the scene's that already has
  more keeps what it has.
- **STRINGS: 4 VOICES (CPU)**: the keys play four string notes at most, and none while the strings' own chord
  pattern plays (mute it, or stop, to play the strings by hand). The note is still written in step entry.
- **DRUMS: 6 SOUNDS A BAR (CPU)**: played by hand, the drums add sounds up to six in a bar with their pattern's.
- **CHORDS: NO OVERLAP (CPU)**: a chord may sound past its step only into a rest or a tied step, not into the
  next chord. Swung, the short steps are shorter: at swing 70 a chord's gate is at most 60 %, and swing cannot be
  raised past what the chords' gates allow.
- **BOX: ONE SOUND A STEP (CPU)**: the effects box's patterns stay note patterns (one of its sounds a step).
- **NONE: THE GRAPH IS FIXED**: a slot without an effect cannot be given one.

### STUDIO on an SMK-37

On an SMK-37, STUDIO opens with a short press of **PATCH** (its HOME). The buttons and knobs are the FM-1's (the
[SMK-37 section](#on-an-smk-37) says which is which: K2 is SELECT, K3 ALGORITHM, K4 PRESETS, K5 to K8 KNOB1 to 4),
and the pads, faders and the SMK-37's own buttons have these jobs:

| SMK-37 | In STUDIO |
| --- | --- |
| **pads** on the steps (SEQ) | the sixteen steps shown: the bottom row steps 1 to 8, the top row 9 to 16 (OCTAVE- and OCTAVE+ the sixteen shown). A pad does what the step's key does: a rest becomes a note, a note a rest |
| **pads** on SONG | the sections, as the keys do |
| **pads** elsewhere (LIVE, PROJECTS and the rest) | bottom row: 1 to 5 mute the bass, lead, strings, drums and box; 6 everyone back (no mutes, no solo); 7 undo; 8 PLAY. Top row: 9 to 12 the edited track's patterns A to D from the next bar line; 13 the edited track alone (solo); 14 and 15 the track before and after; 16 the edited track's steps |
| **pads** in step entry or a recorded pass | nothing (the screen says PADS WAIT FOR THE PASS): the keys are the notes, and an edit then would be taken back with the pass |
| **faders** | the levels of the strings, the bass, the drums and the effects box, as in PERFORM. One move of a fader is one undo (a fader left still for over half a second, or another fader, starts a new move). In step entry or a pass they wait, as the pads do |
| **<** and **>** | SELECT one step back or on (the step, the row or the track, as on the page) |
| **KNOB BANK** | LIVE, and back to the page you were on. Lit on LIVE |
| **FADER BANK** | nothing in STUDIO: the faders are always the levels |

![STUDIO's steps on an SMK-37: the top row lit where steps 9 to 16 have notes](docs/manual/studio-smk37.png)

The Dock lights only the top row of pads, in two colours, so the lights show half of what the pads do: on the steps,
steps 9 to 16 (blue a note, amber the step playing); on SONG, sections 9 to 16 (amber the one playing); elsewhere,
the edited track's patterns (amber the one playing, blue the one waiting for the bar line; stopped, blue the one that
will play) and its solo. The pad lights need a
Dock that has them (fm1-dock 1.1.3 or later); on an older Dock the pads work and stay dark.

The pads need the Dock's **OPTIONS → PADS** set to **NOTES** (the setting PERFORM uses too). They are plain MIDI
(notes 36 to 51 on channel 10, the faders CC 70 to 73), so another controller does the same on an FM-1; on the steps
and SONG pages note 43 is a step or a section, not PLAY.

A track muted with a pad (or with SEL and a key) stops its notes. When it comes back, a note or chord that is held
sounds again at its next step: a chord held for two bars can take two bars to return.

The screen stays as it is while the band plays (as everywhere in ORRERY on the SMK-37); the buttons, knobs, pads,
faders and lights still work, and the screen catches up when you stop. STUDIO on the SMK-37 has been tried in
fm1-emu's SMK-37 model, not yet on a keyboard.

## Saving

- **The scene you are in is kept by itself**, with its sequences and song, or its bass patterns, sections and order
  if it is a backing. Two seconds after any change the module stores where you are, so the unit comes back as you
  left it.
- **Changes to the other scenes last until power-off** unless you press **SAVE**, which stores all sixteen, each
  with its sequences. While something is not stored that way, the screen's second line says **NOT SAVED YET**.
- There is no way on the panel to get a factory scene back once you have saved over it.

### Saving a STUDIO project

STUDIO keeps its projects in flash, apart from the scenes: everything STUDIO edits (five tracks of patterns, the
song, the sounds, the mix and the effects, the tempo, the macros and the project's name). There are six places for
them, **slots 1 to 6**, on the PROJECTS page.

- **SAVE** in STUDIO stores it. With the band stopped the second line says SAVING, then SAVED; the sound stops
  for about a tenth of a second while the flash is written. While the band plays, SAVE says **STOP TO SAVE** and
  nothing is interrupted: the project is saved when you stop (STOPPED: SAVING). During a recorded pass or step
  entry, end it first. The **\*** before the tempo goes once it is saved. (On an SMK-37 the screen waits while the
  band plays, so you see STOPPED: SAVING when you stop.)
- **SAVE** saves to the slot the project came from (slot 1 until you load or save another).
- **SEL held with SAVE** opens **PROJECTS**, and closes it again (a short **SEL** closes it too, back to the page
  you were on):

  ![STUDIO's PROJECTS page](docs/manual/studio-projects.png)

  | PROJECTS | |
  | --- | --- |
  | **SELECT** or **PRESETS** | the slot (**>**); **\*** marks the one the project is from. Each line says the name saved there ((NO NAME) if it has none), or (EMPTY), (DAMAGED) or (NEWER ORRERY). Slot 1 shows (EMPTY) also when the dock's own check of its flash fails |
  | **SAVE** | saves the project in that slot (save as). Over another project it asks first: **SAVE OVER IT? SAVE AGAIN** |
  | **REC** | loads that slot, with the band stopped (**STOP TO LOAD** otherwise). With unsaved changes it asks first: **UNSAVED: REC AGAIN TO LOAD** |
  | **SEL + REC** | erases that slot, after **ERASE IT? SEL+REC AGAIN**, with the band stopped. Slot 1 is not erased: save over it |
  | **KNOB1** | which letter of the name (AT) |
  | **KNOB2** | that letter: a space, A to Z, 0 to 9, - and . (a name is an edit: UNDO takes it back). A name with other letters (one made on a computer) has them turned into spaces when you change it |
  | **FREE** | how many of the dock's banks a save could still take |

  A question waits four seconds for its second press on the same slot; another button, moving SELECT, or closing
  PROJECTS cancels it. On PROJECTS, holding SEL does not open LIVE: SEL is held there for its chords. Erasing the
  slot the project is from leaves it unsaved (the **\***).
  **UNDO** (on the steps' EDIT row) after a load goes back to the project you had before loading.
- **Slots 2 to 6 share the dock's flash with every other synth.** The dock has nine banks for all of them: ORRERY's
  scenes take two and slot 1 one. A save into an empty slot when none is left says **NOT SAVED: THE DOCK IS FULL**:
  erase a slot you no longer need (or another synth's banks, with fm1-dock's tools). A synth removed from the
  dock leaves its banks free for anyone.
- Nothing loads by itself. After switching on, STUDIO opens on the scene as always, and nothing plays until you
  press PLAY.
- If the save cannot be read, the project you have stays and the line says why: **NONE SAVED (OR DAMAGED)**
  (nothing saved, or the flash's own check failed), **SAVED ONE DAMAGED: KEPT** (it did not pass the project's own
  checks), **SAVED BY A NEWER ORRERY**, or one of the reasons in [What STUDIO keeps within](#what-studio-keeps-within)
  if it would ask more of the FM-1 than this scene allows. A load that is refused also loses the undo.
- **NOT SAVED: SAVE AGAIN** means the flash did not take it (the dock says NOT SAVED too); the **\*** stays.
- **No older copy.** A save writes over what that slot held. If the power goes during a save, that slot's project
  is lost (it shows as (EMPTY) or (DAMAGED)); the one in STUDIO is still there until you switch off, so save
  again.

### Backing up to a computer

fm1-dock copies a synth's saved banks to a computer and back, with the unit on USB (fm1-dock's `tools/dock.py`,
version 1.0.0 or later). ORRERY's are its saved scenes and STUDIO's project:

- **Back up:** `tools/dock.py bank-get ORRERY -o orrery.hbk` (in fm1-dock). Save in STUDIO first: the backup holds
  what is in flash, not what is on the screen. It holds **slot 1** only: fm1-dock's tools do not yet copy the
  numbered banks that slots 2 to 6 are in, so save a project you want backed up in slot 1.
- **Look inside:** `python3 tools/project.py info orrery.hbk --deep` (here, in orrery-fm1) says the project's name,
  tempo, sections and parts, and whether this ORRERY can load it.
- **Restore:** `python3 tools/project.py pack project.bin -o restore.hbk --with orrery.hbk` (a project taken out
  with `extract`, and the scenes of that backup), then `tools/dock.py bank-put restore.hbk ORRERY`, then in STUDIO **SEL**
  with **SAVE** (PROJECTS) and **REC** on slot 1. Putting a whole backup back is just `bank-put orrery.hbk ORRERY`.
- Writing the banks restarts ORRERY if it is playing: what is in STUDIO and not saved is lost, and the scenes in the
  file replace the ones on the unit. A transfer cut short changes nothing; the banks are written one after another,
  so one cut between them leaves the new project with the old scenes. `project.py` refuses a file that is damaged, cut short, from a newer ORRERY, or uses an instrument or
  effect this one does not have, before anything is sent.

## On an SMK-37

fm1-dock runs on the M-Vave SMK-37 too, and ORRERY uses what it has more than an FM-1. This section is PERFORM; for
STUDIO see [STUDIO on an SMK-37](#studio-on-an-smk-37). Its buttons carry other
names: fm1-dock's own SMK-37 page says which is which (K5 .. K8 are KNOB1 .. 4, PATCH is HOME, and so on).

| SMK-37 | |
| --- | --- |
| all 37 keys | play together: the outer keys go on from the middle ones, in the same octave. They play the lead; on a backing's bass page they write steps like the others |
| **<** and **>** | the section before and the next one (INTRO, MAIN, LIFT, OUTRO), on any page, from the next bar line. The screen's second line shows what waits |
| **KNOB BANK** | the PLAY page, and back to the page you were on. Lit on PLAY |
| **FADER BANK** | what the four faders are. Off: the levels of the strings, the bass, the drums and the effects box. Lit: the PLAY page's four knobs (INTENSITY, MOVEMENT, BRIGHTNESS, SPACE), so they are under your hand on any page |
| pitch wheel | bends the lead two semitones either way. Not the harmonic voice's sounds |
| mod wheel | closes the filter over everything |

A fader takes its value when you move it: after FADER BANK the first touch jumps to where the fader stands.
While a backing runs, ORRERY holds the LCD image to give the keyboard more time to handle input. The transport
and section lights still update. Stop the backing to refresh the screen.
With a Dock build that supports pad indicators, the first four pads in the top row show beats 1–4 during playback.
The first beat is amber and the next three are blue. Pressing a pad still performs its usual action.

While transport is running, the SMK-37's knobs use this layout on every page. Press **KNOB BANK** before starting
to see the performance controls. Stop the transport to return to the page's editing controls.

| Knob | During playback |
| --- | --- |
| K1 | Output volume |
| K2 | Master filter cutoff |
| K3 | Master filter resonance |
| K4 | Lead level |
| K5 | Intensity |
| K6 | Movement |
| K7 | Brightness |
| K8 | Space |

Hold **FX** to use the usual cutoff, resonance and phaser shortcuts on K5–K8. Use **<** and **>** for section
changes, or the pads for sections and semitone transposition.

With the Dock's **OPTIONS → PADS** set to **NOTES**, the sixteen pads work as follows, starting with the bottom row:

| Pad | |
| --- | --- |
| 1 .. 5 | mute and unmute the bass, the lead, the strings, the drums, the effects box |
| 6 | everyone back (mutes and solo off) |
| 7 | the next scene |
| 8 | PLAY and stop |
| 9 .. 12 | the section: INTRO, MAIN, LIFT, OUTRO, from the next bar line |
| 13, 14 | the key a semitone down, a semitone up, from the next bar line (not in BAND scenes) |
| 15 | a gust of wind while held |
| 16 | a glass bell |

Pads 9 to 16 were the effects box's hits and two bells before the sections had a place. The box's hits are still
on the keys of the [PARTS](#parts-fx-twice) page.

## MIDI

Any controller can do what the SMK-37's pads, faders and wheels do: they are plain MIDI.

| MIDI | |
| --- | --- |
| notes (any channel but the pads') | the lead |
| pitch bend | the lead, two semitones either way |
| program change 0 .. 109 | the lead's sound, by its number |
| CC 7 | the lead's level |
| CC 74 | the lead's cutoff |
| CC 70, 71, 72, 73 | the levels of the strings, the bass, the drums, the effects box |
| CC 1 (mod wheel) | closes the filter over everything |
| CC 64 (pedal) | holds the lead |
| CC 120, 123 | all notes off |
| channel 10, notes 36 .. 51 | the pads above, 1 to 16 |

ORRERY does not follow a MIDI clock and sends no MIDI: fm1-dock gives a module neither.

## Lists

### The lead sounds

| Number | Sound | Instrument |
| --- | --- | --- |
| 0 | SOFT LEAD | ARP 2600 |
| 1 | LASER HARP | Synthex |
| 2 .. 11 | WARM BASS, PLUCK SEQ, GLASS PLUCK, ARP LEAD, LASER SYNC, S&H SPACE, PERCUSSIVE, SEQ BASS, SUB BASS, TWIN SAWS | ARP 2600 |
| 12 .. 90 | the Synthex's factory sounds, below | Synthex |
| 91 .. 99 | HARMONIC PLUCK, HOLLOW PLUCK, GLASS BELLS, PIPES, BRIGHT REED, SOFT FLUTE, OCTAVE CHIME, NASAL LEAD, COMBO ORGAN | harmonic voice |
| 100 | SWELL LEAD | ARP 2600 |
| 101 .. 109 | BREATHY FLUTE, HOLLOW SQUARE, SLOW SWEEP, GLASSY SINE, RESO WHISTLE, SYNC LEAD, SOFT BRASS, VIBRATO LEAD, AIR VOICE | ARP 2600 |

The Synthex's (the screen shows the first fifteen letters, in capitals):

| | | | |
| --- | --- | --- | --- |
| 12 Chunky Synth | 13 Wah brass | 14 Fat Sound | 15 Metallic |
| 16 Pan flutes | 17 Tremolo piano | 18 Chorale | 19 Brass I |
| 20 Brass II | 21 Brass III | 22 Double basses | 23 Ceilos |
| 24 Violins | 25 Church organ | 26 Reed organ | 27 Electronic organ |
| 28 High pass sweep | 29 Filtered brass | 30 Filtered chorus | 31 Filtered strings |
| 32 Metallic piano | 33 Pianet | 34 Funky Clav. | 35 Clavichord I |
| 36 Clavichord II | 37 Clavinet | 38 Electric piano I | 39 Electric piano II |
| 40 Chimes | 41 Vibes | 42 Sweep 1 | 43 Sweep 2 |
| 44 Take-off | 45 Landing | 46 Wash of sound | 47 Fast decay |
| 48 Phased sweep | 49 Bass pluck | 50 Whistle | 51 Cathedral choir |
| 52 Sync. Harmonic Sweep | 53 Filtered Choir | 54 Harsh Clavinet | 55 Echo |
| 56 Double Bass - Nylon Guitar | 57 Sync. 1 | 58 Sync. 2 | 59 De-tuned pipe organ |
| 60 Normal Clavinet | 61 Harsh lead | 62 Solo Violin | 63 Bass Guitar |
| 64 Sync. 3 | 65 Glide Strings | 66 Hammond 1 (John Lord) | 67 Phased Choir |
| 68 Brash Brass | 69 Brushed Cymbals | 70 Hammond 2 (Emerson) | 71 Plink |
| 72 Wah Ring Mod. | 73 Metallic Clavinet | 74 Bass Drum - tom-toms | 75 Hammond 3 (Brooker T) |
| 76 Plucked brass | 77 Snare Drum | 78 Distant Strings | 79 Watery Grave |
| 80 High Portamento | 81 Electric Piano | 82 Oriental Fourths | 83 Wood Blocks |
| 84 Marimba | 85 Harp | 86 Filtered brass | 87 Deep. Sync. |
| 88 Mini Moog Bass | 89 Mini Moog Lead | 90 Steel Drums |  |

### The strings' voices

STRINGS, CELLO, VIOLIN, FULL (the string machine), then the pads: VINTAGE STRINGS, GLASS CHOIR, DUSK ORCHESTRA,
ABYSS PAD, PROFILE A, STRING MACHINE, BREATH CHOIR, DEEP DRONE, GLASS SHIMMER, SLOW SWELL, ROUGH PULSE, SOLO DRIFT,
HUGE ENSEMBLE, RUNNING PAD.

### The bass

Sounds P1 .. P20: WARM BASS, PLUCK SEQ, GLASS PLUCK, ARP LEAD, LASER SYNC, S&H SPACE, PERCUSSIVE, SEQ BASS, SUB BASS,
TWIN SAWS, BREATHY FLUTE, HOLLOW SQUARE, SLOW SWEEP, GLASSY SINE, RESO WHISTLE, SYNC LEAD, SOFT BRASS, VIBRATO LEAD,
AIR VOICE, SOFT LEAD. STUDIO's PRESETS has the same twenty, in this order, for the bass and the lead.

| Sequence | Links | Its tempo |
| --- | --- | --- |
| S1 E MIN ARP | 4 | 128 |
| S2 ROOT PULSE | 4 | 120 |
| S3 OCTAVE ECHO | 4 | 130 |
| S4 C MIN PULSE | 4 | 138 |
| S5 BREATHING | 2 | 112 |
| S6 SLOW TIES | 2 | 96 |
| S7 OCTAVE JAB | 4 | 124 |
| S8 UP AND DOWN | 4 | 134 |

### The rhythms

The ten white keys from the left, with the lever at A and at B:

| Key | Lever A | Lever B |
| --- | --- | --- |
| 1 | Waltz | Jazz Waltz |
| 2 | Samba | Meringue |
| 3 | Mambo | Cha-cha |
| 4 | Rumba | Beguine |
| 5 | Tango | Habanera |
| 6 | Bossanova | Slow Rock |
| 7 | Rock 1 | Rock 2 |
| 8 | Rock 3 | Rock 4 |
| 9 | March 2/4 | March 6/8 |
| 10 | Swing | Latin Swing |

### The halls

ROOM, PLATE, HALL, BIG HALL, DARK HALL, CATHEDRAL, VAST, ENDLESS.

### The effects box's sounds

DROP, PING, BUBBLE, CHIRP, METAL, ZAP, WHISTLE, GULL, TWITTER, BLEEPS, WHOOSH, SURF, THUNDER.

### The effect patterns

EMPTY, DROPLETS, SPARSE, RAIN, BELLS, BUBBLES, SIGNALS, CAVERN, SHORE, STORM, BIRDS, COMPUTER, LASERS, SPACE, SCALES,
CASCADES, CITY, FROST, GONGS, SWEEPS.

## What it cannot do

- **Sequence more than one part in a scene.** Your sequences play the lead's sound. The bass keeps its eight
  built-in lines and the drums their rhythms. [STUDIO](#studio-home) sequences all five parts and keeps one
  project in flash, but the scene does not keep what you did there.
- **Follow the chords.** A sequence plays the notes you wrote, whatever chord is sounding.
- **A song across scenes.** The song chains sequences inside one scene; changing scene still stops and restarts.
- **Record what you play as you play it** outside STUDIO: a scene's sequences take notes a step at a time.
  STUDIO records live (REC while the band plays).
- **The bass's SWEEP knob** and **the strings' COLOR switch** are shown but do nothing yet.
- **A factory reset** of a saved scene.
- **More than a bar of bass pattern in a backing**, more than four patterns, or a length for each note: a pattern
  is eight, twelve or sixteen steps, held notes are ties, and one GATE serves all four. A chord's two bars play its
  pattern twice: a fill in its second bar cannot be written.
- **A second sequenced voice in a backing** (an arpeggio beside the bass). The lead is live only there: sequences
  and a song of the lead's are for AMBIENT and BAND scenes, because a backing keeps its arrangement in their place.
- **A length for each chord, or more than four chords, in a backing.** All four are one bar or all two (a held
  section is the way to stay on one chord longer). No
  inversions: the strings choose the voicing that moves least.
- **Names for your own scenes**, or more scenes than the sixteen. Yours are the factory's, changed.
- **Its own curves for the slow sweeps.** MOVEMENT is how far the two built-in sweeps and the strings' swell go; the swell's four bars cannot be changed.
- **Follow a MIDI clock, or send notes.** fm1-dock gives a module neither.
- **Editing the harmonic voice's or the Synthex's sounds.** You choose one; only its level changes.
