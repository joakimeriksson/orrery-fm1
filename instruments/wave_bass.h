/* SPDX-License-Identifier: GPL-3.0-only */
/* The wave bass: ARGO STAGE's plucked, bright sequenced bass (PR #27, d76c363) as an instrument. Two copies of one wave a few
 * cents apart, each going from an open wave to a softer one as the note dies; the pitch falls into place in the first
 * milliseconds. A note is a pluck: it rings its own length and its end is not listened to. Mono, the same in both ears.
 * With every control in the middle it is STAGE's sound; there is no filter and no equalizer in it. */
#ifndef MD_WAVE_BASS_H
#define MD_WAVE_BASS_H
#include "core/instrument.h"
#include "adapter_common.h"
#include "builtin_ids.h"
#define MD_WAVE_VOICES 4u
#define MD_WAVE_TICK 32u
/* LEVEL has the CS-80's number: a mixer sends it to either. The others are 64 as STAGE has it */
enum { MD_WAVE_BRIGHT = 1, MD_WAVE_LEVEL, MD_WAVE_LENGTH, MD_WAVE_DETUNE, MD_WAVE_PUNCH, MD_WAVE_PARAMS = MD_WAVE_PUNCH };
typedef struct { uint32_t a, b, inc, age; int32_t open, soft, gain, last; uint8_t band, on; } md_wave_voice_t;   /* age: envelope points, Q16 */
typedef struct {
    uint8_t v[MD_WAVE_PARAMS];
    uint32_t at, next;
    int32_t pop;                                 /* what a note cut off left: it falls away, no click */
    md_wave_voice_t voice[MD_WAVE_VOICES];
} md_wave_bass_state_t;
extern const md_instrument_desc_t MD_WAVE_BASS;
#endif
