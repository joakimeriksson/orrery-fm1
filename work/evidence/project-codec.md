# M5-01 evidence: the project codec

Owner: claude. Date: 2026-12-23. Worktree /Users/joakimeriksson/work/orrery-fm1-m4, branch m4-01-project-model on
origin/main 7599ac7, uncommitted (with M4-01..M4-04 accepted, M4-02 accepted, M4-05 in review). Decision:
work/decisions/003-project-format.md (revises 002's regions for the five tracks).

| File | SHA-1 |
| --- | --- |
| core/project_format.h | 7e1bcf0dfac26560c2c56ad2dc5b411a04292f54 |
| core/param.h | c29edbc8a0d5d9bbdb45b46abc7f739fe1648694 |
| core/project.h | 534b52378d6758e8ca42a71ab2717e2569ccc7f2 |
| core/project_codec.h | 58e92741c2f48ac63aefca967e5d345f0e750c3a |
| core/project_codec.c | d46bdb9cb99f9e74967cdfc98d60911af6f7cfc6 |
| core/edit.c | 0df91ecf79420a067b1449737dc69b228588d649 (after M4-05 N7; the reviewer saw 642d5af4 stale) |
| tests/native/codec_test.c | e567435429f7f33813e488ba771a792d1fa743c8 |
| tests/native/contracts_test.c | ead6bc97c723c5cdf045616729b2a3ad4dcabbb4 |
| work/decisions/003-project-format.md | cbd5c18ce1b77360901d9bf8f8a24c9ac11202d6 |
| work/decisions/002-contracts.md | 05efe00cdaee617e6839e37ea94a8fc16d9a856f |
| PLAN.md | f39782659201a818843be8ba4d180d4acc2ff28e |

## Acceptance

- **Max payload <= 8176 (target 8096):** 8096, every region fixed (static asserts in core/project_format.h;
  contracts_test checks the offsets independently: 64, 224, 384, 6784, 7040, 7328, 7840, 8096).
- **Round trip exact:** codec_test `test_round_trips` (both bands of the module: 2600/2600/Eminent/Mini Pops/box and
  2600/Synthex/ENSEMBLE/Mini Pops/box; a 23-byte UTF-8 name, the top tempo, a seed): decode equals the model (all
  but the sections' runtime tags, which decode as 0..), and encoding the decoded project gives the same bytes.
  `test_layout`: the header's fields where decision 003 puts them, the CRC the IEEE one (check value of
  "123456789" 0xcbf43926), track records and the sound pool at their offsets.
- **Every fixed region at its fullest:** `test_fullest`, both bands: twenty patterns of 64 steps with every field
  at its top (chord payloads with the ninth quality and three raised tones, every hit the kit has, ties, slides
  where the instrument slides, accents, gates 1 and 200, probabilities 1 and 100, 8th triplets, swing 75,
  transposes ±48), five tracks' settings at their limits, thirteen effect slots (90 of the 124 payload bytes), 32
  sections, 48 locks over all seven destinations with the three global ones owned: round trip exact, and every
  track, pattern, step, section, lock and effect record of the image non-zero.
- **Malformed input refused, the project in hand unchanged:** `test_refusals` (after each, the current project is
  compared with its copy): each of the 8096 bytes flipped (one bit) is refused (MD_ERR_FORMAT, or the frame's reason
  for the magic and lengths); with a correct CRC: a short buffer, schema 2 (MD_ERR_VERSION), the magic, the header
  and total lengths, four tracks, reserved bytes in the header, a track and the effect region, a track's sound offset,
  an unknown instrument (MD_ERR_NOT_FOUND), an unknown sound version (MD_ERR_VERSION), a sound past the pool, 49
  locks, 33 sections, a section past the count, a lock past the count, two locks on a step, a reserved lock
  destination, an owner without its lock, a gate of 255, a length of 65, a reserved pattern field, a section of 0
  bars, a negative level, an effect's payload length, an unknown effect, a name not UTF-8, a name without its NUL.
  The encoder refuses a project the model does not (a gate of 201) and writes nothing.
- **All supported edits remain saveable:** `test_editor_walk`: 6000 random edits through the editor's API with the
  real instruments and effects (steps, pattern fields, modes, double, locks on parameters that can be locked,
  knob turns, sections inserted, set and deleted, the mix, effects in every slot, tempo, copy and paste, undo); every
  one of the 2559 it accepted was encoded, decoded and compared: all equal. The walk reached 48 locks and 32
  sections.

`python3 tests/run_native.py`: PASS, 23 suites (ASan/UBSan), codec_test among them.

## Limits

The codec is not in the module yet: save and load from the panel, the bank write and RAM for the image are M5-02.
