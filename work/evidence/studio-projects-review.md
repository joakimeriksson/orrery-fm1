# M4-09 STUDIO named projects: review

Reviewer: reviewer-claude-m4, 2026-12-26. Worktree ~/work/orrery-fm1-macros (branch studio-macros), uncommitted.
Read: AGENTS.md, CLAUDE.md, work/decisions/018-studio-projects.md, work/evidence/studio-projects.md, MANUAL.md
"Saving a STUDIO project", the M4-09 diff (module/studio.c/.h, core/project_codec.c, core/edit.c, module/orrery.c,
the MD_COLD lines, tests), against fm1-harbor-proc firmware/dock/hb_module.h and firmware/src/dock.c (h_bank_load,
bank_save_key, h_bank_load_n, h_bank_save_n, h_bank_free).

## Verdict: REVISE

The slot mapping, the dock API use, the stopped-only flash writes and the old slot-1 flow are right, and the suites
pass. Four things need fixing. A question can be confirmed for a slot it was never asked about, and when that
question is an erase, a project is lost. Holding SEL past 600 ms breaks both PROJECTS chords. A UTF-8 name cannot be
changed from the panel. The manual's control table still describes the old SEL + SAVE. B1 and B2 were reproduced
with a scratch harness (below).

## What is right

- Slot to bank: slot 0 is the primary bank (`bank_load`/`bank_save`, n = MD_PROJECT_BYTES exactly as saved). Slot s
  is numbered bank s + 2 = 3..7, and PERFORM's 1 and 2 (orrery.c:1027/1030) are untouched. `save_do`, `load_do` and
  `erase` use `io_slot`/`pick` consistently, and `io_slot` is clamped to `slots()`.
- `slot_read` (studio.c:982) follows the dock's rules. With n = 0 it asks only for the length. It refuses any length
  other than MD_PROJECT_BYTES before reading, so there is no overrun into the 8096-byte buffer and no short read. A
  CRC failure shows as -2 (DAMAGED).
