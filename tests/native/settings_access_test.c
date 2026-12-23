/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/instrument.c core/effect.c instruments/arp.c instruments/electronic_fx.c instruments/eminent.c instruments/ensemble.c instruments/harmonic.c instruments/minipops.c instruments/synthex.c instruments/synthex_synth.c instruments/synthex_voice.c engines/arp_engine.c engines/em_engine.c engines/mp_engine.c engines/ens_engine.c effects/echo.c effects/filter.c effects/phaser.c effects/reverb.c effects/registry.c tests/native/fake_processors.c
/* Decision 008: a parameter read from or written into a settings payload, with no instance, agrees with the
 * engine that loads that payload, for every shipped preset of every instrument and every effect. */
#include <string.h>
#include "core/instrument.h"
#include "core/effect.h"
#include "instruments/arp.h"
#include "instruments/electronic_fx.h"
#include "instruments/eminent.h"
#include "instruments/ensemble.h"
#include "instruments/harmonic.h"
#include "instruments/minipops.h"
#include "instruments/synthex.h"
#include "effects/effects.h"
#include "tests/native/fake_processors.h"
#include "tests/native/test.h"

static _Alignas(64) unsigned char A[32768], B[32768];
static const md_instrument_desc_t *const INSTRUMENTS[] = {
    &MD_ARP2600, &MD_ELECTRONIC_FX, &MD_EMINENT, &MD_ENSEMBLE, &MD_HARMONIC, &MD_MINIPOPS, &MD_SYNTHEX};
static const md_effect_desc_t *const EFFECTS[] = {&MD_FX_FILTER, &MD_FX_PHASER, &MD_FX_ECHO, &MD_FX_REVERB};
static uint32_t checked, live, events, replays;

static int32_t other(const md_param_desc_t *p, int32_t now)   /* another legal value */
{
    int32_t v = now + (p->max - p->min) / 3 + 1;
    if (v > p->max) v = p->min;
    return v == now ? (now == p->min ? p->max : p->min) : v;
}
/* the live controls a payload does not hold */
static int is_live(const md_instrument_desc_t *d, md_param_id_t id)
{
    return d == &MD_ELECTRONIC_FX && id == MD_FX_KIT;
}
/* a parameter whose event loads others with it (test_event_path checks what it writes) */
static int reloads(const md_instrument_desc_t *d, md_param_id_t id)
{
    return d == &MD_ENSEMBLE && id == MD_ENSEMBLE_PRESET;
}
static int one_sound(const md_instrument_desc_t *d, const uint8_t *settings, uint32_t bytes)
{
    const md_processor_desc_t *pd = &d->processor;
    uint16_t version = pd->settings_version;
    md_instrument_t a, b;
    uint8_t buf[256], before[256];
    CHECK(bytes <= sizeof buf);
    CHECK(md_instrument_init(&a, d, A, sizeof A, MD_SAMPLE_RATE) == MD_OK);
    CHECK(md_sound_apply(&a, version, settings, bytes) == MD_OK);
    for (uint32_t i = 0; i < pd->param_count; i++) {
        const md_param_desc_t *p = &pd->params[i];
        int32_t from_payload = -99999, from_engine = -77777;
        int status = md_sound_param_get(d, version, settings, bytes, p->id, &from_payload);
        if (is_live(d, p->id)) { CHECK(status == MD_ERR_NOT_FOUND); live++; continue; }
        CHECK(status == MD_OK);
        CHECK(md_instrument_param_get(&a, p->id, &from_engine) == MD_OK);
        CHECK(from_payload == from_engine);
        /* written: the payload loads with that value and nothing else changed */
        int32_t v = other(p, from_payload);
        memcpy(buf, settings, bytes);
        CHECK(md_sound_param_set(d, version, buf, bytes, p->id, v) == MD_OK);
        CHECK(md_instrument_init(&b, d, B, sizeof B, MD_SAMPLE_RATE) == MD_OK);
        CHECK(md_sound_apply(&b, version, buf, bytes) == MD_OK);
        for (uint32_t k = 0; k < pd->param_count; k++) {
            if (is_live(d, pd->params[k].id)) continue;
            int32_t want = 0, got = -1;
            CHECK(md_instrument_param_get(k == i ? &b : &a, pd->params[k].id, &want) == MD_OK);
            CHECK(md_instrument_param_get(&b, pd->params[k].id, &got) == MD_OK);
            CHECK(k == i ? got == v : (reloads(d, p->id) || got == want));
        }
        /* refused: out of range, and the payload is untouched */
        memcpy(before, buf, bytes);
        if (p->max < 32767) CHECK(md_sound_param_set(d, version, buf, bytes, p->id, p->max + 1) == MD_ERR_RANGE);
        CHECK(!memcmp(before, buf, bytes));
        checked++;
    }
    int32_t v;
    CHECK(md_sound_param_get(d, version, settings, bytes, 0x0777u, &v) == MD_ERR_NOT_FOUND);
    CHECK(md_sound_param_get(d, (uint16_t)(version + 1u), settings, bytes, pd->params[0].id, &v) == MD_ERR_VERSION);
    return 0;
}
/* the event path and the stored path agree: a parameter sent to an engine playing a sound leaves it exactly
 * where loading the payload with that parameter written leaves a fresh one (a parameter whose event reloads
 * others, like the Ensemble's PRESET, must write them into the payload too) */
