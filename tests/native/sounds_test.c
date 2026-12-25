/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/instrument.c instruments/arp.c engines/arp_engine.c
/* The 2600's sound library (M4-06): twenty sounds that differ, sit at one level and end; the panel's rows; and a
 * parameter or a whole sound changed under a held note: no click, no note left. */
#include "instruments/arp.h"
#include "tests/native/test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define BLOCK 256u
static md_arp_state_t state;
static md_instrument_t inst;
static int32_t buf[BLOCK * 2];

static int start(uint32_t sound)
{
    CHECK(md_instrument_init(&inst, &MD_ARP2600, &state, sizeof state, MD_SAMPLE_RATE) == MD_OK);
    CHECK(md_sound_apply(&inst, MD_ARP_SETTINGS_VERSION, MD_ARP2600.presets[sound].settings, MD_ARP_SETTINGS_BYTES) == MD_OK);
    return 0;
}
static int note(uint32_t on, uint8_t key)
{
    md_event_t e = {.kind = on ? MD_EVENT_NOTE_ON : MD_EVENT_NOTE_OFF, .source = 1, .token = 7};
    e.data.note.key = key;
    e.data.note.velocity = 100;
    return md_instrument_event(&inst, &e);
}
/* n blocks: the energy, and the greatest step between two samples (last carries over) */
static double run(uint32_t n, double *step, int32_t *last)
{
    double sum = 0;
    for (uint32_t b = 0; b < n; b++) {
        memset(buf, 0, sizeof buf);
        md_instrument_render_add(&inst, buf, BLOCK);
        for (uint32_t i = 0; i < BLOCK; i++) {
            int32_t x = buf[2u * i];
            sum += (double)x * x;
            if (step && fabs((double)x - *last) > *step) *step = fabs((double)x - *last);
            if (last) *last = x;
        }
    }
    return 10.0 * log10(sum / (n * BLOCK) + 1e-9);
}
static int library(void)
{
    CHECK(MD_ARP2600.preset_count == MD_ARP_SOUNDS && MD_ARP_SOUNDS == 20u);
    CHECK(!strcmp(MD_ARP2600.presets[MD_ARP_SOFT_LEAD].name, "SOFT LEAD"));
    for (uint32_t a = 0; a < MD_ARP_SOUNDS; a++) {
        const md_preset_t *p = &MD_ARP2600.presets[a];
        CHECK(p->id == a + 1u && strlen(p->name) <= 15u);     /* (the LEAD page shows fifteen) */
        CHECK(md_sound_validate(&MD_ARP2600, MD_ARP_SETTINGS_VERSION, p->settings, p->settings_bytes) == MD_OK);
        for (uint32_t b = 0; b < a; b++)
            CHECK(memcmp(p->settings, MD_ARP2600.presets[b].settings, MD_ARP_SETTINGS_BYTES) && strcmp(p->name, MD_ARP2600.presets[b].name));
    }
    /* the nine: a held C5 within 3 dB of SOFT LEAD's, and silent in the end */
    double soft = 0;
    for (uint32_t k = MD_ARP_SOFT_LEAD; k >= MD_ARP_BOOK; k--) {
        CHECK(start(k) == 0 && note(1, 72) == MD_OK);
        run(345, 0, 0);
        double held = run(517, 0, 0);                         /* (three seconds: the slow beats of two saws) */
        if (k == MD_ARP_SOFT_LEAD) soft = held;
        CHECK(note(0, 72) == MD_OK);
        run(1723, 0, 0);
        double tail = run(17, 0, 0);
        printf("  %-14s held %5.1f dB (%+.1f), ten seconds after %5.1f\n", MD_ARP2600.presets[k].name, held, held - soft, tail);
        CHECK(fabs(held - soft) < 3.0 && tail < 20.0);
    }
    return 0;
}
static int rows(void)
{
    const md_processor_desc_t *d = &MD_ARP2600.processor;
    uint32_t seen[64] = {0};
    CHECK(d->row_count == 9u && d->rows);
    for (uint32_t r = 0; r < d->row_count; r++)
        for (uint32_t k = 0; k < 4u; k++) {
            uint32_t id = d->rows[r].id[k], i;
            if (!id) continue;
            for (i = 0; i < d->param_count && d->params[i].id != id; i++) { }
            CHECK(i < d->param_count && strlen(d->params[i].name) > d->rows[r].skip);
            seen[i]++;
        }
    for (uint32_t i = 0; i < d->param_count; i++) CHECK(seen[i] == 1u);
    return 0;
}
/* a knob's click (one step of a parameter) under a held note. A click is a jump the edit itself puts in: the same
 * voice goes on with the edit and without it, and the first sample after is compared, as a share of the note's peak
 * (not the steepest step after: two saws meeting edge to edge are steep, and no click). LEVEL and AMP SUSTAIN are a gain,
 * and glide: theirs is followed over the whole glide, as the ratio of the two where the note is loud, sample to sample
 * (a glide that ends in a snap is caught there, not in the first sample). */
