/* SPDX-License-Identifier: GPL-3.0-only */
/* The city under GLIMT: a rumble that swells and sinks, long falling slides, a kettledrum, a cymbal, a snare. Its shapes are
 * measured from a film's opening (octave bands, times, slopes; nothing of it is here): noise strongest at 40 to 80 Hz
 * and about 6 dB an octave less above, swelling every nine seconds or so; tones an octave apart that sink 0.4 to 1.3
 * semitones a second for ten seconds; the hit (1:10): the rumble
 * swells for two seconds and more, then two strokes half a second apart, each a rough boom about 110 Hz, the second with
 * a crash as loud as the boom, whose top sinks 20 dB a second and whose middle rings longer. Integer, a caller's state. */
#ifndef GLIMT_CITY_H
#define GLIMT_CITY_H
#include <stdint.h>
#include "core/hot.h"
#define CITY_SLIDES 3u
typedef struct {
    uint32_t phase, inc, age, length, fall;     /* fall: 1/65536 of the pitch a control step (64 frames) */
    int32_t amp, pan, haze;
} city_slide_t;
#define CITY_ROOM 4096u
/* What makes the kettledrum large: two more players, a little late and a little out of tune, left and right; a skin an
 * octave under the note that sinks to it; and a stone room that answers after 61 and 83 ms, darker each time round. */
typedef struct {
    uint32_t wait[2], phase[2], under, under_inc, under_end, pos, awake;
    int32_t player[2], amp, skin, dark;          /* Q24 levels */
    int16_t room[CITY_ROOM];
} city_vast_t;
typedef struct {
    city_vast_t vast;
    uint32_t rng, at, swell, boom_phase;
    int32_t hush, cut;                          /* hush: the slides fade out; cut: how far they have, of 4096 */
    int32_t rumble, gain;                       /* percent wanted; Q15 now */
    int32_t lp, lp2, hp, boom, head, stick, thud, rough;   /* Q24 levels dying away: the drum's note, its
                                                 * upper modes, the mallet; what roughens the note */
    int32_t splash, slap, wash, top[2], mid[2], low[2];   /* the crash: its top, its first moment, its middle */
    int32_t tic, tic_a, tic_b;                  /* a tick over a running bass: noise over 5 kHz, gone in 30 ms */
    int32_t roar, roar_lp[2], roar_dc[2];       /* many drums rolling at once: noise from 150 to 900 Hz, left and right */
    int32_t hit_amp;
    uint32_t hit_hz, build, second;              /* the big hit: control steps to the first stroke, to the other */
    uint32_t boom_inc, boom_end;
    int32_t snare, wires, snare_top, tom;
    uint32_t tom_phase, tom_inc, tom_end;
    uint32_t snare_phase;
    city_slide_t slide[CITY_SLIDES];
} city_t;

