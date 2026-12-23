# M4-01 evidence: the editable project model and undo

Date: 2026-12-22. Owner: claude. Worktree `/Users/joakimeriksson/work/orrery-fm1-m4`, branch `m4-01-project-model`
from `origin/main` 7599ac7 (uncommitted). Native compiler Apple clang 21.0.0 (clang-2100.4.1.1), C11,
`-Wall -Wextra -Werror -pedantic`, AddressSanitizer + UndefinedBehaviorSanitizer (tests/run_native.py).
Design and its decisions: work/decisions/007-project-edit-model.md.

| File | SHA-1 |
| --- | --- |
| core/param.h | 7ea30812788b045faf2694c55c0d27232793c31f |
| core/instrument.h | 4b3801d05a8aa2d6a6ab43cad8e3e785ee03828b |
| core/instrument.c | 3719881d9012830c5566b93d332afeb30fa1f95d |
| core/effect.h | 940d5e86b43990712d596d0d5bf2b3aea8ee10b1 |
| core/effect.c | 43cc480dca2d85910dad1f28bc4d16c639326c84 |
| core/processor_internal.h | f88437f05245c0bc4f2e8b0117ade4441a4f490f |
| core/project.h | 12e0c6aa403daf7ba0b9dd68321d628e135878cf |
| core/project.c | 444489ce9311cbf43390735f1cdd26597256b0ae |
| core/edit.h | 99995312693fa079e2fa2943453c80ff01dee7fc |
| core/edit.c | 45ceb63784c120c39d39b334a2f96fad5cb9151b |
| core/session.h | fd140153a391c32fb60b210563f39fb14c3ccd3f |
| core/session.c | 83734897dc48f168c469cf7a3935ef57d64341fd |
| instruments/adapter_common.h | 3815956b648ca21e3f11524edaf49881ba6a3c4d |
| instruments/arp.c | 5ee604bd67763f1afb8935489f646f21f3a0de5f |
| instruments/eminent.c | 3ddc1320c18bfc0ab2b75ddbfe0b9634691f86ed |
| instruments/ensemble.c | 034d8b339111269de3245a25f8305dd6349313e2 |
| instruments/harmonic.c | 2122ba0d4c897815795d4b5ecae63b681f220b6b |
| instruments/minipops.c | a1a0bc371c29a3a61880f255e45f8ed2d9e1b392 |
| instruments/synthex.c | f400ee6fc616af637ba5df5768b2aeeebf3e6adf |
| instruments/electronic_fx.c | c4d82e4722a322698dfc93635abb640f19b6f88f |
| effects/fx_common.h | ae12ffd49a3af14310781e9071018007c036d036 |
| effects/echo.c | ba31a12289b0fc6734490176544380f492fa1998 |
| effects/filter.c | 8b65ab79e710930212e8608384396315ede8cdd8 |
| effects/phaser.c | 3e2659acbdb69e2718ad9ba7ecdd7f3f809b7d32 |
| effects/reverb.c | c3c64764f5840cfa251b6099d3d31694110c98fa |
| tests/native/edit_test.c | d3fdd0f58232d8026f0496f43972b09339967ea9 |
| tests/native/settings_access_test.c | 6a57d5160a4f14eb6ee818c4199c536d7a7897c9 |

## Commands and results (fresh, 2026-12-22)

- `python3 tests/run_native.py edit`: 17 cases pass (see below).
- `python3 tests/run_native.py settings_access`: 828 parameters of every preset of every instrument and every
  effect, plus 13 live controls; 828 event paths agree with the stored path; 262 preset-to-preset replays
  (decision 008).
