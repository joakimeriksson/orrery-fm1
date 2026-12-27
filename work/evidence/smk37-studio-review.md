# M4-07 review: STUDIO on the SMK-37

Reviewer: reviewer-claude-m4, 2026-12-23. Reviewed: the uncommitted change in /Users/joakimeriksson/work/orrery-fm1-m4
(branch smk-studio on origin/main 0770d72): module/studio.c, module/studio.h, module/orrery.c,
tests/native/studio_test.c, tests/integration/smk_emu.py, MANUAL.md "STUDIO on an SMK-37", decision 015, evidence
smk37-studio.md.

## What I ran

- `python3 tests/run_native.py studio`: PASS (12 tests, test_smk_controls among them).
- `python3 tests/run_native.py`: PASS, 23 native suites.
- A scratch probe outside the repo (a copy of studio_test.c with four extra cases, built like the studio suite
  with ASan/UBSan, in the session scratchpad; no repo file touched). It confirmed B1 and B2 below:

      PROBE entry: pad 3 on STEPS: mutes 0 -> 4, cursor 0, entry 1
      PROBE entry: pad 10 on STEPS: edited pattern B, the bass plays pattern 1
      PROBE pass: pad 1 on STEPS: bass muted 0 -> 1, still recording 1, step 1 gate 0
      PROBE pass+fader: strings 32767 -> 5160 during the pass, bass notes 1; one undo: strings 32767, bass notes 0

- Not run (as asked): Docker builds, fm1-emu, anything on hardware.

