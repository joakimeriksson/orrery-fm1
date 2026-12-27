/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MD_PROJECT_H
#define MD_PROJECT_H
#include "effect.h"
#include "instrument.h"
#include "mixer.h"
#include "project_format.h"
#include "module/seq.h"

/* The editable project: everything a project holds, as the main loop edits it (PLAN.md "Projects and storage",
 * decision 002 "Exact v1 wire regions"). It is a logical model, never a byte image: M5-01 encodes it field by
 * field. Audio never reads it; core/edit.h publishes what audio needs through the session's staging and commands.
 *
 * Tracks. The model has the runtime's MD_TRACKS tracks (five: the effects box is the fifth), and so has the wire
 * (decision 003). Sections address the first four (MD_PROJECT_TRACKS): the box plays through a song.
 *
 * Pools. Each track's sound and each effect slot's settings sit packed in their pool in index order: track t's
 * payload starts where track t - 1's ends, so payloads are disjoint by construction and an edit that would not
 * fit is refused before it is made (md_project_validate is the admission). The pools are the wire's sizes. */
#define MD_PROJECT_NAME_BYTES 24u
#define MD_PROJECT_SOUND_POOL MD_PROJECT_SOUND_BYTES                  /* 512 */
#define MD_PROJECT_FX_POOL MD_PROJECT_FX_PAYLOAD_BYTES                /* 124: the effect region after its directory */
#define MD_FX_SLOT_INSERT(track, slot) ((track) * MD_MIX_INSERTS + (slot))
#define MD_FX_SLOT_ECHO (MD_TRACKS * MD_MIX_INSERTS)
#define MD_FX_SLOT_REVERB (MD_FX_SLOT_ECHO + 1u)
#define MD_FX_SLOT_MASTER (MD_FX_SLOT_ECHO + 2u)
#define MD_FX_SLOTS (MD_FX_SLOT_ECHO + 3u)
_Static_assert(MD_FX_SLOTS == MD_PROJECT_FX_SLOTS, "the wire's effect directory has every slot");
#define MD_PROJECT_BPM_MIN (40u * 256u)
#define MD_PROJECT_BPM_MAX (240u * 256u)
enum { MD_TRACK_MUTE = 1u << 0, MD_TRACK_SOLO = 1u << 1 };
enum { MD_INPUT_PANEL = 1u << 0, MD_INPUT_MIDI = 1u << 1 };
enum { MD_RECORD_STEP, MD_RECORD_OVERDUB, MD_RECORD_REPLACE };
enum { MD_FX_BYPASS = 1u << 0 };
#define MD_MIDI_CHANNEL_OFF 0xffu