enum { GLIDE = 1024 };
static int edits_under_a_note(void)
{
    static int32_t left[2u * GLIDE], turned[2u * GLIDE];   /* the note left alone, and with the knob turned */
    double worst = 0, snap = 0, each[64] = {0};
    uint32_t ws = 0, wp = 0;
    for (uint32_t s = 0; s < MD_ARP_SOUNDS; s++) {
        CHECK(start(s) == 0 && note(1, 60) == MD_OK);
        double own = 1;                             /* the note's peak while it is edited */
        int32_t last = 0, v;
        run(60, 0, &last);
        for (uint32_t b = 0; b < 40u; b++) {
            run(1, 0, &last);
            for (uint32_t i = 0; i < BLOCK; i++) if (abs(buf[2u * i]) > own) own = abs(buf[2u * i]);
        }
        for (uint32_t at = 0; at < 8u; at++) {      /* eight places in the waveform */
            run(3, 0, &last);
            const md_arp_state_t here = state;
            memset(left, 0, sizeof left);
            for (uint32_t k = 0; k < GLIDE; k += BLOCK) md_instrument_render_add(&inst, left + 2u * k, BLOCK);
            const int32_t plain = left[0];
            for (uint32_t i = 0; i < MD_ARP2600.processor.param_count; i++) {
                const md_param_desc_t *pd = &MD_ARP2600.processor.params[i];
                if (pd->labels || pd->unit == MD_UNIT_BOOLEAN) continue;   /* (a wave, an octave, sync: another sound at once) */
                state = here;
                CHECK(md_instrument_param_get(&inst, pd->id, &v) == MD_OK);
                md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_NONE};
                e.data.param.id = pd->id;
                e.data.param.value = v < pd->max ? v + 1 : v - 1;
                CHECK(md_instrument_event(&inst, &e) == MD_OK);
                const int gain = pd->id == MD_ARP_LEVEL || pd->id == MD_ARP_AMP_SUSTAIN;
                memset(turned, 0, sizeof turned);
                for (uint32_t k = 0; k < (gain ? GLIDE : BLOCK); k += BLOCK) md_instrument_render_add(&inst, turned + 2u * k, BLOCK);
                double jump = fabs((double)turned[0] - plain) / own;
                if (gain && own > 500.0) {
                    double was = 1;
                    for (uint32_t k = 0; k < GLIDE; k++) {
                        if (abs(left[2u * k]) < own / 2) continue;
                        const double now = (double)turned[2u * k] / left[2u * k];
                        if (k && abs(left[2u * k - 2u]) >= own / 2 && fabs(now - was) > snap) snap = fabs(now - was);
                        was = now;
                    }
                }
                if (own > 500.0 && jump > each[i]) each[i] = jump;   /* (the plucks have fallen away by now) */
                if (own > 500.0 && jump > worst) { worst = jump; ws = s; wp = i; }
            }
            state = here;
        }
        CHECK(note(0, 60) == MD_OK && !state.voice.token);
    }
    for (uint32_t i = 0; i < MD_ARP2600.processor.param_count; i++)
        if (each[i] > 0.005) printf("  one step of %-20s %.2f %% of the peak\n", MD_ARP2600.processor.params[i].name, 100.0 * each[i]);
    printf("  the largest jump an edit makes: %s in %s, %.3f of the note's peak\n",
           MD_ARP2600.processor.params[wp].name, MD_ARP2600.presets[ws].name, worst);
    printf("  LEVEL and AMP SUSTAIN: the gain's largest step in a glide %.2f %%\n", 100.0 * snap);
    CHECK(worst < 0.025 && snap < 0.01);
    for (uint32_t i = 0; i < MD_ARP2600.processor.param_count; i++)
        CHECK((MD_ARP2600.processor.params[i].id != MD_ARP_AMP_SUSTAIN && MD_ARP2600.processor.params[i].id != MD_ARP_LEVEL) || each[i] < 0.005);
    return 0;
}
static int sounds_under_a_note(void)        /* PRESETS turned while a key is held: no note is left, no sample wraps
                                             * (another sound at once: its step is not held to a click's limit) */
{
    CHECK(start(0) == 0 && note(1, 60) == MD_OK);
    double step = 0;
    int32_t last = 0;
    for (uint32_t s = 1; s < 2u * MD_ARP_SOUNDS; s++) {
        CHECK(md_sound_apply(&inst, MD_ARP_SETTINGS_VERSION, MD_ARP2600.presets[s % MD_ARP_SOUNDS].settings, MD_ARP_SETTINGS_BYTES) == MD_OK);
        run(20, &step, &last);
    }
    printf("  the steepest step over all the changes: %.0f\n", step);
    CHECK(step < 32768.0 && note(0, 60) == MD_OK && !state.voice.token);
    run(2600, 0, 0);
    CHECK(run(17, 0, 0) < 20.0);
    return 0;
}
int main(void) { RUN(library); RUN(rows); RUN(edits_under_a_note); RUN(sounds_under_a_note); return 0; }
