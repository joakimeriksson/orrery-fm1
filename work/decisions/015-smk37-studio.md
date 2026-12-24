# 015 — STUDIO on the SMK-37 (M4-07)

Status: implemented (claude, 2026-12-23), for review. Asked for by the owner ("studio controls are great to add").

## What the SMK-37 gives a module

fm1-dock shows the SMK-37 as an FM-1 with extras (fm1-dock `firmware/hal/smk_input.h`, SMK37.md): its buttons by the
FM-1's ids (PATCH is HOME, SCALE SEL, BT SAVE, SEQ PLAY PLAY, SEQ REC REC, ...), K2..K4 the FM-1's SELECT, ALGORITHM
and PRESETS, K5..K8 KNOB1..4 (K1 the volume), its own four buttons as events 14..17 (HB_F_XBTN), the sixteen pads as
notes 36..51 on channel 10 (bottom row 36..43, top row 44..51, OPTIONS → PADS: NOTES), the four faders as CC 70..73.
Pad lights (HB_LED_PAD, fm1-dock 1.1.3): the top row only, three states (idle, a downbeat's amber, a beat's blue).
So STUDIO's buttons and knobs already worked on an SMK-37; its pads (all but pad 8: PLAY), faders, < > and KNOB BANK
did nothing.

## Decision

1. **Pads by page.** On STEPS the sixteen pads are the sixteen steps shown (the step keys' action: step_key), on SONG
   the sections (song_key): the two pages where sixteen of a thing are edited. Elsewhere a fixed map, its bottom row
   PERFORM's (1..5 mute, 6 everyone back, 8 PLAY; 7 undo where PERFORM's is the next scene, which STUDIO has not),
   its top row the edited track: 9..12 its patterns A..D at the next bar line, 13 its solo, 14 / 15 the track
   before / after, 16 its steps (where the pads are its steps). A pad acts on its hit; its release does nothing.
   In step entry or a recorded pass (on STEPS only: leaving STEPS ends them) the pads do nothing: the keys are the
   notes, and an edit would land in the pass's open undo group (review B1: pad 7's undo threw the pass away).
2. **Faders are levels**, the four PERFORM gives them (strings, bass, drums, box), as mixer edits: one move is one undo
   (the editor's gesture: consecutive edits of one key; sealed when another fader moves or one has been still for
   0.6 s). In step entry or a pass they wait too (review B2: a move joined the pass's undo). FADER BANK does nothing in STUDIO: faders are absolute and the
   knobs' parameters relative; mapping one onto the other would jump values.
3. **< > turn SELECT one step**, KNOB BANK opens LIVE and goes back (SEL held does the same; KNOB BANK opens PERFORM's
   PLAY page, its live page). Lamps: KNOB BANK lit on LIVE, < > a glow.
4. **Pad lights**: what the top row's pads do, in the Dock's two colours: steps 9..16 (blue a note, amber the playhead),
   sections 9..16 (amber the one playing), the edited track's patterns (amber playing, blue waiting for the bar line;
   stopped, blue the one that will play), its solo.
   The bottom row cannot be lit. On leaving, the pads are set idle (PERFORM lights its beat). Built only against a
   Dock header with HB_LED_PAD; st_config_t.smk bit 2 says so.
5. **No change to the screen while the band plays**: the SMK-37's host loop waits on LCD transfers with the input, so
   ORRERY does not paint while it runs (M4-02, `lcd_idle_running`). The pad lights and lamps still update, which is
   what makes the pads usable while it plays. Measuring whether a small status area could be painted needs the
   keyboard (fm1-emu's LCD timing is not the unit's).
6. **A mute stops the track's notes** (the session's and the sequencer's, as everywhere in STUDIO): unmuted, a held
   chord returns at its next step. Found in the emulator check (PULSE's strings: two bars); documented, not changed.

## Cost

Module slot 280712 → 281900 B (+1.2 KiB, after the review's fixes). Flash left, measured as the slot's end
against the Dock's BLE-MIDI unit (HX):
- the FM-1 emulator image (fm1-harbor-proc, CS-1 and ORRERY): slot 1 ends at 0x02083D2C, **724 B** before HX at
  0x02084000. This image is a test image (it carries CS-1 too), but it is what tests/integration/orrery_emu.py runs:
  M4-06 cannot add code to it without making room (or dropping CS-1 from the test image).
- a device's 288 KiB deploy area: 294912 − 281900 = 12.7 KiB.
- the SMK-37 package with ORRERY alone (fm1-harbor-proc): slot 0 ends at 0x02059C88, 45 KiB before HX at 0x02065000.
