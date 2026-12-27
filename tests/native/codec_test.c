/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/project_codec.c core/project.c core/edit.c core/commands.c core/session.c core/song.c core/mixer.c core/router.c core/instrument.c core/effect.c module/seq.c core/transport.c instruments/arp.c instruments/electronic_fx.c instruments/eminent.c instruments/ensemble.c instruments/harmonic.c instruments/minipops.c instruments/synthex.c instruments/synthex_synth.c instruments/synthex_voice.c engines/arp_engine.c engines/em_engine.c engines/mp_engine.c engines/ens_engine.c effects/echo.c effects/filter.c effects/phaser.c effects/reverb.c effects/registry.c
/* M5-01, decision 003: the project's bytes. A project the model admits encodes to MD_PROJECT_BYTES that decode to
 * the same project (and encode to the same bytes); the fullest project the model admits, every region populated,
 * does too; a damaged or foreign image is refused and the project in hand is untouched; and a long walk of the
 * editor's own edits stays saveable after every edit. With the module's real instruments and effects. */
#include <stdlib.h>
#include <string.h>
#include "core/edit.h"
#include "core/project_codec.h"
#include "instruments/arp.h"
#include "instruments/electronic_fx.h"
#include "instruments/eminent.h"
#include "instruments/ensemble.h"
#include "instruments/harmonic.h"
#include "instruments/minipops.h"
#include "instruments/synthex.h"
#include "effects/effects.h"
#include "tests/native/test.h"

static const md_instrument_desc_t *const INSTRUMENTS[] = {
    &MD_ARP2600, &MD_ELECTRONIC_FX, &MD_EMINENT, &MD_ENSEMBLE, &MD_HARMONIC, &MD_MINIPOPS, &MD_SYNTHEX};
static const md_effect_desc_t *const EFFECTS[] = {&MD_FX_FILTER, &MD_FX_PHASER, &MD_FX_ECHO, &MD_FX_REVERB};
static const md_instrument_registry_t REG = {INSTRUMENTS, 7};
static const md_effect_registry_t FX_REG = {EFFECTS, 4};
static const md_project_env_t ENV = {&REG, &FX_REG};
/* the module's tracks: bass, lead, strings, drums, box; and the lead's and strings' other instruments */
static const md_instrument_desc_t *const BAND[2][MD_TRACKS] = {
    {&MD_ARP2600, &MD_ARP2600, &MD_EMINENT, &MD_MINIPOPS, &MD_ELECTRONIC_FX},
    {&MD_ARP2600, &MD_SYNTHEX, &MD_ENSEMBLE, &MD_MINIPOPS, &MD_ELECTRONIC_FX}};

static md_project_t P, Q, R, CURRENT, X, Y;
/* the same project but for the sections' tags (runtime, not saved: a decoded one numbers them 0..) */
static int same(const md_project_t *a, const md_project_t *b)
{
    X = *a; Y = *b;
    memset(X.section_tag, 0, sizeof X.section_tag); memset(Y.section_tag, 0, sizeof Y.section_tag);
    return !memcmp(&X, &Y, sizeof X);
}
static uint8_t W[MD_PROJECT_BANK_LIMIT], V[MD_PROJECT_BANK_LIMIT];
static _Alignas(64) uint8_t STATE[1u << 20];

static int band(md_project_t *p, uint32_t which)
{
    uint32_t ids[MD_TRACKS];
    for (uint32_t t = 0; t < MD_TRACKS; t++) ids[t] = BAND[which][t]->processor.id;
    return md_project_init(p, &ENV, ids, 1);
}
static const md_instrument_desc_t *instrument_of(const md_project_t *p, uint32_t t)
{
    return md_instrument_find(&REG, p->track[t].instrument);
}
/* encode, decode into a zeroed project, compare with the model; encode again, compare the bytes */
static int round_trip(const md_project_t *p)
{
    memset(W, 0xa5, sizeof W);
    CHECK(md_project_encode(p, &ENV, W) == MD_OK);
    CHECK(W[MD_PROJECT_BYTES] == 0xa5);                        /* nothing past the project's bytes */
    memset(&R, 0, sizeof R);
    CHECK(md_project_decode(W, sizeof W, &ENV, &R) == MD_OK);
    CHECK(same(&R, p));
    for (uint32_t i = 0; i < R.song_count; i++) CHECK(R.section_tag[i] == i);
    CHECK(md_project_encode(&R, &ENV, V) == MD_OK && !memcmp(V, W, MD_PROJECT_BYTES));
    return 0;
}

