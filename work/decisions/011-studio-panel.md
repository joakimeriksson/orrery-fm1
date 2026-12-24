# 011: STUDIO, the workstation panel (M4-02)

Date: 2026-12-23. Owner: claude. Paths: `module/studio.h`, `module/studio.c`, `module/orrery.c` (the STUDIO block,
`draw`, `ui`, `midi`, init), `module/module.cfg`, `module/string.h`, `core/session.h` / `core/session.c`
(MD_CMD_CAPTURE), `core/edit.h` / `core/edit.c` (md_edit_adopt, md_edit_resync), `tests/native/studio_test.c`,
`tests/integration/studio_native.py`, `tests/integration/orrery_emu.py` (its STUDIO run), `tests/stress/stress18`,
`tools/manual_shots.py`, `MANUAL.md` (STUDIO).

## Decisions

1. **A second panel in the same module, not a replacement.** ORRERY's released panel (PERFORM: the setups, the
   backings, the SMK-37 layout) is unchanged. A short HOME (released within 1.2 s with no other control pressed
   meanwhile) opens STUDIO; a short HOME there returns. HOME did nothing in PERFORM before, and a HOME held 1.5 s
   still opens the host's list (the module sees its release only after the host has acted; a held HOME is not a
   short one). The unit is `module/studio.*` rather than EXECUTION.md's suggested `module/ui.*`: the module's own
   panel already is a UI, and STUDIO is the mode's name on the screen and in the manual.
2. **STUDIO edits what plays.** Opening it waits for PERFORM's pending sends, then asks the session for a capture
   (MD_CMD_CAPTURE, new: at the head of a block the audio copies every base parameter, the mixer's settings, the
   bypasses and each track's bound choice, then acknowledges with the request's generation). The project is made
   from it (`st_project_from`): each instrument's and effect's payload, the sound the module last staged whole (an
   ARP patch) or the one encoded at init before audio started, with every descriptor parameter overwritten from the
   capture; the session's bank; mutes, solos and patterns from the snapshot (a pattern queued for the next bar line
   counts as the one that plays). The editor starts from it with `md_edit_adopt` (everything already published, so
   nothing is sent again). The band plays on throughout.
3. **PERFORM's band logic waits while STUDIO is open.** Its links, sections, motion, gestures, wind and autosave
   run from its `draw`, which STUDIO replaces: the band plays the patterns it plays (or that STUDIO launches) and
   loops them. The song of sections on the panel is M4-05.
4. **Leaving brings the session back to what STUDIO found, then PERFORM sends its setup.** The band is stopped
   (from a fresh snapshot: PERFORM's own predates STUDIO). The capture taken on entry is kept (`studio_entry`), and
   the main loop, a few frames, brings the session back to it: a capture of now; a track STUDIO bound to another
   of its choices gets that instrument's starting sound (the one encoded at init, or the ARP patch last staged:
   its state when STUDIO opened is not readable while it is unbound) and then its own instrument bound back; a
   second capture; every base parameter, mixer setting, return level and bypass that differs sent again
   (`md_session_restore`, retried while the command ring is full). Then every group of PERFORM's state is marked to
   be sent and its mutes, solo and sweep are sent. PERFORM's own groups cover only what it manages: the restore is
   what brings back the inserts, the box's sound, the echo's other parameters, the master's type and the sends
   (review B1). PERFORM is as it was; what STUDIO changed is not kept by PERFORM. The project stays in RAM: opening STUDIO again on the same setup resyncs the editor
   (`md_edit_resync`: every part sent again) instead of making a new one, so its edits come back; another setup
   makes a new project. Saving a project is M5.
5. **The graph is fixed.** The session binds its instruments and effects at init, and the sink admits only those
   (decision 007): a track's instrument is one of its three choices (the lead: 2600, Synthex, HARMONIC; the
   strings: Eminent, ENSEMBLE; the rest one), and an insert slot holds what the module put there (the strings' warm
   filter, the lead's and the box's phasers) or nothing. The INSERTS page edits and bypasses them; an empty slot
   says "NONE: THE GRAPH IS FIXED", another instrument "ONE INSTRUMENT HERE".
