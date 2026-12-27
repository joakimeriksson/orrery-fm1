/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/edit.c core/project_codec.c core/project.c core/commands.c core/session.c core/song.c core/mixer.c core/effect.c core/router.c core/instrument.c core/transport.c module/seq.c tests/native/fake_processors.c
/* M4-01: the editable project model and its undo (core/project.h, core/edit.h). */
#include <string.h>
#include "core/edit.h"
#include "core/project_codec.h"
#include "tests/native/fake_processors.h"
#include "tests/native/test.h"

#define ID_LEAD 0x7fff0101u
#define ID_PAD 0x7fff0102u
#define ID_STRICT 0x7fff0105u   /* another engine: its own settings version, two bytes exactly */
#define ID_DRUM 0x7fff0103u
#define ID_FX 0x7fff0104u
#define P_GAIN 1u
#define P_WIDE 2u    /* automatable, but wider than int16 */
#define P_FIXED 3u   /* not automatable */
#define P_CUT 4u     /* the lead's only */

static const md_param_desc_t lead_params[] = {
    {P_GAIN, MD_PARAM_AUTOMATABLE, "GAIN", 0, 127, 64, MD_UNIT_INTEGER, NULL, 0},
    {P_WIDE, MD_PARAM_AUTOMATABLE, "WIDE", 0, 70000, 0, MD_UNIT_INTEGER, NULL, 0},
    {P_FIXED, 0, "FIXED", 0, 10, 0, MD_UNIT_INTEGER, NULL, 0},
    {P_CUT, MD_PARAM_AUTOMATABLE, "CUT", 0, 100, 50, MD_UNIT_PERCENT, NULL, 0},
};
static const md_drum_voice_desc_t kit[] = {{0, "BD", 36}, {1, "SD", 38}, {2, "HH", 42}, {3, "CB", 56}};
static int any_validate(const uint8_t *src, uint32_t bytes) { return !src && bytes ? MD_ERR_ARGUMENT : MD_OK; }
static int strict_validate(const uint8_t *src, uint32_t bytes) { return src && bytes == 2u && src[1] == 0x5a ? MD_OK : MD_ERR_FORMAT; }
static uint32_t applied;   /* sounds loaded whole */
static int inst_apply(void *state, const uint8_t *src, uint32_t bytes)
{
    applied++;
    if (bytes) ((fake_instrument_state_t *)state)->gain = src[0];
    return MD_OK;
}
/* the lead's and the effect's payloads: GAIN in byte 0, the lead's CUT in byte 1; WIDE and FIXED are live */
static int lead_sget(const uint8_t *src, uint32_t bytes, md_param_id_t id, int32_t *v)
{
    if (id != P_GAIN && id != P_CUT) return MD_ERR_NOT_FOUND;
    if (bytes < 2u) return MD_ERR_FORMAT;
    *v = src[id == P_GAIN ? 0 : 1];
    return MD_OK;
}
static int lead_sset(uint8_t *dst, uint32_t bytes, md_param_id_t id, int32_t v)
{
    if (id != P_GAIN && id != P_CUT) return MD_ERR_NOT_FOUND;
    if (bytes < 2u) return MD_ERR_FORMAT;
    dst[id == P_GAIN ? 0 : 1] = (uint8_t)v;
    return MD_OK;
}
static int fx_sget(const uint8_t *src, uint32_t bytes, md_param_id_t id, int32_t *v)
{
    if (id != P_GAIN) return MD_ERR_NOT_FOUND;
    if (!bytes) return MD_ERR_FORMAT;
    *v = src[0];
    return MD_OK;
}
static int fx_sset(uint8_t *dst, uint32_t bytes, md_param_id_t id, int32_t v)
{
    if (id != P_GAIN) return MD_ERR_NOT_FOUND;
    if (!bytes) return MD_ERR_FORMAT;
    dst[0] = (uint8_t)v;
    return MD_OK;
}
static int fx_apply(void *state, const uint8_t *src, uint32_t bytes)
{
    if (bytes) ((fake_effect_state_t *)state)->gain = src[0];
    return MD_OK;
}
static int lead_get(const void *state, md_param_id_t id, int32_t *value)
{
    if (id == P_GAIN) { *value = ((const fake_instrument_state_t *)state)->gain; return MD_OK; }
    if (id >= P_WIDE && id <= P_CUT) { *value = 0; return MD_OK; }
    return MD_ERR_NOT_FOUND;
}
static md_instrument_desc_t LEAD, PAD, DRUM, STRICT;
static md_effect_desc_t FX;
static const md_instrument_desc_t *items[4];
static const md_effect_desc_t *fx_items[1];
static md_instrument_registry_t reg = {items, 4};
static md_effect_registry_t fx_reg = {fx_items, 1};
static md_project_env_t env = {&reg, &fx_reg};
static const uint32_t ids[MD_TRACKS] = {ID_DRUM, ID_LEAD, ID_PAD, ID_LEAD, ID_PAD};

static md_project_t P, Q;
static md_editor_t E;
static md_session_t S;
static md_instrument_t inst[MD_TRACKS];
static fake_instrument_state_t fake[MD_TRACKS];
static md_effect_t echo;
static fake_effect_state_t echo_state;
static md_instrument_t alt, strict;
static fake_instrument_state_t alt_state, strict_state;
static int32_t out[2u * MD_MAX_RENDER_FRAMES];

static void descriptors(void)
{
    LEAD = FAKE_INSTRUMENT_MONO;
    LEAD.processor.id = ID_LEAD;
    LEAD.processor.params = lead_params;
    LEAD.processor.param_count = 4;
    LEAD.processor.max_settings_bytes = 200;
    LEAD.capabilities |= MD_CAP_SLIDE;
    LEAD.validate = any_validate;
    LEAD.apply = inst_apply;
    LEAD.get_param = lead_get;
    LEAD.settings_get = lead_sget;
    LEAD.settings_set = lead_sset;
    PAD = FAKE_INSTRUMENT;
    PAD.processor.id = ID_PAD;
    PAD.processor.max_settings_bytes = 200;
    PAD.validate = any_validate;
    PAD.apply = inst_apply;
    DRUM = PAD;
    DRUM.processor.id = ID_DRUM;
    DRUM.capabilities = MD_CAP_PERCUSSION | MD_CAP_VELOCITY;
    DRUM.drum_voice_count = 4;
    DRUM.drum_voices = kit;
    FX = FAKE_EFFECT;
    FX.processor.id = ID_FX;
    FX.processor.max_settings_bytes = 60;
    FX.validate = any_validate;
    FX.apply = fx_apply;
    FX.settings_get = fx_sget;
    FX.settings_set = fx_sset;
    STRICT = PAD;
    STRICT.processor.id = ID_STRICT;
    STRICT.processor.settings_version = 9;
    STRICT.validate = strict_validate;
    items[0] = &LEAD; items[1] = &PAD; items[2] = &DRUM; items[3] = &STRICT;
    fx_items[0] = &FX;
}
/* a sink that records and accepts, or refuses the first `refuse` calls of each kind */
static struct {
    uint32_t banks, at_bar, commands, params, sounds, binds, refuse, fail;
    char log[256];
    uint32_t n;
    md_seq_bank_t staged;
} rec;
static void note_call(char c) { if (rec.n + 1u < sizeof rec.log) { rec.log[rec.n++] = c; rec.log[rec.n] = 0; } }
static md_seq_bank_t *r_bank(void *c) { (void)c; return &rec.staged; }
static int r_publish(void *c, uint32_t at_bar)
{
    (void)c;
    if (rec.refuse) { rec.refuse--; return MD_ERR_STATE; }
    rec.banks++; rec.at_bar += at_bar; note_call('B'); return MD_OK;
}
static int r_submit(void *c, const md_command_t *m)
{
    (void)c; (void)m;
    if (rec.refuse) { rec.refuse--; return MD_ERR_CAPACITY; }
    if (rec.fail) { rec.fail--; return MD_ERR_RANGE; }
    rec.commands++; note_call('C'); return MD_OK;
}
static int r_param(void *c, uint8_t t, uint16_t target, int32_t v) { (void)c; (void)t; (void)target; (void)v; rec.params++; note_call('P'); return MD_OK; }
static int r_bind(void *c, uint8_t t, uint32_t id) { (void)c; (void)t; (void)id; rec.binds++; note_call('I'); return MD_OK; }
static int r_sound(void *c, uint8_t t, uint16_t version, const uint8_t *src, uint32_t bytes)
{
    (void)c; (void)t; (void)version; (void)src; (void)bytes; rec.sounds++; note_call('S'); return MD_OK;
}
static const md_edit_sink_t recorder = {NULL, r_bank, r_publish, r_submit, r_param, r_sound, NULL, NULL, NULL, NULL, NULL};
static const md_edit_sink_t binder = {NULL, r_bank, r_publish, r_submit, r_param, r_sound, r_bind, NULL, NULL, NULL, NULL};
static int fresh(void)
{
    memset(&rec, 0, sizeof rec);
    if (md_project_init(&P, &env, ids, 3) != MD_OK) return 1;
    if (md_edit_init(&E, &P, &env, recorder) != MD_OK) return 1;
    md_edit_pump(&E);
    return 0;
}
static md_step_t note(uint16_t pitch) { return (md_step_t){.payload = pitch, .velocity = 100, .gate = 50, .probability = 100}; }
static const md_seq_pattern_t *pat(uint32_t t, uint32_t p) { return &md_edit_project(&E)->bank.pattern[t][p]; }
static int lock_count(uint32_t t, uint32_t p)
{
    const md_seq_bank_t *b = &md_edit_project(&E)->bank;
    int n = 0;
    for (uint32_t i = 0; i < b->lock_count; i++) n += MD_LOCK_TRACK(b->locks[i].step) == t && MD_LOCK_PATTERN(b->locks[i].step) == p;
    return n;
}
static const md_lock_t *lock_on(uint32_t t, uint32_t p, uint32_t k)
{
    const md_seq_bank_t *b = &md_edit_project(&E)->bank;
    for (uint32_t i = 0; i < b->lock_count; i++) if (b->locks[i].step == MD_LOCK_STEP(t, p, k)) return &b->locks[i];
    return NULL;
}