/* the frame: magic, schema, lengths, the five tracks, the CRC; the regions where decision 003 puts them */
static int test_layout(void)
{
    CHECK(MD_PROJECT_BYTES == 8096u && MD_PROJECT_BYTES <= MD_PROJECT_BANK_LIMIT);
    CHECK(MD_PROJECT_TRACK_OFFSET == 64u && MD_PROJECT_PATTERN_OFFSET == 224u && MD_PROJECT_STEP_OFFSET == 384u &&
          MD_PROJECT_SECTION_OFFSET == 6784u && MD_PROJECT_LOCK_OFFSET == 7040u && MD_PROJECT_SOUND_OFFSET == 7328u &&
          MD_PROJECT_EFFECT_OFFSET == 7840u);
    static const uint8_t check[] = "123456789";                /* the IEEE CRC-32's check value */
    CHECK(md_project_crc(check, 9) == 0xcbf43926u);
    CHECK(band(&P, 0) == MD_OK && md_project_encode(&P, &ENV, W) == MD_OK);
    CHECK(!memcmp(W, "MDP1", 4) && W[4] == 1 && W[5] == 0 && W[6] == 64 && W[7] == 0);
    CHECK(W[8] == (MD_PROJECT_BYTES & 255u) && W[9] == MD_PROJECT_BYTES >> 8 && !W[10] && !W[11]);
    CHECK(W[40] == 0 && W[41] == 120 && W[52] == 5);           /* 120 BPM in Q8, five tracks */
    uint32_t crc = W[12] | W[13] << 8 | (uint32_t)W[14] << 16 | (uint32_t)W[15] << 24;
    memset(W + 12, 0, 4);
    CHECK(md_project_crc(W, MD_PROJECT_BYTES) == crc);
    /* track 0's record: its instrument and its sound at the pool's start; track 1's after it */
    const uint8_t *t0 = W + MD_PROJECT_TRACK_OFFSET, *t1 = t0 + MD_PROJECT_TRACK_BYTES;
    uint32_t id = t0[0] | t0[1] << 8 | (uint32_t)t0[2] << 16 | (uint32_t)t0[3] << 24;
    CHECK(id == MD_ARP2600.processor.id && t0[4] == 0 && t0[5] == 0 && t0[6] == P.track[0].sound_bytes);
    CHECK(t1[4] == P.track[0].sound_bytes && t1[12] == 0xff && t1[13] == 0x7f);   /* offset; level 32767 */
    CHECK(!memcmp(W + MD_PROJECT_SOUND_OFFSET, P.sound, MD_PROJECT_SOUND_BYTES));
    return 0;
}

static int test_round_trips(void)
{
    for (uint32_t b = 0; b < 2u; b++) { CHECK(band(&P, b) == MD_OK); CHECK(round_trip(&P) == 0); }
    /* a name of 23 UTF-8 bytes, a tempo, a seed: the header's fields */
    CHECK(band(&P, 0) == MD_OK);
    memcpy(P.name, "ÖRRERY \xe2\x99\xab DEMO \xf0\x9f\x8e\xb9 1", 23);
    P.bpm_q8 = MD_PROJECT_BPM_MAX; P.bank.seed = 0xfedcba98u;
    CHECK(md_project_validate(&P, &ENV) == MD_OK && round_trip(&P) == 0);
    return 0;
}

