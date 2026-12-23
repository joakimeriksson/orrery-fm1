# 014 — Backup and restore of the STUDIO project (M5-03)

Status: implemented (claude, 2026-12-23), for review. The owner may still ask for the in-module import (B below).

## What the dock already does

fm1-dock (v1.0.0 and later; `tools/dock.py` and `tools/hbdeploy.py` in fm1-dock, read at origin/main 2358f4f) copies a
module's banks between the unit and a computer: `dock.py bank-get [NAME] -o FILE.hbk` and `dock.py bank-put FILE.hbk
[NAME]`. Each bank in a `.hbk` carries its length and CRC-32; the unit's bank write erases, writes and writes the
header last, then reads it back (`bank_put`); a module that plays when its bank is written is stopped before
(`release()`) and started after (`init()`), so it loads what is there (hb_module.h, the banks). STUDIO's project is
ORRERY's bank 0 (decision 013), its scenes banks 1 and 2: one `bank-get ORRERY` backs up both.

## Decision

1. **No transfer protocol in the module.** M5-03 planned an HB_F_DATA import into staging and an export protocol. The
   dock's bank transfer already checks lengths and CRCs, writes the header last and restarts the module, and the
   module has no other way to send bulk data to a computer (`midi_send` is three bytes; `data()` answers a status
   only). The emulator image has about 2.4 KiB of flash left (decision 013's evidence). So export and import are the
   dock's, and ORRERY adds a computer-side tool.
2. **`tools/project.py`**: `info` (the frame, the CRC and, `--deep`, a decode with the module's own instruments and
   effects: `tools/project_check.c`, the same codec and registry as module/orrery.c's studio_env), `extract` (the
   project out of a backup) and `pack` (a backup holding a project, checked first, keeping that backup's scene
   banks). Pure Python and the host's `cc`; nothing talks to a unit.
3. **Destination compatibility.** A backup's project is refused before anything is written if its frame, schema, CRC
   or model does not pass (an instrument or effect this ORRERY lacks, a value out of range). The audio budget is the
   scene's on the unit: STUDIO's SEL + SAVE says it if it refuses there (013 (9)).
4. **Restore.** `pack`, then fm1-dock's `bank-put FILE ORRERY`, then STUDIO's SEL + SAVE. A bank write restarts
   ORRERY if it is the module playing: what is in STUDIO and not saved is gone (the restart is the dock's; the manual says so). The scenes in
   the file are restored too, so `pack --with` an older backup puts that backup's scenes back as well.
5. **Interrupted transfers.** The dock stages the whole bank in its RAM (chunks at 256-byte offsets, a resent one
   taken again) and checks that all of it came and its CRC before it touches anything (`D_BANK_WRITE`, review
   backup-review.md S1). A transfer cut before its last frame writes nothing and does not stop ORRERY: the bank and
   STUDIO's project are as they were. Only a power loss during the flash write leaves the bank without a valid
   header (the next SEL + SAVE says NONE SAVED). A `--with` restore is three banks written in turn: cut between
   them, the new project is there with the old scenes. An interrupted bank-get leaves a cut `.hbk`, which this tool
   refuses. M5-04 tests interrupted writes on the unit's side.

## Left for the owner

- **A. This (done).** Backup = `dock.py bank-get ORRERY`, restore = `project.py pack` + `bank-put` + SEL + SAVE.
- **B. Also an import into STUDIO without the flash** (HB_F_DATA frames into a staging buffer, then STUDIO loads it,
  as the scene upload does): it would keep the current project until it is accepted and avoid the restart, but costs
  module flash (about 1 to 2 KiB) that the emulator image barely has.