static int test_empty_project(void)
{
    CHECK(fresh() == 0);
    const md_project_t *p = md_edit_project(&E);
    CHECK(md_project_validate(p, &env) == MD_OK);
    CHECK(p->bank.pattern[0][0].meta.mode == MD_PATTERN_DRUM && p->bank.pattern[1][0].meta.mode == MD_PATTERN_MONO);
    CHECK(p->track[3].input == MD_INPUT_PANEL && p->track[1].input == 0 && p->bpm_q8 == 120u * 256u);
    CHECK(!md_edit_can_undo(&E) && md_edit_undo(&E) == MD_ERR_STATE);
    /* the first pump hands everything over once */
    CHECK(rec.banks == 1 && rec.sounds == MD_TRACKS && rec.params == MD_TRACKS * 4u);
    CHECK(rec.commands == 1u + 3u * MD_TRACKS);          /* tempo, and each track's mute, solo and pattern */
    uint32_t before = rec.commands;
    CHECK(md_edit_pump(&E) == 0 && rec.commands == before && rec.banks == 1);
    uint32_t bad[MD_TRACKS] = {ID_DRUM, 0x1234u, ID_PAD, ID_LEAD, ID_PAD};
    CHECK(md_project_init(&Q, &env, bad, 0) == MD_ERR_NOT_FOUND);
    return 0;
}
static int test_validation(void)
{
    CHECK(fresh() == 0);
    Q = *md_edit_project(&E);
    Q.track[1].input = MD_INPUT_PANEL;                        /* two panel tracks */
    CHECK(md_project_validate(&Q, &env) == MD_ERR_RANGE);
    Q = *md_edit_project(&E);
    Q.section[3].bars = 4;                                     /* past song_count: must be zero */
    CHECK(md_project_validate(&Q, &env) == MD_ERR_FORMAT);
    Q.song_count = 4;
    for (uint32_t i = 0; i < 3; i++) Q.section[i].bars = 1;
    CHECK(md_project_validate(&Q, &env) == MD_OK);
    Q.section[2].pattern[1] = 7;
    CHECK(md_project_validate(&Q, &env) == MD_ERR_RANGE);
    Q = *md_edit_project(&E);
    Q.sound[100] = 1;                                          /* a byte past the pool's payloads */
    CHECK(md_project_validate(&Q, &env) == MD_ERR_FORMAT);
    Q = *md_edit_project(&E);
    Q.bank.pattern[0][0].step[0] = (md_step_t){.payload = 1u << 6, .velocity = 90, .gate = 1, .probability = 100};
    CHECK(md_project_validate(&Q, &env) == MD_ERR_UNSUPPORTED);   /* a hit the kit does not have */
    Q.bank.pattern[0][0].step[0].payload = 1u << 3;
    CHECK(md_project_validate(&Q, &env) == MD_OK);
    CHECK(md_edit_name(&E, "OXYG\xc3\x88NE") == MD_OK);           /* UTF-8 */
    CHECK(md_edit_name(&E, "BAD\xc3") == MD_ERR_FORMAT);
    CHECK(md_edit_name(&E, "\xe0\x80\xaf") == MD_ERR_FORMAT);     /* overlong */
    CHECK(md_edit_name(&E, "123456789012345678901234") == MD_ERR_RANGE);
    CHECK(!strcmp(md_edit_project(&E)->name, "OXYG\xc3\x88NE"));
    return 0;
}
static int test_refusal_changes_nothing(void)
{
    CHECK(fresh() == 0);
    md_step_t s = note(60);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    md_edit_seal(&E);
    Q = *md_edit_project(&E);
    md_project_t U = E.buf[E.undo];
    uint32_t gen = E.bank_gen;
    md_step_t bad = note(200);
    CHECK(md_edit_step(&E, 1, 0, 1, &bad) == MD_ERR_RANGE);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_SWING, 80) == MD_ERR_RANGE);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_WIDE, 5) == MD_ERR_UNSUPPORTED);
    CHECK(md_edit_double(&E, 1, 0) == MD_OK && md_edit_undo(&E) == MD_OK);   /* (a good one, undone) */
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_undo(&E) == MD_OK);           /* back to the double, then not */
    CHECK(!memcmp(md_edit_project(&E), &Q, sizeof Q));
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 40) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK);
    Q = *md_edit_project(&E);
    U = E.buf[E.undo];
    gen = E.bank_gen;
    CHECK(md_edit_step(&E, 1, 0, 1, &bad) == MD_ERR_RANGE);
    CHECK(!memcmp(md_edit_project(&E), &Q, sizeof Q) && !memcmp(&E.buf[E.undo], &U, sizeof U));
    CHECK(E.bank_gen == gen);                                   /* nothing to publish either */
    return 0;
}
static int test_undo_and_gestures(void)
{
    CHECK(fresh() == 0);
    md_step_t s;
    for (uint16_t k = 60; k <= 62; k++) { s = note(k); CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK); }
    CHECK(pat(1, 0)->step[0].payload == 62);
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 0)->step[0].gate == 0);    /* the whole gesture */
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 0)->step[0].payload == 62); /* and forward again */
    md_edit_seal(&E);
    s = note(63);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 0)->step[0].payload == 62); /* sealed: one click back */
    /* another step breaks a gesture by itself */
    CHECK(md_edit_undo(&E) == MD_OK);
    s = note(64);
    CHECK(md_edit_step(&E, 1, 0, 1, &s) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 0)->step[1].gate == 0 && pat(1, 0)->step[0].payload == 63);
    /* performance state is not undone */
    CHECK(md_edit_undo(&E) == MD_OK);
    CHECK(md_edit_mute(&E, 2, 1) == MD_OK && md_edit_launch(&E, 3, 2, 0) == MD_OK);
    s = note(65);
    CHECK(md_edit_step(&E, 1, 0, 2, &s) == MD_OK);
    CHECK(md_edit_solo(&E, 4, 1) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK);
    const md_project_t *p = md_edit_project(&E);
    CHECK(p->bank.pattern[1][0].step[2].gate == 0);
    CHECK((p->track[2].flags & MD_TRACK_MUTE) && p->track[3].pattern == 2 && (p->track[4].flags & MD_TRACK_SOLO));
    CHECK(md_edit_undo(&E) == MD_OK);
    p = md_edit_project(&E);
    CHECK(p->bank.pattern[1][0].step[2].payload == 65 && (p->track[2].flags & MD_TRACK_MUTE) && p->track[3].pattern == 2);
    /* fader moves are one gesture */
    md_edit_seal(&E);
    for (int32_t v = 1000; v <= 5000; v += 1000) CHECK(md_edit_mix(&E, 2, MD_MIX_LEVEL, v) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->track[2].level == 32767u);
    return 0;
}
static int test_half_double(void)
{
    CHECK(fresh() == 0);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 4) == MD_OK);
    md_step_t s;
    for (uint32_t k = 0; k < 4; k++) { s = note((uint16_t)(60 + k)); CHECK(md_edit_step(&E, 1, 0, k, &s) == MD_OK); }
    s = note(99);
    CHECK(md_edit_step(&E, 1, 0, 6, &s) == MD_OK);              /* past the end: overwritten by a double */
    CHECK(md_edit_lock(&E, 1, 0, 1, P_CUT, 80) == MD_OK);
    CHECK(md_edit_lock(&E, 1, 0, 6, P_CUT, 10) == MD_OK);
    CHECK(md_edit_double(&E, 1, 0) == MD_OK);
    CHECK(pat(1, 0)->meta.length == 8 && pat(1, 0)->step[5].payload == 61 && pat(1, 0)->step[6].payload == 62);
    CHECK(lock_on(1, 0, 5) && lock_on(1, 0, 5)->value == 80 && !lock_on(1, 0, 6) && lock_count(1, 0) == 2);
    CHECK(md_edit_half(&E, 1, 0) == MD_OK && pat(1, 0)->meta.length == 4);
    CHECK(pat(1, 0)->step[5].payload == 61 && lock_on(1, 0, 5));    /* kept past the end */
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 0)->meta.length == 8);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 40) == MD_OK);
    CHECK(md_edit_double(&E, 1, 0) == MD_ERR_CAPACITY && pat(1, 0)->meta.length == 40);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 1) == MD_OK);
    CHECK(md_edit_half(&E, 1, 0) == MD_ERR_RANGE);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 32) == MD_OK && md_edit_double(&E, 1, 0) == MD_OK);
    CHECK(pat(1, 0)->meta.length == 64);
    /* structural edits go at the bar line, notes at once */
    uint32_t bars = rec.at_bar, banks = rec.banks;
    md_edit_pump(&E);
    CHECK(rec.banks == banks + 1 && rec.at_bar == bars + 1);
    md_edit_seal(&E);
    s = note(70);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    md_edit_pump(&E);
    CHECK(rec.banks == banks + 2 && rec.at_bar == bars + 1);
    return 0;
}
static int test_clear_mode(void)
{
    CHECK(fresh() == 0);
    md_step_t s = note(60);
    CHECK(md_edit_step(&E, 1, 1, 3, &s) == MD_OK && md_edit_lock(&E, 1, 1, 3, P_CUT, 5) == MD_OK);
    CHECK(md_edit_pattern(&E, 1, 1, MD_PAT_LENGTH, 12) == MD_OK);
    CHECK(md_edit_clear(&E, 1, 1) == MD_OK);
    CHECK(pat(1, 1)->step[3].gate == 0 && lock_count(1, 1) == 0 && pat(1, 1)->meta.length == 12);
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 1)->step[3].payload == 60 && lock_count(1, 1) == 1);
    CHECK(md_edit_mode(&E, 1, 1, MD_PATTERN_CHORD) == MD_ERR_UNSUPPORTED);   /* a mono instrument */
    CHECK(md_edit_mode(&E, 2, 1, MD_PATTERN_CHORD) == MD_OK && pat(2, 1)->meta.mode == MD_PATTERN_CHORD);
    CHECK(md_edit_pattern(&E, 2, 1, MD_PAT_COMMON_TONES, 1) == MD_OK);
    CHECK(md_edit_mode(&E, 2, 1, MD_PATTERN_DRUM) == MD_ERR_UNSUPPORTED);
    return 0;
}
static int test_copy_paste(void)
{
    CHECK(fresh() == 0);
    CHECK(md_edit_paste(&E, 1, 1, 0) == MD_ERR_STATE);         /* nothing copied */
    md_step_t s = note(48);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    CHECK(md_edit_lock(&E, 1, 0, 2, P_CUT, 30) == MD_OK && md_edit_lock(&E, 1, 0, 4, P_GAIN, 90) == MD_OK);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_SWING, 62) == MD_OK);
    CHECK(md_edit_copy(&E, 1, 0) == MD_OK);
    CHECK(md_edit_lock(&E, 3, 2, 9, P_GAIN, 1) == MD_OK);         /* the destination's own lock goes */
    CHECK(md_edit_paste(&E, 3, 2, 0) == MD_OK);
    CHECK(pat(3, 2)->step[0].payload == 48 && pat(3, 2)->meta.swing == 62);
    CHECK(lock_count(3, 2) == 2 && lock_on(3, 2, 2)->value == 30 && !lock_on(3, 2, 9) && lock_count(1, 0) == 2);
    /* the pad has no CUT: refused whole, or pasted without that lock */
    Q = *md_edit_project(&E);
    CHECK(md_edit_paste(&E, 2, 0, 0) == MD_ERR_NOT_FOUND);
    CHECK(!memcmp(md_edit_project(&E), &Q, sizeof Q));
    CHECK(md_edit_paste(&E, 2, 0, MD_PASTE_DROP_LOCKS) == MD_OK && E.dropped == 1);
    CHECK(lock_count(2, 0) == 1 && lock_on(2, 0, 4)->target == P_GAIN);
    CHECK(md_edit_undo(&E) == MD_OK && lock_count(2, 0) == 0);
    /* a drum pattern on a mono instrument */
    CHECK(md_edit_copy(&E, 0, 0) == MD_OK);
    CHECK(md_edit_paste(&E, 1, 3, MD_PASTE_DROP_LOCKS) == MD_ERR_UNSUPPORTED);
    CHECK(md_edit_paste(&E, 0, 2, 0) == MD_OK);
    return 0;
}
static int test_locks(void)
{
    CHECK(fresh() == 0);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_WIDE, 1) == MD_ERR_UNSUPPORTED);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_FIXED, 1) == MD_ERR_UNSUPPORTED);
    CHECK(md_edit_lock(&E, 1, 0, 0, 9, 1) == MD_ERR_NOT_FOUND);
    CHECK(md_edit_lock(&E, 1, 0, 0, 0, 1) == MD_ERR_NOT_FOUND);
    CHECK(md_edit_lock(&E, 1, 0, 0, 0x7001u, 1) == MD_ERR_NOT_FOUND);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_GAIN, 128) == MD_ERR_RANGE);
    CHECK(md_edit_lock(&E, 1, 0, 0, MD_TARGET_INSERT_1 | P_GAIN, 1) == MD_ERR_NOT_FOUND);   /* no insert there */
    CHECK(md_edit_lock(&E, 1, 0, 0, MD_TARGET_MIXER | MD_MIX_PAN, -20000) == MD_OK);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_GAIN, 7) == MD_OK);          /* the step's lock replaced */
    CHECK(lock_count(1, 0) == 1 && lock_on(1, 0, 0)->target == P_GAIN);
    CHECK(md_edit_unlock(&E, 1, 0, 1) == MD_ERR_NOT_FOUND);
    /* capacity: 48 a project, refused whole past it */
    for (uint32_t k = 1; k < MD_MAX_LOCKS; k++) {
        md_edit_seal(&E);
        CHECK(md_edit_lock(&E, (k & 1u) ? 3u : 1u, k / 32u, k % 32u + 16u, P_GAIN, (int16_t)k) == MD_OK);
    }
    CHECK(md_edit_project(&E)->bank.lock_count == MD_MAX_LOCKS);
    CHECK(md_edit_lock(&E, 2, 3, 0, P_GAIN, 1) == MD_ERR_CAPACITY);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_GAIN, 8) == MD_OK);          /* replacing one still fits */
    for (uint32_t i = 1; i < MD_MAX_LOCKS; i++) CHECK(md_edit_project(&E)->bank.locks[i - 1].step < md_edit_project(&E)->bank.locks[i].step);
    /* a double that needs more locks than are left is refused whole: 40 elsewhere, 8 in an 8-step pattern */
    CHECK(fresh() == 0);
    for (uint32_t k = 0; k < 40u; k++) { md_edit_seal(&E); CHECK(md_edit_lock(&E, 3, k / 20u, k % 20u, P_GAIN, 1) == MD_OK); }
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 8) == MD_OK);
    for (uint32_t k = 0; k < 8u; k++) { md_edit_seal(&E); CHECK(md_edit_lock(&E, 1, 0, k, P_GAIN, 2) == MD_OK); }
    Q = *md_edit_project(&E);
    CHECK(md_edit_double(&E, 1, 0) == MD_ERR_CAPACITY && !memcmp(md_edit_project(&E), &Q, sizeof Q));
    CHECK(md_edit_unlock(&E, 3, 0, 0) == MD_OK && md_edit_double(&E, 1, 0) == MD_ERR_CAPACITY);   /* 7 short */
    return 0;
}
static int test_shared_destinations(void)
{
    CHECK(fresh() == 0);
    uint8_t one = 3;
    CHECK(md_edit_lock(&E, 1, 0, 0, MD_TARGET_ECHO | P_GAIN, 50) == MD_ERR_NOT_FOUND);   /* no echo yet */
    CHECK(md_edit_effect(&E, MD_FX_SLOT_ECHO, ID_FX, 1, &one, 1) == MD_OK);
    const md_seq_bank_t *b = &md_edit_project(&E)->bank;
    CHECK(md_edit_lock(&E, 1, 0, 0, MD_TARGET_ECHO | P_GAIN, 50) == MD_OK);
    b = &md_edit_project(&E)->bank;
    CHECK(b->global_owner[0] == 1 && b->global_owner[1] == MD_AUTOMATION_UNOWNED);
    CHECK(md_edit_lock(&E, 1, 0, 1, MD_TARGET_ECHO | P_GAIN, 60) == MD_OK);
    CHECK(md_edit_lock(&E, 2, 0, 0, MD_TARGET_ECHO | P_GAIN, 50) == MD_ERR_STATE);   /* track 1's */
    /* the pasted copy of track 1's pattern on track 2 cannot take the echo */
    CHECK(md_edit_copy(&E, 1, 0) == MD_OK);
    CHECK(md_edit_paste(&E, 2, 1, 0) == MD_ERR_STATE);
    CHECK(md_edit_paste(&E, 1, 2, 0) == MD_OK);                        /* on its own track it can */
    CHECK(md_edit_undo(&E) == MD_OK);
    CHECK(md_edit_unlock(&E, 1, 0, 0) == MD_OK);
    b = &md_edit_project(&E)->bank;
    CHECK(b->global_owner[0] == 1);                                    /* one left */
    CHECK(md_edit_unlock(&E, 1, 0, 1) == MD_OK);
    b = &md_edit_project(&E)->bank;
    CHECK(b->global_owner[0] == MD_AUTOMATION_UNOWNED);
    CHECK(md_edit_lock(&E, 2, 0, 0, MD_TARGET_ECHO | P_GAIN, 50) == MD_OK);
    CHECK(md_edit_project(&E)->bank.global_owner[0] == 2);
    /* a step's echo lock replaced by an instrument lock frees the echo (sealed: else one gesture with the last) */
    md_edit_seal(&E);
    CHECK(md_edit_lock(&E, 2, 0, 0, P_GAIN, 50) == MD_OK);
    CHECK(md_edit_project(&E)->bank.global_owner[0] == MD_AUTOMATION_UNOWNED);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->bank.global_owner[0] == 2);
    /* the echo replaced: its locks go with it, in the same undoable edit */
    CHECK(md_edit_effect(&E, MD_FX_SLOT_ECHO, 0, 0, NULL, 0) == MD_OK);
    b = &md_edit_project(&E)->bank;
    CHECK(b->lock_count == 0 && b->global_owner[0] == MD_AUTOMATION_UNOWNED);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->bank.lock_count == 1);
    CHECK(md_edit_bypass(&E, MD_FX_SLOT_ECHO, 1) == MD_ERR_UNSUPPORTED);
    return 0;
}
static int test_instruments(void)
{
    CHECK(fresh() == 0);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_CUT, 5) == MD_OK);
    CHECK(md_edit_lock(&E, 1, 0, 1, MD_TARGET_MIXER | MD_MIX_LEVEL, 100) == MD_OK);
    uint8_t snd[3] = {1, 2, 3};
    CHECK(md_edit_instrument(&E, 1, ID_PAD, 1, snd, 3, 0) == MD_OK);
    const md_project_t *p = md_edit_project(&E);
    CHECK(p->track[1].instrument == ID_PAD && lock_count(1, 0) == 1 && lock_on(1, 0, 1));   /* the mixer's stays */
    CHECK(p->track[1].sound_bytes == 3 && p->sound[md_project_sound_offset(p, 1)] == 1);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->track[1].instrument == ID_LEAD && lock_count(1, 0) == 2);
    CHECK(md_edit_instrument(&E, 1, 0x4444u, 1, NULL, 0, 0) == MD_ERR_NOT_FOUND);
    md_step_t hit = {.payload = 1, .velocity = 100, .gate = 1, .probability = 100};
    CHECK(md_edit_step(&E, 0, 0, 0, &hit) == MD_OK);
    CHECK(md_edit_instrument(&E, 0, ID_LEAD, 1, NULL, 0, 0) == MD_ERR_UNSUPPORTED);   /* drum patterns */
    CHECK(md_edit_instrument(&E, 0, ID_LEAD, 1, NULL, 0, MD_REPLACE_CLEAR_PATTERNS) == MD_OK);
    CHECK(pat(0, 0)->meta.mode == MD_PATTERN_MONO && pat(0, 0)->step[0].gate == 0);
    CHECK(md_edit_undo(&E) == MD_OK && pat(0, 0)->meta.mode == MD_PATTERN_DRUM && pat(0, 0)->step[0].payload == 1);
    return 0;
}
static int test_pools_and_effects(void)
{
    CHECK(fresh() == 0);
    static uint8_t big[200];
    for (uint32_t i = 0; i < 200; i++) big[i] = (uint8_t)i;
    CHECK(md_edit_sound(&E, 1, 1, big, 200) == MD_OK && md_edit_sound(&E, 3, 1, big, 200) == MD_OK);
    CHECK(md_edit_sound(&E, 2, 1, big, 200) == MD_ERR_CAPACITY);       /* 600 > 512 */
    CHECK(md_edit_sound(&E, 2, 1, big, 112) == MD_OK);
    CHECK(md_edit_sound(&E, 2, 1, big, 113) == MD_ERR_CAPACITY);
    CHECK(md_edit_sound(&E, 4, 2, big, 0) == MD_ERR_VERSION);
    CHECK(md_edit_sound(&E, 1, 1, big + 10, 5) == MD_OK);              /* shrinking moves the others */
    const md_project_t *p = md_edit_project(&E);
    CHECK(p->sound[md_project_sound_offset(p, 3)] == 0 && p->sound[md_project_sound_offset(p, 3) + 199] == 199);
    CHECK(p->sound[md_project_sound_offset(p, 1)] == 10 && md_project_sound_offset(p, MD_TRACKS) == 317);
    CHECK(md_project_validate(p, &env) == MD_OK);
    /* the effect pool, and locks that follow their effect */
    uint8_t a[60], c[60];
    memset(a, 0xa, sizeof a);
    memset(c, 0xc, sizeof c);
    CHECK(md_edit_effect(&E, MD_FX_SLOT_INSERT(1, 0), ID_FX, 1, a, 60) == MD_OK);
    CHECK(md_edit_effect(&E, MD_FX_SLOT_INSERT(1, 1), ID_FX, 1, c, 40) == MD_OK);
    CHECK(md_edit_effect(&E, MD_FX_SLOT_MASTER, ID_FX, 1, c, 60) == MD_ERR_CAPACITY);   /* 160 > 124 */
    CHECK(md_edit_effect(&E, MD_FX_SLOT_MASTER, ID_FX, 1, c, 24) == MD_OK);
    CHECK(md_edit_lock(&E, 1, 0, 3, MD_TARGET_INSERT_1 | P_GAIN, 11) == MD_OK);
    CHECK(md_edit_lock(&E, 1, 0, 4, MD_TARGET_INSERT_2 | P_GAIN, 22) == MD_OK);
    CHECK(md_edit_bypass(&E, MD_FX_SLOT_INSERT(1, 0), 1) == MD_OK);
    CHECK(md_edit_bypass(&E, MD_FX_SLOT_INSERT(2, 0), 1) == MD_ERR_STATE);   /* empty */
    CHECK(md_edit_swap_inserts(&E, 1) == MD_OK);
    p = md_edit_project(&E);
    uint32_t s0 = MD_FX_SLOT_INSERT(1, 0), s1 = MD_FX_SLOT_INSERT(1, 1);
    CHECK(p->fx[s0].bytes == 40 && p->fx[s1].bytes == 60 && (p->fx[s1].flags & MD_FX_BYPASS));
    CHECK(p->fx_payload[md_project_fx_offset(p, s0)] == 0xc && p->fx_payload[md_project_fx_offset(p, s1)] == 0xa);
    CHECK(lock_on(1, 0, 3)->target == (MD_TARGET_INSERT_2 | P_GAIN) && lock_on(1, 0, 4)->target == (MD_TARGET_INSERT_1 | P_GAIN));
    CHECK(md_edit_effect(&E, s1, 0, 0, NULL, 0) == MD_OK);               /* the moved first goes, its lock too */
    CHECK(!lock_on(1, 0, 3) && lock_on(1, 0, 4));
    CHECK(md_edit_undo(&E) == MD_OK && lock_on(1, 0, 3));
    return 0;
}
static int test_params(void)
{
    CHECK(fresh() == 0);
    uint8_t snd[2] = {40, 50}, one = 64;
    int32_t v;
    CHECK(md_edit_param(&E, 1, P_GAIN, 10) == MD_ERR_FORMAT);         /* no sound to hold it yet */
    CHECK(md_edit_sound(&E, 1, 1, snd, 2) == MD_OK);
    md_edit_seal(&E);
    md_edit_pump(&E);
    uint32_t sounds = rec.sounds, params = rec.params;
    for (int32_t g = 41; g <= 45; g++) CHECK(md_edit_param(&E, 1, P_GAIN, g) == MD_OK);   /* one knob, turned */
    CHECK(md_edit_param_get(&E, 1, P_GAIN, &v) == MD_OK && v == 45);
    const md_project_t *p = md_edit_project(&E);
    CHECK(p->sound[md_project_sound_offset(p, 1)] == 45 && p->sound[md_project_sound_offset(p, 1) + 1] == 50);
    CHECK(md_edit_pump(&E) == 0 && rec.sounds == sounds && rec.params == params + 1u);   /* a parameter, no reload */
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_param_get(&E, 1, P_GAIN, &v) == MD_OK && v == 40);
    CHECK(md_edit_pump(&E) == 0 && rec.sounds == sounds && rec.params == params + 2u);   /* the undo too */
    CHECK(md_edit_param(&E, 1, P_CUT, 101) == MD_ERR_RANGE);
    CHECK(md_edit_param(&E, 1, P_WIDE, 5) == MD_ERR_NOT_FOUND);       /* a live control: not in the sound */
    CHECK(md_edit_param(&E, 1, 9, 5) == MD_ERR_NOT_FOUND);
    CHECK(md_edit_param(&E, 2, P_GAIN, 5) == MD_ERR_UNSUPPORTED);     /* the pad offers no settings access */
    CHECK(md_edit_param(&E, 1, 0x7001u, 5) == MD_ERR_RANGE);
    /* the mixer through the same call */
    CHECK(md_edit_param(&E, 2, MD_TARGET_MIXER | MD_MIX_PAN, -100) == MD_OK);
    CHECK(md_edit_param_get(&E, 2, MD_TARGET_MIXER | MD_MIX_PAN, &v) == MD_OK && v == -100);
    /* effects: an insert and the echo */
    CHECK(md_edit_param(&E, 1, MD_TARGET_INSERT_1 | P_GAIN, 9) == MD_ERR_NOT_FOUND);   /* empty */
    CHECK(md_edit_effect(&E, MD_FX_SLOT_INSERT(1, 0), ID_FX, 1, &one, 1) == MD_OK);
    CHECK(md_edit_effect(&E, MD_FX_SLOT_ECHO, ID_FX, 1, &one, 1) == MD_OK);
    md_edit_pump(&E);
    params = rec.params;
    CHECK(md_edit_param(&E, 1, MD_TARGET_INSERT_1 | P_GAIN, 9) == MD_OK);
    CHECK(md_edit_param(&E, 3, MD_TARGET_ECHO | P_GAIN, 99) == MD_OK);
    p = md_edit_project(&E);
    CHECK(p->fx_payload[md_project_fx_offset(p, MD_FX_SLOT_INSERT(1, 0))] == 9);
    CHECK(p->fx_payload[md_project_fx_offset(p, MD_FX_SLOT_ECHO)] == 99);
    CHECK(md_edit_param_get(&E, 0, MD_TARGET_ECHO | P_GAIN, &v) == MD_OK && v == 99);   /* any track's echo */
    CHECK(md_edit_pump(&E) == 0 && rec.params == params + 2u);
    /* a whole sound that differs in more than parameters is sent whole */
    uint8_t three[3] = {1, 2, 3};
    sounds = rec.sounds;
    CHECK(md_edit_sound(&E, 1, 1, three, 3) == MD_OK && md_edit_pump(&E) == 0 && rec.sounds == sounds + 1u);
    return 0;
}
static int test_review_fixes(void)
{
    CHECK(fresh() == 0);
    /* an edit that changes nothing makes no undo point */
    md_step_t s = note(60);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    md_edit_seal(&E);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK && pat(1, 0)->step[0].gate == 0);
    /* an owner holds its destination by a lock */
    Q = *md_edit_project(&E);
    Q.bank.global_owner[0] = 1;
    CHECK(md_project_validate(&Q, &env) == MD_ERR_FORMAT);
    /* the shared echo knob turned from two pages is one gesture */
    uint8_t one = 64;
    int32_t v;
    CHECK(md_edit_effect(&E, MD_FX_SLOT_ECHO, ID_FX, 1, &one, 1) == MD_OK);
    md_edit_seal(&E);
    CHECK(md_edit_param(&E, 1, MD_TARGET_ECHO | P_GAIN, 10) == MD_OK && md_edit_param(&E, 2, MD_TARGET_ECHO | P_GAIN, 20) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_param_get(&E, 0, MD_TARGET_ECHO | P_GAIN, &v) == MD_OK && v == 64);
    /* a refusal that is not busy is counted once and dropped, not retried */
    md_edit_pump(&E);
    rec.fail = 1;
    uint32_t before = rec.commands;
    CHECK(md_edit_mute(&E, 1, 1) == MD_OK && E.refused == 1 && E.last_error == MD_ERR_RANGE);
    CHECK(md_edit_pump(&E) == 0 && rec.commands == before && E.refused == 1);
    /* a new instrument, its sound and its bank go in one pump, in that order; so does its undo */
    CHECK(md_edit_init(&E, md_edit_project(&E), &env, binder) == MD_ERR_ARGUMENT);   /* not from inside itself */
    Q = *md_edit_project(&E);
    CHECK(md_edit_init(&E, &Q, &env, binder) == MD_OK);
    md_edit_pump(&E);
    CHECK(md_edit_lock(&E, 1, 0, 0, P_CUT, 5) == MD_OK && md_edit_pump(&E) == 0);
    md_edit_seal(&E);
    rec.n = 0; rec.log[0] = 0;
    CHECK(md_edit_instrument(&E, 1, ID_PAD, 1, NULL, 0, 0) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(!strcmp(rec.log, "ISB"));
    rec.n = 0; rec.log[0] = 0;
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_pump(&E) == 0 && !strcmp(rec.log, "ISB"));
    /* the instrument waits while the bank cannot follow it */
    CHECK(md_edit_instrument(&E, 1, ID_PAD, 1, NULL, 0, 0) == MD_OK);
    rec.refuse = 1;          /* the bank is busy: nothing goes, then everything */
    rec.n = 0; rec.log[0] = 0;
    CHECK(md_edit_pump(&E) == MD_PENDING_BANK && !strcmp(rec.log, "IS"));
    return 0;
}
static int test_pump_retries(void)
{
    CHECK(fresh() == 0);
    md_step_t s = note(60);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    rec.refuse = 1;
    CHECK(md_edit_pump(&E) == MD_PENDING_BANK);
    CHECK(md_edit_pump(&E) == 0 && !memcmp(&rec.staged, &md_edit_project(&E)->bank, sizeof rec.staged));
    rec.refuse = 3;    /* the mute's pump; then the second pump retries the mute and tries the solo */
    uint32_t before = rec.commands;
    CHECK(md_edit_mute(&E, 1, 1) == MD_OK && md_edit_solo(&E, 2, 1) == MD_OK);
    CHECK(rec.commands == before);
    CHECK(md_edit_pump(&E) == 0 && rec.commands == before + 2u && E.refused == 0);
    CHECK(md_edit_pump(&E) == 0 && rec.commands == before + 2u);
    CHECK(md_edit_launch(&E, 1, 0, 1) == MD_OK && rec.commands == before + 3u);   /* the same pattern again */
    return 0;
}

