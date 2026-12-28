/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef GLIMT_SMK_RIBBON_H
#define GLIMT_SMK_RIBBON_H
#include <stdint.h>

/* Main-loop state. Keep held pads in press order so reversing a slide
 * or lifting an older finger never cancels the last finger. */
typedef struct {
    uint8_t held[8], count;
    int32_t wheel;
} smk_ribbon_t;

static inline void smk_finger(smk_ribbon_t *r, uint8_t pad, int down)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < r->count; i++)
        if (r->held[i] != pad) r->held[n++] = r->held[i];
    if (down && pad < 8) r->held[n++] = pad;
    r->count = (uint8_t)n;
}

/* Signed 14-bit bend to 1/256 semitone. Square the travel for fine
 * vibrato near centre. Round both asymmetric endpoints to an octave. */
static inline int32_t smk_wheel(int32_t bend)
{
    int32_t x = bend == 8191 ? 8192 : bend;
    int32_t pitch = (x * x * 3 + 32768) >> 16;
    return x < 0 ? -pitch : pitch;
}

static inline int32_t smk_target(const smk_ribbon_t *r)
{
    static const int8_t steps[8] = {-12,-7,-5,-2,2,5,7,12};
    return r->wheel + (r->count ? 256 * steps[r->held[r->count - 1]] : 0);
}

/* Audio thread. Slew in pitch space at 44.1 kHz, about 70 ms/octave
 * on a slide and 180 ms/octave returning home. Keep fractional steps. */
static inline int32_t smk_slide(int32_t current, int32_t target, uint32_t frames)
{
    int32_t step = (int32_t)frames * (target ? 256 : 99);
    int32_t delta = target * 256 - current;
    return current + (delta > step ? step : delta < -step ? -step : delta);
}
#endif
