/* SPDX-License-Identifier: GPL-3.0-only */
/* The ribbon on the SELECT encoder, as CS-1 has it (twochannels, GPL-3.0-only; app_loop() in its cs1.c, at its
 * defaults): a detent bends by RANGE, up to two octaves either way; left alone it springs back to the note. Main loop
 * only, milliseconds in; the position is what MD_CS80_RIBBON takes. */
#ifndef GLIMT_RIBBON_H
#define GLIMT_RIBBON_H
#include <stdint.h>
#include "engines/cs1_tables.h"
#define RIBBON_RANGE 70u                /* CS-1's knob values: the cents a detent (RIB_CENTS), */
#define RIBBON_RETURN 40u               /* the spring's time (RIB_MS), */
#define RIBBON_DELAY 28u                /* and how long it waits, 0 .. 3 s on a square law */
#define RIBBON_MAX (24 * 256)
typedef struct { int32_t pos; uint32_t moved, stepped; } ribbon_t;   /* pos: 1/256 semitone */
static inline void ribbon_turn(ribbon_t *r, int32_t clicks, uint32_t ms)
{
    int32_t p = r->pos + clicks * ((int32_t)RIB_CENTS[RIBBON_RANGE] * 256 / 100);
    r->pos = p < -RIBBON_MAX ? -RIBBON_MAX : p > RIBBON_MAX ? RIBBON_MAX : p;
    r->moved = ms;
}
static inline void ribbon_spring(ribbon_t *r, uint32_t ms)   /* every pass of the main loop */
{
    if (r->pos && ms - r->moved > RIBBON_DELAY * RIBBON_DELAY * 3000u / 16129u) {
        uint32_t dt = ms - r->stepped, tau = (uint32_t)RIB_MS[RIBBON_RETURN] / 3u + 1u;
        if (dt) {
            int32_t d = r->pos * (int32_t)(dt > tau ? tau : dt) / (int32_t)tau;
            if (!d) d = r->pos > 0 ? 1 : -1;
            r->pos -= d;
        }
    }
    r->stepped = ms;
}
#endif