/* ---- with a session: what audio plays ---- */
static int session_setup(void)
{
    if (md_project_init(&P, &env, ids, 3)) return 1;
    P.fx[MD_FX_SLOT_ECHO] = (md_fx_slot_t){.id = ID_FX, .version = 1, .bytes = 1};   /* what the session plays */
    P.fx_payload[0] = 64;
    md_session_config_t c = {.bank = &P.bank, .bpm_q8 = P.bpm_q8};
    if (md_instrument_init(&alt, &PAD, &alt_state, sizeof alt_state, MD_SAMPLE_RATE)) return 1;
    c.alternate[1] = &alt;
    if (md_instrument_init(&strict, &STRICT, &strict_state, sizeof strict_state, MD_SAMPLE_RATE)) return 1;
    c.alternate[3] = &strict;
    const md_instrument_desc_t *d[MD_TRACKS] = {&DRUM, &LEAD, &PAD, &LEAD, &PAD};
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        if (md_instrument_init(&inst[t], d[t], &fake[t], sizeof fake[t], MD_SAMPLE_RATE)) return 1;
        c.instrument[t] = &inst[t];
    }
    if (md_effect_init(&echo, &FX, &echo_state, sizeof echo_state, MD_SAMPLE_RATE)) return 1;
    c.bus[MD_MIX_BUS_ECHO] = &echo;
    if (md_session_init(&S, &c)) return 1;
    return md_edit_init(&E, &P, &env, md_edit_session_sink(&S)) != MD_OK;
}
static int render(uint32_t blocks)
{
    for (uint32_t i = 0; i < blocks; i++) {
        memset(out, 0, sizeof out);
        if (md_session_render(&S, out, MD_MAX_RENDER_FRAMES)) return 1;
        md_edit_pump(&E);
    }
    return 0;
}
/* render until the editor and the session have nothing waiting */
static int settle(void)
{
    for (uint32_t i = 0; i < 16u; i++) {
        if (!md_edit_pump(&E) && !md_session_pending(&S)) return 0;
        if (render(1)) return 1;
    }
    return 1;
}
static int test_session_publication(void)
{
    CHECK(session_setup() == 0);
    CHECK(md_edit_pump(&E) == MD_PENDING_SOUND);       /* one sound in flight at a time */
    for (uint32_t i = 0; i < MD_TRACKS + 1u && md_edit_pump(&E); i++) CHECK(render(1) == 0);
    CHECK(md_edit_pump(&E) == 0 && render(1) == 0 && md_session_pending(&S) == 0);
    /* an edit never touches what audio plays until audio takes it */
    md_seq_bank_t live = *S.seq.bank;
    md_step_t s = note(72);
    CHECK(md_edit_step(&E, 1, 0, 0, &s) == MD_OK);
    CHECK(!memcmp(S.seq.bank, &live, sizeof live));
    CHECK(md_edit_pump(&E) == 0 && !memcmp(S.seq.bank, &live, sizeof live));
    CHECK(render(1) == 0 && S.seq.bank->pattern[1][0].step[0].payload == 72);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_pump(&E) == 0 && render(1) == 0);
    CHECK(S.seq.bank->pattern[1][0].step[0].gate == 0);
    /* mute, mix, tempo, sound */
    uint8_t g = 5;
    CHECK(md_edit_mute(&E, 2, 1) == MD_OK && md_edit_mix(&E, 3, MD_MIX_LEVEL, 1000) == MD_OK);
    CHECK(md_edit_tempo(&E, 100u * 256u) == MD_OK && md_edit_sound(&E, 1, 1, &g, 1) == MD_OK);
    CHECK(md_edit_pump(&E) == 0 && render(2) == 0);
    md_session_snapshot_t snap;
    CHECK(md_session_snapshot(&S, &snap) == MD_OK);
    CHECK((snap.mute_mask & 4u) && snap.bpm_q8 == 100u * 256u && S.mixer.track[3].level == 1000 && fake[1].gain == 5);
    CHECK(snap.command_errors == 0);
    /* a knob turned: the parameter changes, the sound is not reloaded; undo the same */
    uint8_t two[2] = {20, 30};
    CHECK(md_edit_sound(&E, 1, 1, two, 2) == MD_OK && md_edit_pump(&E) == 0 && render(2) == 0 && fake[1].gain == 20);
    md_edit_seal(&E);
    uint32_t loads = applied;
    CHECK(md_edit_param(&E, 1, P_GAIN, 77) == MD_OK && md_edit_pump(&E) == 0 && render(2) == 0);
    CHECK(fake[1].gain == 77 && applied == loads);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_pump(&E) == 0 && render(2) == 0 && fake[1].gain == 20 && applied == loads);
    /* the echo the session plays, by its parameter */
    uint8_t one = 64;
    CHECK(md_edit_effect(&E, MD_FX_SLOT_ECHO, ID_FX, 1, &one, 1) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(md_edit_param(&E, 0, MD_TARGET_ECHO | P_GAIN, 99) == MD_OK && md_edit_pump(&E) == 0 && render(2) == 0);
    CHECK(echo_state.gain == 99 && E.refused == 0);
    CHECK(md_session_snapshot(&S, &snap) == MD_OK && snap.command_errors == 0);
    return 0;
}
/* the song's sections: put in, set, taken out, undone, and sent with the bank to the session */
static int test_song_sections(void)
{
    CHECK(fresh() == 0);
    CHECK(md_edit_section(&E, 0, MD_SEC_BARS, 8) == MD_ERR_RANGE);        /* none yet */
    CHECK(md_edit_section_insert(&E, 1) == MD_ERR_RANGE);
    uint32_t banks = rec.banks;
    CHECK(md_edit_section_insert(&E, 0) == MD_OK && md_edit_project(&E)->song_count == 1 && md_edit_project(&E)->section[0].bars == 4);
    CHECK(md_edit_project(&E)->section[0].pattern[0] == 0 && md_edit_project(&E)->section[0].pattern[3] == 0);
    CHECK(md_edit_pump(&E) == 0 && rec.banks == banks + 1u && rec.at_bar == 0);  /* the song goes with the bank */
    CHECK(md_edit_section(&E, 0, MD_SEC_PATTERN + 2, MD_PATTERN_REST) == MD_OK);
    CHECK(md_edit_section(&E, 0, MD_SEC_PATTERN + 1, 4) == MD_ERR_RANGE);
    CHECK(md_edit_section(&E, 0, MD_SEC_BARS, 65) == MD_ERR_RANGE && md_edit_section(&E, 0, MD_SEC_BARS, 2) == MD_OK);
    CHECK(md_edit_section(&E, 0, MD_SEC_TRANSPOSE, -3) == MD_OK && md_edit_section(&E, 0, MD_SEC_MUTE, 16) == MD_ERR_RANGE);
    CHECK(md_edit_section(&E, 0, MD_SEC_MUTE, 9) == MD_OK);
    md_edit_seal(&E);
    CHECK(md_edit_section_insert(&E, 1) == MD_OK && md_edit_project(&E)->song_count == 2);   /* a copy of the one before */
    CHECK(md_edit_project(&E)->section[1].bars == 2 && md_edit_project(&E)->section[1].transpose == -3 && md_edit_project(&E)->section[1].pattern[2] == MD_PATTERN_REST);
    md_edit_seal(&E);
    CHECK(md_edit_section(&E, 1, MD_SEC_PATTERN + 0, MD_PATTERN_HOLD) == MD_OK);
    md_edit_seal(&E);
    CHECK(md_edit_section_insert(&E, 0) == MD_OK);   /* at the front: a copy of nothing, the first */
    CHECK(md_edit_project(&E)->song_count == 3 && md_edit_project(&E)->section[0].bars == 4 && md_edit_project(&E)->section[1].bars == 2 && md_edit_project(&E)->section[2].pattern[0] == MD_PATTERN_HOLD);
    md_edit_seal(&E);
    CHECK(md_edit_section_delete(&E, 0) == MD_OK);
    CHECK(md_edit_project(&E)->song_count == 2 && md_edit_project(&E)->section[0].bars == 2 && md_edit_project(&E)->section[2].bars == 0);   /* past the count: zero */
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->song_count == 3);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->song_count == 2);       /* redo */
    md_edit_seal(&E);
    CHECK(md_edit_song_loop(&E, 2) == MD_ERR_RANGE && md_edit_song_loop(&E, 0) == MD_OK && md_edit_project(&E)->loop == 0);
    CHECK(md_edit_section_delete(&E, 2) == MD_ERR_RANGE);
    for (uint32_t i = 2; i < MD_MAX_SECTIONS; i++) CHECK(md_edit_section_insert(&E, i) == MD_OK);
    CHECK(md_edit_section_insert(&E, 0) == MD_ERR_CAPACITY && md_edit_project(&E)->song_count == MD_MAX_SECTIONS);
    /* through the session: the table staged with the bank plays */
    CHECK(session_setup() == 0);
    for (uint32_t i = 0; i < MD_TRACKS + 2u && md_edit_pump(&E); i++) CHECK(render(1) == 0);
    CHECK(md_edit_section_insert(&E, 0) == MD_OK && md_edit_section(&E, 0, MD_SEC_BARS, 3) == MD_OK);
    CHECK(md_edit_section_insert(&E, 1) == MD_OK && md_edit_song_loop(&E, 1) == MD_OK);
    CHECK(md_edit_pump(&E) == 0 && render(1) == 0 && md_session_pending(&S) == 0);
    const md_song_table_t *t = &S.song_table[S.song_live];
    CHECK(t->count == 2 && t->loop == 1 && t->section[0].bars == 3 && t->section[1].bars == 3);
    md_command_t go = {.kind = MD_CMD_SONG, .arg = MD_SONG_OP_START, .value = 1};
    CHECK(md_session_submit(&S, &go) == MD_OK && render(1) == 0);
    md_session_snapshot_t snap;
    CHECK(md_session_snapshot(&S, &snap) == MD_OK && snap.song_playing && snap.song_current == 1 && snap.song_next == 0);
    CHECK(snap.song_bars == 3 && snap.command_errors == 0);
    return 0;
}
static int test_session_bar_line(void)
{
    CHECK(session_setup() == 0);
    for (uint32_t i = 0; i < 8u && md_edit_pump(&E); i++) CHECK(render(1) == 0);
    md_step_t s;
    for (uint32_t k = 0; k < 16; k++) { s = note((uint16_t)(60 + k)); CHECK(md_edit_step(&E, 1, 0, k, &s) == MD_OK); md_edit_seal(&E); }
    CHECK(md_edit_pump(&E) == 0 && render(1) == 0);
    md_command_t start = {.kind = MD_CMD_START};
    CHECK(md_session_submit(&S, &start) == MD_OK && render(1) == 0);
    md_session_snapshot_t snap;
    CHECK(render(100) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.running && snap.position.quarter < 4u);
    CHECK(md_edit_pattern(&E, 1, 0, MD_PAT_LENGTH, 8) == MD_OK);   /* waits for the bar line */
    CHECK(md_edit_pump(&E) == 0 && render(1) == 0 && S.seq.bank->pattern[1][0].meta.length == 16);
    s = note(90);
    CHECK(md_edit_step(&E, 1, 0, 1, &s) == MD_OK);
    CHECK(md_edit_pump(&E) == MD_PENDING_BANK);                 /* behind the swap that waits */
    CHECK(S.seq.bank->pattern[1][0].meta.length == 16);
    uint32_t blocks = 0;
    while (S.seq.bank->pattern[1][0].meta.length == 16 && blocks < 400u) { CHECK(render(1) == 0); blocks++; }
    CHECK(md_session_snapshot(&S, &snap) == MD_OK && snap.position.quarter == 4u);   /* at the bar line */
    CHECK(S.seq.bank->pattern[1][0].meta.length == 8 && S.seq.bank->pattern[1][0].step[1].payload == 61);
    CHECK(render(1) == 0 && md_edit_pump(&E) == 0 && render(1) == 0);
    CHECK(S.seq.bank->pattern[1][0].step[1].payload == 90);     /* the note came after it, at once */
    CHECK(md_session_snapshot(&S, &snap) == MD_OK && snap.command_errors == 0 && snap.seq_faults == 0);
    return 0;
}