/* every region at what the model admits most of */
static uint16_t hits_of(const md_project_t *p, uint32_t t, md_seq_pattern_t *q)
{
    uint16_t mask = 0, keep = q->step[0].payload;
    for (uint32_t b = 0; b < MD_DRUM_VOICES; b++) {
        q->step[0].payload = (uint16_t)(1u << b);
        if (md_project_pattern_playable(q, instrument_of(p, t)) == MD_OK) mask |= (uint16_t)(1u << b);
    }
    q->step[0].payload = keep;
    return mask;
}
static int fill_pattern(md_project_t *p, uint32_t t, uint32_t n)
{
    md_seq_pattern_t *q = &p->bank.pattern[t][n];
    const md_instrument_desc_t *d = instrument_of(p, t);
    uint32_t drum = q->meta.mode == MD_PATTERN_DRUM;
    uint16_t mask = drum ? hits_of(p, t, q) : 0;
    for (uint32_t pass = 0; pass < 3u; pass++) {   /* chord if it plays chords, then mono with slides, then without */
        uint32_t mode = drum ? MD_PATTERN_DRUM : pass == 0 ? MD_PATTERN_CHORD : MD_PATTERN_MONO;
        q->meta = (md_pattern_meta_t){.length = 64, .division = MD_DIV_8TH_T, .swing = 75,
                                      .transpose = drum ? 0 : (int8_t)(n & 1u ? 48 : -48), .mode = (uint8_t)mode,
                                      .flags = mode == MD_PATTERN_CHORD ? MD_PATTERN_COMMON_TONES : 0};
        for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++) {
            md_step_t *s = &q->step[k];
            s->gate = k & 1u ? 1u : 200u;
            s->velocity = 127u;
            s->probability = k % 3u ? 100u : 1u;
            s->flags = MD_STEP_ACCENT;
            if (!drum && k % 4u == 1u) s->flags |= MD_STEP_TIE;
            if (mode == MD_PATTERN_MONO && pass == 1u && k % 4u == 2u) s->flags |= MD_STEP_SLIDE;
            s->payload = drum ? mask
                       : mode == MD_PATTERN_CHORD ? (uint16_t)(127u | (MD_CHORD_COUNT - 1u) << 8 | 0x7000u)
                       : (uint16_t)(127u - (k & 1u));
        }
        if (md_project_pattern_playable(q, d) == MD_OK) return 0;
        if (drum) break;
    }
    CHECK(!"no mode the instrument plays");
    return 1;
}
static int put_effect(md_project_t *p, uint32_t slot, const md_effect_desc_t *d, uint16_t flags)
{
    md_effect_t fx;
    CHECK(md_effect_init(&fx, d, STATE, sizeof STATE, MD_SAMPLE_RATE) == MD_OK);
    uint32_t at = md_project_fx_offset(p, slot);
    int bytes = md_effect_encode(&fx, p->fx_payload + at, MD_PROJECT_FX_POOL - at);
    CHECK(bytes > 0);
    p->fx[slot] = (md_fx_slot_t){.id = d->processor.id, .version = d->processor.settings_version, .flags = flags,
                                 .bytes = (uint16_t)bytes};
    return 0;
}
static int fill_max(md_project_t *p, uint32_t which)
{
    CHECK(band(p, which) == MD_OK);
    memcpy(p->name, "ABCDEFGHIJKLMNOPQRSTUVW", 23);
    p->bpm_q8 = MD_PROJECT_BPM_MIN; p->bank.seed = 0xffffffffu; p->loop = 1;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        md_track_settings_t *s = &p->track[t];
        s->pattern = 3; s->midi_channel = (uint8_t)(t == 4 ? MD_MIDI_CHANNEL_OFF : 15u - t);
        s->level = 32767u; s->pan = (int16_t)(t & 1u ? -32767 : 32767); s->send[0] = 32767u; s->send[1] = 1u;
        s->flags = MD_TRACK_MUTE | MD_TRACK_SOLO; s->input = MD_INPUT_MIDI | (t == 1 ? MD_INPUT_PANEL : 0);
        s->octave = (int8_t)(t & 1u ? -4 : 4); s->record_mode = MD_RECORD_REPLACE;
        for (uint32_t n = 0; n < MD_PATTERNS_PER_TRACK; n++) CHECK(fill_pattern(p, t, n) == 0);
    }
    if (md_project_validate(p, &ENV) != MD_OK) { CHECK(!"the tracks"); }
    /* every effect slot: a filter and a phaser in each track's inserts (bypassed alternately), the buses */
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        CHECK(put_effect(p, MD_FX_SLOT_INSERT(t, 0), &MD_FX_FILTER, t & 1u ? MD_FX_BYPASS : 0) == 0);
        CHECK(put_effect(p, MD_FX_SLOT_INSERT(t, 1), &MD_FX_PHASER, t & 1u ? 0 : MD_FX_BYPASS) == 0);
    }
    CHECK(put_effect(p, MD_FX_SLOT_ECHO, &MD_FX_ECHO, 0) == 0);
    CHECK(put_effect(p, MD_FX_SLOT_REVERB, &MD_FX_REVERB, 0) == 0);
    CHECK(put_effect(p, MD_FX_SLOT_MASTER, &MD_FX_FILTER, MD_FX_BYPASS) == 0);
    if (md_project_validate(p, &ENV) != MD_OK) { CHECK(!"the effects"); }
    /* 32 sections */
    p->song_count = MD_MAX_SECTIONS;
    for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) {
        md_section_t *s = &p->section[i];
        memset(s, 0, sizeof *s);
        for (uint32_t t = 0; t < MD_PROJECT_TRACKS; t++)
            s->pattern[t] = (uint8_t)((i + t) % 6u < 4u ? (i + t) % 6u : (i + t) % 6u == 4u ? MD_PATTERN_HOLD : MD_PATTERN_REST);
        s->bars = (uint8_t)(i & 1u ? 64u : 1u); s->transpose = (int8_t)(i & 1u ? -48 : 48); s->mute_mask = (uint8_t)(i % 16u);
    }
    if (md_project_validate(p, &ENV) != MD_OK) { CHECK(!"the sections"); }
    /* 48 locks, the instrument's, the inserts', the mixer's and the three global destinations' (owned) */
    static const uint16_t GROUPS[] = {0x0000u, 0x1000u, 0x2000u, 0x3000u, 0x4000u, 0x5000u, 0x6000u};
    uint32_t used = 0;
    for (uint32_t g = 0; g < 3u; g++) p->bank.global_owner[g] = (uint8_t)g;
    for (uint32_t i = 0; i < 1280u && used < MD_MAX_LOCKS; i += 26u) {
        uint32_t t = MD_LOCK_TRACK(i), group = GROUPS[(i / 26u) % 7u];
        if (group >= 0x4000u && t != (group >> 12) - 4u) group = 0;
        const md_param_desc_t *d = NULL;
        for (uint16_t id = 1; id < 64u && !d; id++)
            if (md_project_lock_param(p, &ENV, t, (uint16_t)(group | id), &d) != MD_OK) d = NULL;
            else p->bank.locks[used] = (md_lock_t){(uint16_t)i, (uint16_t)(group | id), (int16_t)(used & 1u ? d->max : d->min)};
        if (d) used++;
    }
    p->bank.lock_count = (uint8_t)used;
    CHECK(used == MD_MAX_LOCKS);
    for (uint32_t g = 0; g < 3u; g++) {   /* an owner without a lock of its destination is no owner */
        uint32_t held = 0;
        for (uint32_t i = 0; i < used; i++) held |= p->bank.locks[i].target >> 12 == 4u + g;
        if (!held) p->bank.global_owner[g] = MD_AUTOMATION_UNOWNED;
    }
    int status = md_project_validate(p, &ENV);
    if (status) { CHECK(!"the locks"); }
    return 0;
}
static int test_fullest(void)
{
    for (uint32_t b = 0; b < 2u; b++) {
        CHECK(fill_max(&P, b) == 0);
        uint32_t fx = 0, sound = 0, owned = 0;
        for (uint32_t s = 0; s < MD_FX_SLOTS; s++) fx += P.fx[s].id != 0;
        for (uint32_t t = 0; t < MD_TRACKS; t++) sound += P.track[t].sound_bytes;
        for (uint32_t g = 0; g < 3u; g++) owned += P.bank.global_owner[g] != MD_AUTOMATION_UNOWNED;
        if (owned != 3u) fprintf(stderr, "fx %u sound %u owned %u locks %u\n", fx, sound, owned, P.bank.lock_count);
        CHECK(fx == MD_FX_SLOTS && sound > 0 && owned == 3u && P.bank.lock_count == MD_MAX_LOCKS);
        CHECK(round_trip(&P) == 0);
        uint32_t fx_bytes = 0;
        for (uint32_t i = 0; i < MD_FX_SLOTS; i++) fx_bytes += P.fx[i].bytes;
        fprintf(stderr, "  fullest (band %u): sounds %u of %u bytes, effects %u of %u, %u locks, %u sections\n", b,
                sound, MD_PROJECT_SOUND_BYTES, fx_bytes, MD_PROJECT_FX_PAYLOAD_BYTES, P.bank.lock_count, P.song_count);
        /* the image is populated in every region (no region left as zeros the encoder never wrote) */
        static const uint32_t AT[][2] = {
            {MD_PROJECT_TRACK_OFFSET, MD_PROJECT_PATTERN_OFFSET}, {MD_PROJECT_PATTERN_OFFSET, MD_PROJECT_STEP_OFFSET},
            {MD_PROJECT_STEP_OFFSET, MD_PROJECT_SECTION_OFFSET}, {MD_PROJECT_SECTION_OFFSET, MD_PROJECT_LOCK_OFFSET},
            {MD_PROJECT_LOCK_OFFSET, MD_PROJECT_SOUND_OFFSET}, {MD_PROJECT_EFFECT_OFFSET, MD_PROJECT_BYTES}};
        for (uint32_t r = 0; r < 6u; r++) {
            uint32_t nonzero = 0, records = r == 2 ? 1280u : r == 3 ? 32u : r == 4 ? 48u : 1u;
            uint32_t size = (AT[r][1] - AT[r][0]) / records;
            for (uint32_t i = 0; i < records; i++) {
                uint32_t any = 0;
                for (uint32_t k = 0; k < size; k++) any |= W[AT[r][0] + i * size + k];
                nonzero += any != 0;
            }
            CHECK(nonzero == records);
        }
    }
    return 0;
}