typedef struct {
    uint32_t instrument;            /* stable instrument ID, nonzero */
    uint16_t sound_version, sound_bytes;   /* the payload in the sound pool (packed, track order) */
    uint8_t pattern;                /* selected pattern 0..3 (what a launch asked for) */
    uint8_t midi_channel;           /* 0..15, or MD_MIDI_CHANNEL_OFF */
    int16_t pan;                    /* -32767..32767 */
    uint16_t level;                 /* Q15 0..32767 */
    uint16_t send[MD_MIX_BUSES];    /* Q15 0..32767: echo, reverb */
    uint8_t flags;                  /* MD_TRACK_MUTE, MD_TRACK_SOLO */
    uint8_t input;                  /* MD_INPUT_PANEL (at most one track), MD_INPUT_MIDI */
    int8_t octave;                  /* panel octave offset -4..4 */
    uint8_t record_mode;            /* MD_RECORD_* */
} md_track_settings_t;
/* the four performance macros (ORRERY-STUDIO-PLAN.md 8.1), each -MD_MACRO_MAX..MD_MACRO_MAX */
enum { MD_MACRO_INTENSITY, MD_MACRO_MOVEMENT, MD_MACRO_BRIGHTNESS, MD_MACRO_SPACE, MD_MACROS };
#define MD_MACRO_MAX 50
typedef struct {
    uint32_t id;                    /* processor ID; 0 empty (and then every field zero) */
    uint16_t version, flags, bytes; /* settings version, MD_FX_BYPASS, payload in the effect pool */
} md_fx_slot_t;
typedef struct {
    char name[MD_PROJECT_NAME_BYTES];   /* UTF-8, NUL-terminated, zero after */
    uint16_t bpm_q8;
    uint8_t song_count, loop;       /* sections in use 0..32; loop 0/1 */
    int8_t macro[MD_MACROS];        /* the performance macros, -50..50 (0: as the project has it): what is sent
                                     * moves by them, the project's own values do not (core/edit.h) */
    md_seq_bank_t bank;             /* patterns, locks, seed and the global destinations' owners */
    md_track_settings_t track[MD_TRACKS];
    md_section_t section[MD_MAX_SECTIONS];
    md_fx_slot_t fx[MD_FX_SLOTS];
    uint8_t sound[MD_PROJECT_SOUND_POOL];
    uint8_t fx_payload[MD_PROJECT_FX_POOL];
    /* Each section's tag while it lives in the editor: kept by its edits and moved with it by an insert or a delete
     * (and by undo, which restores the project with its tags), new for an inserted one. A song playing finds its
     * section by it in a table edited under it (decision 012). Not saved: a decoded project numbers them 0.. */
    uint8_t section_tag[MD_MAX_SECTIONS];
} md_project_t;
/* What validation looks processors up in. Both registries must outlive the project's use. */
typedef struct {
    const md_instrument_registry_t *instruments;
    const md_effect_registry_t *effects;
} md_project_env_t;

/* An empty project: instrument[t] on track t (its sound its first preset's, or empty without presets), 120 BPM,
 * every pattern sixteen sixteenths of rests (drum patterns on percussion instruments, mono otherwise), levels
 * at unity, no sections, no locks, no effects, the panel playing panel_track (0xff none). An unknown instrument
 * or sounds past the pool are refused before *p is written; the result is validated. */
int md_project_init(md_project_t *p, const md_project_env_t *env, const uint32_t instrument[MD_TRACKS],
                    uint8_t panel_track);
/* Everything decision 002 asks of a project before it is published, plus what the descriptors allow: modes and
 * flags the track's instrument can play, drum hits it has, sounds and effect settings its descriptor validates,
 * pools, and every lock's target a declared automatable, writable parameter whose range fits int16, its value
 * in range and its global destination owned by its track. MD_OK or the first failure; no mutation. */
int md_project_validate(const md_project_t *p, const md_project_env_t *env);
/* Payload of track t's sound / effect slot s inside its pool (offsets are derived, never stored). */
uint32_t md_project_sound_offset(const md_project_t *p, uint32_t track);
uint32_t md_project_fx_offset(const md_project_t *p, uint32_t slot);
/* The descriptor of a lock target on a track: MD_ERR_NOT_FOUND for no such parameter (or processor), MD_ERR_UNSUPPORTED
 * for one that cannot be locked (not automatable, read-only, or a range wider than int16). */
int md_project_lock_param(const md_project_t *p, const md_project_env_t *env, uint32_t track, uint16_t target,
                          const md_param_desc_t **out);
/* A pattern the instrument can play: its mode, SLIDE only with MD_CAP_SLIDE, drum hits the instrument has. */
int md_project_pattern_playable(const md_seq_pattern_t *pattern, const md_instrument_desc_t *instrument);
/* A lock's step reference and back. */
#define MD_LOCK_STEP(track, pattern, index) \
    ((uint16_t)(((track) * MD_PATTERNS_PER_TRACK + (pattern)) * MD_STEPS_PER_PATTERN + (index)))
#define MD_LOCK_TRACK(step) ((step) / (MD_PATTERNS_PER_TRACK * MD_STEPS_PER_PATTERN))
#define MD_LOCK_PATTERN(step) ((step) / MD_STEPS_PER_PATTERN % MD_PATTERNS_PER_TRACK)
#define MD_LOCK_INDEX(step) ((step) % MD_STEPS_PER_PATTERN)
#endif