- `python3 tests/run_native.py`: **PASS: 19 native suites** (the 17 before, edit_test and settings_access_test).
- Device build (fm1-harbor-proc dd948cd, `HB_MOUNT=$HOME/work/orrery-fm1-m4 ./build.sh --no-package --only
  --modules cs1,$HOME/work/orrery-fm1-m4/module`): exit 0. ORRERY: code 215,788 B, data 52, bss 205,532 of
  278,528, ram_text 16,340 of 16,384, crc 84f67fce; after the R1 fix code 215,896 B, bss 205,548, ram_text 16,340, crc 0cd8ece8. Untouched origin/main built the same way: code 214,552 B,
  bss 205,532, ram_text 16,340, crc 2e6130b5. So API 3 costs 1,236 B of flash and no RAM, and the RAM code was
  16,340 B before this work (CLAUDE.md's 16,324 is older). The module does not use the editor yet, so this shows only that
  API 3 builds for the device. The build's only warnings are the old -Wmissing-braces ones in transport.c, seq.c,
  router.c and orrery.c.
- Sizes (host, `sizeof`): md_project_t 9588 B, md_editor_t 29872 B, md_seq_bank_t 8136 B, md_session_t 72232 B.

## What the cases prove (tests/native/edit_test.c)

Test instruments are copies of the shared fakes, made inside the test so the shared fixtures are unchanged. They
are a mono lead (GAIN, a parameter wider than int16, a non-automatable one, and a CUT the pad lacks, plus SLIDE),
a poly pad and a four-voice drum kit, all with up to 200 bytes of settings, and an effect with up to 60.

| Case | Acceptance point |
| --- | --- |
| empty_project | A valid default project, drum and mono modes by capability, one panel track, nothing to undo; the first pump hands everything over once and the second nothing |
| validation | Two panel tracks, a non-zero section past song_count, a non-zero byte past the sound pool, a hit the kit lacks, malformed/overlong UTF-8 and 24-byte names are refused |
| refusal_changes_nothing | Atomic edits: a refused step, swing, lock or capacity edit leaves the project, its undo buffer and the bank generation byte-identical |
| undo_and_gestures | One-level undo and redo; a gesture is one undo point until sealed; another step starts a new one; mute, solo and launch survive undo and redo; a fader move is one gesture |
| half_double | Double copies steps and locks over the second half; half keeps what is past the end; double past 64 refused; half of 1 refused; length/double published at the bar line, a note at once |
| clear_mode | Clear keeps the shape, drops steps and locks, undoable; a mode the instrument cannot play is refused |
| copy_paste | A paste carries meta, steps and locks and replaces the destination's locks; a lock the destination lacks refuses the paste whole (project unchanged) or is dropped and counted with MD_PASTE_DROP_LOCKS; a drum pattern on a mono track is refused |
| locks | Non-automatable, too-wide, unknown, zero, reserved-namespace, out-of-range and empty-insert targets are refused; a step's lock is replaced in place; 48 a project, the 49th refused; a double needing more than the locks left is refused whole; locks stay sorted, one a step |
| shared_destinations | The first echo lock claims the echo for its track; another track's lock or paste is MD_ERR_STATE; the echo is free when its last lock goes; replacing the echo drops its locks in one undoable edit; echo bypass is refused (it has a return level) |
| instruments | Replacing an instrument drops its instrument locks, keeps mixer locks, replaces the sound, undoes whole; drum patterns refuse a pitched instrument unless MD_REPLACE_CLEAR_PATTERNS |
| pools_and_effects | 512-byte sound pool and 124-byte effect pool refused past capacity; repacking keeps the other payloads; an insert swap moves the payloads and bypass and retargets the locks (stable targets); removing an effect drops its locks |
| params | One parameter edit rewrites the stored payload byte, is one gesture, and is sent as a parameter with no sound reload; its undo too; range, live-control, unknown, no-access and reserved-namespace refusals; the mixer through the same call; insert and echo parameters (any track's echo); a whole sound with more than parameter changes is sent whole |
| review_fixes | No-op edits keep the undo; an owner without a lock is invalid; the shared echo knob from two tracks is one gesture; a non-busy refusal is counted once and dropped; a new instrument, its sound and its bank go out bind, sound, bank in one pump, and so does its undo; an instrument waits while the bank is busy; init refuses a project inside the editor |
| pump_retries | A refused publish or command is retried on the next pump with nothing lost; a launch of the same pattern is sent again |
| session_publication | With a real md_session_t: an edit never touches the live bank before audio takes it; undo is published; mute, mixer level, tempo and a sound reach audio with no command errors; a knob turn and its undo change the instrument's parameter with no sound reload; an echo parameter reaches the session's echo bus |
| session_admission | With a real session: an instrument outside the track's choices, an insert the session lacks and removing the echo are refused, with the project unchanged; the track's alternate is bound (MD_CMD_BIND) with its sound and its locks; undo binds the first again with its lock; an echo parameter reaches the session's echo; no command errors, nothing refused |
| session_bar_line | Running: a length edit waits for the bar line (the live bank keeps the old length mid-bar, the new one from quarter 4); a note edited while that swap waits stays pending, then goes at once; no sequencer faults |

## Not covered (stated limits)

- The editor is not in the module yet: it enters with M4-02, which brings its RAM (about 39 KiB: the editor plus
  init's static project, against about 73 KiB free) and the emulator run.
- The session sink cannot bind a new instrument or rebuild an effect chain (a session's are fixed at init).
  Those edits count as published, and M4-02 must bind them through MD_CMD_BIND or refuse them in the panel.
- No codec: the wire's fifth-track and thirteen-slot questions are M5-01's (decision 007, point 2).
- Sections are stored and validated, but section behaviour, seeking and editing are M4-03.

## Review (reviewer-claude-m4, work/evidence/project-edit-review.md) and what was done

| Finding | Done |
| --- | --- |
| B1 Ensemble PRESET stored differs from heard | settings_set(PRESET) writes the preset's ATTACK/RELEASE/ENS/TONE (instruments/ensemble.c); decision 008's rule; test_event_path (828, 0 mismatches) and replays |
| S1 session sink reports binds/effects as done | sink `admit` refuses at edit time what the session cannot play; session `bind` (MD_CMD_BIND to a choice) and `effect`; test_session_admission |
| S2 permanent refusals retried forever | one rule: busy waits, anything else is counted and dropped (handed, send_params) |
| S3 bank before the instrument it locks | binds and sounds go before the bank in one pump; a bind waits for the bank's staging; test_review_fixes checks "ISB" |
| Nits | edit.h error codes documented as returned; stale fx/inst parameter bits cleared on replacement; an owner needs a lock (validate); CLEAR_PATTERNS at once documented; shared-knob gesture key without the track; no-op edits make no undo point; init's static gone; RAM code measured on main (16,340 there too) |

The reviewer's own checks rerun against the fixes (/private/tmp/claude-501/s/647715523957/scratchpad/review): event_vs_payload 828 checked, 0
mismatches; fuzz.c with Ensemble PRESET included, 8 runs of 30,000 operations (busy refusals on and off): 0 fails,
sink refused 0.

## Re-review R1 and what was done

| Finding | Done |
| --- | --- |
| R1 a replacement's sound validated against the old instrument (bind queued, not yet taken) | core/session.c: `main_choice[track]` set at submit of a bind naming a choice; `md_session_stage_sound` validates against that choice and no longer reads audio's `instrument[]` |
| nit: a bind refused for good still staged its sound | the editor drops that track's sound and parameters with it (core/edit.c) |
| nit: shift past 64 parameters | the effect's full mask is capped at 64 |
| nit: a bank busy after a bind follows a pump later | documented at the call (the ring was full; it goes before any later sound) |

Test: edit_test test_session_admission binds STRICT (version 9, two bytes exactly, refused by the lead) on track
3 through the editor, then undo and redo, all refused 0; and on the session alone: a sound staged right after
a bind is checked against that bind's choice; a bind naming no choice changes nothing (one command error).
19 native suites PASS. tests/integration/backing_native.py all passed; tests/integration/part_iv_native.py 31 ok,
exit 0 (the module's own bind-then-sound path). The reviewer's session_bind2.c (ARP 2600 to the effects box) and
session_bind3.c (ARP 2600 to Synthex) against the fix: bound and project agree, 0 parameters differ, refused 0,
command errors 0, also after undo. fuzz.c 4 more runs of 30,000: 0 fails.
