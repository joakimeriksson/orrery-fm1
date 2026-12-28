/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/instrument.c core/router.c instruments/cs80.c
/* The CS-80 against CS-1 itself (engines/cs1_voice.h, included below as it is): every sound, every sample, through
 * notes, taken voices, glide, bend, the ribbon, pressure on all notes and on one. CS-1's delay, phaser and reverb are
 * turned off there. Then what the instrument has of its own: hands and the automatic curve note by note. */
#include "instruments/cs80.h"
#include "core/router.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- CS-1 (someone else's code: neither this project's warnings nor its sanitizers are for it) */
#define HALF_FRAMES 256u
#define FS 44100u
#define FM1_POOL
typedef void (*worker_fn)(void *);
static int audio_worker_submit(worker_fn fn, void *ctx) { (void)fn; (void)ctx; return 0; }
static void audio_worker_join(void) {}
static uint32_t fm1_ticks(void) { return 0; }
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wall"
#pragma clang diagnostic ignored "-Wextra"
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang attribute push(__attribute__((no_sanitize("undefined"))), apply_to = function)
#endif
#include "engines/cs1_dsp.h"
#include "engines/cs1_voice.h"
#if defined(__clang__)
#pragma clang attribute pop
#pragma clang diagnostic pop
#endif
#include "instruments/cs80_sounds.h"
_Static_assert(sizeof(patch_t) == sizeof(md_cs80_patch_t), "the panels are the same bytes");

static void cs1_reset(uint32_t sound)
{
    memset(voices, 0, sizeof voices);
    memset(g_mix, 0, sizeof g_mix); memset(cho_line, 0, sizeof cho_line); memset(&tone_c, 0, sizeof tone_c);
    bend256 = tune256 = rib_target256 = rib256 = 0; rm_trig = rm_seen = 0; aat_on = 1; tone_set = 100;
    dc_x = dc_y = tone_s1 = tone_s2 = 0; last256 = 60 * 256; g_at = 0;
    lfo_ph = pwm_ph[0] = pwm_ph[1] = 0; noise_st = 0x12345678u; lfo_sh = 0;
    rm_ph = 0; rm_env = 0; rm_stage = 0; cho_w = cho_ph = 0; cho_fb = 0; voice_ages = 0;
    memcpy(&patch, CS80_SOUNDS[sound], sizeof patch);
    patch.dly_mix = patch.rv_mix = patch.rv_shim = patch.ph_mix = 0;
}

static md_cs80_state_t state, other;
static md_instrument_t inst, inst2;
static int send(md_instrument_t *x, md_event_t e) { return md_instrument_event(x, &e); }
static md_event_t on(uint32_t token, uint32_t key, uint32_t velocity)
{
    md_event_t e = {.kind = MD_EVENT_NOTE_ON, .source = MD_SOURCE_PANEL, .token = token};
    e.data.note.key = (uint8_t)key; e.data.note.velocity = (uint8_t)velocity;
    return e;
}
static md_event_t off(uint32_t token) { return (md_event_t){.kind = MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = token}; }
static md_event_t press(uint32_t token, int32_t v)
{
    md_event_t e = {.kind = MD_EVENT_PRESSURE, .source = MD_SOURCE_PANEL, .token = token};
    e.data.value = v;
    return e;
}
static md_event_t bend(int32_t q16)
{
    md_event_t e = {.kind = MD_EVENT_BEND, .source = MD_SOURCE_PANEL};
    e.data.value = q16;
    return e;
}
static md_event_t value(uint16_t id, int32_t v)
{
    md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
    e.data.param.id = id; e.data.param.value = v;
    return e;
}
static int fresh(md_instrument_t *x, md_cs80_state_t *s, uint32_t sound)
{
    memset(s, 0xA5, sizeof *s);
    CHECK(md_instrument_init(x, &MD_CS80, s, sizeof *s, MD_SAMPLE_RATE) == MD_OK);
    CHECK(send(x, value(MD_CS80_SOUND, (int32_t)sound)) == MD_OK);
    return 0;
}
static const md_cs80_voice_t *holder(const md_cs80_state_t *s, uint32_t token)
{
    for (uint32_t i = 0; i < MD_CS80_VOICES; i++) if (s->voice[i].token == token) return &s->voice[i];
    return NULL;
}