static int same_params(const md_instrument_desc_t *d, const md_instrument_t *x, const md_instrument_t *y)
{
    for (uint32_t k = 0; k < d->processor.param_count; k++) {
        md_param_id_t id = d->processor.params[k].id;
        if (is_live(d, id)) continue;
        int32_t a = -1, b = -2;
        CHECK(md_instrument_param_get(x, id, &a) == MD_OK && md_instrument_param_get(y, id, &b) == MD_OK);
        if (a != b) { fprintf(stderr, "%s param %u: %d vs %d\n", d->processor.name, (unsigned)id, (int)a, (int)b); return 1; }
    }
    return 0;
}
static int event_path(const md_instrument_desc_t *d, const uint8_t *settings, uint32_t bytes)
{
    uint16_t version = d->processor.settings_version;
    uint8_t buf[256];
    for (uint32_t i = 0; i < d->processor.param_count; i++) {
        const md_param_desc_t *p = &d->processor.params[i];
        if (is_live(d, p->id)) continue;
        int32_t now;
        CHECK(md_sound_param_get(d, version, settings, bytes, p->id, &now) == MD_OK);
        int32_t v = other(p, now);
        md_instrument_t a, b;
        CHECK(md_instrument_init(&a, d, A, sizeof A, MD_SAMPLE_RATE) == MD_OK && md_sound_apply(&a, version, settings, bytes) == MD_OK);
        md_event_t ev = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_NONE};
        ev.data.param.id = p->id;
        ev.data.param.value = v;
        CHECK(md_instrument_event(&a, &ev) == MD_OK);
        memcpy(buf, settings, bytes);
        CHECK(md_sound_param_set(d, version, buf, bytes, p->id, v) == MD_OK);
        CHECK(md_instrument_init(&b, d, B, sizeof B, MD_SAMPLE_RATE) == MD_OK && md_sound_apply(&b, version, buf, bytes) == MD_OK);
        CHECK(same_params(d, &a, &b) == 0);
        events++;
    }
    return 0;
}
/* the pump's replay: from sound x to sound y by the parameters that differ, in descriptor order */
static int replay(const md_instrument_desc_t *d, const md_preset_t *x, const md_preset_t *y)
{
    uint16_t version = d->processor.settings_version;
    if (x->settings_bytes != y->settings_bytes) return 0;
    md_instrument_t a, b;
    CHECK(md_instrument_init(&a, d, A, sizeof A, MD_SAMPLE_RATE) == MD_OK && md_sound_apply(&a, version, x->settings, x->settings_bytes) == MD_OK);
    CHECK(md_instrument_init(&b, d, B, sizeof B, MD_SAMPLE_RATE) == MD_OK && md_sound_apply(&b, version, y->settings, y->settings_bytes) == MD_OK);
    for (uint32_t i = 0; i < d->processor.param_count; i++) {
        md_param_id_t id = d->processor.params[i].id;
        int32_t vx, vy;
        if (is_live(d, id)) continue;
        CHECK(md_sound_param_get(d, version, x->settings, x->settings_bytes, id, &vx) == MD_OK);
        CHECK(md_sound_param_get(d, version, y->settings, y->settings_bytes, id, &vy) == MD_OK);
        if (vx == vy) continue;
        md_event_t ev = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_NONE};
        ev.data.param.id = id;
        ev.data.param.value = vy;
        CHECK(md_instrument_event(&a, &ev) == MD_OK);
    }
    CHECK(same_params(d, &a, &b) == 0);
    replays++;
    return 0;
}
static int test_event_path(void)
{
    for (uint32_t n = 0; n < sizeof INSTRUMENTS / sizeof INSTRUMENTS[0]; n++) {
        const md_instrument_desc_t *d = INSTRUMENTS[n];
        for (uint32_t p = 0; p < d->preset_count; p++) {
            CHECK(event_path(d, d->presets[p].settings, d->presets[p].settings_bytes) == 0);
            CHECK(replay(d, &d->presets[p], &d->presets[(p + 1u) % d->preset_count]) == 0);
            CHECK(replay(d, &d->presets[p], &d->presets[0]) == 0);
        }
    }
    return 0;
}
static int test_instruments(void)
{
    for (uint32_t n = 0; n < sizeof INSTRUMENTS / sizeof INSTRUMENTS[0]; n++) {
        const md_instrument_desc_t *d = INSTRUMENTS[n];
        CHECK(d->settings_get && d->settings_set);
        for (uint32_t p = 0; p < d->preset_count; p++)
            CHECK(one_sound(d, d->presets[p].settings, d->presets[p].settings_bytes) == 0);
    }
    CHECK(checked > 600u && live == MD_ELECTRONIC_FX.preset_count);
    return 0;
}
static int test_effects(void)
{
    for (uint32_t n = 0; n < sizeof EFFECTS / sizeof EFFECTS[0]; n++) {
        const md_effect_desc_t *d = EFFECTS[n];
        const md_processor_desc_t *pd = &d->processor;
        md_effect_t a, b;
        uint8_t settings[64], buf[64];
        CHECK(d->settings_get && d->settings_set);
        CHECK(md_effect_init(&a, d, A, sizeof A, MD_SAMPLE_RATE) == MD_OK);
        int bytes = md_effect_encode(&a, settings, sizeof settings);
        CHECK(bytes > 0);
        for (uint32_t i = 0; i < pd->param_count; i++) {
            const md_param_desc_t *p = &pd->params[i];
            int32_t from_payload = -99999, from_engine = -77777;
            CHECK(md_effect_settings_get(d, pd->settings_version, settings, (uint32_t)bytes, p->id, &from_payload) == MD_OK);
            CHECK(md_effect_param_get(&a, p->id, &from_engine) == MD_OK && from_payload == from_engine);
            int32_t v = other(p, from_payload);
            memcpy(buf, settings, (uint32_t)bytes);
            CHECK(md_effect_settings_set(d, pd->settings_version, buf, (uint32_t)bytes, p->id, v) == MD_OK);
            CHECK(md_effect_init(&b, d, B, sizeof B, MD_SAMPLE_RATE) == MD_OK);
            CHECK(md_effect_apply(&b, pd->settings_version, buf, (uint32_t)bytes) == MD_OK);
            for (uint32_t k = 0; k < pd->param_count; k++) {
                int32_t want = 0, got = -1;
                CHECK(md_effect_param_get(k == i ? &b : &a, pd->params[k].id, &want) == MD_OK);
                CHECK(md_effect_param_get(&b, pd->params[k].id, &got) == MD_OK);
                CHECK(k == i ? got == v : got == want);
            }
            CHECK(md_effect_settings_set(d, pd->settings_version, buf, (uint32_t)bytes, p->id, p->min - 1) == MD_ERR_RANGE);
            /* the event path: the parameter set on the playing effect */
            md_effect_t c;
            CHECK(md_effect_init(&c, d, B, sizeof B, MD_SAMPLE_RATE) == MD_OK);
            CHECK(md_effect_apply(&c, pd->settings_version, settings, (uint32_t)bytes) == MD_OK && md_effect_param(&c, p->id, v) == MD_OK);
            uint8_t enc[64];
            CHECK(md_effect_encode(&c, enc, sizeof enc) == bytes && !memcmp(enc, buf, (uint32_t)bytes));
            events++;
            checked++;
        }
    }
    return 0;
}
static md_param_desc_t locked[2];
static int test_refusals(void)
{
    uint8_t one = 3;
    int32_t v;
    /* no access offered */
    CHECK(md_sound_param_get(&FAKE_INSTRUMENT, 1, &one, 1, FAKE_PARAM_GAIN, &v) == MD_ERR_UNSUPPORTED);
    CHECK(md_sound_param_set(&FAKE_INSTRUMENT, 1, &one, 1, FAKE_PARAM_GAIN, 4) == MD_ERR_UNSUPPORTED);
    CHECK(md_effect_settings_get(&FAKE_EFFECT, 1, &one, 1, FAKE_PARAM_GAIN, &v) == MD_ERR_UNSUPPORTED && one == 3);
    /* a read-only parameter is read, never written */
    md_instrument_desc_t ro = MD_HARMONIC;
    memcpy(locked, MD_HARMONIC.processor.params, sizeof locked);
    locked[0].flags |= MD_PARAM_READ_ONLY;
    ro.processor.params = locked;
    uint8_t s[2];
    memcpy(s, MD_HARMONIC.presets[0].settings, 2);
    CHECK(md_sound_param_get(&ro, ro.processor.settings_version, s, 2, locked[0].id, &v) == MD_OK);
    CHECK(md_sound_param_set(&ro, ro.processor.settings_version, s, 2, locked[0].id, 1) == MD_ERR_UNSUPPORTED);
    CHECK(!memcmp(s, MD_HARMONIC.presets[0].settings, 2));
    /* an invalid payload is refused before it is read */
    uint8_t bad[2] = {255, 255};
    CHECK(md_sound_param_get(&MD_HARMONIC, MD_HARMONIC.processor.settings_version, bad, 2, MD_HARMONIC_LEVEL, &v) == MD_ERR_RANGE);
    /* the effects box's wind needs the long payload */
    uint8_t shortfx[16];
    memcpy(shortfx, MD_ELECTRONIC_FX.presets[0].settings, 16);
    CHECK(md_sound_param_get(&MD_ELECTRONIC_FX, MD_ELECTRONIC_FX.processor.settings_version, shortfx, 16, MD_FX_WIND_COLOUR, &v) == MD_OK && v == 50);
    CHECK(md_sound_param_set(&MD_ELECTRONIC_FX, MD_ELECTRONIC_FX.processor.settings_version, shortfx, 16, MD_FX_WIND, 10) == MD_ERR_CAPACITY);
    return 0;
}
int main(void)
{
    RUN(test_instruments);
    RUN(test_effects);
    RUN(test_event_path);
    RUN(test_refusals);
    printf("settings access: %u parameters checked, %u live controls, %u event paths, %u replays\n", (unsigned)checked,
           (unsigned)live, (unsigned)events, (unsigned)replays);
    return 0;
}