/* a damaged or foreign image: refused, staging only written, the project in hand untouched */
static void restamp(uint8_t *b)
{
    memset(b + 12, 0, 4);
    uint32_t c = md_project_crc(b, MD_PROJECT_BYTES);
    b[12] = (uint8_t)c; b[13] = (uint8_t)(c >> 8); b[14] = (uint8_t)(c >> 16); b[15] = (uint8_t)(c >> 24);
}
static int refused(uint8_t *b, uint32_t length, int want, int stamp)
{
    if (stamp) restamp(b);
    int got = md_project_decode(b, length, &ENV, &Q);
    if (want ? got != want : got == MD_OK) {
        fprintf(stderr, "decode gave %d, wanted %d\n", got, want);
        return 1;
    }
    CHECK(!memcmp(&CURRENT, &P, sizeof P));
    return 0;
}
static int test_refusals(void)
{
    CHECK(fill_max(&P, 0) == 0 && md_project_encode(&P, &ENV, W) == MD_OK);
    memcpy(&CURRENT, &P, sizeof P);
    /* every byte flipped: the CRC (or the frame before it) refuses it */
    for (uint32_t i = 0; i < MD_PROJECT_BYTES; i++) {
        memcpy(V, W, MD_PROJECT_BYTES);
        V[i] ^= (uint8_t)(1u << (i % 8u));
        CHECK(refused(V, MD_PROJECT_BYTES, i < 12u || i == 52u ? 0 : MD_ERR_FORMAT, 0) == 0);
    }
    /* the frame, with the CRC made right: */
    memcpy(V, W, MD_PROJECT_BYTES); CHECK(refused(V, MD_PROJECT_BYTES - 1u, MD_ERR_FORMAT, 0) == 0);   /* short */
    CHECK(refused(V, 10, MD_ERR_FORMAT, 0) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[4] = 2; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_VERSION, 1) == 0);
    {   /* md_project_peek (decision 018): a whole image's name; a newer one said; anything else nothing */
        char nm[MD_PROJECT_NAME_BYTES];
        CHECK(md_project_peek(W, MD_PROJECT_BYTES, nm) == MD_OK && !strcmp(nm, P.name));
        CHECK(md_project_peek(V, MD_PROJECT_BYTES, nm) == MD_ERR_VERSION && !nm[0]);   /* (V: schema 2, restamped) */
        memcpy(V, W, MD_PROJECT_BYTES); V[3000] ^= 1u;
        CHECK(md_project_peek(V, MD_PROJECT_BYTES, nm) == MD_ERR_FORMAT && !nm[0]);
        CHECK(md_project_peek(W, MD_PROJECT_BYTES - 1u, nm) == MD_ERR_FORMAT);
        memcpy(V, W, MD_PROJECT_BYTES); V[0] = 'X'; restamp(V);
        CHECK(md_project_peek(V, MD_PROJECT_BYTES, nm) == MD_ERR_FORMAT);
    }
    memcpy(V, W, MD_PROJECT_BYTES); V[0] = 'X'; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[6] = 128; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[9]++; CHECK(refused(V, MD_PROJECT_BANK_LIMIT, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[52] = 4; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[63] = 1; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);   /* reserved */
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_BYTES - 1u] = 1; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_TRACK_OFFSET + 31u] = 1; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    /* references and lengths */
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_TRACK_OFFSET + 32u + 4u]++;   /* track 1's sound offset */
    CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_TRACK_OFFSET + 3u] = 0x7e;     /* an instrument nobody has */
    CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_NOT_FOUND, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_TRACK_OFFSET + 8u]++;          /* a sound version it has not */
    CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_VERSION, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_TRACK_OFFSET + 6u] += 200u;    /* its sound past the pool */
    CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[48] = MD_MAX_LOCKS + 1u; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[42] = MD_MAX_SECTIONS + 1u; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[42] = 31; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);   /* a 32nd past the count */
    memcpy(V, W, MD_PROJECT_BYTES); V[48] = 47; CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);   /* a lock past the count */
    uint8_t *lock = V + MD_PROJECT_LOCK_OFFSET;
    memcpy(V, W, MD_PROJECT_BYTES); memcpy(lock + 6, lock, 2); CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);   /* two on a step */
    memcpy(V, W, MD_PROJECT_BYTES); lock[3] = 0x70; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);   /* a reserved destination */
    memcpy(V, W, MD_PROJECT_BYTES); V[49] = 4; CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);   /* the echo's owner */
    /* values: a step's gate, a pattern's length, a section's bars, a level, an effect's payload */
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_STEP_OFFSET + 3u] = 0xff; CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_PATTERN_OFFSET] = 65; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_PATTERN_OFFSET + 6u] = 1; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_SECTION_OFFSET + 4u] = 0; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_RANGE, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_TRACK_OFFSET + 13u] = 0x80; CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_EFFECT_OFFSET + 8u]++; CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[MD_PROJECT_EFFECT_OFFSET + 0u] = 0x7e; CHECK(refused(V, MD_PROJECT_BYTES, 0, 1) == 0);
    /* a name that is not UTF-8, or not ended */
    memcpy(V, W, MD_PROJECT_BYTES); V[16] = 0xc0; V[17] = 0x80; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    memcpy(V, W, MD_PROJECT_BYTES); V[16 + 23] = 'X'; CHECK(refused(V, MD_PROJECT_BYTES, MD_ERR_FORMAT, 1) == 0);
    /* and the encoder: a project the model does not admit is not written */
    memcpy(&Q, &P, sizeof P); Q.bank.pattern[0][0].step[0].gate = 201;
    memset(V, 0x5a, MD_PROJECT_BYTES);
    CHECK(md_project_encode(&Q, &ENV, V) == MD_ERR_RANGE && V[0] == 0x5a && V[MD_PROJECT_BYTES - 1u] == 0x5a);
    return 0;
}