/* ---- the same samples. A block's worth of random playing goes to both, then a block from each. With touch 1 the
 * pressure is each note's own (and the automatic curve is off: there the two differ, on purpose) */
static int one_sound(uint32_t sound, uint32_t touch, uint32_t span, double *loud)
{
    uint32_t held[128] = {0}, token = 0, seed = 77u + sound * 2u + touch;
    double sum = 0;
    cs1_reset(sound);
    CHECK(!fresh(&inst, &state, sound));
    if (touch) { aat_on = 0; CHECK(send(&inst, value(MD_CS80_AUTO, 0)) == MD_OK); }
    for (uint32_t b = 0; b < 700u; b++) {
        int32_t a[512] = {0}, c[512] = {0};
        uint32_t r = noise32(&seed), key = 36u + (r >> 8) % 55u;
        if (b < 560u && r % 9u == 0u && !held[key]) {
            uint32_t velocity = 1u + (r >> 16) % 127u;
            CHECK(send(&inst, on(++token, key, velocity)) == MD_OK);
            voice_on(key, velocity);
            for (uint32_t k = 0; k < 128u; k++) if (held[k] && !holder(&state, held[k])) held[k] = 0;   /* taken */
            held[key] = token;
        }
        if (r % 13u == 0u || b > 560u)
            for (uint32_t k = 0, n = (r >> 20) % 8u; k < 128u; k++) if (held[k] && (b > 560u || !n--)) {
                CHECK(send(&inst, off(held[k])) == MD_OK);
                voice_off(k); held[k] = 0;
                break;
            }
        if (touch && r % 3u == 0u)
            for (uint32_t k = 0, n = (r >> 20) % 8u; k < 128u; k++) if (held[k] && !n--) {
                CHECK(send(&inst, press(held[k], (int32_t)(r >> 12) & 127)) == MD_OK);
                voices_pressure((int32_t)k, (r >> 12) & 127u);
                break;
            }
        if (!touch) {                            /* (all notes' pressure: CS-1 gives it to the notes there are, so again each block) */
            int32_t v = b % 160u < 80u ? 0 : (int32_t)(b % 80u) * 127 / 79;
            CHECK(send(&inst, press(0, v)) == MD_OK);
            voices_pressure(-1, (uint32_t)v);
        }
        if (r % 31u == 0u) { int32_t v = (int32_t)((r >> 9) & 1023u) - 512; CHECK(send(&inst, bend(v * 256)) == MD_OK); bend256 = v; }
        if (r % 37u == 0u) { int32_t v = (int32_t)((r >> 9) & 4095u) - 2048; CHECK(send(&inst, value(MD_CS80_RIBBON, v)) == MD_OK); rib_target256 = v; }
        voices_block(a, 256);
        for (uint32_t at = 0; at < 256u;) {
            uint32_t n = 256u - at < span ? 256u - at : span;
            md_instrument_render_add(&inst, c + 2u * at, n);
            at += n;
        }
        if (memcmp(a, c, sizeof a)) {
            uint32_t k = 0;
            while (a[k] == c[k]) k++;
            fprintf(stderr, "%s: block %u, sample %u: CS-1 %d, here %d\n", md_cs80_name(sound), b, k, a[k], c[k]);
            return 1;
        }
        for (uint32_t k = 0; k < 512u; k++) sum += (double)a[k] * a[k];
    }
    *loud = sqrt(sum / (700.0 * 512.0));
    return 0;
}
static int every_sound_is_cs1(void)
{
    double quiet = 1e9, loud = 0;
    for (uint32_t i = 0; i < MD_CS80_CS1_SOUNDS; i++) for (uint32_t touch = 0; touch < 2u; touch++) {
        double rms;
        CHECK(!one_sound(i, touch, touch ? 256u : 1u + i * 7u % 256u, &rms));
        CHECK(rms > 20.0);
        if (rms < quiet) quiet = rms;
        if (rms > loud) loud = rms;
    }
    printf("  %u sounds twice, %u samples each, all equal; RMS %.0f .. %.0f\n", MD_CS80_CS1_SOUNDS, 700u * 512u, quiet, loud);
    return 0;
}

