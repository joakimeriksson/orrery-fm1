/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/instrument.c instruments/wave_bass.c
/* The wave bass: a pluck that ends by itself, the same whatever spans it is asked for in, clean at every setting, and with
 * no partial of a high note folded back. */
#include "instruments/wave_bass.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static md_wave_bass_state_t state;
static md_instrument_t inst;
static uint32_t token;
static int value(uint32_t id, int32_t v)
{
    md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
    e.data.param.id = (md_param_id_t)id; e.data.param.value = v;
    return md_instrument_event(&inst, &e);
}
static int strike(uint32_t key, uint32_t velocity)
{
    md_event_t e = {.kind = MD_EVENT_NOTE_ON, .source = MD_SOURCE_PANEL, .token = ++token};
    e.data.note.key = (uint8_t)key; e.data.note.velocity = (uint8_t)velocity;
    CHECK(md_instrument_event(&inst, &e) == MD_OK);
    e.kind = MD_EVENT_NOTE_OFF;
    CHECK(md_instrument_event(&inst, &e) == MD_OK);
    return 0;
}
static int fresh(void) { CHECK(md_instrument_init(&inst, &MD_WAVE_BASS, &state, sizeof state, MD_SAMPLE_RATE) == MD_OK); return 0; }
static void draw(int32_t *out, uint32_t frames, uint32_t span)
{
    for (uint32_t at = 0; at < frames;) { uint32_t n = frames - at < span ? frames - at : span; md_instrument_render_add(&inst, out + 2u * at, n); at += n; }
}
static double power(const int32_t *x, uint32_t from, uint32_t to) { double s = 0; for (uint32_t i = from; i < to; i++) s += (double)x[2u * i] * x[2u * i]; return s; }
static int test_pluck(void)
{
    static int32_t a[2 * 22050], b[2 * 22050];
    memset(a, 0, sizeof a); memset(b, 0, sizeof b);
    CHECK(!fresh()); CHECK(!strike(43, 100)); draw(a, 22050, 256);
    CHECK(!fresh()); CHECK(!strike(43, 100)); draw(b, 22050, 37);
    CHECK(!memcmp(a, b, sizeof a));
    CHECK(power(a, 1000, 3000) > 1e9 && power(a, 13500, 22050) == 0);   /* 0.29 s, and nothing after */
    for (uint32_t i = 0; i < 22050u; i++) CHECK(a[2u * i] == a[2u * i + 1u]);
    memset(b, 0, sizeof b);
    CHECK(!fresh()); CHECK(value(MD_WAVE_LEVEL, 0) == MD_OK); CHECK(!strike(43, 127)); draw(b, 22050, 256);
    CHECK(power(b, 0, 22050) == 0);
    memset(b, 0, sizeof b);
    CHECK(!fresh()); CHECK(value(MD_WAVE_LENGTH, 100) == MD_OK); CHECK(!strike(43, 100)); draw(b, 22050, 256);
    CHECK(power(b, 13500, 20000) > 1e7);
    return 0;
}
/* the energy near f of a held stretch of a note, by correlation */
static double near(const int32_t *x, double f)
{
    double re = 0, im = 0;
    for (uint32_t i = 0; i < 4096u; i++) { double w = .5 - .5 * cos(2 * M_PI * i / 4096), p = 2 * M_PI * f * i / 44100; re += x[2u * (i + 1500u)] * w * cos(p); im += x[2u * (i + 1500u)] * w * sin(p); }
    return re * re + im * im;
}
static int test_clean(void)                      /* between the partials of a high note there is nothing to hear */
{
    static int32_t a[2 * 8192];
    for (uint32_t key = 60; key <= 108u; key += 6u) {
        memset(a, 0, sizeof a);
        CHECK(!fresh()); CHECK(value(MD_WAVE_DETUNE, 0) == MD_OK); CHECK(value(MD_WAVE_PUNCH, 0) == MD_OK); CHECK(!strike(key, 127)); draw(a, 8192, 256);
        double f = 440 * pow(2, ((double)key - 69) / 12), note = near(a, f), most = 0;
        for (uint32_t k = 0; k < 8u; k++) { double v = near(a, f * (k + 1.25)); if (v > most) most = v; }
        if (most > note / 3000) { fprintf(stderr, "key %u: %.1f dB between its partials\n", key, 10 * log10(most / note)); return 1; }
    }
    return 0;
}
static int test_edges(void)                      /* any setting, notes on top of notes: no overflow, no click larger than a strike */
{
    uint32_t r = 1;
    CHECK(!fresh());
    for (uint32_t b = 0; b < 6000u; b++) {
        int32_t x[512] = {0};
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        if (r % 5u == 0) { uint32_t id = 1u + (r >> 8) % MD_WAVE_PARAMS, top = id == MD_WAVE_LEVEL ? 200u : 127u; CHECK(value(id, (r >> 16 & 1u) ? (int32_t)top : (int32_t)((r >> 17) % (top + 1u))) == MD_OK); }
        if (r % 3u == 0) CHECK(!strike(b < 3000u ? 24u + (r >> 9) % 85u : (r >> 9) % 128u, 1u + (r >> 20) % 127u));
        draw(x, 256, 1u + (r >> 12) % 256u);
        for (uint32_t i = 0; i < 512u; i++) CHECK(abs(x[i]) < 400000);
    }
    CHECK(value(MD_WAVE_PARAMS + 1u, 0) == MD_ERR_NOT_FOUND && value(MD_WAVE_BRIGHT, 128) == MD_ERR_RANGE);
    return 0;
}
int main(void)
{
    CHECK(!test_pluck()); CHECK(!test_clean()); CHECK(!test_edges());
    puts("PASS wave bass");
    return 0;
}