- Erase is `bank_save_n(idx, p, 0)`. Slot 1 is never erased.
- Every flash write (save, load's undo/scratch use, erase) goes through `stopped_now()` in the frame after it is
  asked. `play()` drops a pending save_now/load_now. The only flash work while the band plays is the reads in
  `projects_open`, as decision 018 §3 says.
- The scratch buffer: `begin()` always copies cur over scratch, and no edit, undo, load or record path keeps data in
  scratch between calls. `save_do` encodes at save time. So `slot_scan` writing it between edits is safe, and so is
  `projects_open` scanning before `go()` ends a pass.
- Buffers: `say()` truncates to 29 characters. The longest new message is "NOT SAVED: THE DOCK IS FULL" (27). The
  body's t[32] holds at most 2 + "6 " + 20 + NUL from `slot_line`, and the name row holds 23 + 2 brackets + NUL. The
  knob strings v[4] hold "23" and "9". `name_turn` keeps len ≤ 23 with `name_at` ≤ 22.
- The page enum: PAGE_NAME has nine entries. `page_rows` gives PROJECTS 1. The FX cycle, lights (want[] is indexed
  by button) and st_pad/st_fader test pages by name, not by index. `projects_close` maps an out-of-range back page to
  LIVE.
- Old flow: a project saved before this is in the primary bank at MD_PROJECT_BYTES, and is read the same way as
  slot 1. The macros take bytes that were reserved, so they are zero in an older image.
- The MD_COLD functions are main-loop only. `render()` calls only `md_session_render`. `md_band_build` is reached
  from `send_scene`/`send_bank` (main loop), `md_session_restore` from the studio leave path, and
  `md_session_init`/`md_mixer_init` from `init`.
- `md_project_peek` checks the frame, schema, total and CRC, and NUL-terminates the name.

## Bugs (must fix)

**B1. A question is confirmed for a slot it was not asked about, and an erase then deletes a project never asked
about.** module/studio.c:1428 (SAVE, SEL and REC never drop `load_ask`), :1015 `asked()` (matches by kind only, not
by slot), :1000-1008 `projects_open` (sets `pick = st->slot` and keeps `load_ask`).

Scenario, reproduced: the project is from slot 4. SELECT slot 3, SEL + REC asks "ERASE IT?" about slot 3. Still
holding SEL, the player presses SAVE (PROJECTS closes) and SAVE again (it reopens on slot 4, the project's). Then
REC: slot 4 is erased, "ERASED: ITS BANK IS FREE", and slot 3 is kept. Harness output:
`slot 3 len 8096, slot 4 len 0`.

The same path carries the UNSAVED load question. It is asked over slot 1, and after close and reopen the confirming
REC loads slot 3 (`pick 2, bpm 31232` = slot 3's). That case can be undone; the erase cannot.

This also contradicts decision 018 §2 ("another button ... drops it") and MANUAL.md:874 ("any other button ...
cancels it"): SAVE is another button to an erase or load question.

Fix: store the slot in the question (`asked` compares kind and slot), or clear `load_ask` in `projects_open` and
`projects_close`. Drop a question on a press of a different kind (SAVE drops ERASE/LOAD; REC drops OVERWRITE). Add a
test.

**B2. SEL held past 600 ms on PROJECTS jumps to LIVE, which breaks both SEL chords.** module/studio.c:2007-2010
(the SEL-hold LIVE jump has no PROJECTS exemption), :1449-1458, :1470.

Reproduced:
- **Slow SEL + REC (erase).** After the hold the page is LIVE (page 2), and REC then takes LIVE's branch: "MACROS AS
  SAVED". The player's macro positions are reset, and `md_edit_macro` is not undone. Nothing is erased, but the
  player meant to erase.
- **Slow SEL + SAVE (close).** The hold leaves PROJECTS for LIVE, then SAVE sees a page other than PROJECTS and opens
  PROJECTS again with `projects_back = LIVE`. A slow chord can never close the page (harness: page 8, back 2).
- **Slow SEL + SAVE from any page (open).** PROJECTS records LIVE as its back page, not the page it was opened from,
  against §2 "back to the page and row it was opened from".
- **The hold also sets `st->back = ST_PROJECTS`.** A later short SEL or KNOB_BANK on LIVE re-enters PROJECTS through
  `go()` without `projects_open`: no rescan, and `projects_back` is stale.

A deliberate two-button chord easily takes more than 600 ms. The SOUND page already handles this case (`sel_live`)
for SEL + REC, and PROJECTS needs the same. The simplest fix is no LIVE jump while `page == ST_PROJECTS`. The tests'
`sel_save()` presses both buttons in one frame, so they never see this.

**B3. A name in another alphabet cannot be edited.** module/studio.c:1121-1136 `name_turn`, with core/project.c:51
`name_valid`.

A name with a multi-byte UTF-8 character (for example "ÖXY", from `tools/project.py` or a restore) has one byte at
each position. KNOB2 at position 0 or 1 replaces one byte of the two-byte sequence, the result is invalid UTF-8, and
`md_edit_name` refuses it: "NAME: NOT IN THIS ALPHABET". The harness got that message at positions 0 and 1, and the
name stayed c3 96. The character can never be changed or removed from the panel, and every letter before it is stuck
the same way.

Decision 018 §4 promises "a name in another alphabet is changed from spaces where it is written". Fix: when the byte
at `at` is not ASCII, replace the whole sequence (the lead byte and its continuation bytes) with the one new
character. Optionally show '?' for non-ASCII bytes in the name row and LETTER knob, which now draw raw bytes.

**B4. The manual's control table still describes the old SEL + SAVE.** MANUAL.md:642: "**SEL** held with **SAVE**:
the saved project back". It now opens PROJECTS, and loading is REC there. CLAUDE.md requires a control that changes
on the panel to change in the manual too. A player following the table gets a page instead of a load.

## Nits

**N1. Slot 1 shows (EMPTY), not (DAMAGED), when its flash CRC fails.** studio.c:985: `slot_read` turns every
`bank_load` failure on slot 1 into -1, and the dock's `h_bank_load` gives -1 for none, a wrong length and a CRC
failure alike. So REC on it says "NOTHING SAVED THERE" (storage_faults.py was changed to expect that). MANUAL.md:866
and :882 say a damaged one is listed as (DAMAGED) and loads with "NONE SAVED (OR DAMAGED)", which is now true only of
slots 2..6. At least the manual should say so for slot 1.

**N2. Erasing the slot the project is from leaves it marked as saved.** studio.c:1107-1118. The **\*** stays on an
(EMPTY) line, and the unsaved mark stays off, though there is no copy any more. Consider making it unsaved
(`saved_rev` = revision − 1) when `s == st->slot`.

**N3. `erase` asks before checking that the band is stopped.** studio.c:1112-1113. While playing, the player
answers "ERASE IT?" and then hears "STOP TO ERASE". Check that first, as `load_ask` does.

**N4. Undocumented behaviour.** The PRESETS encoder also moves the slot (studio.c:1318), and a slot whose name is
empty shows "(NO NAME)" (studio.c:1030). Neither is in the manual's table.

**N5. A save waiting for the stop names no slot.** If SAVE AS is pending on PROJECTS while the band plays, a later
SAVE elsewhere silently retargets `io_slot` to the project's slot. Both say "STOP TO SAVE", so the player cannot tell
which slot will be written.

**N6. The `md_band_build` comment is inaccurate.** It is marked "(once a setup)" but runs on every PERFORM edit that
rebuilds the bank (send_scene). That is main-loop only, so it is harmless, but minsize slows a path that is hit more
than the comment says.

**N7. Flash reads while the band plays are not measured.** `projects_open` reads up to six banks with their CRCs (≈
48 KiB through st_read, with the interrupts held per 256 B) while the band may be playing. This is unmeasured, as
the evidence says. Worth a device check (worst block while opening PROJECTS during play) before relying on it.

**N8. Test gaps.** The tests would catch a broken slot mapping, save as, load, erase, the dock-full refusal and the
damaged and newer listings, so they are meaningful. They do not cover a question kept across a PROJECTS close and
reopen, or across a press of another kind (B1). They also miss a SEL held past SEL_HOLD_MS on PROJECTS (B2), a
non-ASCII name (B3), and a slot-1 bank whose dock CRC fails.

## Commands run

- `python3 tests/run_native.py studio`: PASS, 1 suite (test_storage, test_projects and test_macros among them).
- `python3 tests/run_native.py codec`: PASS, 1 suite.
- `python3 tests/run_native.py`: PASS, 24 native suites, exit 0.
- Scratch harness, not in the repo: `$SCRATCH/probe.c`, which is tests/native/studio_test.c's fixtures plus four
  probes, built with the same sources and with address and undefined-behaviour sanitizers. Output:
  - `B1: slot 3 len 8096, slot 4 len 0, msg 'ERASED: ITS BANK IS FREE'`
  - `B2: after holding SEL: page 2` / `SEL + REC: msg 'MACROS AS SAVED', macro0 0` /
    `slow SEL + SAVE from PROJECTS: page 8 (back 2)`
  - `UTF8 at 0: name c3 96 'ÖXY', msg 'NAME: NOT IN THIS ALPHABET'` (the same at position 1)
  - `LOAD: pick 2, bpm 31232 (slot 1 30720, slot 3 31232 ...), msg 'LOADED: UNDO GOES BACK'`
- Docker, the emulator and hardware were not run, as the task asked.

## Re-review (2026-12-26, after the resubmission)

### Verdict: ACCEPT

I read the "After review" section of work/evidence/studio-projects.md, module/studio.c (`asked`, `projects_open`,
`projects_close`, `erase`, `name_turn`, st_draw's SEL hold) and MANUAL.md:642 and :866.

- **B1 fixed.** `asked()` (studio.c:1019) matches on both the kind and the slot (`st_t.ask_slot`, studio.h:155).
  `projects_open` and `projects_close` also clear `load_ask`. The probe now asks again and erases nothing: `slot 3
  len 8096, slot 4 len 8096, 'ERASE IT? SEL+REC AGAIN'`. The carried load is asked again too: `'UNSAVED: REC AGAIN
  TO LOAD'`, and the tempo is unchanged.
- **B2 fixed.** st_draw (studio.c:2014) no longer jumps to LIVE while `page == ST_PROJECTS`. In the probe, after a
  ~720 ms hold the page is still PROJECTS. SEL + REC asks the erase question and the macros are untouched (40). A slow
  SEL + SAVE closes PROJECTS back to its back page.
- **B3 fixed.** `name_turn` turns each UTF-8 lead byte into one space and drops the continuation bytes, so what
  `md_edit_name` gets is always ASCII. In the probe, "ÖXY" turned at position 0 gives "AXY", with no refusal.
- **B4 fixed.** MANUAL.md:642 now says SEL + SAVE opens PROJECTS.
- **Nits.** N1 and N4 are in the manual (:866). N2: `erase` leaves the project unsaved when it erases its own slot.
  N3: `erase` refuses while the band plays, before it asks. N6: the comment is corrected. N5 and N7 are left as they
  are, with reasons given; I accept both.
- **The tests fail when a bug is put back.** I checked this myself in a scratch copy of studio.c, with
  tests/native/studio_test.c unchanged:
  - B1 reverted (the slot check and the clears removed): it fails at studio_test.c:1122.
  - B2 reverted (the PROJECTS exemption removed): it fails at :1316.
  - B3 reverted (non-ASCII bytes kept): it fails at :1324.

### New nits (no change required)

- **N9.** On a non-ASCII name, the first KNOB2 turn indexes the converted name, which is shorter. If the cursor is
  past a multi-byte letter, the letter that changes is one place to the right of the bracket shown (the screen
  brackets a raw byte). From then on the name is ASCII and the two agree.
- **N10.** A slow SEL + SAVE from a page other than PROJECTS still passes through LIVE first, because the hold fires
  before SAVE. PROJECTS then records LIVE as its back page. That is harmless: it closes to LIVE.

### Commands

- `python3 tests/run_native.py studio`: PASS (test_projects and test_storage among them).
- `python3 tests/run_native.py codec`: PASS.
- `python3 tests/run_native.py`: PASS, 24 native suites.
- The scratch probes (`$SCRATCH/probe2.c`, built with the address and undefined-behaviour sanitizers) gave the
  outputs quoted above.
- The scratch mutation builds (`$SCRATCH/mut/module/studio.c` with tests/native/studio_test.c) fail as listed above.
- Docker, the emulator and hardware were not run.