/* ---- the instrument's own */
static int settings(void)
{
    const md_instrument_desc_t *items[] = {&MD_CS80};
    md_instrument_registry_t reg = {items, 1};
    CHECK(md_instrument_registry_validate(&reg) == MD_OK);
    CHECK(!fresh(&inst, &state, 5));
    CHECK(state.patch.brill == CS80_SOUNDS[5][offsetof(md_cs80_patch_t, brill)]);
    const uint8_t wire[MD_CS80_SETTINGS_BYTES] = {7, 120, 50, 90, 33, 0, 6, 150, 44, 20, 77};
    uint8_t back[MD_CS80_SETTINGS_BYTES], bad[MD_CS80_SETTINGS_BYTES];
    CHECK(md_sound_apply(&inst, 1, wire, sizeof wire) == MD_OK && md_sound_encode(&inst, back, sizeof back) == sizeof back);
    CHECK(!memcmp(wire, back, sizeof wire) && state.voices == 6u && state.patch.porta == 33u);
    memcpy(bad, wire, sizeof bad); bad[6] = 0;
    CHECK(md_sound_validate(&MD_CS80, 1, bad, sizeof bad) == MD_ERR_RANGE);
    bad[6] = 6; bad[0] = MD_CS80_SOUNDS;
    CHECK(md_sound_validate(&MD_CS80, 1, bad, sizeof bad) == MD_ERR_RANGE && md_sound_validate(&MD_CS80, 1, wire, 9) == MD_ERR_FORMAT);
    md_instrument_reset(&inst);
    CHECK(md_sound_encode(&inst, back, sizeof back) == sizeof back && !memcmp(wire, back, sizeof wire));
    return 0;
}
static double level_at(const int32_t *x, uint32_t n, double hz)
{
    double re = 0, im = 0;
    for (uint32_t i = 0; i < n; i++) {
        double w = 0.5 - 0.5 * cos(2.0 * M_PI * i / n);
        re += w * x[i] * cos(2.0 * M_PI * hz * i / 44100.0); im += w * x[i] * sin(2.0 * M_PI * hz * i / 44100.0);
    }
    return 4.0 * sqrt(re * re + im * im) / n;
}
/* BLADE LEAD: dark under a finger that rests, opened by one that leans, step by step, and its fundamental stays */
static int the_lead_opens(void)
{
    static int32_t x[2 * 256], y[16384];
    for (uint32_t note = 57; note <= 69u; note += 12u) {
        double f0 = 440.0 * pow(2.0, ((double)note - 69.0) / 12.0), first = 0, before = 0, low = 0;
        for (int32_t p = 0; p <= 120; p += 40) {
            CHECK(!fresh(&inst, &state, MD_CS80_BLADE_LEAD));
            CHECK(send(&inst, value(MD_CS80_VIBRATO, 0)) == MD_OK);
            state.patch.vintage = 0; state.patch.detune = 64;
            CHECK(send(&inst, on(1, note, 90)) == MD_OK && send(&inst, press(1, p)) == MD_OK);
            for (uint32_t at = 0; at < 344u * 256u; at += 256u) {
                memset(x, 0, sizeof x);
                md_instrument_render_add(&inst, x, 256);
                if (at >= 280u * 256u) for (uint32_t i = 0; i < 256u; i++) y[at - 280u * 256u + i] = x[2u * i];
            }
            double high = 0, base = 20.0 * log10(level_at(y, 16384, f0));
            for (uint32_t h = 1; h * f0 < 12000.0; h++)
                if (h * f0 > 3000.0) { double a = level_at(y, 16384, h * f0); high += a * a; }
            high = 10.0 * log10(high + 1e-9);
            if (!p) { first = high; low = base; }
            else CHECK(high > before && base > low - 4.0);
            before = high;
        }
        printf("  note %u: %+.1f dB above 3 kHz from rest to a lean\n", note, before - first);
        CHECK(before - first > 35.0);
    }
    return 0;
}
/* two keys held, one of them leaned on: that note alone gets louder */
static int one_key_is_pressed(void)
{
    static int32_t plain[2][8192], x[2 * 256];
    for (uint32_t k = 0; k < 2u; k++) {
        CHECK(!fresh(&inst, &state, 0));
        CHECK(send(&inst, value(MD_CS80_VIBRATO, 0)) == MD_OK);      /* (a vibrato would spread the partials measured) */
        CHECK(send(&inst, on(1, 57, 100)) == MD_OK && send(&inst, on(2, 64, 100)) == MD_OK);
        CHECK(send(&inst, press(1, 0)) == MD_OK && send(&inst, press(2, k ? 127 : 0)) == MD_OK);
        state.patch.vintage = 0; state.patch.cho_mode = 0; state.patch.detune = 64; state.patch.porta = 0;
        for (uint32_t at = 0; at < 88200u / 256u * 256u; at += 256u) {
            memset(x, 0, sizeof x);
            md_instrument_render_add(&inst, x, 256);
            for (uint32_t i = 0; i < 256u && at >= 44032u && at + i < 44032u + 8192u; i++) plain[k][at + i - 44032u] = x[2u * i];
        }
        CHECK(holder(&state, 1)->at_eff == 0 && holder(&state, 2)->at_eff == (k ? 127 * 258 : 0));
    }
    double a0 = level_at(plain[0], 8192, 220.0), a1 = level_at(plain[1], 8192, 220.0);
    double e0 = level_at(plain[0], 8192, 329.63), e1 = level_at(plain[1], 8192, 329.63);
    printf("  E4 leaned on: E4 %+.1f dB, A3 beside it %+.1f dB\n", 20 * log10(e1 / e0), 20 * log10(a1 / a0));
    CHECK(e1 > 1.3 * e0 && fabs(20 * log10(a1 / a0)) < 0.5);
    return 0;
}
static void run(md_instrument_t *x, uint32_t blocks)
{
    while (blocks--) {
        int32_t out[512] = {0};              /* (an instrument adds to what is there) */
        md_instrument_render_add(x, out, 256);
    }
}
/* a note with a hand on it (its own pressure came, if only 0) is left alone by the automatic curve; its neighbour,
 * from a key that cannot sense, plays the curve; and a hand that comes late takes over without a step */