static int test_session_admission(void)
{
    CHECK(session_setup() == 0);
    for (uint32_t i = 0; i < 8u && md_edit_pump(&E); i++) CHECK(render(1) == 0);
    Q = *md_edit_project(&E);
    /* nothing the session cannot play is accepted */
    CHECK(md_edit_instrument(&E, 1, ID_DRUM, 1, NULL, 0, MD_REPLACE_CLEAR_PATTERNS) == MD_ERR_UNSUPPORTED);
    uint8_t one = 5;
    CHECK(md_edit_effect(&E, MD_FX_SLOT_INSERT(1, 0), ID_FX, 1, &one, 1) == MD_ERR_UNSUPPORTED);   /* no insert there */
    CHECK(md_edit_effect(&E, MD_FX_SLOT_ECHO, 0, 0, NULL, 0) == MD_ERR_UNSUPPORTED);              /* the echo stays */
    CHECK(!memcmp(md_edit_project(&E), &Q, sizeof Q));
    /* the track's alternate is bound, and its sound reaches it */
    uint8_t g = 33;
    CHECK(md_edit_lock(&E, 1, 0, 0, P_CUT, 5) == MD_OK);
    md_edit_seal(&E);
    CHECK(md_edit_instrument(&E, 1, ID_PAD, 1, &g, 1, 0) == MD_OK);
    CHECK(settle() == 0 && render(1) == 0);
    CHECK(S.instrument[1] == &alt && alt_state.gain == 33 && md_edit_project(&E)->bank.lock_count == 0);
    CHECK(md_edit_undo(&E) == MD_OK && settle() == 0 && render(1) == 0);
    CHECK(S.instrument[1] == &inst[1] && S.seq.bank->lock_count == 1 && E.refused == 0);
    /* another engine, whose sound the first refuses (review R1): bound, then its sound reaches it, both ways */
    uint8_t two[2] = {44, 0x5a};
    CHECK(md_edit_instrument(&E, 3, ID_STRICT, 9, two, 2, 0) == MD_OK && settle() == 0 && render(1) == 0);
    CHECK(S.instrument[3] == &strict && strict_state.gain == 44 && E.refused == 0);
    CHECK(md_edit_undo(&E) == MD_OK && settle() == 0 && render(1) == 0);
    CHECK(S.instrument[3] == &inst[3] && E.refused == 0);
    CHECK(md_edit_undo(&E) == MD_OK && settle() == 0 && render(1) == 0);   /* redo */
    CHECK(S.instrument[3] == &strict && strict_state.gain == 44 && E.refused == 0);
    /* the session on its own: a sound staged right after a bind is checked against the bound choice */
    md_command_t b = {.kind = MD_CMD_BIND, .track = 3, .value = 0};
    CHECK(md_session_submit(&S, &b) == MD_OK);
    CHECK(md_session_stage_sound(&S, 3, 9, two, 2) != MD_OK);              /* the lead refuses version 9 */
    b.value = 1;
    CHECK(md_session_submit(&S, &b) == MD_OK && md_session_stage_sound(&S, 3, 9, two, 2) == MD_OK);
    b.value = 2;                                                            /* no third choice: nothing changes */
    CHECK(md_session_submit(&S, &b) == MD_OK && md_session_stage_sound(&S, 3, 9, two, 2) == MD_ERR_STATE);
    CHECK(render(2) == 0 && S.instrument[3] == &strict && md_session_stage_sound(&S, 3, 9, two, 2) == MD_OK);
    CHECK(render(1) == 0 && strict_state.gain == 44);
    /* an echo parameter set before the session played it reaches it when admitted */
    CHECK(md_edit_param(&E, 0, MD_TARGET_ECHO | P_GAIN, 21) == MD_OK && md_edit_pump(&E) == 0 && render(1) == 0);
    CHECK(echo_state.gain == 21);
    md_session_snapshot_t snap;
    CHECK(md_session_snapshot(&S, &snap) == MD_OK && snap.command_errors == 1);   /* the bind naming no third */
    return 0;
}
/* M5-02: the image saved from the editor's own buffers, loaded back as one undoable edit; a refusal keeps the project */
static uint8_t image[sizeof(md_project_t)];
static int test_storage(void)
{
    CHECK(fresh() == 0);
    const uint8_t *w;
    uint32_t r0 = md_edit_revision(&E);
    CHECK(md_edit_tempo(&E, 100u * 256u) == MD_OK && md_edit_revision(&E) == r0 + 1u);
    CHECK(md_edit_mute(&E, 2, 1) == MD_OK && md_edit_revision(&E) == r0 + 2u);   /* performance state counts */
    md_step_t n = note(64);
    CHECK(md_edit_step(&E, 1, 0, 3, &n) == MD_OK);
    CHECK(md_edit_image(&E, &w) == MD_OK && w);
    memcpy(image, w, MD_PROJECT_BYTES);
    CHECK(md_project_decode(image, MD_PROJECT_BYTES, &env, &Q) == MD_OK);
    for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) Q.section_tag[i] = md_edit_project(&E)->section_tag[i];   /* (runtime) */
    CHECK(!memcmp(&Q, md_edit_project(&E), sizeof Q));
    /* the image is in scratch: the next edit is unaffected by it */
    CHECK(md_edit_tempo(&E, 140u * 256u) == MD_OK && md_edit_project(&E)->bpm_q8 == 140u * 256u);
    n = note(65);
    CHECK(md_edit_step(&E, 1, 0, 3, &n) == MD_OK);
    P = *md_edit_project(&E);
    /* a damaged image: refused, the project kept, the undo gone */
    uint8_t *buf = md_edit_load_buffer(&E);
    CHECK(buf && !md_edit_can_undo(&E));
    memcpy(buf, image, MD_PROJECT_BYTES);
    buf[900] ^= 0x10u;
    uint32_t r1 = md_edit_revision(&E);
    CHECK(md_edit_load(&E, MD_PROJECT_BYTES) == MD_ERR_FORMAT);
    CHECK(!memcmp(&P, md_edit_project(&E), sizeof P) && md_edit_revision(&E) == r1 && !md_edit_can_undo(&E));
    CHECK(md_edit_load(&E, sizeof(md_project_t) + 1u) == MD_ERR_ARGUMENT);
    /* the image: loaded whole, handed over at once, and undo goes back */
    memset(&rec, 0, sizeof rec);
    buf = md_edit_load_buffer(&E);
    memcpy(buf, image, MD_PROJECT_BYTES);
    CHECK(md_edit_load(&E, MD_PROJECT_BYTES) == MD_OK && md_edit_revision(&E) == r1 + 1u);
    CHECK(md_edit_project(&E)->bpm_q8 == 100u * 256u && pat(1, 0)->step[3].payload == 64u);
    CHECK(md_edit_project(&E)->track[2].flags & MD_TRACK_MUTE);
    md_edit_pump(&E);
    md_edit_pump(&E);
    printf("    after the load: %u bank, %u commands, %u sounds, %u params; tempo sent %u\n", rec.banks, rec.commands, rec.sounds, rec.params, E.sent.bpm_q8 / 256u);
    CHECK(rec.banks == 1 && E.sent.bpm_q8 == 100u * 256u);
    CHECK(md_edit_can_undo(&E) && md_edit_undo(&E) == MD_OK);
    CHECK(md_edit_project(&E)->bpm_q8 == 140u * 256u && pat(1, 0)->step[3].payload == 65u);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_project(&E)->bpm_q8 == 100u * 256u);   /* and forward */
    /* an open group: no load (a pass in progress) */
    CHECK(md_edit_group(&E, 1) == MD_OK && md_edit_load_buffer(&E) == NULL && md_edit_load(&E, MD_PROJECT_BYTES) == MD_ERR_STATE);
    CHECK(md_edit_group(&E, 0) == MD_OK);
    return 0;
}

