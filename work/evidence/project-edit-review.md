# M4-01 review: the editable project model and undo

Reviewer: reviewer-claude-m4. Date: 2026-12-22. Worktree `/Users/joakimeriksson/work/orrery-fm1-m4`, branch
`m4-01-project-model` on origin/main 7599ac7, uncommitted (the files and SHA-1s of work/evidence/project-edit.md).
Read: AGENTS.md, EXECUTION.md (M4-01), CLAUDE.md, PLAN.md (sequencer, projects), decisions 002, 005, 007, 008.

**Verdict: revise.** One blocking finding (B1), three should-fix, some nits. Otherwise the model holds up well. A
300,000-operation random-edit fuzz against real instances found no atomicity, validity, undo or pool defect.

## Blocking

### B1. An Ensemble PRESET edit sends audio something other than what the project stores, and undo cannot restore it

`core/edit.c:128-147` (`param_diff`), `instruments/ensemble.c:52-53` (`MD_ADAPTER_BYTE_ACCESS`, PRESET = byte 0
only), against `instruments/ensemble.c:95` (the PRESET event runs `ens_load`, which overwrites ATTACK, RELEASE, ENS
and TONE).

`param_diff` decides that "the parameters explain the whole difference" by checking payload bytes. That assumes
each parameter's event changes only that parameter in the engine, and the Ensemble's PRESET breaks it.
`md_edit_param(track, PRESET, v)` rewrites byte 0 only. The diff then finds PRESET alone, and the pump sends one
PRESET event. The engine reloads the preset's envelope and tone. The stored payload keeps the old ATTACK, RELEASE,
ENS and TONE. The new sound is never sent whole.

Reproduced through a real `md_session_t` with the session sink (scratch `session_bind.c`):

```
ensemble PRESET -> 9: edit 0, pending 0; ATTACK stored 60, in the session 120 (was 60)
```

What follows from it:
- What is heard is not what SAVE writes. Reloading the project gives a different sound.
- An undo sends PRESET back, so the engine gets the old preset's defaults. It does not get the stored old
  payload, so a tweaked ATTACK, RELEASE, ENS or TONE is lost from audio. M4-06 requires "undo restores the exact
  sound".
- The session's base for those four parameters goes stale too: a lock restore puts the stale base back.

Event path against payload path, for every writable parameter of every preset and effect (scratch
`event_vs_payload.c`): 828 checked, 67 mismatches. All 67 are ENSEMBLE PRESET, on all 14 presets; every other
parameter of every engine agrees. `settings_access_test` misses this because it compares
apply(payload) with apply(edited payload), never an event with a stored edit.

Fix (either):
- Make the Ensemble's `settings_set(PRESET, v)` write what the event does: byte 0 = v, and bytes 1..4 from preset
  v, level kept. param_diff would then send PRESET, ATTACK, RELEASE, ENS and TONE in descriptor order (PRESET is
  index 0, first), and undo would be exact.
- Or add a descriptor flag for "this parameter's event reloads others", so param_diff sends the sound whole.

Then add the event-against-payload comparison to `tests/native/settings_access_test.c`.

## Should-fix

### S1. The session sink counts instrument, effect and insert-swap changes as published, and can stage a foreign payload into the old engine

`core/edit.c:297`, `:315`, `:379-382`.

The sink's `bind` and `effect` are NULL, so the pump marks them sent. `md_session_stage_sound` checks the payload
only against the descriptor bound now. Reproduced: on a session whose track 0 is a Synthex,
`md_edit_instrument(0, HARMONIC, preset 5)` gives this:

```
edit 0, pending 0, refused 0; the session's track 0 is still SYNTHEX, its PATCH now 5 (the Harmonic payload's byte 0 = 5)
```

Harmonic and Synthex are both version 1 with 2 bytes, so the Harmonic payload is silently applied as a Synthex
patch. When versions or sizes differ, the stage is refused and retried forever instead (see S2).

`md_edit_swap_inserts` and `md_edit_effect` have the same problem. The project's retargeted 0x1/0x2 locks and
swapped bypass flags are published, but the session's inserts did not move. The locks then drive the other
physical insert with the first effect's parameter IDs.

