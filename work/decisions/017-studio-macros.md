# 017 — STUDIO's performance macros (M4-08)

Status: implemented (claude, 2026-12-26), for review. Asked for by the owner: ORRERY-STUDIO-PLAN.md 8.1 requires the
four macros in Studio; PERFORM's PLAY page has had them (module/orrery.c, "the macros") and STUDIO had none.

1. **What they move: PERFORM's rule, on STUDIO's project.** INTENSITY: the drums' level x(100+I)/100, the bass's and
   the box's x(200+I)/200, the strings' x(400-I)/400; the lead never. MOVEMENT (PERFORM's is the scene's slow sweeps,
   which wait while STUDIO is open): the strings' ensemble depth (the Eminent's ENSEMBLE, the ensemble's ENS) + M/200
   of its range, the bass's LFO FILTER + M/400, the box's phaser's DEPTH + M/200 and RATE + M/400. The strings play in
   every scene, so MOVEMENT is heard in all sixteen (review B1: the phasers alone were bypassed in ten). BRIGHTNESS:
   the bass's and the strings' parameter named CUTOFF or TONE (+3B/1000 of its range: PERFORM's 3/10 of a 0..100
   cutoff) and an insert filter's cutoff (+B/250), never the master filter's (FX held owns it) and never a
   resonance (the Eminent's COLOR is a switch: not moved, review B3). An insert filter is moved whatever its type
   (only the strings' warm low-pass is in the chain). **The lead's own sound is never moved** (its instrument and its
   insert: plan 8.1 "keep live lead patch unaffected", review B2); SPACE moves its sends, as PERFORM's does. SPACE: the lead's and strings' reverb sends + S/100 of full,
   echo sends + S/200, the echo's feedback + S/400 of its range, capped at 75 % (a project's own higher feedback is
   kept). Each is -50..50 (PERFORM's), five a click; every result is clamped to the parameter's range.
2. **Never written into the project.** The macros sit beside the project (md_project_t.macro) and move what is
   sent. The editor asks an optional sink rule (md_edit_sink_t.shape, STUDIO's st_shape) for every mixer value and
   parameter it hands to audio: the knobs on the other pages show the project's values, an edit or undo of a moved
   value is sent moved, and a macro at 0 sends the project's value exactly. The rule says which parameters it moves
   without regard to the macros' values, so the editor knows what to send again when a macro turns (reshape), when a
   sound is staged whole (its moved parameters go again after it) and when a load brings other macros. Keeping it a
   sink rule keeps core/ free of the effects' and instruments' IDs.
3. **Performance, not edits.** md_edit_macro writes both the project and the undo buffer, as a mute does: UNDO does
   not take a macro back. The one exception is a mute's too: UNDO right after a load goes back to the project before
   it, its macros with it (the manual says so). md_edit_adopt sends moved what a project's macros move when they are
   not all 0 (review N4; today only a fresh project, all 0, is adopted). It counts as a change (the * before the tempo): SAVE
   keeps the macros, as the plan asks ("SAVE explicitly commits defaults"); nothing is written for a movement.
4. **Saved in four reserved header bytes.** The header's bytes 53..56 were reserved (zero); they hold the four
   macros as signed bytes. A project saved before has zeros there and loads with every macro at 0, as it sounded.
   The schema stays 1: no ORRERY with STUDIO has been released. A build from before this reads a project with a
   macro set as damaged (a reserved byte not zero), not as newer. Out of range on load: refused (RANGE).
5. **The LIVE page.** KNOB1..4 are the macros (they were the first four tracks' levels, which MIX and an SMK-37's
   faders have); PRESETS is the level of the track SELECT picks; REC puts all four back to the values last saved,
   loaded or made with (st_t.macro_saved). A value that differs from them is lit. LIVE was PLAY in the plan.
6. **Locks win.** A step that locks a moved parameter plays the locked value (the sequencer sets it in audio);
   documented, not changed.

Measured: in fm1-emu, with the lead, strings and box muted, INTENSITY -50 takes the bass and drums from RMS 709 to 517
(a run without it, same windows); after REC, 537 against 538. In the whole mix INTENSITY -50 is a little louder (the
strings' eighth up outweighs the drums), PERFORM's rule: the manual says so.

Cost: ORRERY's code +1,232 B, bss +32 B (three project buffers, st_t), no fast RAM. The FM-1 test image (CS-1 and
ORRERY, fm1-harbor-proc c165531) has 3,096 B before HX (4,328 before); about 2.3 KiB once the Mini Pops speed-up
(mini-pops-loop, +740 B) is in.
