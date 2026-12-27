# ARGO: the panel

A CS-80 to lead with, over a backing that follows your chords or plays its own.

## Playing

| Control | |
| --- | --- |
| **ALGORITHM** | the scene |
| **PRESETS** | the lead's sound |
| **PLAY** | the scene plays its own chords, and the whole keyboard is the lead. Again: stop. A scene with none says NO CHORDS YET |
| the keys, stopped | below SPLIT (C4) a chord, held until the next; from there up the lead |
| **SEQ** | the part: QUIET, BUILD, FULL, on the bar. Most scenes begin QUIET and go through them by themselves, one each time round the chords, until you press it |
| **SELECT** | the ribbon |
| **REC** | the big double hit (NIGHT FALL: the lead falls) |
| both **OCT** | everything off |
| **SEL** + **PLAY** | HOLD |
| **SAVE** | stores all scenes. `ARGO *`: something is not stored |
| **SEL** + **SAVE** | this scene as you saved it; again: as it was made |

Pages: **EDIT** PLAY (again: SETUP), **LFO** TOUCH (again: automatic after-touch), **FX** ROOM, **ENV** BACK, **GLO** SKY, **SEL** CITY,
**ARP** BEAT, STEPS, CHORDS.

## How far a lean opens the lead (LFO: TOUCH)

BLADE LEAD rests dark and quiet, and a full lean opens it. **KNOB1 TOUCH** is how hard you have to press: turn it up if a
comfortable press does not open it all the way. **KNOB3 OPEN** makes any lead rest darker and open further. A lead sound comes
with its own OPEN: BLADE LEAD at 0, the brass of CONQUEST at 127. CHARIOTS's lead is STAGE PIANO: how hard you strike sets how loud and bright it is, and a lean does nothing.

A lead opens only when you open it: by after-touch or the mod wheel. If your keys do not sense, **LFO** pressed again on its page
(NOTE REPEAT on the SMK-37) lets long notes open slowly by themselves; the screen says `AUTO ON` or `AUTO OFF`. It is off until you ask.

## The night (GLO: SKY, SEL: CITY)

RAIN is a soft patter, THUNDER rolls far away, RUMBLE is the deep bed under everything. SLIDES brings the long falling tones, and
glass: a bell on a note of your chord now and then. Every quarter of a minute or so something moves over the city: a tone peels off
the chord and sinks, or rises, or swoops down, or a cascade of glass falls through it.

The kettledrum is several players in a stone room: the strings and the bass give way as it lands. DRUM on the BEAT page is how loud.

**NIGHT CITY** (two clicks back from NIGHT RAIN) unfolds like a film's opening. Press PLAY: deep tones breathe alone, the strings come in,
everything surges, and after some 47 seconds the big hit lands. Then the whole keyboard is yours, on top of the night. SEQ goes on to the
next part when you want it instead. REC is the big hit, at any time.

## Two keyboards (EDIT twice: SETUP)

**KNOB1 LEAD CH**: the MIDI channel that always plays the lead, on all of its keys, whatever SPLIT says. OFF (as it comes):
every key goes by SPLIT. The bottom line shows the channel of the last MIDI key played, so play the keyboard and set that
one. It is kept for all scenes.

- The FM-1's own keys and every other channel still go by SPLIT. **OCT-** twice puts all the FM-1's keys under C4: chords.
- Channel pressure from the other channels is left out, so a chord does not open the lead. The mod wheel, pitch bend and pedal
  of any keyboard are the lead's.
- The dock's OPTIONS > MIDI CH has to be ALL (as it comes): on one channel, everything reaches ARGO as channel 1.
- On an SMK-37 channel 1 is not offered: its own outer keys use it. Put the other keyboard on channel 2.

## UPLOAD: a piece from the computer

The last scene, one click back from NIGHT RAIN, is empty until you send it a piece: a name, chords, bass, drums, tempo, sounds
and levels in one small file. ARGO never plays the lead: that is yours. **SILVER SKY** is the first one.

    python3 tools/argo_piece.py argo/pieces/silver-sky.json

and, from fm1-dock, with ARGO on the screen:

    uv run --with python-rtmidi tools/dock.py send /path/to/build/argo/pieces/silver-sky.argo

ARGO goes to the piece by itself. Press PLAY. Change it like any other scene. **SAVE** keeps it, and its name; the next piece takes its
place, so SAVE only when you mean to. To make your own, copy the .json: its letters are those at the top of `argo/scenes.h`.

## STEPS (ARP twice): the bass, the drum and the snare

Two bars of sixteenths, one bar on the screen. **SELECT** moves the cursor, the box.

| Control | |
| --- | --- |
| KNOB1 LINE | BASS, DRUM or SNARE |
| KNOB2 STEP | what is on the step. BASS: REST, HOLD (the note before goes on), ROOT, FIFTH, 7TH, OCT, 9TH, or NOTE 1 to 8, the chord's own notes from the lowest up. DRUM: HARD, SOFT, LOW (the fifth below), LOW S (soft), ROLL, BIG (the big beat). SNARE: HARD, SOFT, ROLL, CRASH, CR S |
| KNOB3 SOUND | the bass line's sound |
| KNOB4 LEVEL | the line's level |
| **REC** | the first sixteen keys are the steps: press one to write or clear it. **OCT** chooses the bar. Again: the keys play |

A scene with no bass line has a drone on the chord's lowest note instead. The drums and the snare are heard in FULL.

## CHORDS (ARP three times): what PLAY goes round

Up to eight chords. **SELECT** moves the cursor.

| Control | |
| --- | --- |
| **REC** | play a chord, on any keys. When you let go it is written (its lowest four notes) and the cursor moves on. Again: done |
| KNOB1 BEATS | how long this chord lasts, 1 to 16 |
| KNOB2 CHORDS | how many there are: fewer takes the last away, more repeats it |
| KNOB3 TOP | turns the chord over: its lowest note an octave up, or its highest down |
| KNOB4 KEY | all the chords, a semitone a click |

On both pages **SEL** + **REC** undoes (eight edits) and **SEL** + **ARP** clears the line or the chords. NIGHT FALL's notes
are fixed.