Decision 007 point 12 discloses the gap and gives it to M4-02. But the session sink is M4-01 code, and right now it
makes a wrong publication look complete. Give the session sink `bind` and `effect` callbacks that refuse
(UNSUPPORTED, so the panel can say why), or that bind through `MD_CMD_BIND` to the session's alternate and third
instruments. Do not stage a sound whose instrument was not bound.

### S2. Non-busy refusals are retried every pump forever, with `refused` counting each retry, while parameters are dropped

`core/edit.c:244-249`, `:286-361`, against `:274-276`.

`handed()` returns 0 for any error. For the bank, bind, sound, effect, commands and mixer, that keeps the
generation unsent, so the same refused hand-over is retried on every pump, `refused` goes up every time, and
`MD_PENDING_*` never clears. For a track whose sound is refused, the `continue` at `:298` / `:305` also holds back
that track's parameter changes indefinitely. A refused parameter (`send_params`), on the other hand, is dropped.

The documents disagree as well. Decision 007 point 12 says "a busy refusal … is retried … any other refusal is
counted in refused", which suggests no retry. `md_editor_t.refused` says "(retried)".

Pick one policy. Suggested: a permanent refusal marks the generation done, records `last_error`, and is counted
once.

### S3. The bank is published before the instrument it locks is bound

`core/edit.c:286-311`. The pump hands over the bank first, then bind and sound.

When an instrument replacement is undone, the bank brings back the old instrument's 0x0 locks while the new
instrument is still bound. With a sink that binds (M4-02), those locks fire on the wrong engine: a shared ID sets a
different parameter, and a missing one is NOT_FOUND. The fuzz's mirror sink counted 2 to 5 bank publishes per
30,000 operations with an instrument lock whose ID the bound engine does not have.

Hold the bank while any track's bind is pending, or hand over bind and sound before the bank when the bank
references the new instrument.

## Nits

- `core/edit.c:710`: `md_edit_param` sends group 3 to `md_edit_mix`, which returns `MD_ERR_ARGUMENT` for an
  unknown mixer ID; edit.h says NOT_FOUND. `:696`: a reserved namespace returns `MD_ERR_RANGE`.
- `core/edit.c:317`: with `sink.effect` NULL, `fx_params` is not cleared when a slot's processor changes. A bit
  still pending is then read against the new descriptor and sent to the session's old effect.
- `core/project.c:177-201`: `md_project_validate` accepts a global owner with no locks. Decision 002 has the header
  "designate" an owner (255 = manual only); decision 007 makes ownership implicit. A loaded project with a
  designated owner refuses other tracks' locks until some commit's `owners_settle` clears it. Owner track 4 is also
  outside the wire's 0..3 (M5-01, already flagged).
- `core/edit.c:566`: `md_edit_instrument` with `MD_REPLACE_CLEAR_PATTERNS` clears patterns at once. Clear and mode
  wait for the bar line.
- `core/edit.c:715`: the K_PARAM key includes the track for the echo, reverb and master filter. The same shared
  knob turned from two tracks' pages becomes two undo points.
- `core/edit.c:610-628` and others: an edit that changes nothing (for example, swapping two empty inserts) still
  makes a new undo point identical to the current project, so the real previous undo is lost.
- `core/project.c:205`: `md_project_init`'s static project is 9.6 KiB of permanent device RAM for a one-time
  build. Decision 007 notes the cost.
- Not verified: the evidence's device `ram_text` 16,340 B is 16 B over the 16,324 B recorded before. Nothing hot
  changed, so this probably comes from main moving rather than from this change (only 44 B are left).

## What I checked and found correct

- **Atomicity.** Every edit works on `buf[scratch]` (`begin`) and commits only after `md_project_validate`. Every
  refusal returns before `commit_as`. The fuzz checked, after every refused operation, that `cur`, `undo`,
  `has_undo` and `gesture` were byte-identical to before: 0 failures in about 74,000 refusals.
- **Buffer rotation.** In `commit_as` (new point: cur←scratch, scratch←undo, undo←old cur; coalesced: cur←scratch,
  scratch←old cur) and in `md_edit_undo` (swap), the three indices stay distinct. Asserted after every operation.
- **Undo.** After a sealed edit that commits, `buf[undo]` is byte-identical to the project before it. No
  coalescing happens across a seal. Undo and redo flags (`undo_at_bar`, `undo_whole`) describe the edit between
  the two buffers. All asserted in the fuzz.