/* the performance macros: what the sink's shape moves is sent moved, never written into the project; not undone;
 * saved with the image; a load with other macros sends again what they move */
typedef struct { uint8_t t; uint16_t target; int32_t v; } sent_t;
static sent_t sent_log[256];
static uint32_t sent_n;
static int m_param(void *c, uint8_t t, uint16_t target, int32_t v)
{
    (void)c;
    if (sent_n < 256u) sent_log[sent_n++] = (sent_t){t, target, v};
    rec.params++;
    return MD_OK;
}
static int m_shape(void *c, const int8_t *m, uint32_t t, uint16_t target, uint32_t proc, const md_param_desc_t *d, int32_t *v)
{
    (void)c; (void)d;
    if (t == 0u && target == (MD_TARGET_MIXER | MD_MIX_LEVEL)) { *v += m[MD_MACRO_INTENSITY] * 100; return 1; }
    if (t == 1u && target == (MD_TARGET_INSTRUMENT | P_GAIN) && proc == ID_LEAD) { *v += m[MD_MACRO_BRIGHTNESS]; return 1; }
    return 0;
}
static int last_sent(uint8_t t, uint16_t target, int32_t *v)
{
    for (uint32_t i = sent_n; i-- > 0;) if (sent_log[i].t == t && sent_log[i].target == target) { *v = sent_log[i].v; return 1; }
    return 0;
}
static int test_macros(void)
{
    md_edit_sink_t sink = recorder;
    sink.param = m_param;
    sink.shape = m_shape;
    memset(&rec, 0, sizeof rec);
    sent_n = 0;
    CHECK(md_project_init(&P, &env, ids, 3) == MD_OK && md_edit_init(&E, &P, &env, sink) == MD_OK);
    uint8_t snd[2] = {40, 50}, snd2[2] = {60, 50};
    CHECK(md_edit_sound(&E, 1, 1, snd, 2) == MD_OK);
    md_edit_seal(&E);
    md_edit_pump(&E);
    int32_t level = md_edit_project(&E)->track[0].level, gain, v;
    CHECK(md_edit_param_get(&E, 1, MD_TARGET_INSTRUMENT | P_GAIN, &gain) == MD_OK);
    CHECK(last_sent(0, MD_TARGET_MIXER | MD_MIX_LEVEL, &v) && v == level);   /* at 0: the project's own */
    /* a macro: what it moves is sent moved; the project keeps its own; not an undo point */
    uint32_t r0 = md_edit_revision(&E);
    CHECK(md_edit_macro(&E, MD_MACRO_INTENSITY, -10) == MD_OK && md_edit_revision(&E) == r0 + 1u);
    CHECK(last_sent(0, MD_TARGET_MIXER | MD_MIX_LEVEL, &v) && v == level - 1000);
    CHECK(md_edit_project(&E)->track[0].level == level);
    sent_n = 0;
    CHECK(md_edit_macro(&E, MD_MACRO_BRIGHTNESS, 7) == MD_OK);
    CHECK(last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == gain + 7);
    CHECK(!last_sent(3, MD_TARGET_INSTRUMENT | P_GAIN, &v));                /* (the other lead: not this rule's) */
    CHECK(md_edit_param_get(&E, 1, MD_TARGET_INSTRUMENT | P_GAIN, &v) == MD_OK && v == gain);
    /* a sound staged whole: what the macros move goes again after it */
    sent_n = 0;
    CHECK(md_edit_sound(&E, 1, 1, snd2, 2) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == 67);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_pump(&E) == 0 && md_edit_pump(&E) == 0);
    CHECK(last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == gain + 7);
    /* an edit of a moved value: sent moved; its undo too; the macros stay */
    CHECK(md_edit_mix(&E, 0, MD_MIX_LEVEL, 20000) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(last_sent(0, MD_TARGET_MIXER | MD_MIX_LEVEL, &v) && v == 19000);
    CHECK(md_edit_param(&E, 1, MD_TARGET_INSTRUMENT | P_GAIN, 30) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == 37);
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == gain + 7 && md_edit_project(&E)->macro[MD_MACRO_BRIGHTNESS] == 7);
    CHECK(md_edit_macro(&E, MD_MACRO_SPACE, 51) == MD_ERR_ARGUMENT && md_edit_macro(&E, 4, 0) == MD_ERR_ARGUMENT);
    /* saved with the image; loaded back, what they move is sent moved again */
    const uint8_t *w;
    CHECK(md_edit_image(&E, &w) == MD_OK && md_project_decode(w, MD_PROJECT_BYTES, &env, &Q) == MD_OK);
    CHECK(Q.macro[MD_MACRO_INTENSITY] == -10 && Q.macro[MD_MACRO_BRIGHTNESS] == 7 && Q.macro[MD_MACRO_SPACE] == 0);
    memcpy(image, w, MD_PROJECT_BYTES);
    CHECK(md_edit_macro(&E, MD_MACRO_BRIGHTNESS, 0) == MD_OK && last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == gain);
    uint8_t *buf = md_edit_load_buffer(&E);
    CHECK(buf != NULL);
    memcpy(buf, image, MD_PROJECT_BYTES);
    sent_n = 0;
    CHECK(md_edit_load(&E, MD_PROJECT_BYTES) == MD_OK && md_edit_pump(&E) == 0 && md_edit_pump(&E) == 0);
    CHECK(md_edit_project(&E)->macro[MD_MACRO_BRIGHTNESS] == 7);
    CHECK(last_sent(1, MD_TARGET_INSTRUMENT | P_GAIN, &v) && v == gain + 7);
    /* a macro out of range in an image: refused */
    buf = md_edit_load_buffer(&E);
    memcpy(buf, image, MD_PROJECT_BYTES);
    buf[53] = 60;                                       /* (the header's INTENSITY byte) */
    CHECK(md_project_decode(buf, MD_PROJECT_BYTES, &env, &Q) != MD_OK);
    /* adopted with macros set (audio has the project's own values): what they move is sent moved (review N4) */
    CHECK(md_project_init(&P, &env, ids, 3) == MD_OK);
    P.macro[MD_MACRO_INTENSITY] = 10;
    sent_n = 0;
    CHECK(md_edit_init(&E, &P, &env, sink) == MD_OK && md_edit_adopt(&E) == MD_OK && md_edit_pump(&E) == 0);
    CHECK(last_sent(0, MD_TARGET_MIXER | MD_MIX_LEVEL, &v) && v == md_edit_project(&E)->track[0].level + 1000);
    /* adopted with every macro at 0: nothing sent again */
    P.macro[MD_MACRO_INTENSITY] = 0;
    sent_n = 0;
    CHECK(md_edit_init(&E, &P, &env, sink) == MD_OK && md_edit_adopt(&E) == MD_OK && md_edit_pump(&E) == 0 && sent_n == 0);
    return 0;
}
int main(void)
{
    descriptors();
    CHECK(md_instrument_registry_validate(&reg) == MD_OK && md_effect_registry_validate(&fx_reg) == MD_OK);
    RUN(test_empty_project);
    RUN(test_validation);
    RUN(test_refusal_changes_nothing);
    RUN(test_undo_and_gestures);
    RUN(test_half_double);
    RUN(test_clear_mode);
    RUN(test_copy_paste);
    RUN(test_locks);
    RUN(test_shared_destinations);
    RUN(test_instruments);
    RUN(test_pools_and_effects);
    RUN(test_params);
    RUN(test_review_fixes);
    RUN(test_pump_retries);
    RUN(test_session_publication);
    RUN(test_session_bar_line);
    RUN(test_song_sections);
    RUN(test_session_admission);
    RUN(test_storage);
    RUN(test_macros);
    return 0;
}
