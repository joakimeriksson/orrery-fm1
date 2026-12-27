# M4-08 review: STUDIO's performance macros

Reviewer: reviewer-claude-m4, 2026-12-26. Worktree /Users/joakimeriksson/work/orrery-fm1-macros (branch studio-macros,
uncommitted on 0a2a8a4). I read AGENTS.md, decision 017, the evidence, MANUAL.md "LIVE: the four macros",
ORRERY-STUDIO-PLAN.md 8.1 and the whole diff. I followed the send paths in core/edit.c and the factory chain in
module/orrery.c and module/setups.h.

## Run

- `python3 tests/run_native.py edit`: PASS (test_macros among them).
- `python3 tests/run_native.py studio`: PASS (test_macros among them).
- `python3 tests/run_native.py`: 24 native suites PASS.
- No Docker build, no emulator run, nothing sent to hardware (the evidence file has the emulator results).

## What holds

- **Send paths.** Every parameter goes through send_params, which shapes it (edit.c:375). Mixer values are shaped
  before the comparison with `sent.mix` (edit.c:515), so a macro turn needs no stale-value handling. A sound staged
  whole is followed by the parameters that are moved (edit.c:449). It goes through the same ring as the parameters,
  in order (session.c:417). A whole effect resends all its parameters, which are shaped. reshape() uses the new
  project (b) in changed() and cur() in md_edit_macro. fx_ns gives the master slot 0x6000 (MASTER_FILTER), and
  st_shape excludes it. No resonance is named. Locks restore to the session's base, which is the shaped value that
  was sent (session.c:80-104).
- **Arithmetic.** A macro at 0 is exact (x*400/400, x+0). The largest products are about 1.6 M (50 x 32767), so
  nothing overflows. Rounding is symmetric (truncation toward zero), and every result is clamped to the
  descriptor. The echo cap is right in every case: a feedback past 75 % is kept, one under is capped at 75, and a
  negative SPACE is never capped.
- **Format.** encode and decode use bytes 53..56. Reserved bytes are now 57..63, still checked for zero. The range
  is checked in md_project_validate, which runs after decode and on every commit. Old images have zeros there and
  load with every macro at 0. tools/project.py does not check reserved bytes, and its deep check is rebuilt from the
  C decoder.
- **macro_saved.** It is set at st_init (a made project: all 0), after a successful SAVE and after a successful
  load. A failed load leaves it alone.
- **UI.** KNOB1..4 map to k 0..3. PRESETS uses live_track. FX held with KNOB1/2 still sweeps the master filter first.
  REC with SEL held, when SEL opened LIVE, still copies the sound, and that is checked before the macro reset.
- **Module safety.** st_shape and named() call nothing from libc and divide only in 32 bits by constants. shaped()
  only shifts 64-bit values. Both run in the main loop, never in render.

## Bugs

**B1: MOVEMENT changes nothing audible in 10 of the 16 factory setups.** st_shape moves only a phaser's DEPTH and
RATE (module/studio.c:267). No factory setup sets `lead_phaser`, and only setups 1, 3, 6, 7, 9 and 10 set
`box_phaser` (module/setups.h:257, 281, 312, 323, 343, 355). PERFORM bypasses an insert phaser it does not use
(module/orrery.c:732), and st_project_from copies that bypass into STUDIO's project (module/studio.c:951-953).

Scenario: setup 2 PULSE (or setup 4, 5, 8, 11..16) → STUDIO → KNOB2 to +50. The knob is lit and reads +50. The
bypassed lead and box phasers get new depth and rate, and nothing else moves, so the sound does not change.

Plan 8.1 asks MOVEMENT to "make a static scene evolve" and says "Do not silently substitute unsupported
parameters". The evidence's "Limits" does not say the phasers are usually bypassed. Possible fixes:
- move something that is always heard, for example the strings' own phaser or ensemble (MD_EMINENT_PHASER,
  MD_ENSEMBLE_ENS) or the warm filter;
- or turn on a phaser that MOVEMENT moves, as PERFORM turns on the warm filter for BRIGHTNESS (orrery.c:731);
- or say plainly, on the screen and in the manual, when MOVEMENT has nothing to move.

The tests check the lead phaser's parameter values (studio_test.c test_macros), not whether it is in the signal.

**B2: BRIGHTNESS moves the lead's patch.** In the instrument branch only tracks 3 and 4 are excluded
(module/studio.c:265: `t > 2u`). The lead (t = 1) therefore has its ARP 2600 CUTOFF moved by ±15. Plan 8.1 says:
"Keep live lead patch unaffected unless the musician explicitly enables a lead mapping."

Decision 017 point 1 calls this "PERFORM's rule", but PERFORM's BRIGHTNESS never touches the lead. The lead's cutoff
is set.lead_cut alone (module/orrery.c:583, 587), and bright() is "for the bass's cutoff" (orrery.c:607, 635).

Scenario: LIVE, SELECT on the lead, play the 2600 lead and turn KNOB3. The patch you are playing gets brighter or
darker, and MANUAL.md:659 says it will. INTENSITY rightly leaves the lead alone, and BRIGHTNESS should do the same
unless there is an explicit opt-in. Whether SPACE should move the lead's sends and MOVEMENT the lead's phaser needs
to be decided against the same clause. PERFORM does move the lead's sends (orrery.c:702, 720).

**B3: the manual says BRIGHTNESS moves the Eminent's COLOR. It cannot.** COLOR is a boolean, 0..1
(instruments/eminent.c:22). For it, st_shape adds `bright * 1 * 3 / 1000`, which is 0 for every |B| ≤ 50
(studio.c:266). MANUAL.md:659 lists "the Eminent's COLOR" among the things moved by 15 % of the range.