- **Performance state.** `both()` writes mute, solo and pattern to cur and undo; `begin` copies cur, so scratch and
  coalesced commits carry it. Asserted equal after every successful operation.
- **Locks.** Insertion is sorted and one per step (`lock_put`), and the 48 cap is checked. Owners are claimed in
  `lock_admit` and settled in `commit_as`, and on replace in `md_edit_lock` and after the drop in `md_edit_paste`.
  Double drops the second half's locks before copying. Mode, clear, instrument (0x0), effect (its group, all
  tracks for buses) and insert swap (0x1↔0x2 by XOR 0x3000) are handled, and the result is always revalidated
  (`md_seq_bank_validate`: order, namespaces 0..6, global owner = locking track; `locks_valid`: automatable,
  writable, int16, in range). The fuzz reached up to 40 locks and owned shared destinations on about 9,000
  publishes, with every buffer valid.
- **Pools.** `pool_put`'s bounds (`used - n_old + n_new`, the move length, the zeroed tail), `sound_set`,
  `md_edit_effect` (removal: `id` 0 with zero version and bytes), and `md_edit_swap_inserts` (adjacent payloads,
  `na + nb ≤ 124`). The fuzz filled all 13 slots with real effects, removed them and swapped them, then checked
  each slot's stored parameters against a live instance. All matched.
- **The pump against real instances.** A mirror sink with real instruments and effects bound and applied, run
  with and without random busy refusals (STATE and CAPACITY on a third of calls): after pumping, every stored
  parameter of every track and slot equals the instance's readback, the bank is identical, and the mixer is equal.
  0 failures over 10 runs of 30,000 operations (seeds 1 to 5, each with an idle and a busy sink), then 6 more runs
  with the undo and ordering checks added (seeds 1 to 3), all with Ensemble PRESET left out. With it included, B1
  shows up in about 900 operations.
- **The session.** `MD_CMD_SOUND` and parameter events share one FIFO ring, so a parameter sent after a staged
  sound is applied after it. Shared-destination parameters sent with track 0 reach the bus, and an active lock by
  any track keeps them underneath (`locked()` handles the global groups).