/* a long walk of the editor's own edits: whatever it accepts is saveable and comes back the same */
static md_editor_t E;
static md_seq_bank_t SINK_BANK;
static md_seq_bank_t *k_bank(void *c) { (void)c; return &SINK_BANK; }
static int k_publish(void *c, uint32_t at_bar) { (void)c; (void)at_bar; return MD_OK; }
static int k_submit(void *c, const md_command_t *m) { (void)c; (void)m; return MD_OK; }
static int k_param(void *c, uint8_t t, uint16_t target, int32_t v) { (void)c; (void)t; (void)target; (void)v; return MD_OK; }
static int k_sound(void *c, uint8_t t, uint16_t ver, const uint8_t *src, uint32_t n)
{ (void)c; (void)t; (void)ver; (void)src; (void)n; return MD_OK; }
static uint32_t rnd(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static int test_editor_walk(void)
{
    CHECK(band(&P, 0) == MD_OK);
    md_edit_sink_t sink = {NULL, k_bank, k_publish, k_submit, k_param, k_sound, NULL, NULL, NULL, NULL, NULL};
    CHECK(md_edit_init(&E, &P, &ENV, sink) == MD_OK);
    uint32_t seed = 12345u, accepted = 0, saved = 0, locked = 0, most = 0;
    for (uint32_t i = 0; i < 6000u; i++) {
        uint32_t t = rnd(&seed) % MD_TRACKS, n = rnd(&seed) % 4u, k = rnd(&seed) % 64u, op = rnd(&seed) % 16u;
        int32_t v = (int32_t)(rnd(&seed) % 400u) - 100;
        md_step_t s = {.payload = (uint16_t)(rnd(&seed) & 0x7fffu), .velocity = (uint8_t)(1u + rnd(&seed) % 127u),
                       .gate = (uint8_t)(1u + rnd(&seed) % 200u), .flags = (uint8_t)(rnd(&seed) & 7u),
                       .probability = (uint8_t)(rnd(&seed) % 101u)};
        if (rnd(&seed) & 1u) s.payload &= 0x7fu, s.flags &= MD_STEP_ACCENT;
        int status;
        if (op == 14 && rnd(&seed) % 4u) op = 5;   /* (deletes rarer: the song grows) */
        switch (op) {
        case 0: case 1: status = md_edit_step(&E, t, n, k, &s); break;
        case 2: status = md_edit_pattern(&E, t, n, rnd(&seed) % 6u, v); break;
        case 3: status = md_edit_mode(&E, t, n, rnd(&seed) % 3u); break;
        case 4: status = md_edit_double(&E, t, n); break;
        case 5: case 15: {   /* a parameter that can be locked there, at a value in its range */
            const md_param_desc_t *d = NULL;
            uint16_t target = 0;
            for (uint32_t tries = 0; tries < 32u && !d; tries++) {
                target = (uint16_t)((rnd(&seed) % 7u) << 12 | (1u + rnd(&seed) % 24u));
                if (md_project_lock_param(md_edit_project(&E), &ENV, t, target, &d) != MD_OK) d = NULL;
            }
            status = d ? md_edit_lock(&E, t, n, k, target, (int16_t)(d->min + (int32_t)(rnd(&seed) % (uint32_t)(d->max - d->min + 1))))
                       : MD_ERR_NOT_FOUND;
            if (!status) locked++;
            break;
        }
        case 6: status = md_edit_param(&E, t, (uint16_t)(1u + rnd(&seed) % 24u), v); break;
        case 7: status = md_edit_section_insert(&E, rnd(&seed) % 33u); break;
        case 8: status = md_edit_section(&E, rnd(&seed) % 32u, rnd(&seed) % 7u, (int32_t)(rnd(&seed) % 70u) - 3); break;
        case 9: status = md_edit_mix(&E, t, rnd(&seed) % 4u, (int32_t)(rnd(&seed) % 70000u) - 35000); break;
        case 10: {
            const md_effect_desc_t *d = EFFECTS[rnd(&seed) % 4u];
            uint32_t slot = rnd(&seed) % MD_FX_SLOTS;
            md_effect_t fx;
            uint8_t buf[64];
            if (md_effect_init(&fx, d, STATE, sizeof STATE, MD_SAMPLE_RATE) != MD_OK) { status = 1; break; }
            int bytes = md_effect_encode(&fx, buf, sizeof buf);
            status = bytes < 0 ? bytes : md_edit_effect(&E, slot, d->processor.id, d->processor.settings_version, buf, (uint32_t)bytes);
            break;
        }
        case 11: status = md_edit_undo(&E); break;
        case 12: status = md_edit_tempo(&E, (uint16_t)(rnd(&seed) % 70000u)); break;
        case 13: status = md_edit_unlock(&E, t, n, k); break;
        case 14: status = md_edit_section_delete(&E, rnd(&seed) % 32u); break;
        default: status = md_edit_copy(&E, t, rnd(&seed) % 4u) ? MD_ERR_STATE : md_edit_paste(&E, t, n, 0); break;
        }
        if (status != MD_OK) continue;
        accepted++;
        (void)md_edit_pump(&E);
        const md_project_t *now = md_edit_project(&E);
        CHECK(md_project_encode(now, &ENV, W) == MD_OK);
        memset(&R, 0, sizeof R);
        CHECK(md_project_decode(W, MD_PROJECT_BYTES, &ENV, &R) == MD_OK && same(&R, now));
        saved++;
        if (now->bank.lock_count > most) most = now->bank.lock_count;
    }
    const md_project_t *now = md_edit_project(&E);
    fprintf(stderr, "  editor walk: %u edits accepted (%u locks set; at most %u at once), all saved and read back; "
            "%u locks, %u sections at the end\n", accepted, locked, most, now->bank.lock_count, now->song_count);
    CHECK(accepted > 1000u && saved == accepted && most >= 24u);
    return 0;
}

int main(void)
{
    RUN(test_layout);
    RUN(test_round_trips);
    RUN(test_fullest);
    RUN(test_refusals);
    RUN(test_editor_walk);
    return 0;
}