Checked and fine: st_config_t's initializer order in module/orrery.c:2871 (… slot_fx, `smk` → lcd_idle_running,
budget, `lamps` → smk) and the test's at studio_test.c:198; the HB_LED_PAD #ifdef (lamps 1 without, 3 with; the pad
static assert only where the macro exists); the button ids (14..17 match hb_module.h; ids above RIGHT dropped in
studio_ui; an FM-1 never sends 14..17, and the test checks no 0x80+ lamp is sent with smk 0); velocity-0 note-ons
and 0x80 note-offs reach st_pad with 0 and do nothing; the project pointer in st_pad (mute/solo/launch edit the
current buffer in place via both(), so `p` cannot go stale; pad 6's loop re-reads anyway); the STEPS lights are
bounded by the pattern's length and the view (`index >= length` skipped); leaving sets all eight pads idle, which
matters because PERFORM's leds(1) only repaints pads 0..3; PERFORM's full repaint restores the SMK lamps.

## Bugs

**B1. On STEPS during step entry or a recorded pass, the pads silently become the "elsewhere" map.**
module/studio.c:1017 makes pads steps only when `!st->entry && !st->rec`; otherwise it falls through to the MIX-page
map at 1018..1036. MANUAL.md:753 says that on the steps the pads are the sixteen steps, with no exception, and the
top row's lights keep showing steps 9..16 (studio.c:1656 tests only `!st->sel_down`), so the lights say one thing
and the pads do another. Failing scenarios (probe output above):
- Stopped, STEPS, REC (step entry on), hit pad 3 meaning "step 3": the strings are muted.
- Same, hit pad 10: the bass launches pattern B and `st->pattern[0]` becomes B while the recorder is still entering
  into A: the page shows B and the keys write A.
- Running, REC armed (a pass), hit pad 1: the bass is muted while recording; pad 7 is md_edit_undo with the pass's
  group open, which drops what was recorded so far and, in a REPLACE pass, brings back the steps the pass had
  cleared, after which the rest of the pass writes on top of them.
Fix: decide what the pads do in entry and in a pass, and make the code, the lights and the manual say the same. The
simplest: on STEPS in entry/pass, pads do nothing but what is documented (for example only 16 REC to end it), and
the lights show that.

**B2. A fader moved during a recorded pass joins the pass's undo point.**
st_fader (studio.c:1039..1043) commits md_edit_mix while the recorder's editor group is open, and commit_as
(core/edit.c:193) turns every key into the group's. Failing scenario (probe above): PLAY, STEPS, REC; during the
pass play a note and pull the strings fader down (32767 → 5160); when the pass ends, one undo (pad 7, or the EDIT
row's UNDO) takes away the pass *and* puts the strings back to 32767. MANUAL.md:756 says "One move of a fader is one
undo". On an FM-1 nothing can make a mix edit during a pass (the knobs edit steps there), so the faders are the
first control that reaches this path; riding a fader while recording is the obvious thing to do on this keyboard.
Fix: refuse fader moves while `st->rec` is past the count-in (say why), or hold them until the pass ends, or
document that fader moves during a pass are undone with it (and test whichever is chosen).

## Nits

- **N1.** Pad 16 "REC" (studio.c:1036) can only reach REC on pages where REC refuses: on STEPS and SONG pad 16 is a
  step / a section, so elsewhere it always says "REC: ON STEPS OR SONG" (the test checks exactly that). Its only
  working use is the B1 fall-through (ending entry or a pass on STEPS). MANUAL.md:755 "16 REC" oversells it.
- **N2.** pads[7], the REC light (studio.c:1673), is in the branch for pages other than STEPS, where rec and entry
  are always 0 (go() ends them): it is lit only on STEPS with SEL held during entry/pass. The manual (765) says the
  REC light shows "elsewhere".
- **N3.** With SEL held on STEPS the top row shows the pattern/solo map (studio.c:1656) while the pads still write
  steps (st_pad has no SEL case).
- **N4.** Pattern lights (studio.c:1671): "blue the one asked for" is `st->pattern[t]`, the pattern the pages edit,
  so a pattern chosen with PRESET on STEPS and never launched shows as asked; and amber shows `snap.pattern` while
  stopped too. snap.queued/requested would say "asked" exactly.
- **N5.** CC 70..73 on any channel, and notes 36..51 on channel 10, act in STUDIO on an FM-1 as well
  (orrery.c:3159, 3161). PERFORM already does this for CCs, so it is consistent, but an external controller whose
  knobs send CC 71/73 (often resonance/attack) now changes STUDIO's levels and replaces the undo. Also: note 43 on
  channel 10 used to be PLAY on every STUDIO page; on STEPS/SONG it is now step 8 / section 8 (CLAUDE.md's "note
  43 starts and stops the band" no longer holds in STUDIO there).
- **N6.** "One move is one undo" is really "until something seals": two separate moves of one fader with nothing
  between are one undo, and moving two faders at once alternates keys, so one undo reverts only the last CC step.
- **N7.** The _Static_assert at orrery.c:2763 checks KNOB_BANK and RIGHT but not FADER_BANK and LEFT (they match
  hb_module.h today: 15, 16).
- **N8.** EXECUTION.md's paths name tests/integration/orrery_emu.py for the SMK-37 case; it is a new
  smk_emu.py. Its "steps" check only says the screen changed, not which step.

## Verdict

REVISE. B1 (the pads' meaning on STEPS during step entry and a pass: mutes, launches that split the shown pattern
from the entered one, undo inside an open pass) and B2 (a fader move during a pass undone with the pass, against
the manual's "one move, one undo") must change or be decided and documented with tests. The rest of the change
(the pad and fader maps elsewhere, the lights' bounds, < > and KNOB BANK, the MIDI paths, the #ifdef, the config
order, leaving) is correct as far as I can see, and the native suites pass.

## Re-review (reviewer-claude-m4, 2026-12-23)

Re-read the resubmitted diff (module/studio.c st_pad, st_fader, lights; module/orrery.c's assert; the new cases in
tests/native/studio_test.c test_smk_controls; MANUAL.md "STUDIO on an SMK-37"; the evidence's "After review").

Ran:
- `python3 tests/run_native.py studio`: PASS (12 tests).
- `python3 tests/run_native.py`: PASS, 23 native suites.
- The same scratch probe as before, rebuilt against the fixed code (outside the repo):

      PROBE entry: pad 3 on STEPS: mutes 0 -> 0, cursor 0, entry 1
      PROBE entry: pad 10 on STEPS: edited pattern A, the bass plays pattern 0
      PROBE pass: pad 1 on STEPS: bass muted 0 -> 0, still recording 1, step 1 gate 0
      PROBE pass+fader: strings 32767 -> 32767 during the pass, bass notes 1; one undo: strings 32767, bass notes 0

Findings:
- B1 fixed: on STEPS with `entry || rec` the pads only say PADS WAIT FOR THE PASS (studio.c st_pad); rec and entry
  exist only on STEPS (go() ends them), so no other page can reach the open pass group. Manual and code agree.
- B2 fixed: st_fader returns while `entry || rec` (this includes an armed pass's count-in: conservative, documented
  as "in step entry or a pass they wait"). A fader can no longer commit inside the recorder's group.
- N1/N2 fixed (pad 16: the edited track's steps; no REC light), N3 fixed (STEPS lights are steps with SEL held),
  N4 fixed (queued/requested from the snapshot; stopped: the project's pattern; tested), N6 fixed (seal on another
  fader or after 600 ms; tested), N7 and N8 fixed, N5 documented in the manual.

New nits (no change needed for acceptance):
- R1. On an SMK-37 the screen is not painted while the band plays, so "PADS WAIT FOR THE PASS" / "FADERS WAIT FOR
  THE PASS" are not seen during a running pass (they are in stopped step entry); the pad simply does nothing.
- R2. In st_pad the pattern pads' `if (st->rec && t == st->c.record->track) rec_end(...)` is now unreachable (rec
  only on STEPS, where the pads return earlier). Harmless.
- R3. st_fader's `last` / `last_t` are function statics, not in st_t: not reset on st_enter (at most one extra or
  missing seal at the first move after re-entry). Harmless.
- R4. A fader moved during a pass is ignored, so its physical position and the level differ until it moves again
  (then the level jumps to it). Inherent to absolute faders; the manual says they wait.

Verdict: ACCEPT. No remaining bugs; the native suites pass and the probes that showed B1 and B2 now show neither.
