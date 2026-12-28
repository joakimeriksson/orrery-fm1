/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK lower row. Performance strokes share the city's kettle, snare
 * and metal. The kettle changes tension on each stroke. Only audio
 * advances the two short fills and the cymbal swell. */
#ifndef GLIMT_PAD_KIT_H
#define GLIMT_PAD_KIT_H
#include "city.h"

enum { KIT_LOW, KIT_MID, KIT_HIGH, KIT_SNARE, KIT_CRASH, KIT_ROLL, KIT_DOUBLE, KIT_SWELL };
static const char *const kit_labels[] = {"LOW", "MID", "HI", "SNR", "CYM", "ROL", "2X", "UP"};
typedef struct {
    uint32_t roll_left, roll_wait, pair_wait, swell_left;
    int32_t roll_amp, pair_amp, swell_amp;
} pad_kit_t;

static void kit_kettle(city_t *c, uint32_t drum, int32_t amp)
{
    static const uint32_t tuning[] = {21096,31608,42192}; /* E2, B2, E3 in Q8 */
    city_drum(c, tuning[drum], amp);
}
static void kit_hit(pad_kit_t *k, city_t *c, uint32_t pad_id, uint32_t velocity)
{
    /* A gentle curve keeps soft strokes playable under a sustained lead. */
    int32_t amp = (int32_t)velocity * (72 + (int32_t)velocity / 2);
    switch (pad_id) {
    case KIT_LOW: case KIT_MID: case KIT_HIGH:
        kit_kettle(c, pad_id, amp);
        break;
    case KIT_SNARE: city_snare(c, amp * 3 / 4); break;
    case KIT_CRASH: city_cymbal(c, amp * 2 / 3); break;
    case KIT_ROLL:
        k->roll_amp = amp;
        k->roll_left = 6;
        k->roll_wait = 0;
        break;
    case KIT_DOUBLE:
        k->pair_amp = amp;
        k->pair_wait = 23373;                  /* 530 ms */
        city_drum(c, 110u * 256, amp);
        city_cymbal(c, amp / 6);
        break;
    case KIT_SWELL:
        k->swell_amp = amp * 2 / 3;
        k->swell_left = 2 * MD_SAMPLE_RATE;
        break;
    }
}
static void kit_tick(pad_kit_t *k, city_t *c, uint32_t frames)
{
    if (k->roll_left) {
        if (k->roll_wait < frames) {
            uint32_t i = 6u - k->roll_left--;
            kit_kettle(c, 2u - i / 2u, k->roll_amp * (int32_t)(3u + i) / 8);
            k->roll_wait += MD_SAMPLE_RATE / 9;
        }
        k->roll_wait -= frames;
    }
    if (k->pair_wait) {
        if (k->pair_wait <= frames) {
            k->pair_wait = 0;
            city_drum(c, 103u * 256, k->pair_amp);
            city_cymbal(c, k->pair_amp * 2 / 3);
        } else k->pair_wait -= frames;
    }
    if (k->swell_left) {
        k->swell_left = k->swell_left > frames ? k->swell_left - frames : 0;
        int32_t rise = 1024 - (int32_t)(k->swell_left * 1024 / (2 * MD_SAMPLE_RATE));
        city_cymbal(c, ((k->swell_amp * rise) >> 10) * rise >> 10);
    }
}
#endif