static int hands_and_the_curve(void)
{
    CHECK(!fresh(&inst, &state, 0));             /* BLADE BRASS: the curve goes to 100 */
    memset(state.line, 0, sizeof state.line);
    CHECK(send(&inst, on(1, 57, 90)) == MD_OK && send(&inst, press(1, 0)) == MD_OK && send(&inst, on(2, 64, 90)) == MD_OK);
    run(&inst, 600);
    int32_t curve = holder(&state, 2)->at_eff;
    printf("  after 3.5 s: under a resting hand %d, on the curve %d (of 32766)\n", holder(&state, 1)->at_eff, curve);
    CHECK(holder(&state, 1)->at_eff == 0 && curve == 100 * 256);
    CHECK(send(&inst, press(2, 10)) == MD_OK);
    for (uint32_t b = 0, last = (uint32_t)curve; b < 200u; b++) {
        run(&inst, 1);
        uint32_t now = (uint32_t)holder(&state, 2)->at_eff;
        CHECK(now <= last && last - now < 3000u);
        last = now;
    }
    CHECK(holder(&state, 2)->at_eff == 10 * 258);
    CHECK(send(&inst, press(1, 127)) == MD_OK && send(&inst, value(MD_CS80_TOUCH, 50)) == MD_OK);
    run(&inst, 1);
    CHECK(holder(&state, 1)->at_eff == 127 * 258 / 2);
    CHECK(send(&inst, value(MD_CS80_TOUCH, 200)) == MD_OK);
    run(&inst, 1);
    CHECK(holder(&state, 1)->at_eff == 127 * 258);   /* (never past full) */
    /* the next note on a voice starts without the hand of the one before */
    CHECK(send(&inst, value(MD_CS80_VOICE_COUNT, 1)) == MD_OK && send(&inst, on(3, 70, 90)) == MD_OK);
    CHECK(!holder(&state, 3)->hand && !holder(&state, 3)->pressure);
    CHECK(send(&inst, press(2, 99)) == MD_OK && !holder(&state, 3)->pressure);   /* a stale token presses nothing */
    CHECK(send(&inst, press(3, 128)) == MD_ERR_RANGE);
    return 0;
}
/* SMOOTH: a lean that comes in steps of 20 ms moves the filter without them, and arrives; without it, it jumps */
static int the_steps_are_gone(void)
{
    int32_t jump[2] = {0};
    for (int32_t smooth = 0; smooth < 2; smooth++) {
        CHECK(!fresh(&inst, &state, MD_CS80_BLADE_LEAD));
        CHECK(send(&inst, value(MD_CS80_SMOOTH, smooth)) == MD_OK && send(&inst, on(1, 57, 90)) == MD_OK);
        int32_t last = 0;
        for (int32_t b = 0; b < 160; b++) {
            if (b % 4 == 0) CHECK(send(&inst, press(1, b < 120 ? b : 120)) == MD_OK);
            run(&inst, 1);
            int32_t now = holder(&state, 1)->at_eff, d = now - last;
            CHECK(d >= 0);
            if (b > 40 && b < 120 && d > jump[smooth]) jump[smooth] = d;
            last = now;
        }
        CHECK(last == 120 * 258);
    }
    printf("  the largest move in a block: %d in steps, %d smooth (even: 258)\n", jump[0], jump[1]);
    CHECK(jump[0] == 4 * 258 && jump[1] < 330);
    for (int32_t b = 0; b < 40; b++) {           /* and a knob's turn */
        if (!b) CHECK(send(&inst, value(MD_CS80_BRILLIANCE, 100)) == MD_OK);
        int32_t was = state.brill_now;
        run(&inst, 1);
        CHECK(state.brill_now - was <= 9 * 256 + 1);
    }
    CHECK(state.brill_now == 100 * 256);
    return 0;
}
/* a player's panel (md_cs80_sound_set) under a held note: its filters glide there, without SMOOTH too, and arrive where a sound made so is */
static int the_panel_glides(void)
{
    static md_cs80_state_t other;
    md_instrument_t made;
    md_cs80_sound_t t;
    for (uint32_t sound = 0; sound < MD_CS80_SOUNDS; sound += 7u) for (uint32_t again = 0; again < 2u; again++) {
        CHECK(!fresh(&inst, &state, sound) && !fresh(&made, &other, sound));
        CHECK(send(&inst, on(1, 57, 90)) == MD_OK);
        run(&inst, 40);
        md_cs80_sound(sound, &t);
        t.patch.ch[0].lp_cut = (uint8_t)(t.patch.ch[0].lp_cut < 64 ? t.patch.ch[0].lp_cut + 2 : t.patch.ch[0].lp_cut - 2);
        t.patch.ch[1].hp_res = 77; t.patch.brill = 80;
        if (again) CHECK(send(&inst, value(MD_CS80_SOUND, (int32_t)sound)) == MD_OK);   /* (as GLIMT does: the sound as made, then the edits) */
        md_cs80_sound_set(&state, &t); md_cs80_sound_set(&other, &t);
        int32_t at = state.panel_now[2], hq = state.panel_now[5], bright = state.brill_now, n = 0;
        for (; n < 200 && (state.panel_now[2] != t.patch.ch[0].lp_cut * 256 || state.panel_now[5] != 77 * 256); n++) {
            run(&inst, 1);
            CHECK(abs(state.panel_now[2] - at) <= 32 && abs(state.panel_now[5] - hq) <= 8 * 256 && abs(state.brill_now - bright) <= 32 * 256);
            at = state.panel_now[2]; hq = state.panel_now[5]; bright = state.brill_now;
        }
        CHECK(n > 8 && n < 150);
        run(&made, 1);                           /* silent: it is there at once */
        CHECK(!memcmp(state.panel_now, other.panel_now, sizeof state.panel_now) && other.brill_now == 80 * 256);
        CHECK(send(&inst, value(MD_CS80_SOUND, (int32_t)sound)) == MD_OK);
        run(&inst, 1);
        md_cs80_sound(sound, &t);
        CHECK(state.panel_now[2] == t.patch.ch[0].lp_cut * 256 && state.brill_now == t.patch.brill * 256);   /* a sound as made: there, as ever */
    }
    return 0;
}
/* the chorus' and the flanger's DEPTH under a held note: the first frame after a click is where it would have been */
static int the_chorus_does_not_click(void)
{
    static md_cs80_state_t with;
    static int32_t a[2 * MD_CS80_BLOCK], b[2 * MD_CS80_BLOCK];
    int32_t worst = 0, swung = 0;
    for (uint32_t sound = 0; sound < MD_CS80_SOUNDS; sound++) {
        md_cs80_sound_t t;
        int32_t peak = 1, step = 0;
        md_cs80_sound(sound, &t);
        if (t.patch.cho_mode != 1 && t.patch.cho_mode != 3) continue;
        CHECK(!fresh(&inst, &state, sound));
        md_cs80_sound_set(&state, &t);
        CHECK(send(&inst, on(1, 69, 100)) == MD_OK);
        run(&inst, 300);
        t.patch.cho_depth = (uint8_t)(t.patch.cho_depth > 120 ? t.patch.cho_depth - 2 : t.patch.cho_depth + 2);
        for (uint32_t i = 0; i < 100u; i++) {
            run(&inst, 5);
            with = state; md_cs80_sound_set(&with, &t);
            md_cs80_state_t *plain = &state; static md_cs80_state_t copy; copy = *plain;
            memset(a, 0, sizeof a); memset(b, 0, sizeof b);
            MD_CS80.render_add(&copy, a, MD_CS80_BLOCK); MD_CS80.render_add(&with, b, MD_CS80_BLOCK);
            for (uint32_t k = 0; k < 2u * MD_CS80_BLOCK; k++) if (abs(a[k]) > peak) peak = abs(a[k]);
            if (abs(b[0] - a[0]) > step) step = abs(b[0] - a[0]);
        }
        if (step * 1000 / peak > worst) worst = step * 1000 / peak;
        md_cs80_sound_set(&state, &t); run(&inst, 1);
        int32_t from = state.swing_now; run(&inst, 200); swung += from != state.swing_now;
        with = state; run(&inst, 1); CHECK(with.swing_now == state.swing_now && !(state.swing_now & 255));   /* it is there */
    }
    printf("  DEPTH, a click: at most %d/1000 of the note at once, %d sounds glided\n", worst, swung);
    CHECK(worst < 20 && swung > 20);
    return 0;
}
/* events between a block's edges, and the frames asked for in any spans: the same samples */
static int spans(void)
{
    static const uint32_t SPANS[] = {1, 7, 31, 32, 33, 100, 256};
    static int32_t one[2 * 12000], cut[2 * 12000];
    static const struct { uint32_t at; uint8_t kind, a, b; } E[] = {
        {0, 0, 57, 100}, {333, 0, 64, 80}, {900, 2, 1, 90}, {1501, 0, 69, 127}, {4000, 1, 1, 0}, {4001, 2, 2, 60}, {7777, 0, 45, 30}, {9000, 1, 2, 0}};
    for (uint32_t s = 0; s < sizeof SPANS / sizeof SPANS[0]; s++) for (uint32_t sound = 0; sound < 12u; sound += 5u) {
        int32_t *x = s ? cut : one;
        for (uint32_t pass = s ? 0u : 1u; pass < 2u; pass++) {
            x = pass ? one : cut;
            uint32_t span = pass ? 64u : SPANS[s], token = 0, e = 0;
            memset(x, 0, sizeof one);
            CHECK(!fresh(&inst, &state, sound));
            for (uint32_t at = 0; at < 12000u;) {
                while (e < sizeof E / sizeof E[0] && E[e].at == at) {
                    CHECK(send(&inst, E[e].kind == 0u ? on(++token, E[e].a, E[e].b) : E[e].kind == 1u ? off(E[e].a) : press(E[e].a, E[e].b)) == MD_OK);
                    e++;
                }
                uint32_t n = 12000u - at < span ? 12000u - at : span;
                if (e < sizeof E / sizeof E[0] && E[e].at - at < n) n = E[e].at - at;
                md_instrument_render_add(&inst, x + 2u * at, n);
                at += n;
            }
        }
        if (s) CHECK(!memcmp(one, cut, sizeof one));
    }
    return 0;
}
static int voices_and_silence(void)
{
    CHECK(!fresh(&inst, &state, 0));
    CHECK(send(&inst, value(MD_CS80_VOICE_COUNT, 6)) == MD_OK);
    for (uint32_t k = 0; k < 7u; k++) { CHECK(send(&inst, on(1u + k, 50u + k, 100)) == MD_OK); run(&inst, 1); }
    uint32_t held = 0;
    for (uint32_t i = 0; i < MD_CS80_VOICES; i++) held += state.voice[i].gate;
    CHECK(held == 6u && !holder(&state, 1) && holder(&state, 7));
    CHECK(send(&inst, on(7, 80, 100)) == MD_ERR_STATE && send(&inst, off(1)) == MD_OK);
    for (uint32_t k = 1; k < 7u; k++) CHECK(send(&inst, off(1u + k)) == MD_OK);
    run(&inst, 6u * 173u);
    for (uint32_t i = 0; i < MD_CS80_VOICES; i++) CHECK(!state.voice[i].active && !state.voice[i].c[0].on);
    int32_t out[512] = {0};
    md_instrument_render_add(&inst, out, 256);
    for (uint32_t i = 0; i < 512u; i++) CHECK(out[i] == 0);
    return 0;
}
/* the ribbon and the glide are heard where they say: the first channel's step is the pitch */
static int ribbon_and_glide(void)
{
    CHECK(!fresh(&inst, &state, 0));
    state.patch.vintage = 0; state.patch.porta = 0; state.patch.lfo_vco = 0;
    CHECK(send(&inst, value(MD_CS80_VIBRATO, 0)) == MD_OK);
    CHECK(send(&inst, on(1, 60, 100)) == MD_OK);
    run(&inst, 2);
    double base = state.voice[0].c[0].inc;
    CHECK(send(&inst, value(MD_CS80_RIBBON, 7 * 256)) == MD_OK);
    run(&inst, 1);
    double first = 12.0 * log2(state.voice[0].c[0].inc / base);
    run(&inst, 60);
    double there = 12.0 * log2(state.voice[0].c[0].inc / base);
    CHECK(first > 1.0 && first < 3.0 && fabs(there - 7.0) < 0.05);
    CHECK(send(&inst, value(MD_CS80_RIBBON, 0)) == MD_OK && send(&inst, value(MD_CS80_GLIDE, 60)) == MD_OK);
    run(&inst, 60);
    CHECK(send(&inst, value(MD_CS80_VOICE_COUNT, 1)) == MD_OK && send(&inst, on(2, 72, 100)) == MD_OK);
    run(&inst, 20);
    double half = 12.0 * log2(state.voice[0].c[0].inc / base);
    run(&inst, 300);
    printf("  ribbon: %.2f then %.2f semitones of 7; glide an octave up: %.1f on its way, then %.2f\n", first, there, half,
           12.0 * log2(state.voice[0].c[0].inc / base));
    CHECK(half > 0.5 && half < 11.0 && fabs(12.0 * log2(state.voice[0].c[0].inc / base) - 12.0) < 0.05);
    return 0;
}