With the Eminent (the default strings), only the warm filter moves. shaped() still flags COLOR, so every macro click
sends the Eminent the unchanged COLOR again, which runs em_set_patch. That is harmless but pointless. Fix: drop COLOR
from the rule and from the manual, or give it a real mapping.

## Nits

- **N1:** work/decisions/003-project-format.md:32 still says the header's bytes 53..63 are reserved. It should say
  macros [53..56], reserved [57..63].
- **N2:** an UNDO after a load brings back the macros from before the load. md_edit_load copies the whole old
  project into the undo (core/edit.c:259). Decision 017 point 3 ("an undo never changes them") and the manual
  ("UNDO does not take it back") do not cover this. macro_saved then still holds the loaded values, so REC goes to
  those. Mutes already behave this way, so document it rather than change it.
- **N3:** md_edit_macro always bumps the revision (core/edit.c:885 onward). REC back to the saved values, or a
  macro turned away and back, leaves the * (unsaved) mark on although nothing differs from what was saved. This is
  consistent with how other edits behave.
- **N4:** md_edit_adopt (core/edit.c:303-316) clears inst_params and fx_params and records the mixer values unshaped
  as sent. Adopting a project whose macros are not 0 would leave moved instrument and effect parameters unsent,
  because only the mixer is fixed by the next comparison. This is latent: orrery.c adopts only a made project, whose
  macros are 0. The edit.h comment on adopt could say so.
- **N5:** the insert-filter branch (studio.c:269) moves any track's insert filter whatever its TYPE. On a high-pass
  filter, BRIGHTNESS up makes the sound darker. The manual says only "the strings' warm filter". This is latent in
  the factory chain, which has only that filter.
- **N6:** plan 8.1's acceptance asks for "all macro extremes together" and "changes during recording". No test turns
  all four to ±50 at once, and none turns a macro during a REC pass on STEPS.

## Verdict

**REVISE.** The editor plumbing, the format, the arithmetic, macro_saved and the LIVE UI are correct, and the tests
pass. Three things must change:
- B1: MOVEMENT is inaudible in most factory setups.
- B2: BRIGHTNESS moves the live lead's patch, against plan 8.1 and against the "PERFORM's rule" the decision claims.
- B3: the manual claims BRIGHTNESS moves the Eminent's COLOR, which it cannot.

## Re-review (2026-12-26, after the resubmission)

I read the evidence's "After review" section, decision 017 items 1 and 3, the MANUAL.md LIVE section, the decision
003 diff, the new st_shape and md_edit_adopt, and the new edit_test and studio_test cases.

Run: `python3 tests/run_native.py edit` PASS, `python3 tests/run_native.py studio` PASS, `python3 tests/run_native.py`
24 native suites PASS. No Docker, no emulator, no hardware.

### Fixed

- **B1, fixed.** MOVEMENT now also moves the strings' ensemble depth, the bass's LFO FILTER and the box's phaser.
  The ensemble depth is the Eminent's ENSEMBLE or the ensemble's ENS, moved by M/200 of its range and only on
  track 2. The bass's LFO FILTER moves by M/400. `named()` matches the whole name, so "ENS" does not also catch
  "ENSEMBLE ..." names. The strings play in every scene. Neither instrument has a live control there, so nothing is
  counted as refused. studio_test checks the values reach audio.
- **B2, fixed.** `else if (t == 1u) return 0;` comes before the instrument and effect branches. fx_ns gives the
  lead's insert slots track 1 and the echo, reverb and master slots track 0, so the lead's instrument and insert are
  never moved, while the lead's mixer sends still go through the mixer branch. studio_test checks the lead's
  cutoff and the lead's phaser depth stay as they are.
- **B3, fixed.** COLOR is gone from the rule and from the manual.
- **N1, fixed.** Decision 003 lists the macros at bytes 53..56 and reserved bytes at 57..63.
- **N2, N3, N5, documented.** The manual and decision 017 cover UNDO right after a load, the `*` after turning back,
  and an insert filter moving whatever its type.
- **N4, fixed.** md_edit_adopt with any macro not 0 calls reshape and sets the mixer values the rule moves to
  INT32_MIN, so the next pump sends them moved. With all four at 0 it behaves as before, and edit_test covers both.
- **N6, covered.** studio_test now drives all four to −50 and +50 together, then REC brings the values back exactly.
  It also turns a macro during a recorded pass: the pass is undone and the macro stays, sent moved.

### New nits

- **N7:** in the nine Eminent factory setups the strings' ENSEMBLE is already at 100, its maximum (`.depth = 100`,
  set.str_ens, orrery.c:820). There, MOVEMENT above 0 cannot raise it further. In setups 2, 4, 8 and 16, which have
  no box phaser, the upward half of MOVEMENT therefore rests on the bass's LFO FILTER alone (+12 at +50). Below 0 the
  ensemble does move. That fits the knob's meaning (minus is stiller), so I don't count it as a bug. The manual could
  say that the ensemble is usually at full and only comes down.
- **N8:** the bass's LFO FILTER is heard only if the bass sound's LFO RATE is above 0. The descriptor's default is 30,
  but I did not check every factory bass sound, and no spectrogram shows MOVEMENT in setups 2, 4, 8 or 16.

### Verdict

**ACCEPT.** B1..B3 are fixed and checked by the tests. N1 and N4 are fixed, N2, N3 and N5 are documented, and N6 is
tested. N7 and N8 are worth a line in the manual or a later listen, but they don't block.