MD_INLINE int32_t city_sine(uint32_t phase)     /* two parabolas, Q15 */
{
    int32_t x = (int32_t)phase >> 16, y = (x * (32768 - (x < 0 ? -x : x))) >> 13;
    return y > 32767 ? 32767 : y;
}
MD_INLINE uint32_t city_noise(uint32_t *r) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; return *r; }
static void city_init(city_t *c)
{
    *c = (city_t){.rng = 0x6C1E92B5u};
}
/* hz to where it starts, fall as above, seconds long, amp Q15, pan 0 .. 32768 */
static void city_slide(city_t *c, uint32_t hz, uint32_t fall, uint32_t seconds, int32_t amp, int32_t pan)
{
    city_slide_t *s = &c->slide[0];
    for (uint32_t i = 1; i < CITY_SLIDES; i++) if (c->slide[i].length - c->slide[i].age < s->length - s->age) s = &c->slide[i];
    *s = (city_slide_t){.inc = hz * 97392u, .length = seconds * 689u, .fall = fall, .amp = amp, .pan = pan};
}
MD_INLINE void city_strike(int32_t *level, int32_t amp) { if (*level < amp << 9) *level = amp << 9; }
/* a kettledrum on hz_q8 (the chord's note, so that it is of the music), struck a little sharp; amp Q15 */
/* the size of a stroke, without the stroke: the players, the skin under it and the room */
static void city_vast(city_t *c, uint32_t hz_q8, int32_t amp)
{
    c->boom_end = hz_q8 * 380u;
    c->boom_inc = c->boom_end + (c->boom_end >> 3);
    c->vast.wait[0] = 480u; c->vast.wait[1] = 1130u;             /* 11 and 26 ms */
    c->vast.amp = amp;
    c->vast.under_inc = c->boom_end;
    c->vast.under_end = c->boom_end >> 1;
    if (c->vast.skin < 256) c->vast.under = 0;
    city_strike(&c->vast.skin, amp);
    c->vast.awake = MD_SAMPLE_RATE * 4u;
}
static void city_drum(city_t *c, uint32_t hz_q8, int32_t amp)
{
    city_vast(c, hz_q8, amp);
    city_strike(&c->boom, amp);
    city_strike(&c->head, amp);
    city_strike(&c->stick, amp);
}
/* a clean drum whose pitch falls from one note to another in a tenth of a second: a tom, or a big beat */
static void city_tom(city_t *c, uint32_t from_hz, uint32_t to_hz, int32_t amp)
{
    c->tom_inc = from_hz * 97392u;
    c->tom_end = to_hz * 97392u;
    c->tom_phase = 0;
    c->tom = amp << 9;
}
static void city_cymbal(city_t *c, int32_t amp)
{
    city_strike(&c->splash, amp);
    city_strike(&c->slap, amp);
    city_strike(&c->wash, amp);
}
/* the big hit, after `build` control steps (689 a second; 1: now) of the rumble swelling */
static void city_hit(city_t *c, uint32_t hz_q8, int32_t amp, uint32_t build)
{
    c->hit_hz = hz_q8;
    c->hit_amp = amp;
    c->build = build ? build : 1u;
}
/* the hit's clock: once a block, before it renders, n frames */
static void city_tick(city_t *c, uint32_t n)
{
    uint32_t k = n / 64u;
    if (c->second) {
        if (c->second > k) c->second -= k;
        else { c->second = 0; city_drum(c, c->hit_hz - (c->hit_hz >> 4), c->hit_amp); city_cymbal(c, c->hit_amp); }
    }
    if (c->build) {
        if (c->build > k) c->build -= k;
        else { c->build = 0; city_drum(c, c->hit_hz, c->hit_amp); city_cymbal(c, c->hit_amp / 5); c->second = 365u; }
    }
}
static void city_snare(city_t *c, int32_t amp)
{
    city_strike(&c->snare, amp);
    city_strike(&c->wires, amp);
}
static void city_tic(city_t *c, int32_t amp) { city_strike(&c->tic, amp); }
static void city_tic_add(city_t *c, int32_t *out, uint32_t n)
{
    uint32_t r = c->rng ^ 0x3C3C9876u;
    if (c->tic < 4096 && c->roar < 4096) return;
    for (uint32_t i = 0; i < n; i++) {
        int32_t v = (int32_t)(city_noise(&r) >> 16) - 32768;
        c->tic_a += (v - c->tic_a) >> 1; v -= c->tic_a;
        c->tic_b += (v - c->tic_b) >> 1; v -= c->tic_b;
        v = (v * (c->tic >> 10)) >> 14;
        c->tic -= c->tic >> 9;
        for (uint32_t k = 0; k < 2u; k++) {
            int32_t w = (int32_t)(city_noise(&r) >> 16) - 32768;
            c->roar_lp[k] += (w - c->roar_lp[k]) >> 3;
            c->roar_dc[k] += (c->roar_lp[k] * 16 - c->roar_dc[k]) >> 6;
            out[2u * i + k] += v + (((c->roar_lp[k] - (c->roar_dc[k] >> 4)) * (c->roar >> 10)) >> 12);
        }
        c->roar -= c->roar >> 13;
    }
}
/* the tips of the drums rounded: from 13000 a quarter of what is over, so several strokes on each other stay in range */
MD_INLINE int32_t city_round(int32_t v)
{
    if (v > 13000) return 13000 + ((v - 13000) >> 2);
    if (v < -13000) return -13000 - ((-13000 - v) >> 2);
    return v;
}
MD_HOT static void city_render_add(city_t *c, int32_t *out, uint32_t n)
{
    uint32_t at = c->at, r = c->rng;
    for (uint32_t i = 0; i < n; i++, at++) {
        if (!(at & 63u)) {                      /* a control step: 1.45 ms */
            int32_t want, breath;
            c->swell += 687195u;                /* nine seconds */
            breath = 22000 + ((city_sine(c->swell) * 5000) >> 15) + ((city_sine(c->swell * 3u + (c->swell >> 1)) * 5000) >> 15);
            want = c->rumble * breath / 100;
            if (c->build) {                     /* up to twice as loud */
                uint32_t gone = c->build < 1800u ? 1800u - c->build : 0;
                want += (want >> 10) * (int32_t)(gone >> 1) + (int32_t)(gone >> 1);
                if (want > 32767) want = 32767;
            }
            c->cut = c->hush ? (c->cut < 4032 ? c->cut + 64 : 4096) : (c->cut > 64 ? c->cut - 64 : 0);
            c->gain += (want - c->gain) >> 6;
            if (c->gain < 64 && !c->rumble) c->gain = 0;
            c->boom -= (c->boom >> 8) + (c->boom > 0);           /* 0.37 s to a third: it rings about two */
            c->head -= (c->head >> 7) + (c->head > 0);
            c->stick -= (c->stick >> 3) + (c->stick > 0);
            c->tom -= (c->tom >> 7) + (c->tom > 0);
            c->tom_inc -= (c->tom_inc - c->tom_end) >> 5;
            c->snare -= (c->snare >> 5) + (c->snare > 0);
            c->wires -= (c->wires >> 6) + (c->wires > 0);
            c->splash -= (c->splash >> 8) + (c->splash > 0);
            c->slap -= (c->slap >> 5) + (c->slap > 0);
            c->wash -= (c->wash >> 10) + (c->wash > 0);
            c->boom_inc -= (c->boom_inc - c->boom_end) >> 5;
            c->vast.under_inc -= (c->vast.under_inc - c->vast.under_end) >> 6;
            c->vast.skin -= (c->vast.skin * 3 >> 10) + (c->vast.skin > 0);   /* half a second to a third */
            for (uint32_t k = 0; k < 2u; k++) c->vast.player[k] -= (c->vast.player[k] >> 8) + (c->vast.player[k] > 0);
            for (uint32_t k = 0; k < CITY_SLIDES; k++) {
                city_slide_t *s = &c->slide[k];
                if (s->age >= s->length) continue;
                s->age++;
                s->inc -= (s->inc >> 16) * s->fall;
                s->haze += ((int32_t)(city_noise(&r) >> 16) - 32768 - s->haze) >> 2;
            }
        }
        int32_t white = (int32_t)(city_noise(&r) >> 16) - 32768, l, q;
        c->lp += ((white * 256 - c->lp) >> 15) * 420;            /* 90 Hz, then 260 Hz; 25 Hz off the bottom */
        c->lp2 += ((c->lp - c->lp2) >> 12) * 150;
        c->hp += (c->lp2 - c->hp) >> 8;
        l = (((c->lp2 - c->hp) >> 7) * c->gain) >> 13;
        int32_t bed = l, side = 0;
        if (c->boom > 256) {
            /* the note times slow noise is a band of noise about it: a great loose skin, not a tuned one */
            uint32_t p = c->boom_phase;
            int32_t up = (city_sine(p + (p >> 1)) >> 1) + (city_sine(p * 2u + (p >> 2)) >> 1), body;
            c->rough += ((white * 256) - c->rough) >> 9;
            body = 11000 + (c->rough >> 8) * 30;
            if (body > 32767) body = 32767;
            if (body < -32767) body = -32767;
            c->thud += ((white * 256 - c->thud) >> 12) * 340;
            up = (up * ((body >> 1) + 12000)) >> 15;
            l += (((city_sine(p) * body) >> 15) * (c->boom >> 9)) >> 15;
            l += ((up * (c->head >> 10)) >> 15) + (((c->thud >> 8) * (c->stick >> 10)) >> 13);
            c->boom_phase += c->boom_inc;
        }
        if (c->tom > 512) {
            l += (((city_sine(c->tom_phase) + (city_sine(c->tom_phase * 2u) >> 2)) >> 1) * (c->tom >> 9)) >> 14;
            c->tom_phase += c->tom_inc;
        }
        q = l;
        if (c->vast.awake) {
            city_vast_t *v = &c->vast;
            int32_t two[2] = {0, 0}, a, b, in;
            v->awake--;
            for (uint32_t k = 0; k < 2u; k++) {
                if (v->wait[k] && !--v->wait[k]) { city_strike(&v->player[k], v->amp); if (v->player[k] == v->amp << 9) v->phase[k] = 0; }
                if (v->player[k] < 512) continue;
                two[k] = ((city_sine(v->phase[k]) + (city_sine(v->phase[k] + (v->phase[k] >> 1)) >> 2)) * (v->player[k] / 700)) >> 15;
                v->phase[k] += k ? c->boom_inc + (c->boom_inc >> 6) : c->boom_inc - (c->boom_inc >> 6);
            }
            side = (city_sine(v->under) * (v->skin / 700)) >> 15;
            v->under += v->under_inc;
            a = v->room[(v->pos - 2690u) % CITY_ROOM]; b = v->room[(v->pos - 3660u) % CITY_ROOM];
            in = ((l - bed + side) >> 1) + ((two[0] + two[1]) >> 1) + ((a + b) * 15 >> 6);
            v->dark += (in * 256 - v->dark) >> 3;
            in = v->dark >> 8;
            v->room[v->pos++ % CITY_ROOM] = (int16_t)(in > 32767 ? 32767 : in < -32767 ? -32767 : in);
            l += side + two[0] + (two[1] >> 2) + ((a * 3 + b) >> 2);
            q += side + two[1] + (two[0] >> 2) + ((b * 3 + a) >> 2);
            l = bed + city_round(l - bed); q = bed + city_round(q - bed);
        }
        if (c->wash > 2048) {        /* the crash: noise of its own left and right */
            int32_t a = (c->splash >> 11) + (c->slap >> 11), b = (c->wash >> 10), w = white;
            for (uint32_t k = 0; k < 2u; k++) {
                int32_t v;
                c->top[k] += (w - c->top[k]) >> 1;               /* over 5 kHz; and 2 to 5 kHz */
                c->low[k] += (w - c->low[k]) >> 2;
                c->mid[k] += (w - c->low[k] - c->mid[k]) >> 1;
                v = (((w - c->top[k]) * a) >> 15) * 3 + ((c->mid[k] * b) >> 16);
                if (k) q += v; else l += v;
                w = (int32_t)(city_noise(&r) >> 16) - 32768;
            }
        }
        for (uint32_t k = 0; k < CITY_SLIDES; k++) {
            city_slide_t *s = &c->slide[k];
            if (s->age >= s->length) continue;
            uint32_t up = s->age < 256u ? s->age : 256u, left = s->length - s->age, down = left < 2048u ? left >> 3 : 256u;
            int32_t v = city_sine(s->phase) + (city_sine(s->phase >> 1) >> 1);
            v = (v * (int32_t)((up * down) >> 8)) >> 9;
            v = (v * s->amp) >> 15;
            if (c->cut) v = (v * (4096 - c->cut)) >> 12;
            s->phase += s->inc + (uint32_t)((int32_t)(s->inc >> 16) * (s->haze >> 4));   /* a haze about its pitch */
            l += (v * (32768 - s->pan)) >> 15;
            q += (v * s->pan) >> 15;
        }
        out[2u * i] += l;
        out[2u * i + 1u] += q;
    }
    c->at = at;
    c->rng = r;
}
/* the snare by itself (it goes to the tape echo, the kettledrum does not) */
MD_HOT static void city_snare_add(city_t *c, int32_t *out, uint32_t n)
{
    uint32_t r = c->rng ^ 0x5A5A1234u;
    if (c->wires < 1024) return;
    for (uint32_t i = 0; i < n; i++) {
        int32_t white = (int32_t)(city_noise(&r) >> 16) - 32768, v;
        c->snare_top += (white - c->snare_top) >> 3;
        v = (((white - c->snare_top) >> 1) * (c->wires >> 10)) >> 15;
        v += (city_sine(c->snare_phase) * (c->snare >> 10)) >> 15;
        c->snare_phase += 186u * 97392u;
        out[2u * i] += v;
        out[2u * i + 1u] += v;
    }
}
#endif