/* ---- pressure with a token through core/ */
static int got_n; static md_event_t got;
static int plain_event(void *s, const md_event_t *e) { (void)s; got = *e; got_n++; return MD_OK; }
static int core_routes_one_notes_pressure(void)
{
    md_router_t router;
    md_instrument_t *tracks[MD_TRACKS] = {&inst};
    CHECK(!fresh(&inst, &state, 0));
    CHECK(md_router_init(&router, tracks) == MD_OK);
    md_event_t a = on(10, 60, 100), b = on(11, 60, 100), c = on(12, 64, 100), e;
    b.source = MD_SOURCE_MIDI_BASE;
    CHECK(md_router_event(&router, &a) == MD_OK && md_router_event(&router, &b) == MD_OK && md_router_event(&router, &c) == MD_OK);
    e = press(12, 77); CHECK(md_router_event(&router, &e) == MD_OK);
    CHECK(holder(&state, 12)->pressure == 77 && holder(&state, 10)->pressure == 0);
    e = press(11, 50); e.source = MD_SOURCE_MIDI_BASE;   /* the second owner of a pitch presses the voice the first began */
    CHECK(md_router_event(&router, &e) == MD_OK && holder(&state, 10)->pressure == 50);
    e = off(10); CHECK(md_router_event(&router, &e) == MD_OK);
    e = press(11, 60); e.source = MD_SOURCE_MIDI_BASE;   /* and still when the first has gone */
    CHECK(md_router_event(&router, &e) == MD_OK && holder(&state, 10)->pressure == 60);
    e = press(10, 99); CHECK(md_router_event(&router, &e) == MD_OK && holder(&state, 10)->pressure == 60);   /* stale: nothing */
    e = press(11, 99); CHECK(md_router_event(&router, &e) == MD_ERR_ARGUMENT);   /* another source's note */
    e = press(0, 5); CHECK(md_router_event(&router, &e) == MD_OK && state.channel_pressure == 5);
    CHECK(router.backend_errors == 0);
    /* an instrument with pressure but not a note's own: refused as it always was, and nothing reaches it */
    static md_cs80_state_t s;
    md_instrument_desc_t d = MD_CS80;
    d.capabilities &= ~(uint32_t)MD_CAP_POLY_PRESSURE; d.event = plain_event;
    CHECK(md_instrument_init(&inst2, &d, &s, sizeof s, MD_SAMPLE_RATE) == MD_OK);
    got_n = 0;
    CHECK(send(&inst2, press(3, 5)) == MD_ERR_ARGUMENT && got_n == 0 && send(&inst2, press(0, 5)) == MD_OK && got_n == 1);
    d.capabilities &= ~(uint32_t)MD_CAP_PRESSURE;
    CHECK(send(&inst2, press(3, 5)) == MD_ERR_ARGUMENT && send(&inst2, press(0, 5)) == MD_ERR_UNSUPPORTED);
    d.capabilities |= MD_CAP_POLY_PRESSURE;      /* one without the other says nothing */
    CHECK(md_instrument_init(&inst2, &d, &other, sizeof other, MD_SAMPLE_RATE) == MD_ERR_ARGUMENT);
    return 0;
}
int main(void)
{
    RUN(settings);
    RUN(every_sound_is_cs1);
    RUN(the_lead_opens);
    RUN(one_key_is_pressed);
    RUN(hands_and_the_curve);
    RUN(the_steps_are_gone);
    RUN(the_panel_glides);
    RUN(the_chorus_does_not_click);
    RUN(spans);
    RUN(voices_and_silence);
    RUN(ribbon_and_glide);
    RUN(core_routes_one_notes_pressure);
    return 0;
}
