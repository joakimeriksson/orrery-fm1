# M5-04 evidence: persistence and interrupted writes

claude, 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4 (uncommitted). Decisions 013, 014.

| File | SHA-1 |
| --- | --- |
| tests/integration/storage_faults.py | 787fcc8a4628670168164d3d77f898e69a5d6147 |
| tests/integration/orrery_emu.py | a2de50a25ef2b73173b26a99216b989eacc4ae85 |
| tests/integration/project_tool.py | b65446a560fab5ee9fcd67b2e9134879ad06a8f1 |
| tools/project.py | ae5932b44ecfab73ba7e73dcfe665b4b10ab050a |
| module/studio.c | a097f060906be775da2f67367a0bcac228ee82cb |
| core/edit.c | 1cea033f17742374675e8940dbfee075dc96b57a |
| MANUAL.md | af2922282b1a290e5152ebe0bbf6bacbada828b6 |

## The mechanism, and what is claimed

One project in ORRERY's primary bank, written in place by the dock: erase, the bytes, the 16-byte header (magic
"HBK2", key, length, CRC-32) last (fm1-harbor-proc firmware/src/dock.c `bank_save_key`, the emulator image's dock,
which neither reads the bank back nor waits for the header before it logs "bank saved"; fm1-dock main's `bank_put`
writes in the same order and then reads the bank back). There is no second bank and no generation record, so **the previous
project is not claimed to survive** an interrupted save: the manual says a power loss during SAVE loses the saved
project, and the one in STUDIO lasts until power-off. No last-good recovery was added (it would need two reserved
banks with a commit record or an atomic host service: PLAN.md "Projects and storage").

## Fault injection (fm1-emu, its flash in a file)

`python3 tests/integration/storage_faults.py`: all passed. A project saved at 150 BPM (STUDIO on PULSE), the flash
changed, then a boot from it: STUDIO, SEL + SAVE, PLAY; the hat's period says which tempo plays (200 ms: 150, the
saved; 250 ms: 120, the scene's).

| Case (what a fault leaves) | The dock | What plays | Boot |
| --- | --- | --- | --- |
| erased: power lost after the erase (8 KiB of 0xFF) | no bank | the scene at 120 (250 ms 0.80, 200 ms -0.05) | normal, 0 overruns |
| no header: lost after the bytes, before the header | no bank | the scene at 120 | normal, 0 overruns |
| bad bytes: a project byte changed under a good header | no bank (its CRC) | the scene at 120 | normal, 0 overruns |
| bad project: the same, the dock's CRC made right | loaded | the scene at 120 (ORRERY's codec refused it) | normal, 0 overruns |
| restored: a fresh unit given the saved bank as bank-put writes it | loaded | the saved 150 (200 ms 0.78, 250 ms -0.10) | normal, 0 overruns |

In every case the unit boots as always (the session line in the log, no crash record), nothing plays before PLAY
(orrery_emu.py's "no autoplay" case), and a refused load leaves the project STUDIO made from the scene. STUDIO's
message for each (NONE SAVED (OR DAMAGED), SAVED ONE DAMAGED: KEPT, LOADED) is checked in `studio_test
test_storage`, not on the emulator's screen (the message has gone by the end of the run).

## Backup and restore

- The procedure is in MANUAL.md "Backing up to a computer": fm1-dock's `dock.py bank-get ORRERY -o FILE.hbk`, this
  repository's `tools/project.py info / extract / pack`, `dock.py bank-put`, then SEL + SAVE.
- `python3 tests/integration/project_tool.py`: all passed (the file side, 25 checks, fm1-dock's own reader included).
- The "restored" case above is the unit's side of a restore: the bank as bank-put writes it, loaded and played.
- `bank-get` / `bank-put` against a real FM-1 were not run (nothing was sent to a device).

## Other runs

- `python3 tests/integration/orrery_emu.py`: all passed (save, power cycle, load, no autoplay).
- `python3 tests/run_native.py`: 23 suites PASS.

## Limits

- Interrupted writes are simulated in the flash file as the dock's write order leaves it, not cut at random points
  of a real erase: a fault inside one 4 KiB erase leaves part of the bank 0xFF, which the "erased" and "no header"
  cases cover (no valid header either way).
- The device's flash timing and a real power cut were not tested.
- A header torn part way through its own 16 bytes is not modelled. It fails the dock's checks by its fields: a torn
  magic or key is no bank, a torn length fails the length check, a torn CRC the CRC.
- Three of the cases (erased, no header, bad bytes) show the refusal by the absence of the dock's "bank loaded" and
  by what plays; the reviewer's controls (persistence-review.md) show that "bank loaded" and the 150 come only
  with SEL + SAVE on a good bank. A log line of ORRERY's own on a refusal would make each stand alone (review N1).