6. **The audio budget is admitted where edits are made (studio.h).** The supported set
   (work/evidence/audio-budget.md) is what M3-05 measured; PERFORM can already reach all three inserts on (FX +
   KNOB3/4, the warm filter with motion) and any tempo 40 .. 240, so STUDIO's INSERTS page and its tempo add
   nothing. What it could add:
   - **Drum density.** The editor's sink is wrapped (`st_budget_sink`): its admit refuses an edit that leaves a
     drum pattern with more of the kit's sounds than six, or more hits on one step than five, unless that pattern
     had as many when STUDIO made the project (PERFORM's own patterns stay editable, never denser). Six and five
     are the densest single factory rhythm without the extras (Beguine, lever B: six sounds, five on a step, 47
     hits in 32 sixteenths), measured from module/band.c's conversion of all ten keys on both levers. Every route
     goes through the editor's admit (a key, the HIT knob, a paste, a recorded pass), and the screen says "DRUMS: 6
     SOUNDS MAX (CPU)" or "DRUMS: 5 HITS A STEP (CPU)". The cap at its worst (six sounds struck every 32nd at 240
     BPM under the chord pattern, the held lead, echo and reverb: tests/stress/stress18): the run's worst block,
     its start included, was 60.6 % (60.2 % on the revised build), so no block at the cap was over that (the reviewer's variants, whatever their
     drums, reached the same 60.2 .. 60.6: the start sets the figure, and the cap's own blocks are below it).
   - **Chords do not overlap.** A chord held into the next chord's attack doubles the voices (eight strings):
     refused ("CHORDS: NO OVERLAP (CPU)") unless the pattern already had it. Gates are percent of a straight step and
     a swung step may be 2 x (100 - swing) % of one (a step's parity follows its visits, so any step may be the short
     one): the rule is a gate over that, 100 % unswung, 50 % at swing 75 (re-review R1). Into a rest or a tied step
     it adds none and is allowed. STUDIO's new chord steps take at most that gate, and the recorder is told
     (`md_record_t.chord_gate_max`, 100 % of the shorter span in STUDIO) to end a recorded or entered chord there, so
     a pass is never refused for it. Swing raised on a pattern whose chords are longer is refused with the same
     message.
   - **The effects box stays MONO.** PERFORM plays it one sound a step (its kit sound locked per step); a drum or
     chord pattern on it, which the reviewer measured as a third more of a typical block, is refused ("BOX: ONE
     SOUND A STEP (CPU)").
   - **Live keys.** PERFORM's keys play the lead or set chords; STUDIO's play any track. A live key sounds within
     its track's cap: the strings four voices, counting four for the chord pattern while it plays (so none then,
     four when it is stopped, muted or a rest); the drums six sounds a bar, counting the playing pattern's. Refused,
     the key is still entered or recorded, and the screen says "STRINGS: 4 VOICES (CPU)" or "DRUMS: 6 SOUNDS A BAR
     (CPU)". The lead and the bass are as in PERFORM.
7. **A control held across the switch is let go.** Entering and leaving STUDIO clear PERFORM's held state (the
   gust, FX held, the rhythm keys held, the latch's keys, the bass line's held key, the outer keys' notes) without
   sending anything (review B2): a release that arrives in the other panel finds nothing to end, and the wind is
   sent again when PERFORM's groups go out.
8. **SEL is two controls.** PLAN.md's panel section gave SEL both "the next row" and "LIVE"; here a short press is
   the next row (from LIVE: back to the page before) and a hold of 0.6 s opens LIVE. While SEL is down the keys are
   the modifier map, shown on screen: 1..5 mute, 6..10 solo, 11..26 the first four tracks' four patterns at the next
   bar line. A key's release goes to what its press did, whatever the page, octave or SEL did meanwhile; MIDI notes
   are released on the track they sounded on, and every live note (panel and MIDI) is released on leaving.
9. **The SMK-37 keeps its LCD idle while the band plays** (as PERFORM since V0-03): STUDIO still takes every
   control and drives the lights, and repaints the whole screen when the band stops.
10. **Flash.** STUDIO, the editor, the project and the recorder are compiled `-Os` (they run on the panel, never in
   a block): with them `-O2` the modules overran their flash region by 8 KiB. ORRERY's code is 250 KB; the region
   ends about 10 KiB after it. The stress runner builds ORRERY with CS-1 only (with SCINTILLA as well the modules no
   longer fit), ORRERY in the second slot.

## Not done here

- SAVE in STUDIO (M5-01 .. M5-04): the project lives until the module is left or another setup's is made.
- The song and REC workflow on the panel (M4-05), and the sound library (M4-06).
- Swapping an instrument or rebuilding an effect chain at runtime: the graph stays fixed (5).
