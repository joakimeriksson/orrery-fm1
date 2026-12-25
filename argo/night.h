/* SPDX-License-Identifier: GPL-3.0-only */
/* ARGO's own weather and glass. (ORRERY's effects box played these before: its drops are pitched and its thunder cracks,
 * and it sounded like a machine, not like a night.)
 *   rain     a hush between 0.4 and 3 kHz that comes in gusts, and a patter in it: moments of noise, never a tone; a few
 *            drops nearer than the rest. Nothing above 6 kHz, where a film's background has nothing either
 *   thunder  far away: noise under 200 Hz that rolls, five or six swells of it, each its own height; no crack
 *   glass    bells of two sines, one bending the other, as the early FM keyboards: a note of the chord now and then, and
 *            seldom a cascade that falls through the chord for four or five seconds
 * Integer, a caller's state, all in the audio interrupt. */
#ifndef ARGO_NIGHT_H
#define ARGO_NIGHT_H
#include "city.h"
#define NIGHT_GLASS 6u
typedef struct { uint32_t carrier, bender, inc; int32_t amp, bend, left, right; } night_glass_t;
typedef struct {
    uint32_t rng, at, gust, roll_left, roll_next, next_thunder, next_glass, next_fall, fall_left, fall_wait;
    int32_t rain, thunder, glass;               /* percent wanted */
    int32_t wet, bed, patter[2], a[2], b[2], c[2];
    int32_t far_to, far, far_a, far_b;
    night_glass_t bell[NIGHT_GLASS];
} night_t;
static void night_init(night_t *s) { *s = (night_t){.rng = 0x3A7F19C5u, .next_thunder = 2600u, .next_glass = 2000u, .next_fall = 7000u}; }
/* key in the chord's own octave or above it; amp Q15 */
static void night_bell(night_t *s, uint32_t inc, int32_t amp, uint32_t pan)
{
    night_glass_t *g = &s->bell[0];
    for (uint32_t i = 1; i < NIGHT_GLASS; i++) if (s->bell[i].amp < g->amp) g = &s->bell[i];
    *g = (night_glass_t){.inc = inc, .amp = amp << 9, .bend = 1 << 23, .left = (int32_t)(32767u - pan), .right = (int32_t)pan};
}
/* what comes when: once a block, before it renders. inc(key) is a key's step; keys: the chord, n of them (0: none yet) */
static void night_tick(night_t *s, uint32_t frames, const uint8_t *keys, uint32_t n, uint32_t (*inc)(int32_t key))
{
    uint32_t k = frames / 64u, r;
    if (!k) return;
    if (!s->thunder) s->next_thunder = 2600u;
    else if (s->next_thunder > k) s->next_thunder -= k;
    else {                                       /* three to six seconds of it, every 15 to 35 */
        s->roll_left = 2000u + city_noise(&s->rng) % 2100u;
        s->roll_next = 0;
        s->next_thunder = 10000u + city_noise(&s->rng) % 14000u;
    }
    if (!s->glass || !n) { s->next_glass = 2000u; s->next_fall = 7000u; s->fall_left = 0; return; }
    if (s->fall_left) {
        if (s->fall_wait > k) { s->fall_wait -= k; return; }
        uint32_t at = --s->fall_left;            /* 17 down to 0: from four octaves over the chord to one and a half */
        r = city_noise(&s->rng);
        s->fall_wait = 130u + (r & 63u) + (at < 5u ? (5u - at) * 40u : 0);
        night_bell(s, inc(keys[(at + 100u * n) % n] + 12 * (int32_t)(1u + at * 4u / 18u)), s->glass * (int32_t)(40u + (r >> 8 & 15u) + (at < 12u ? 12u : 24u - at)), 4000u + (r >> 16) % 24000u);
        return;
    }
    if (s->next_fall > k) s->next_fall -= k;
    else { s->fall_left = 18u; s->fall_wait = 0; s->next_fall = 18000u + city_noise(&s->rng) % 17000u; s->next_glass = 3000u; return; }
    if (s->next_glass > k) { s->next_glass -= k; return; }
    r = city_noise(&s->rng);
    s->next_glass = 2400u + (r >> 4) % 5200u;
    night_bell(s, inc(keys[r % n] + 24 + 12 * (int32_t)(r >> 20 & 1u)), s->glass * (int32_t)(40u + (r >> 24 & 15u)), 4000u + (r >> 12) % 24000u);
}
/* the knobs at full are loud, never more than half of all there is */
MD_INLINE int32_t night_half(int32_t v) { return v > 16000 ? 16000 : v < -16000 ? -16000 : v; }
MD_HOT static void night_render_add(night_t *s, int32_t *out, uint32_t n)
{
    uint32_t at = s->at, r = s->rng;
    for (uint32_t i = 0; i < n; i++, at++) {
        int32_t l = 0, q = 0;
        if (!(at & 63u)) {                       /* 689 a second */
            s->wet += (s->rain * 327 - s->wet) >> 7;
            if (s->wet < 128 && !s->rain) s->wet = 0;
            s->gust += 760000u;                  /* eight seconds, and one that does not fit it */
            s->bed = (s->wet * (17000 + ((city_sine(s->gust) * 5000) >> 15) + ((city_sine(s->gust * 2u + (s->gust >> 2)) * 5000) >> 15))) >> 15;
            for (uint32_t k = 0; k < 2u && s->wet; k++) {
                uint32_t x = city_noise(&r);
                if ((x & 1023u) < 40u + (uint32_t)s->rain * 2u) {
                    int32_t u = (int32_t)(x >> 24), hit = ((u * u >> 8) * u * (s->wet >> 5)) >> 9;
                    if (s->patter[k] < hit) s->patter[k] = hit;
                }
            }
            if (s->roll_left) {
                s->roll_left--;
                if (s->roll_next) s->roll_next--;
                else {
                    uint32_t x = city_noise(&r);
                    s->roll_next = 60u + x % 300u;
                    s->far_to = (int32_t)((x >> 16 & 0x5FFFu) + 5000u) * (int32_t)(s->roll_left > 1500u ? 1500u : s->roll_left) / 1500 * s->thunder / 100;
                }
            } else s->far_to = 0;
            s->far += (s->far_to - s->far) >> (s->far_to > s->far ? 5 : 7);
            if (!s->far_to && s->far < 128) s->far = 0;
            for (uint32_t k = 0; k < NIGHT_GLASS; k++) {
                night_glass_t *g = &s->bell[k];
                g->amp -= (g->amp >> 10) + (g->amp > 0);
                g->bend -= g->bend >> 8;
            }
        }
        uint32_t x = city_noise(&r);
        if (s->wet) {
            int32_t w[2] = {(int16_t)x, (int16_t)(x >> 16)}, y[2];
            for (uint32_t k = 0; k < 2u; k++) {
                int32_t v = (w[k] * ((s->bed + s->patter[k]) >> 3)) >> 9;   /* (Q15 and three bits) */
                s->patter[k] -= (s->patter[k] >> 6) + (s->patter[k] > 0);
                s->a[k] += (v - s->a[k]) >> 2;
                s->b[k] += (s->a[k] - s->b[k]) >> 2;
                s->c[k] += (s->b[k] - s->c[k]) >> 4;
                y[k] = (s->b[k] - s->c[k]) >> 4;
            }
            l += night_half(y[0]); q += night_half(y[1]);
        }
        if (s->far) {
            s->far_a += (((int16_t)x * 64) - s->far_a) >> 5;
            s->far_b += (s->far_a - s->far_b) >> 6;
            int32_t v = ((s->far_b >> 6) * s->far) >> 12;
            v = night_half(v);
            l += v; q += v;
        }
        for (uint32_t k = 0; k < NIGHT_GLASS; k++) {
            night_glass_t *g = &s->bell[k];
            if (g->amp < 1024) continue;
            int32_t v = (city_sine(g->carrier + (uint32_t)(city_sine(g->bender) * (g->bend >> 8))) * (g->amp >> 9)) >> 15;
            g->carrier += g->inc;
            g->bender += g->inc * 3u + (g->inc >> 1);
            l += (v * g->left) >> 15; q += (v * g->right) >> 15;
        }
        out[2u * i] += l;
        out[2u * i + 1u] += q;
    }
    s->at = at;
    s->rng = r;
}
#endif
