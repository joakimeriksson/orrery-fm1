# M5-03 evidence: backup and restore of the STUDIO project

claude, 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4 (uncommitted). Decision 014.

| File | SHA-1 |
| --- | --- |
| tools/project.py | 1d668de06b8cb03e6ae767464df55448a9336c6a |
| tools/project_check.c | 3d41510b313b08dcb923263f57ea82d9a99b3062 |
| tests/integration/project_tool.py | 423b794aae79c20269cf19d43ba0c24cbedd31be |
| MANUAL.md | fa1e9b65e09fea64da455f9d0d4edf91d97d1fcb |
| work/decisions/014-project-backup.md | f9869a67ccb365b3ffe559caa3134e416786db5a |

## Commands and results

- `python3 tests/integration/project_tool.py`: all passed (24 checks).
  - A sample image from the codec (`project_check --sample`) passes `info --deep`.
  - `pack --with` a backup in dock.py's format: the project first as ORRERY bank 0 (the backup's version), ORRERY's
    banks 1 and 2 kept byte for byte, the old project and another synth's bank left out; packed twice, the same
    bytes; `extract` gives the image back byte for byte.
  - fm1-dock's own `tools/hbdeploy.py` (fm1-harbor-c1 checkout) reads the file to the same banks, and this tool reads
    what its `hbk_pack` writes.
  - Refused, with nothing written: a flipped bit (CRC), one byte short, one over, schema 2 (CRC restamped), an
    instrument this ORRERY lacks (CRC restamped: the frame passes, the deep check refuses; `pack` too), another
    file's magic; a backup with a damaged bank, cut short, with bytes after its last bank, holding the project twice,
    without a project, or with a bank over 8176 bytes.
  - The project the module saved itself in fm1-emu (orrery_emu.py's storage case, the dock's flash file) is found in
    the flash, passes `info --deep` and reads 150 BPM, the tempo set before SAVE.
- `python3 tests/run_native.py`: 23 suites PASS (the module is unchanged by M5-03).

## Acceptance (EXECUTION.md M5-03)

| Item | Where |
| --- | --- |
| Export / import round trip reproducible | project_tool: reproducible, round trip; the transfer itself is fm1-dock's bank-get / bank-put (decision 014) |
| Duplicate chunks safe | the dock's frames (resent frames are taken again, hb_module.h); a backup with a bank twice is refused here |
| Oversized / out-of-order data rejected | oversize, cut and trailing data refused here; frame order is the dock's protocol |
| Interrupted transfer leaves the current project intact | decision 014 (5): the dock checks the whole bank before writing; a cut transfer changes nothing (review S1) |
| Lengths, checksum, destination compatibility | frame and CRC in Python; model and instruments by the module's own decoder (--deep) |

## Limits

- Nothing was sent to a unit: `bank-get` / `bank-put` against a real FM-1 were not run.
- A completed restore restarts ORRERY if it plays, losing an unsaved STUDIO project (said in the manual). Option B in
  decision 014 (an import into STUDIO without the flash) would keep it, at a flash cost.

## After the review (backup-review.md: accepted)

- S1: decision 014 (5), this file and the manual now say what the dock does: a cut transfer writes nothing.
- N1: `info` checks the header's track count (5); project_tool refuses an image with 4 there (CRC restamped).
- N2, N3: the manual says a `--with` restore cut between banks leaves the new project with the old scenes, and that
  a bank write restarts ORRERY only if it is the module playing.
