# M5-03 review: backup and restore of the STUDIO project

Reviewer: reviewer-claude-m4. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, uncommitted.

What I checked against:
- EXECUTION.md's M5-03 acceptance and decision 014;
- work/evidence/backup.md (its 5 SHA-1s match the files);
- fm1-dock at ~/work/fm1-harbor-c1, origin/main (v1.1.3-25-g2358f4f), read-only: tools/dock.py, tools/hbdeploy.py
  and firmware/src/dock.c (`D_BANK_WRITE`, `bank_put`, `h_bank_load`).

**Verdict: accept.** One should-fix is about documentation only: the decision describes an interrupted transfer as
worse than it is. Three nits follow.

## The scope deviation (no HB_F_DATA protocol in the module)

**The argument holds.** fm1-dock's bank write already does what the planned module protocol was for. At dock.c
`D_BANK_WRITE`:

- **Bounded staging in RAM.** The B frame carries the length (≤ HB_BANK_MAX, otherwise `D_TOO_BIG`), the CRC and the
  module's name. D frames go into `bw_buf` at 256-byte aligned offsets: a misaligned or wrong-sized chunk is
  `D_BAD_MSG`, and each chunk sets a bit in `bw.have`.
- **Nothing touches the flash or the module before E.** E checks that every chunk arrived (`D_MISSING`) and that the
  CRC matches (`D_BAD_CRC`).
- **Only then the write.** If the module that owns the bank is playing, it is stopped. `bank_put` erases, writes the
  data, writes the header last and reads it back (`bank_check`). Then the module is started again.

Against the acceptance:

| Acceptance item | What happens |
| --- | --- |
| Duplicate chunks safe | a resent D chunk overwrites the same offset with the same bytes |
| Out-of-order data | placed by offset, so order does not matter; misaligned chunks are rejected |
| Oversized data | rejected by the dock (`D_TOO_BIG`), and by project.py before sending |

The module has no bulk channel to a computer (`midi_send` is three bytes), and the emulator image has about 2.4 KiB of
flash left. Using the dock's protocol and adding a computer tool is the right trade-off. Option B (an import into
STUDIO without the flash) is honestly left to the owner.

## S1 (should-fix, documentation): an interrupted bank-put is safer than decision 014 (5) and the evidence say

Decision 014 (5) says:

> An interrupted bank-put leaves the bank … either written whole, or without a valid header … The project in STUDIO
> at that point is lost to the restart either way.

The dock's code shows otherwise:

- **Interrupted at any point before E** (the USB cable, the computer, the tool): nothing is written and the module is
  *not* stopped. The bank on the unit and the project in STUDIO are both intact.
- **Power lost after E, during `bank_put`:** this is the only way to leave the bank without a valid header (the next
  load says NONE SAVED). ORRERY was already stopped then, so unsaved STUDIO work is lost.

So the acceptance's "interrupted transfer leaves the playing/current project intact" holds in the ordinary case. Fix
decision 014 (5) and the evidence's acceptance row to say this.

## Checked and found correct

- **project.py's frame check** (`frame()`) follows the decoder's order: length, then magic, then schema (its own
  message), then header and total length, then the CRC over everything with its own field zeroed. It requires exactly
  8096 bytes, which is stricter than the decoder's "at least" and right for a bank. The deep check (`project_check`)
  is the module's own decoder with the same registry as orrery.c's `studio_env`: the same seven instruments in the
  same order, and `MD_FX_REGISTRY`.
- **`pack --with`:**
  - The project goes first as ORRERY bank 0. Its version is taken from the backup's bank 0, or else from another
    ORRERY bank.
  - ORRERY's other banks are kept byte for byte with their names and versions. Other synths' banks and the old
    project are dropped.
  - The image passes `frame` and `deep` before anything is written.
  - My probe ran the dock's own `hbdeploy.bank_write_frames` over the packed file. Each bank's B frame carried idx
    0, 1 and 2, the right lengths (8096, 240, 3000) and the right CRCs, and the D chunks reassembled to the bytes.
  - Name matching is exact-case on the unit ("ORRERY"), and bank-put writes each entry by its name and idx. I found
    no way to write a wrong bank.
- **Reading .hbk files:** project.py's `hbk_unpack` is stricter than the dock's: it also refuses trailing bytes and
  duplicate banks. It reads what the dock's `hbk_pack` writes, and the dock reads what project.py writes
  (project_tool checks both directions).
- **The manual's commands match dock.py:** `bank-get [NAME] -o FILE` and `bank-put FILE [NAME]`. bank-get has been in
  fm1-dock since v1.0.0 (commit f036b2e is in the v1.0.0 tag). The restore step (bank-put, then SEL + SAVE) matches
  decision 013's rule that nothing loads by itself.
- **The dock's write and restart claims** (header last, read back, stop and start of the owning module) are true as
  quoted. `h_bank_load` wants the exact length, so a short or other-length bank reads as NONE SAVED.
- **Tests:** project_tool.py passes all 24 checks. They include:
  - fm1-dock's own `hbk_pack` / `hbk_unpack`;
  - the emulator's saved project found in the flash file;
  - every refusal, with nothing written.

## Nits

- **N1.** `project.py info` without `--deep` does not check the track-count byte (header byte 52). In my probe, an
  image with 4 there and a re-stamped CRC passed `info`, and `--deep` refused it. `pack` always runs the deep check.
  Either check the byte in `frame()`, or say that `info` alone checks only the frame and CRC.
- **N2.** Restoring with `--with` writes three banks one after another. An interruption between them leaves the new
  project with the old scenes. dock.py says how many banks it wrote, so this is worth one line in the manual.
- **N3.** "Writing the banks restarts ORRERY" is true when ORRERY is the module playing. When another module plays,
  the bank is written without a restart. That changes nothing for the user, but it is more precise.

## Commands

| Command | Result |
| --- | --- |
| `python3 tests/integration/project_tool.py` | all passed (24 checks) |
| Scratch probe: project.py `frame` / `deep` on track count 4; `pack --with` a three-scene backup, then `hbdeploy.bank_write_frames` | N1; every bank's frames correct |
| SHA-1 check of backup.md | 5 of 5 match |

The module is unchanged by M5-03; the 23 native suites passed in the M5-02 re-review just before. I sent nothing to a
unit.
