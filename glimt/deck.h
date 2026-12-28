/* SPDX-License-Identifier: GPL-3.0-only */
/* What a long backing needs beside the scenes' instruments: bells and pitched rolls (single partials that ring, sixteen at
 * once), one sweep whose pitch and level are drawn, and a reed. The first core starts them and
 * renders them, beside the lead: the second has the strings and the basses. Integer, a caller's state. */
#ifndef GLIMT_DECK_H
#define GLIMT_DECK_H
#include "city.h"
#define DECK_RINGS 16u
typedef struct { uint32_t phase, inc; int32_t env, left, right, decay; uint32_t wait, roll; } deck_ring_t;
typedef struct {
    deck_ring_t ring[DECK_RINGS];
    uint32_t at, sweep_phase, sweep_was, sweep_now, reed_phase, reed_inc;
    int32_t swell_was, swell_now, reed_to, reed;   /* Q15; the reed's in Q24 */
} deck_t;
/* wait: frames into this block; decay: 1/65536 of it each 32 frames. The faintest gives way when all ring */
static void deck_ring(deck_t *d, uint32_t inc, int32_t left, int32_t right, int32_t decay, uint32_t wait, uint32_t roll)
{
    deck_ring_t *g = &d->ring[0];
    for (uint32_t i = 0; i < DECK_RINGS && g->env; i++) if (d->ring[i].env < g->env) g = &d->ring[i];
    *g = (deck_ring_t){.inc = inc, .env = 32767, .left = left, .right = right, .decay = decay, .wait = wait, .roll = roll};
}
static void deck_reed(deck_t *d, uint32_t inc) { if (inc) d->reed_inc = inc; d->reed_to = inc ? 32767 << 9 : 0; }
/* the gains are Q12 with eight bits more: at the block's start, and what a frame adds */
MD_HOT static void deck_add(deck_t *d, int32_t *out, uint32_t n, const int32_t *from, const int32_t *step)
{
    for (uint32_t k = 0; k < DECK_RINGS; k++) {
        deck_ring_t *g = &d->ring[k];
        if (!g->env) continue;
        uint32_t i = g->wait, p = g->phase, inc = g->inc;
        int32_t env = g->env, l = g->left, r = g->right, v = from[g->roll] + step[g->roll] * (int32_t)i, dv = step[g->roll];
        g->wait = 0;
        for (int32_t *o = out + 2u * i; i < n; i++, o += 2, p += inc, v += dv) {
            int32_t x = (((city_sine(p) * env) >> 15) * (v >> 8)) >> 12;
            o[0] += (x * l) >> 15; o[1] += (x * r) >> 15;
            if (!((d->at + i) & 31u)) env -= (env * g->decay + 65535) >> 16;
        }
        g->phase = p;
        g->env = env < 32 ? 0 : env;
    }
    if (d->swell_was | d->swell_now) {
        int32_t a = d->swell_was << 8, da = (d->swell_now - d->swell_was) * 256 / (int32_t)n, v = from[2], dv = step[2];
        uint32_t inc = d->sweep_was, di = (uint32_t)((int32_t)(d->sweep_now - d->sweep_was) / (int32_t)n);
        for (uint32_t i = 0; i < n; i++, a += da, v += dv, inc += di) {
            int32_t x = (((city_sine(d->sweep_phase) * (a >> 8)) >> 15) * (v >> 8)) >> 12;
            d->sweep_phase += inc;
            out[2u * i] += x; out[2u * i + 1u] += x;
        }
    }
    if ((d->reed_to || d->reed) && (from[3] || step[3])) {
        int32_t v = from[3], dv = step[3];
        for (uint32_t i = 0; i < n; i++, v += dv) {
            d->reed += (d->reed_to - d->reed) >> 11;   /* 46 ms */
            int32_t x = (city_sine(d->reed_phase) + (city_sine(d->reed_phase * 2u) * 3 >> 2) + (city_sine(d->reed_phase * 3u) >> 2)) / 10;
            x = (((x * (d->reed >> 9)) >> 15) * (v >> 8)) >> 12;
            d->reed_phase += d->reed_inc;
            out[2u * i] += x; out[2u * i + 1u] += x;
        }
        if (!d->reed_to && d->reed < 4096) d->reed = 0;
    }
    d->at += n;
}
#endif