- **Adapters.** Each `settings_get`/`settings_set` matches its encode and apply (the author's test), and its
  event (my comparison), for every parameter except Ensemble PRESET. That covers the ARP field table, Eminent's
  byte 6 skip, the effects box's u16 and signed fields and its 16/18/19-byte lengths, and the effects' two bytes a
  parameter.
- **API 3.** Every descriptor uses `MD_API_VERSION` with designated initializers. `module/` is unchanged and does
  not use the editor. The author's device build (exit 0) covers compilation; I did not rerun it.

## Commands and results

- `python3 tests/run_native.py` (ASan + UBSan): **PASS: 19 native suites** (exit 0).
- `python3 tests/run_native.py edit settings_access`: these pass inside the full run above (`settings access: 828
  parameters checked, 13 live controls`).
- Throwaway checks, not in the repo, all in `/private/tmp/claude-501/s/647715523957/scratchpad/review/`. Each was
  built with `cc -std=c11 -O1 -g -fsanitize=address,undefined` against the worktree's sources:
  - `event_vs_payload.c`: for every parameter, an event on apply(payload) compared with apply(settings_set(payload)).
    `checked 828, mismatches 67`, all ENSEMBLE PRESET.
  - `fuzz.c [N] [skip_preset] [busy] [seed]`: random edit sequences on the real registry (24 kinds of operation),
    with the mirror sink and the invariants above. Results: `fuzz 20000 0 0` fails at about op 880 (B1);
    `fuzz 30000 1 {0,1} {1..5}`: `fails 0` in every run. The second build adds the S3 counter ("early instrument
    locks", 0 to 5 per run).
  - `session_bind.c`: the real session with the session sink; the S1 and B1 outputs quoted above.

---

# Re-review (2026-12-22, after the fixes listed at the end of work/evidence/project-edit.md)

**Verdict: revise.** B1, S2, S3 and the nits are fixed. The S1 fix introduces one new blocking defect (R1): it
binds an instrument and stages its sound in the same pump, and the session still checks that sound against the
instrument it had before.

## How each finding was fixed

| Finding | Status | How it was checked |
| --- | --- | --- |
| B1 Ensemble PRESET | **Fixed** | `settings_set(PRESET)` writes the preset's ATTACK/RELEASE/ENS/TONE (`instruments/ensemble.c:58-65`). My `event_vs_payload.c`, rebuilt: `checked 828, mismatches 0`. `fuzz.c` with PRESET included (seeds 11 to 13, busy on and off, 6 × 30,000 ops, 6 to 15 PRESET edits a run): `fails 0`. If a PRESET change plus kept tweaks cannot be explained by parameters, `param_diff`'s exactness check falls back to sending the sound whole. I traced that path by hand. |
| S1 session sink | **Partly fixed; see R1** | `admit` refuses what the session cannot play, at edit time and at init (`core/edit.c:192`, `:232`, `:410-419`). An instrument is bound with `MD_CMD_BIND` (`:420-426`). Admitted effects get every stored parameter (`:329-332`). |
| S2 retry policy | **Fixed** | `handed()` (`:250-255`): busy waits; any other refusal is counted and dropped. `send_params` (`:280-281`) follows it too. |
| S3 bank before bind | **Fixed** | Bind, then sound, then bank, in one pump (`:294-326`). The fuzz's "early instrument locks" counter is now 0 in every run (it was 0 to 5). |
| Nits | **Fixed** | Return codes are documented. `inst_params`/`fx_params` are cleared on replacement (`:166`, `:179`). An owner without a lock is refused (`core/project.c:187-191`). CLEAR_PATTERNS taking effect at once is documented. The shared-knob key no longer has the track (`:769`). A no-op makes no undo point (`:194`). Init builds in place (contract updated in project.h). |

## R1 (blocking): a replacement's sound is checked against the outgoing instrument and silently dropped

Files: `core/edit.c:298-312` (bind and stage in one pump), `:388-393` (`s_sound`), and `core/session.c:312-315`,
where `md_session_stage_sound` validates against `s->instrument[track]`.

`s_bind` only queues `MD_CMD_BIND`. `s->instrument[track]` changes when audio drains that command
(`core/session.c:414`). In the same pump the editor then calls `s_sound`, and `md_session_stage_sound` validates
the new payload against the old instrument's descriptor. What happens next depends on the pair:

- **Different settings version** (to or from the effects box or the MiniPops, which are v2): `MD_ERR_VERSION`.
- **Payload the old instrument's validate refuses**: `MD_ERR_FORMAT`.

Under the S2 rule both are dropped. The sound is marked sent, the pump returns 0 pending, and the new instrument
plays whatever it held before. Only when the payload is larger than the old instrument's maximum
(`MD_ERR_CAPACITY`) is it treated as busy and retried after audio has bound, and only then does it arrive.

Reproduced with the real session and the session sink:

- `session_bind3.c`, the lead's real pair: track 0 bound to the ARP 2600 with the Synthex as its alternate,
  `md_edit_instrument(0, SYNTHEX, preset 3)`:
  ```
  pumps until 0 pending: 1 (pending 0)
  after replacement: bound SYNTHEX (project SYNTHEX), 1 parameters differ from the stored sound, refused 1 (last -6)
  ```
  The Synthex keeps patch 0 while the project says preset 3. (Synthex → ARP on undo arrives, because 36 bytes is
  CAPACITY for the Synthex.)
- `session_bind2.c`, ARP 2600 → effects box preset 3:
  ```
  after replacement: bound ELECTRONIC FX (project ELECTRONIC FX), 9 parameters differ from the stored sound, refused 1 (last -5)
  after undo: bound ARP 2600 (project ARP 2600), 0 parameters differ from the stored sound, refused 2 (last -5)
  ```
  The undo's ARP sound is refused too. It matches only because the ARP instance still held its old state.

`test_session_admission` passes because its two fake instruments share version 1 and an accept-all validate, and
the edit_test fakes cannot show it.

The session's own contract adds to this. `md_session_stage_sound` says "bindings are fixed after init". With the
editor now issuing `MD_CMD_BIND`, the main loop reads `s->instrument[track]` while audio writes it.

Fix (one of these):
- `s_sound` returns `MD_ERR_STATE` (wait) until the session acknowledges the bind.
- The session keeps a main-side "bound choice" set when `MD_CMD_BIND` is submitted, and `md_session_stage_sound`
  validates against that.
- The sink passes the target descriptor through.

Then add a test with two real instruments of different settings versions or sizes, for example ARP 2600 ↔
Synthex, and ↔ effects box.

## New nits

- `core/edit.c:300-305`: a bind refused for good (non-busy) is counted, dropped and marked bound, and its sound
  is then staged to the instrument still there. `admit` makes this unreachable through the session sink, but a
  third-party sink would hit it. Skipping the sound when its bind was refused would be safer.
- `core/edit.c:332`: `~(uint64_t)0 >> (64u - param_count)` is undefined if a descriptor ever declares more than 64
  parameters. None does; the session's limit is 48.
- `core/edit.c:323`: when the bank publish is refused as busy after a bind went out in the same pump, the bank
  follows a pump later. The new instrument runs a block or more under the old bank's locks. This is rare: the
  staging was just opened, so it needs the ring to be full.

## Commands and results (re-review)

- `python3 tests/run_native.py` (ASan + UBSan): **PASS: 19 native suites**, exit 0.
- Scratch checks, rebuilt against the fixed sources
  (`/private/tmp/claude-501/s/647715523957/scratchpad/review/`):
  - `event_vs_payload.c` → `checked 828, mismatches 0`.
  - `fuzz.c 30000 0 {0,1} {11,12,13}` → `fails 0` in all 6 runs, early instrument locks 0, up to 44 locks.
  - `session_bind2.c` and `session_bind3.c` → R1, outputs above.

---

# Third review (2026-12-22, R1)

**Verdict: accept.** R1 is fixed and no new blocking or should-fix finding was found.

## What changed and what I checked

The fix is in the session.
- `core/session.c:228-230`: when `md_session_submit` successfully pushes an `MD_CMD_BIND`, it records the choice in
  `main_choice[track]`. It does so only when the bind is one audio will take (the track is in range, the value is
  ≤ 2, and that choice exists).
- `core/session.c:315-319`: `md_session_stage_sound` now validates against `choice[track][main_choice[track]]`. It
  no longer reads audio's `instrument[]`, which also removes the cross-context read.

I compared these conditions with audio's `bind()` (`core/session.c:405-418`). Audio switches in exactly the cases
the main side records:
- Out of range or no such choice: audio refuses, and the main side records nothing.
- Binding the instrument already bound: audio does nothing, and the main side records the same choice.
- `read_bases` fails: audio still switches, and the main side has already recorded it.

BIND and SOUND go through the one FIFO ring and neither is a release, so a sound validated against the choice is
applied after that choice is bound. A sound that was already in flight before a bind was validated against the
old instrument and lands on it before the BIND. A bind refused because the ring is full records nothing.

`choice[][]` is written only at init (`:146-148`), and `main_choice` starts at 0, the init's instrument (memset at
`:139`). The module's own binds (`module/orrery.c:418-421`, `:727-728`) go through `md_session_submit` too, so
they are covered. `module/` is unchanged.

The editor nits:
- A bind refused for good now drops that track's sound and parameters (`core/edit.c` pump: the `refused` counter
  check).
- The parameter mask shift is capped at 64 (`:340`).
- A bank refused as busy after a bind is documented at the call.

## Commands and results (third review)

- `python3 tests/run_native.py` (ASan + UBSan): **PASS: 19 native suites**, exit 0.
- My scratch checks, rebuilt against the fixed sources
  (`/private/tmp/claude-501/s/647715523957/scratchpad/review/`):
  - `session_bind3.c` (ARP 2600 → Synthex preset 3, real session and session sink): "bound SYNTHEX (project
    SYNTHEX), 0 parameters differ …, refused 0, command errors 0", and the same after undo.
  - `session_bind2.c` (ARP 2600 → effects box): 0 parameters differ, refused 0, command errors 0, replacement and
    undo.
  - `fuzz.c 30000 0 {0,1} {21,22}`, with Ensemble PRESET included and busy refusals on and off: `fails 0` in all
    4 runs.
- I did not rerun the device build (the author reports exit 0, crc 0cd8ece8). Nothing in the change is
  device-only.

## Left open (not blocking)

These are the limits work/evidence/project-edit.md already states:
- The editor is not yet in the module, so its RAM and an emulator run come with M4-02.
- There is no project codec, so the fifth track, the thirteen effect slots and owner track 4 are M5-01's.
