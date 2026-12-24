# M5-04 review: persistence and interrupted writes

Reviewer: reviewer-claude-m4. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, uncommitted.

What I checked against:
- EXECUTION.md M5-04;
- decisions 013 and 014;
- work/evidence/persistence.md (its 7 SHA-1s match the files);
- the emulator image's dock: ~/work/fm1-harbor-proc, branch orrery-engines, firmware/src/dock.c `bank_find`,
  `h_bank_load` and `bank_save_key`, lines 882-946;
- fm1-dock main's `bank_put` (read in the M5-02 and M5-03 reviews).

**Verdict: accept.** I found no blocking or should-fix defects. There are three nits.

## The fault models against the dock's write order

The emulator dock's `bank_save_key` works in this order:
1. find the module's bank, or a free one;
2. erase two 4 KiB sectors;
3. write the 8096 bytes at +16;
4. write the 16-byte header [magic "HBK2", key, length, CRC-32] last.

`bank_find` matches on magic and key. `h_bank_load` then needs the exact length and the CRC. On a CRC failure it
returns -1 and clears the buffer; it logs "bank loaded" only when it succeeds.

| Test case | What it models | Matches the dock? |
| --- | --- | --- |
| erased (8 KiB of 0xFF) | power lost after both erases | yes. A loss between the two erases leaves the first sector 0xFF, so there is no header either |
| no header (the bytes there, the header 0xFF) | power lost after the bytes, before the header | yes. A loss part way through the bytes also leaves the header 0xFF, so this covers it |
| bad bytes | a flash fault under a good header | yes: the dock's CRC refuses it (no "bank loaded") |
| bad project (the dock's CRC re-stamped) | the dock loads, ORRERY's codec refuses | yes. The flipped byte is project byte 2000, in the steps region; the project's own CRC refuses it |
| restored | the bank as bank-put writes it | yes, see below |

The **restored** case writes, into a fresh unit's flash:
- a whole 8 KiB slot of 0xFF;
- the bytes at +16;
- a header of the same magic, the same key (derived from the module's name, so the same on any unit), length 8096,
  and `zlib.crc32`.

That is what `bank_put` / `bank_save_key` leave. The CRC is the dock's own: the bad-project case re-stamps with
`zlib.crc32` and the dock loads it, so `crc_upd(0, …)` is the standard CRC-32.

The test picks the first free slot from the saved offset, while the dock picks the first free one from `BANK_LO`.
That only changes the position, and `bank_find` searches every slot.

Interrupted bank-puts from a computer reach the flash through the same write order (main's `bank_put`). Cuts before
the final frame write nothing (M5-03 review, now in decision 014 (5)). So the same flash states cover the transfer
side.

## Could it pass for the wrong reason?

I ran three control runs on the emulator (`faults_control.py`):

| Run | Hat at 200 ms | Hat at 250 ms | "bank loaded" | What it plays |
| --- | ---: | ---: | --- | --- |
| restored flash, no SEL+SAVE | -0.05 | 0.80 | no | 120 |
| restored flash, SAVE alone | -0.05 | 0.80 | no ("bank saved" instead) | 120 |
| saved flash, SEL+SAVE | 0.78 | -0.10 | yes | 150 |

So:
- the tempo test tells 150 from 120 by a wide margin;
- the load is caused by SEL+SAVE and nothing else;
- "bank loaded" comes only from that load, because ORRERY's scene banks go through `bank_load_n`, which does not log.

The three no-bank cases (erased, no header, bad bytes) cannot prove that a load was attempted, because the dock logs
nothing on -1. The script and the boot are the same, deterministic ones as in the bad-project and restored cases,
where the load visibly happens, and those cases differ only in the bank's bytes. STUDIO's message for each refusal is
checked natively in studio_test `test_storage`. I accept this, with N1.

## No survival claim

I searched MANUAL.md, decisions 013 and 014, PLAN.md and the evidence files (storage.md, backup.md, persistence.md)
for survival, recovery, last-good and older-copy claims:

- MANUAL.md: "One project, and no older copy … If the power goes during a save, the project in flash is lost".
- Decision 013 (8): "no last-good copy … The previous project is not kept".
- persistence.md: "the previous project is not claimed to survive".
- PLAN.md keeps last-good recovery conditional on atomic storage.

Nothing claims that the previous project survives. That meets the acceptance's last clause.

## Nits

- **N1.** The erased, no-header and bad-bytes cases infer that the dock refused the load from the absence of "bank
  loaded". A positive marker would make them stand alone, for example a module log line for the refusal, or reading
  STUDIO's message on the screen before it lapses.
- **N2.** persistence.md says the emulator image's dock writes "then a read-back". fm1-harbor-proc's `bank_save_key`
  has no read-back, and it logs "bank saved" before the header is written. fm1-dock main's `bank_put` has the
  read-back. The order the faults model is the same in both.
- **N3.** A torn header (a power loss inside the 16-byte header write) is not modelled. It is logically covered: a
  torn length fails `h[2] != n`, and a torn CRC fails the CRC check. Worth a sentence in the limits.

## Commands

| Command | Result |
| --- | --- |
| `python3 tests/integration/storage_faults.py` | all passed. Saved at 0xea000; erased, no header and bad bytes play 120 with no bank loaded; bad project is loaded by the dock, refused by ORRERY, and plays 120; restored plays 150 (hat 200 ms 0.78). 0 overruns, normal boots |
| `faults_control.py` (scratch) | as in the table above |
| SHA-1 check of persistence.md | 7 of 7 match |

I sent nothing to a device. The control script is at
/private/tmp/claude-501/s/647715523957/scratchpad/review/faults_control.py.
