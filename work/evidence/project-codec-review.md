# M5-01 review: the project codec

Reviewer: reviewer-claude-m4. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, uncommitted.
I checked against EXECUTION.md's M5-01 acceptance and work/decisions/003-project-format.md. The files read were
core/project_codec.c/.h, core/project_format.h, tests/native/codec_test.c, tests/native/contracts_test.c and
work/evidence/project-codec.md.

**Verdict: accept.** I found no blocking or should-fix defects. There is one nit, about the evidence.

## Checks and results

### Refusals leave the current project untouched

- `md_project_decode` writes only `*staging`; it never touches the project in hand.
- `md_project_encode` validates before it writes anything. A project the model refuses leaves `out` unwritten.
- `put_step`'s range refusal cannot happen after validation: the validator's ranges are inside the 40-bit fields.
- codec_test `test_refusals` compares `CURRENT` with its copy after every refusal.

### Every region round-trips

- **The tests.** `test_round_trips` and `test_fullest` cover both bands. In `test_fullest` every record of every
  region in the image is non-zero, the model compares equal after decode, and re-encoding gives the same bytes.
  `test_editor_walk` saves and reloads all 2559 edits it accepted.
- **Canonical form (my probe).** For three projects, every byte except the CRC was flipped by nine masks and the CRC
  re-stamped, about 72,800 variants per project. The projects were band 0 default, band 1 default and the fullest
  band 0.
  - Accepted variants: 27,759, 27,578 and 41,697.
  - Every accepted variant re-encodes to exactly the same bytes: **0 not canonical**.
  - So no decoded field is dropped or normalised, and no byte the decoder ignores goes unchecked.

### Reserved and tail bytes are refused

I set one byte in each place below, re-stamped the CRC and decoded; every one was refused:

- the sound pool after the sounds, and its last byte;
- the effect payload after the payloads, and its last byte;
- name bytes after the NUL;
- an empty effect slot's version, and an effect's reserved flag bit;
- a lock value past the lock count;
- the box's MIDI channel out of range.

All but the last are refused with MD_ERR_FORMAT; the MIDI channel is refused with MD_ERR_RANGE.

### The CRC covers everything but its own field

- `crc_of` runs over all 8096 bytes with bytes 12..15 read as zero.
- `test_layout` checks it against the IEEE check value 0xcbf43926 and against a plain CRC of the image with the field
  zeroed.
- `test_refusals` refuses a single-bit flip of each of the 8096 bytes.

### The box and the 13 effect slots survive

- The box is track 4. `fill_max` puts its settings at the limits (MIDI channel OFF, level, pan, sends, flags, input,
  octave, record mode) and writes four full patterns.
- `fill_max` also fills all 13 effect slots: a filter and a phaser in each track's inserts, bypassed alternately, plus
  echo, reverb and a master filter. They take 90 of the 124 payload bytes.
- The whole model compares equal after decode.
- `MD_PROJECT_WIRE_TRACKS == MD_TRACKS` and the 13-slot budget are static asserts.

### No read past the input

- Decode checks `length < 64` before reading the header, and `length < 8096` before the CRC or any region.
- My probe decoded exact-size heap buffers of every length from 0 to 8096 under ASan/UBSan. There was no report.
  Every length short of 8096 was refused, and 8096 decoded.
- All accesses are byte-wise (`get16`/`get32`), so there are no alignment or endianness assumptions.

### Layout

- The offsets 64, 224, 384, 6784, 7040, 7328, 7840 and 8096 match decision 003.
- They are static-asserted, and contracts_test checks them independently.
- 8096 ≤ 8176.

## Nit

- **N1.** work/evidence/project-codec.md lists core/edit.c as 642d5af…. The file has changed since then (M4-05's N7:
  `md_edit_init` now numbers section tags), so that SHA no longer matches. The other 10 SHAs match. Refresh the SHA
  when M5-01 is recorded.

## Commands

| Command | Result |
| --- | --- |
| `python3 tests/run_native.py` | PASS, 23 suites (ASan/UBSan) |
| `python3 tests/run_native.py codec contracts` | PASS: `test_layout`, `test_round_trips`, `test_fullest` (band 0: sounds 104/512, effects 90/124, 48 locks, 32 sections), `test_refusals`, `test_editor_walk` (2559 edits), contracts |
| `codec_fuzz.c` (scratch, ASan/UBSan) | canonical: 0 of 97,034 accepted variants differ; tails and reserved fields all refused; lengths 0..8096: no over-read |
| SHA-1 check of the evidence table | 10 of 11 match; core/edit.c has changed since (N1) |

The probe is /private/tmp/claude-501/s/647715523957/scratchpad/review/codec_fuzz.c, built from codec_test.c's own
helpers.
