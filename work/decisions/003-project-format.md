# 003: the project's bytes, v1 (M5-01)

Date: 2026-12-23. Owner: claude. Paths: `core/project_format.h` (the regions), `core/project_codec.h`,
`core/project_codec.c`, `tests/native/codec_test.c`, `tests/native/contracts_test.c`. It revises decision 002's
"Exact v1 wire regions"; what 002 says of the fields' meanings and rules stands.

## Why a revision

Decision 002 laid out four tracks. ORRERY plays five (the effects box is the fifth: its patterns, sound, inserts and
locks are a project's like the others'), and five tracks of 6-byte steps (7680 bytes) do not fit the bank with the
rest. No project has been written in 002's layout (the codec is this task), so v1 is revised rather than versioned.
It keeps 002's total, 8096 bytes in the 8176-byte bank, by packing what 002 left loose:

| Region | Start | Bytes | Was (002) |
| --- | ---: | ---: | --- |
| Header | 0 | 64 | 128 (76 reserved) |
| 5 track records × 32 | 64 | 160 | 4 × 32 |
| 20 pattern metadata × 8 | 224 | 160 | 16 × 8 |
| 1280 steps × 5 | 384 | 6400 | 1024 × 6 |
| 32 sections × 8 | 6784 | 256 | × 16 (8 reserved) |
| 48 locks × 6 | 7040 | 288 | same |
| Sound pool | 7328 | 512 | same |
| Effects: 13 records × 10, 124 payload, 2 reserved | 7840 | 256 | 11 × 12, 124 |
| End | 8096 | | 8096 |

## The fields

All multibyte fields little endian; every reserved byte zero, and a decoder refuses one that is not.

- **Header** (64): magic `MDP1` [0], schema u16 = 1 [4], header length u16 = 64 [6], total length u32 = 8096 [8],
  CRC-32 u32 [12], name bytes[24] [16], BPM Q8 u16 [40], song count u8 [42], loop u8 [43], seed u32 [44], lock count
  u8 [48], echo/reverb/master owners u8[3] [49], track count u8 = 5 [52], the four performance macros s8[4] [53..56] (decision 017: zero in a project saved before them, every macro at 0), reserved [57..63]. The CRC is 002's (IEEE,
  reflected 0xedb88320, initial and final XOR 0xffffffff) over all 8096 bytes with its own field zero.
- **Track** (32): 002's record unchanged (instrument ID, sound offset, length, version, selected pattern, MIDI
  channel, level, pan, two sends, flags, input, octave, record mode, 8 reserved). The sound offset is stored and
  must be where the pool packs it (the tracks' sounds in track order, disjoint, the rest of the pool zero).
- **Pattern** (8): 002's, track-major then pattern-major; division may be MD_DIV_8TH_T (6), flags
  MD_PATTERN_COMMON_TONES on a chord pattern.
- **Step** (5, 40 bits little endian): payload bits 0..14, velocity 15..21, gate 22..29, flags 30..32, probability
  33..39. The model's ranges all fit (payload < 0x8000 in every mode, velocity and probability <= 127, three flags);
  the encoder refuses one that does not rather than truncate.
- **Section** (8): pattern[4] (the first four tracks; the box plays through a song), bars, transpose, mute mask,
  flags. Sections past the song count are all zero.
- **Lock** (6): 002's, strictly increasing by step, past the count all zero.
- **Effects**: thirteen 10-byte records, index track × 2 + slot for the inserts, 10 echo, 11 reverb, 12 master
  filter: processor ID u32, settings version u16, flags u16 (bit 0 bypass), payload length u16. Payloads are packed in
  record order in the 124 bytes after the records (their offsets derived, not stored), the rest zero; then 2 reserved.

## Encode and decode

`md_project_encode` runs `md_project_validate` first: what the editor admitted (its admission is that validator)
encodes; a project it refuses is not written. `md_project_decode` reads into the caller's staging project and
checks, in order: the frame (magic, then schema: MD_ERR_VERSION; header and total lengths, the buffer's length,
the track count: MD_ERR_FORMAT), the CRC, the reserved bytes, the stored sound offsets and empty sections, then the
whole model with `md_project_validate` (instruments known, sound versions, effects and their capabilities, locks
and owners, every range). The project in hand is never written: the caller publishes the staging project only on
MD_OK (M5-02). The section tags (decision 012) are not saved; a decoded project numbers its sections 0...

## Limits

- Schema 1 only; a later schema is refused with MD_ERR_VERSION (migration is M5-02's).
- The sound pool (512) and effect payload (124) are the model's pools: an edit that does not fit is refused when
  made. The module's instruments use at most 104 of the sound pool (two 2600s, Eminent, Mini Pops, the box);
  the fullest effect set (thirteen slots: a filter and a phaser in every insert, echo, reverb, a master filter)
  90 of the 124.
- The codec is main-loop code and not yet in the module (M5-02 adds save and load); RAM for an 8096-byte image is
  M5-02's to find.
