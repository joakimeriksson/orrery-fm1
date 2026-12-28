/* SPDX-License-Identifier: GPL-3.0-only */
/* GLIMT's own weather and glass. (ORRERY's effects box played these before: its drops are pitched and its thunder cracks,
 * and it sounded like a machine, not like a night.)
 *   rain     a hush between 0.4 and 3 kHz that comes in gusts, and a patter in it: moments of noise, never a tone; a few
 *            drops nearer than the rest. Nothing above 6 kHz, where a film's background has nothing either
 *   thunder  far away: noise under 200 Hz that rolls, five or six swells of it, each its own height; no crack
 *   glass    bells of two sines, one bending the other, as the early FM keyboards: a note of the chord now and then, and
 *            seldom a cascade that falls through the chord for four or five seconds
 *   moves    a tone with a string's harmonics that comes off a note of the chord: it peels away and sinks nine semitones,
 *            or rises four, or swoops down two octaves and a half in a moment. One each 12 to 24 seconds, or a cascade
 *   breath   four deep tones, the root's octaves and a fifth, each coming and going at a pace of its own (night_breath)
 * The shapes and times are measured from a film's opening; which notes, and when, are the chord's and the dice's.
 * Integer, a caller's state, all in the audio interrupt. */
#ifndef GLIMT_NIGHT_H
#define GLIMT_NIGHT_H
#include "city.h"
#define NIGHT_GLASS 6u
typedef struct { uint32_t carrier, bender, inc; int32_t amp, bend, left, right; } night_glass_t;
typedef struct { uint32_t left, right, inc, age, length; int32_t fall, amp, bend; } night_move_t;   /* fall: 1/65536 of the pitch a control step */
#define NIGHT_MOVES 2u
typedef struct {
    uint32_t rng, at, gust, roll_left, roll_next, next_thunder, next_glass, next_fall, fall_left, fall_wait;
    int32_t rain, thunder, glass, moves;        /* percent wanted; glass: the bells and their cascade, moves: the rest */
    int32_t bell_hush, move_hush, bell_cut, move_cut;   /* faded out: how far, of 4096 */
    int32_t wet, bed, patter[2], a[2], b[2], c[2];
    int32_t far_to, far, far_a, far_b;
    night_glass_t bell[NIGHT_GLASS];
    night_move_t move[NIGHT_MOVES];
    uint32_t moved;
} night_t;
static void night_init(night_t *s) { *s = (night_t){.rng = 0x3A7F19C5u, .next_thunder = 2600u, .next_glass = 2000u, .next_fall = 7000u}; }
/* key in the chord's own octave or above it; amp Q15 */
static void night_bell(night_t *s, uint32_t inc, int32_t amp, uint32_t pan)
{
    night_glass_t *g = &s->bell[0];
    for (uint32_t i = 1; i < NIGHT_GLASS; i++) if (s->bell[i].amp < g->amp) g = &s->bell[i];
    *g = (night_glass_t){.inc = inc, .amp = amp << 9, .bend = 1 << 23, .left = (int32_t)(32767u - pan), .right = (int32_t)pan};
}
enum { NIGHT_PEEL, NIGHT_RISE, NIGHT_SWOOP, NIGHT_CASCADE, NIGHT_KINDS };
static void night_go(night_t *s, uint32_t kind, uint32_t inc, int32_t amp)
{
    static const struct { int16_t fall; uint16_t length; int32_t bend; uint8_t loud; } K[] = {{15, 2500, 26000, 100}, {-10, 1700, 50000, 70}, {120, 1000, 40000, 80}};
    night_move_t *m = &s->move[0];
    for (uint32_t i = 1; i < NIGHT_MOVES; i++) if (s->move[i].length - s->move[i].age < m->length - m->age) m = &s->move[i];
    *m = (night_move_t){.inc = inc, .right = 0x40000000u, .length = K[kind].length, .fall = K[kind].fall, .bend = K[kind].bend, .amp = amp * K[kind].loud / 100};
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
    if (!(s->glass | s->moves) || !n) { s->next_glass = 2000u; s->next_fall = 7000u; s->fall_left = 0; return; }
    if (s->fall_left) {
        if (s->fall_wait > k) { s->fall_wait -= k; return; }
        uint32_t at = --s->fall_left;            /* 17 down to 0: from four octaves over the chord to one and a half */
        r = city_noise(&s->rng);
        s->fall_wait = 130u + (r & 63u) + (at < 5u ? (5u - at) * 40u : 0);
        night_bell(s, inc(keys[(at + 100u * n) % n] + 12 * (int32_t)(1u + at * 4u / 18u)), s->glass * (int32_t)(40u + (r >> 8 & 15u) + (at < 12u ? 12u : 24u - at)), 4000u + (r >> 16) % 24000u);
        return;
    }
    if (s->next_fall > k) s->next_fall -= k;
    else {
        uint32_t kind = city_noise(&s->rng) % (NIGHT_KINDS - 1u);
        if (kind >= s->moved) kind++;            /* (not the same twice) */
        s->moved = kind;
        s->next_fall = 8000u + city_noise(&s->rng) % 8500u;
        if (kind == NIGHT_CASCADE) { s->fall_left = 18u; s->fall_wait = 0; s->next_fall += 3000u; s->next_glass = 3000u; return; }
        r = city_noise(&s->rng);
        night_go(s, kind, inc(keys[r % n] + (kind == NIGHT_SWOOP ? 36 : 24)), s->moves * 90);
    }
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
            s->bell_cut = s->bell_hush ? (s->bell_cut < 4032 ? s->bell_cut + 64 : 4096) : (s->bell_cut > 64 ? s->bell_cut - 64 : 0);
            s->move_cut = s->move_hush ? (s->move_cut < 4032 ? s->move_cut + 64 : 4096) : (s->move_cut > 64 ? s->move_cut - 64 : 0);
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
            for (uint32_t k = 0; k < NIGHT_MOVES; k++) {
                night_move_t *m = &s->move[k];
                if (m->age >= m->length) continue;
                m->age++;
                m->inc -= (uint32_t)((int32_t)(m->inc >> 16) * m->fall * (int32_t)(m->age < 256u ? m->age : 256u) / 256);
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
            if (s->bell_cut) v = (v * (4096 - s->bell_cut)) >> 12;
            g->carrier += g->inc;
            g->bender += g->inc * 3u + (g->inc >> 1);
            l += (v * g->left) >> 15; q += (v * g->right) >> 15;
        }
        for (uint32_t k = 0; k < NIGHT_MOVES; k++) {
            night_move_t *m = &s->move[k];
            if (m->age >= m->length) continue;
            uint32_t up = m->age < 256u ? m->age : 256u, left = m->length - m->age, down = left < 768u ? left / 3u : 256u;
            int32_t a = (m->amp * (int32_t)(up * down >> 8)) >> 8;
            if (s->move_cut) a = ((a >> 2) * (4096 - s->move_cut)) >> 10;
            l += (city_sine(m->left + (uint32_t)(city_sine(m->left) * m->bend)) * a) >> 15;
            q += (city_sine(m->right + (uint32_t)(city_sine(m->right) * m->bend)) * a) >> 15;
            m->left += m->inc; m->right += m->inc + (m->inc >> 9);
        }
        out[2u * i] += l;
        out[2u * i + 1u] += q;
    }
    s->at = at;
    s->rng = r;
}
/* the deep tones: of the second core, so a state of their own. inc: the lowest one's step (0: silence), level Q15 */
typedef struct { uint32_t at, inc, phase[4], pace[4]; int32_t gain, tone[4]; } night_breath_t;
static void night_breath_init(night_breath_t *s) { *s = (night_breath_t){.pace = {0x90000000u, 0xE0000000u, 0x10000000u, 0xB0000000u}}; }
MD_HOT static void night_breath_add(night_breath_t *s, int32_t *out, uint32_t n, uint32_t inc, int32_t level)
{
    if (!inc) level = 0;
    if (!level && !s->gain) { s->inc = inc; return; }
    for (uint32_t i = 0; i < n; i++, s->at++) {
        if (!(s->at & 63u)) {
            int32_t to = inc == s->inc ? level : 0;                  /* a new note: down to nothing first, then it */
            s->gain += (to - s->gain) >> 7;
            if (to && s->gain < to) s->gain++;
            if (!to && s->gain < 160) { s->gain = 0; s->inc = inc; }
            for (uint32_t k = 0; k < 4u; k++) {                      /* 5.6, 3.9, 3.1 and 4.6 seconds */
                static const uint32_t PACE[4] = {1113000u, 1598000u, 2011000u, 1355000u};
                static const int32_t LOUD[4] = {26000, 32767, 13000, 8000};
                int32_t open = (city_sine(s->pace[k] += PACE[k]) + 32768) >> 1;
                open = 3000 + ((((open * open) >> 15) * 29000) >> 15);
                s->tone[k] = (((open * LOUD[k]) >> 15) * s->gain) >> 15;
            }
        }
        int32_t v = 0;
        for (uint32_t k = 0; k < 4u; k++) {
            static const uint8_t TIMES[4] = {1, 2, 4, 3};
            v += (city_sine(s->phase[k]) * s->tone[k]) >> 15;
            s->phase[k] += s->inc * TIMES[k];
        }
        out[2u * i] += v;
        out[2u * i + 1u] += v;
    }
}
#endif
