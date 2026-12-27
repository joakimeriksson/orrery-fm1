/* SPDX-License-Identifier: GPL-3.0-only */
/* STUDIO: the workstation panel (studio.h). MAIN context only: everything here goes through the editor (edits),
 * the recorder (step entry) or the session's MAIN calls (live notes, transport, the snapshot). */
#include "module/studio.h"
#include "effects/effects.h"
#include "core/project_codec.h"
#include <string.h>

#define ST_RGB(r, g, b) ((uint16_t)((((r) & 0xF8u) << 8) | (((g) & 0xFCu) << 3) | ((b) >> 3)))

#define C_ACC ST_RGB(255, 150, 60)
#define C_CREAM ST_RGB(235, 205, 130)
#define C_BLUE ST_RGB(90, 120, 170)
#define C_WHITE 0xFFFFu
#define C_GREY ST_RGB(110, 110, 110)
#define C_DIM ST_RGB(50, 46, 40)
#define C_BLACK 0u
#define C_RED ST_RGB(235, 70, 60)
#define SEL_HOLD_MS 600u
#define MSG_MS 2200u
#define KEY0 53                                  /* key 0 is F3 in octave 3 */

static const char *const TRACK_NAME[MD_TRACKS] = {"BASS", "LEAD", "STRINGS", "DRUMS", "BOX"};
static const char *const PAGE_NAME[ST_PAGES] = {"SOUND", "STEPS", "LIVE", "SONG", "MIX", "INSERTS", "RETURNS", "MASTER", "PROJECTS"};
static const char *const ROW_NAME[ST_STEP_ROWS] = {"NOTE", "CHORD", "FLAGS", "LOCK", "PATTERN", "EDIT", "RECORD"};
static const char *const SONG_ROW[ST_SONG_ROWS] = {"SECTION", "MUTES", "EDIT"};
static const char *const SONG_OP[] = {"ADD", "INSERT", "DELETE", "UNDO"};
#define N_SONG_OPS 4u
static const char *const OP_NAME[] = {"COPY", "PASTE", "CLEAR", "HALF", "DOUBLE", "UNDO"};
#define N_OPS 6u
static const char *const DIV_NAME[] = {"1/32", "1/16", "1/8", "1/4", "1/2", "BAR", "1/8T"};
static const char *const MODE_NAME[] = {"MONO", "CHORD", "DRUMS"};
static const char *const QUAL_NAME[MD_CHORD_COUNT] = {"MAJ", "MIN", "MAJ7", "MIN7", "SUS2", "SUS4", "5TH", "MIN9", "ADD9"};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
/* the screen's blocks: each repainted whole when anything in it changes */
enum { B_HEAD1, B_HEAD2, B_KNOB0, B_KNOB1, B_KNOB2, B_KNOB3, B_ROW, B_BODY, B_HINT, B_BLOCKS };
static const int16_t BLOCK_RECT[B_BLOCKS][4] = {
    {0, 0, 240, 22}, {0, 22, 240, 24}, {4, 54, 56, 60}, {63, 54, 56, 60}, {122, 54, 56, 60}, {181, 54, 56, 60},
    {0, 118, 240, 22}, {0, 142, 240, 76}, {0, 220, 240, 20}};

/* ---- text without a library ---- */
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char t[12];
    uint32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static char *put_i(char *p, int32_t v, int sign)
{
    if (v < 0) { *p++ = '-'; return put_u(p, (uint32_t)-v); }
    if (sign && v > 0) *p++ = '+';
    return put_u(p, (uint32_t)v);
}
static char *put_upper(char *p, const char *s, uint32_t max)
{
    for (uint32_t i = 0; s[i] && i < max; i++) *p++ = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    *p = 0;
    return p;
}
static char *put_note(char *p, int32_t n)
{
    if (n < 0 || n > 127) return put_s(p, "--");
    p = put_s(p, NOTE_NAME[n % 12]);
    return put_i(p, n / 12 - 1, 0);
}

/* ---- the screen: items this frame, blocks repainted when they change ---- */
static uint8_t block_now;
static uint32_t block_hash[B_BLOCKS], shown_hash[B_BLOCKS];
static void block(uint8_t b) { block_now = b; }
static void hash_in(uint32_t *h, const void *p, uint32_t n)
{
    const uint8_t *b = p;
    for (uint32_t i = 0; i < n; i++) *h = (*h ^ b[i]) * 16777619u;
}
static void item(st_t *st, uint8_t kind, int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t c)
{
    if (st->items >= ST_ITEMS) return;
    st_item_t *it = &st->item[st->items++];
    memset(it, 0, sizeof *it);
    it->kind = kind; it->x = (int16_t)x; it->y = (int16_t)y; it->w = (int16_t)w; it->big = (uint8_t)big;
    it->colour = c; it->block = block_now;
    if (s) { uint32_t i = 0; for (; s[i] && i < sizeof it->s - 1u; i++) it->s[i] = s[i]; }
    hash_in(&block_hash[block_now], it, sizeof *it);
}
static void text(st_t *st, int32_t x, int32_t y, int32_t w, const char *s, uint16_t c) { item(st, 1, x, y, w, 0, s, c); }
static void fill(st_t *st, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { item(st, 2, x, y, w, (uint32_t)h, 0, c); }
static void frame(st_t *st, int32_t x, int32_t y, uint16_t c)   /* a step's box, 27 by 18 */
{
    fill(st, x, y, 27, 2, c); fill(st, x, y + 16, 27, 2, c);
    fill(st, x, y, 2, 18, c); fill(st, x + 25, y, 2, 18, c);
}
static void paint(st_t *st, uint32_t full)
{
    const st_host_t *H = st->c.host;
    if (full || !st->cleared) { H->fill(0, 0, 240, 240, C_BLACK); st->cleared = 1; for (uint32_t b = 0; b < B_BLOCKS; b++) shown_hash[b] = 0; }
    for (uint32_t b = 0; b < B_BLOCKS; b++) {
        if (block_hash[b] == shown_hash[b]) continue;
        const int16_t *r = BLOCK_RECT[b];
        H->fill(r[0], r[1], r[2], r[3], C_BLACK);
        for (uint32_t i = 0; i < st->items; i++) {
            const st_item_t *it = &st->item[i];
            if (it->block != b) continue;
            if (it->kind == 2) H->fill(it->x, it->y, it->w, it->big, it->colour);
            else H->text(it->x, it->y, it->w, 0, it->s, it->colour, 0);
        }
        shown_hash[b] = block_hash[b];
    }
}

/* ---- the project ---- */
static const md_project_t *proj(const st_t *st) { return md_edit_project(st->c.editor); }
static const md_instrument_desc_t *inst_desc(const st_t *st, uint32_t t)
{
    return md_instrument_find(st->c.env->instruments, proj(st)->track[t].instrument);
}
static const md_effect_desc_t *fx_desc(const st_t *st, uint32_t slot)
{
    const md_effect_t *fx = st->c.slot_fx[slot];
    return fx && proj(st)->fx[slot].id ? fx->desc : NULL;
}
static const md_seq_pattern_t *pat(const st_t *st) { return &proj(st)->bank.pattern[st->track][st->pattern[st->track]]; }
static void say(st_t *st, const char *s)
{
    char *p = st->msg;
    for (uint32_t i = 0; s[i] && i < sizeof st->msg - 1u; i++) *p++ = s[i];
    *p = 0;
    st->msg_t = st->c.host->ms();
    if (!st->msg_t) st->msg_t = 1;
}
static const char *why(int status)
{
    switch (status) {
    case MD_ERR_RANGE: return "OUT OF RANGE";
    case MD_ERR_UNSUPPORTED: return "NOT ON THIS PART";
    case MD_ERR_STATE: return "NOT NOW: OWNED/BUSY";
    case MD_ERR_CAPACITY: return "FULL";
    case MD_ERR_NOT_FOUND: return "NOTHING THERE";
    case MD_ERR_FORMAT: return "NOT VALID";
    default: return "REFUSED";
    }
}
static int done(st_t *st, int status)   /* an edit's result on the screen */
{
    if (status) say(st, status == ST_ERR_BUDGET && st->c.budget && st->c.budget->why ? st->c.budget->why : why(status));
    return status;
}

/* MIDI's keys: each note's token and the track it sounds on (its release goes there, whatever is live by then) */
static struct { md_note_token_t token; uint8_t track; } midi_key[128];

/* ---- the audio budget (studio.h) ---- */
static uint32_t pop16(uint32_t m) { uint32_t n = 0; for (; m; m &= m - 1u) n++; return n; }
static uint32_t drum_mask(const md_seq_pattern_t *q, uint32_t *most)   /* the sounds the played steps strike */
{
    uint32_t all = 0, top = 0;
    for (uint32_t i = 0; i < q->meta.length && i < MD_STEPS_PER_PATTERN; i++) {
        if (!q->step[i].gate) continue;
        uint32_t n = pop16(q->step[i].payload);
        all |= q->step[i].payload;
        if (n > top) top = n;
    }
    if (most) *most = top;
    return all;
}
static uint32_t cap_of(uint32_t limit, uint32_t had) { return had > limit ? had : limit; }
/* the longest gate (percent of a straight step) that ends within a step's shorter swung span: 2 x (100 - swing);
 * a step's parity follows the visits, not the index, so any step may be the short one */
static uint32_t short_gate(const md_seq_pattern_t *q) { return q->meta.swing >= 50u && q->meta.swing <= 75u ? 2u * (100u - q->meta.swing) : 100u; }
static uint32_t overlaps(const md_seq_pattern_t *q)   /* a chord held past the next chord's attack: twice the voices */
{
    uint32_t n = 0, len = q->meta.length < MD_STEPS_PER_PATTERN ? q->meta.length : MD_STEPS_PER_PATTERN, top = short_gate(q);
    for (uint32_t i = 0; i < len; i++) {
        const md_step_t *a = &q->step[i], *b = &q->step[(i + 1u) % len];
        n += a->gate > top && b->gate && !(b->flags & MD_STEP_TIE);
    }
    return n;
}
static md_seq_bank_t *b_edit_bank(void *c) { st_budget_t *b = c; return b->inner.edit_bank(b->inner.context); }
static int b_song(void *c, const md_section_t *s, const uint8_t *tags, uint8_t n, uint8_t loop) { st_budget_t *b = c; return b->inner.stage_song(b->inner.context, s, tags, n, loop); }
static int b_publish(void *c, uint32_t at_bar) { st_budget_t *b = c; return b->inner.publish_bank(b->inner.context, at_bar); }
static int b_submit(void *c, const md_command_t *m) { st_budget_t *b = c; return b->inner.submit(b->inner.context, m); }
static int b_param(void *c, uint8_t t, uint16_t target, int32_t v) { st_budget_t *b = c; return b->inner.param(b->inner.context, t, target, v); }
static int b_sound(void *c, uint8_t t, uint16_t ver, const uint8_t *src, uint32_t n)
{
    st_budget_t *b = c;
    return b->inner.stage_sound(b->inner.context, t, ver, src, n);
}
static int b_bind(void *c, uint8_t t, uint32_t id) { st_budget_t *b = c; return b->inner.bind ? b->inner.bind(b->inner.context, t, id) : MD_OK; }
static int b_effect(void *c, uint32_t slot, const md_fx_slot_t *fx, const uint8_t *payload)
{
    st_budget_t *b = c;
    return b->inner.effect ? b->inner.effect(b->inner.context, slot, fx, payload) : MD_OK;
}
static int b_admit(void *c, const md_project_t *p)
{
    st_budget_t *b = c;
    int status = b->inner.admit ? b->inner.admit(b->inner.context, p) : MD_OK;
    if (status) return status;
    for (uint32_t t = 0; t < MD_TRACKS; t++)
        for (uint32_t n = 0; n < MD_PATTERNS_PER_TRACK; n++) {
            const md_seq_pattern_t *q = &p->bank.pattern[t][n];
            uint32_t most, sounds;
            if ((b->mono_only >> t & 1u) && q->meta.mode != MD_PATTERN_MONO && !(b->modes[t][n] >> q->meta.mode & 1u)) {
                b->why = "BOX: ONE SOUND A STEP (CPU)";
                return ST_ERR_BUDGET;
            }
            if (q->meta.mode == MD_PATTERN_CHORD && overlaps(q) > b->overlaps[t][n]) { b->why = "CHORDS: NO OVERLAP (CPU)"; return ST_ERR_BUDGET; }
            if (q->meta.mode != MD_PATTERN_DRUM) continue;
            sounds = pop16(drum_mask(q, &most));
            if (sounds > cap_of(ST_DRUM_SOUNDS, b->sounds[t][n])) { b->why = "DRUMS: 6 SOUNDS MAX (CPU)"; return ST_ERR_BUDGET; }
            if (most > cap_of(ST_DRUM_HITS, b->hits[t][n])) { b->why = "DRUMS: 5 HITS A STEP (CPU)"; return ST_ERR_BUDGET; }
        }
    return MD_OK;
}
md_edit_sink_t st_budget_sink(st_budget_t *b, md_edit_sink_t inner, const md_project_t *start)
{
    b->inner = inner;
    b->why = 0;
    b->mono_only = 0;
    for (uint32_t t = 0; t < MD_TRACKS; t++)
        for (uint32_t n = 0; n < MD_PATTERNS_PER_TRACK; n++) {
            const md_seq_pattern_t *q = &start->bank.pattern[t][n];
            uint32_t most = 0, sounds = q->meta.mode == MD_PATTERN_DRUM ? pop16(drum_mask(q, &most)) : 0u;
            b->sounds[t][n] = (uint8_t)sounds;
            b->hits[t][n] = (uint8_t)most;
            b->modes[t][n] = (uint8_t)(1u << q->meta.mode);
            b->overlaps[t][n] = (uint8_t)(q->meta.mode == MD_PATTERN_CHORD ? overlaps(q) : 0u);
        }
    return (md_edit_sink_t){b, b_edit_bank, b_publish, b_submit, b_param, b_sound, inner.bind ? b_bind : 0,
                            inner.effect ? b_effect : 0, b_admit, inner.stage_song ? b_song : 0, inner.shape};
}
static void seal(st_t *st) { md_edit_seal(st->c.editor); }

/* ---- the performance macros (decision 017): PERFORM's four, on what STUDIO's project has. Each moves what is sent
 * from the project's own value, clamped to the parameter's range; 0 sends the project's value exactly.
 *   INTENSITY   the drums' level (+-50 %), the bass's and the box's half as far, the strings' an eighth the other way
 *   MOVEMENT    the strings' ensemble depth (ENSEMBLE, ENS: +-25 % of its range), the bass's LFO to its filter
 *               (+-12.5 %), the box's phaser's depth (+-25 %) and, half as far, its rate
 *   BRIGHTNESS  the bass's and the strings' CUTOFF or TONE (+-15 %), an insert filter's cutoff (+-20 %); never a
 *               resonance
 *   SPACE       the lead's and the strings' reverb sends (+-50 % of full), their echo sends half as far, the echo's
 *               feedback a quarter of that (never past 75 % by this)
 * The lead's own sound (its instrument and its insert) is never moved: it is played live (plan 8.1). */
static int named(const md_param_desc_t *d, const char *a)   /* (no strcmp in a module) */
{
    const char *n = d->name;
    if (!n) return 0;
    while (*a && *n == *a) n++, a++;
    return *n == *a;
}
int st_shape(void *c, const int8_t *m, uint32_t t, uint16_t target, uint32_t proc, const md_param_desc_t *d, int32_t *v)
{
    (void)c;
    uint32_t ns = target & MD_TARGET_GROUP_MASK, id = target & MD_TARGET_LOCAL_MASK;
    int32_t r = d->max - d->min, x = *v, space = m[MD_MACRO_SPACE], bright = m[MD_MACRO_BRIGHTNESS];
    if (ns == MD_TARGET_MIXER) {
        int32_t i = m[MD_MACRO_INTENSITY];
        if (id == MD_MIX_LEVEL && t != 1u) x = x * (t == 2u ? 400 - i : t == 3u ? 100 + i : 200 + i) / (t == 2u ? 400 : t == 3u ? 100 : 200);
        else if ((id == MD_MIX_ECHO_SEND || id == MD_MIX_REVERB_SEND) && (t == 1u || t == 2u))
            x += space * r / (id == MD_MIX_REVERB_SEND ? 100 : 200);
        else return 0;
    } else if (t == 1u) return 0;                       /* (the lead's sound: its instrument, its insert) */
    else if (ns == MD_TARGET_INSTRUMENT) {
        int32_t move = m[MD_MACRO_MOVEMENT];
        if (t > 2u) return 0;
        if (named(d, "CUTOFF") || named(d, "TONE")) x += bright * r * 3 / 1000;
        else if (t == 2u && (named(d, "ENSEMBLE") || named(d, "ENS"))) x += move * r / 200;
        else if (t == 0u && named(d, "LFO FILTER")) x += move * r / 400;
        else return 0;
    } else if (proc == MD_FX_PHASER_ID && (id == MD_PHASER_DEPTH || id == MD_PHASER_RATE))
        x += m[MD_MACRO_MOVEMENT] * r / (id == MD_PHASER_DEPTH ? 200 : 400);
    else if (proc == MD_FX_FILTER_ID && id == MD_FILTER_CUTOFF && ns != MD_TARGET_MASTER_FILTER) x += bright * r / 250;
    else if (proc == MD_FX_ECHO_ID && id == MD_ECHO_FEEDBACK) {
        int32_t cap = d->min + r * 3 / 4;
        x += space * r / 400;
        if (space > 0 && x > cap) x = *v > cap ? *v : cap;     /* (a project's own feedback past it stays) */
    } else return 0;
    *v = x < d->min ? d->min : x > d->max ? d->max : x;
    return 1;
}

/* a parameter's value as it reads */
static void value_text(char *p, const md_param_desc_t *d, int32_t v)
{
    if (d->labels && v >= d->min && v - d->min < (int32_t)d->label_count) { put_upper(p, d->labels[v - d->min], 7); return; }
    switch (d->unit) {
    case MD_UNIT_BOOLEAN: put_s(p, v ? "ON" : "OFF"); return;
    case MD_UNIT_Q15: p = put_i(p, (v * 100 + (v < 0 ? -16383 : 16383)) / 32767, 0); put_s(p, "%"); return;
    case MD_UNIT_PERCENT: p = put_i(p, v, 0); put_s(p, "%"); return;
    case MD_UNIT_MS:
        if (v < 1000) { p = put_i(p, v, 0); put_s(p, "MS"); }
        else { p = put_u(p, (uint32_t)v / 1000u); p = put_s(p, "."); p = put_u(p, (uint32_t)v / 100u % 10u); put_s(p, "S"); }
        return;
    case MD_UNIT_HZ:
        if (v < 1000) { p = put_i(p, v, 0); put_s(p, "HZ"); }
        else { p = put_u(p, (uint32_t)v / 1000u); p = put_s(p, "."); p = put_u(p, (uint32_t)v / 100u % 10u); put_s(p, "K"); }
        return;
    case MD_UNIT_SEMITONES: p = put_i(p, v, 1); put_s(p, "ST"); return;
    case MD_UNIT_CENTS: p = put_i(p, v, 1); put_s(p, "C"); return;
    default: put_i(p, v, 0); return;
    }
}
static int32_t step_of(const md_param_desc_t *d)
{
    int32_t range = d->max - d->min;
    if (d->labels || d->unit == MD_UNIT_BOOLEAN || range <= 200) return 1;
    return range / 100;
}
static uint8_t bar_of(const md_param_desc_t *d, int32_t v)
{
    int32_t range = d->max - d->min;
    return (uint8_t)(range > 0 ? (int64_t)(v - d->min) * 100 / range : 0);
}
static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static const char *short_name(const char *name)   /* a knob's name in six letters (the next column's starts at 7.4) */
{
    static const char *const LONG[][2] = {{"RESONANCE", "RESO"}, {"FEEDBACK", "FEEDBK"}, {"VELOCITY", "VELO"},
                                          {"STRINGS", "STRNGS"}, {"DAMPING", "DAMP"}, {"SWEEP TIME", "SWEEPT"},
                                          {"PITCH SWEEP", "SWEEP"}, {"MOD DEPTH", "MODDEP"},
                                          {"PULSE WIDTH", "WIDTH"}, {"SUSTAIN", "SUST"}, {"RELEASE", "REL"}, {"KEYBOARD TRACK", "KEYTRK"},
                                          {"FILTER ENV", "ENV>F"}, {"LFO FILTER", "LFO>F"}, {"SAMPLE HOLD FILTER", "S&H>F"},
                                          {"ENVELOPE PITCH", "ENV>P"}};
    static char cut[8];
    uint32_t i;
    for (i = 0; i < sizeof LONG / sizeof LONG[0]; i++) {
        const char *a = name, *b = LONG[i][0];
        while (*a && *b && (*a == *b || *a - 32 == *b)) a++, b++;
        if (!*a && !*b) return LONG[i][1];
    }
    for (i = 0; i < 6u && name[i]; i++) cut[i] = name[i] >= 'a' && name[i] <= 'z' ? (char)(name[i] - 32) : name[i];
    cut[i] = 0;
    return cut;
}
static void knob(st_t *st, uint32_t k, const char *name, const char *val, uint8_t bar, uint16_t c)
{
    int32_t x = 4 + (int32_t)k * 59;
    block((uint8_t)(B_KNOB0 + k));
    text(st, x, 56, 56, short_name(name), C_GREY);
    text(st, x, 78, 56, val, c);
    fill(st, x + 2, 104, 52, 6, C_DIM);
    if (bar) fill(st, x + 2, 104, (int32_t)(bar > 100u ? 100u : bar) * 52 / 100, 6, c == C_GREY ? C_DIM : C_ACC);
}
static void knob_none(st_t *st, uint32_t k) { knob(st, k, "", "", 0, C_GREY); }
/* a processor's parameter i on knob k: target is its namespace on track t (0 for the instrument) */
static void knob_param(st_t *st, uint32_t k, const md_processor_desc_t *d, uint32_t i, uint32_t t, uint16_t space, uint32_t skip)
{
    if (!d || i >= d->param_count) { knob_none(st, k); return; }
    const md_param_desc_t *pd = &d->params[i];
    char val[12];
    const char *name = pd->name + skip;
    int32_t v;
    if (md_edit_param_get(st->c.editor, t, (uint16_t)(space | pd->id), &v)) { knob(st, k, name, "LIVE", 0, C_GREY); return; }
    value_text(val, pd, v);
    knob(st, k, name, val, bar_of(pd, v), pd->flags & MD_PARAM_READ_ONLY ? C_GREY : C_WHITE);
}
static void turn_param(st_t *st, const md_processor_desc_t *d, uint32_t i, uint32_t t, uint16_t space, int32_t clicks)
{
    if (!d || i >= d->param_count) return;
    const md_param_desc_t *pd = &d->params[i];
    if (pd->flags & MD_PARAM_READ_ONLY) { say(st, "READ ONLY"); return; }
    int32_t v;
    if (md_edit_param_get(st->c.editor, t, (uint16_t)(space | pd->id), &v)) { say(st, "A LIVE CONTROL"); return; }
    v = clamp(v + clicks * step_of(pd), pd->min, pd->max);
    (void)done(st, md_edit_param(st->c.editor, t, (uint16_t)(space | pd->id), v));
}
static uint32_t rows_of(const md_processor_desc_t *d)
{
    return d && d->row_count ? d->row_count : d && d->param_count ? (d->param_count + 3u) / 4u : 1u;
}
/* the parameter (its index) on knob k of a row: the descriptor's named rows, or four at a time in its order */
static uint32_t row_param(const md_processor_desc_t *d, uint32_t row, uint32_t k)
{
    if (!d || !d->row_count) return row * 4u + k;
    uint32_t i = 0, id = row < d->row_count ? d->rows[row].id[k] : 0u;
    while (i < d->param_count && d->params[i].id != id) i++;
    return i;                                           /* (param_count: an empty place) */
}

/* ---- live notes ---- */
static md_session_t *S_(st_t *st) { return st->c.session; }
static int32_t key_note(const st_t *st, uint32_t k, uint32_t track)
{
    const md_instrument_desc_t *d = inst_desc(st, track);
    if (d && (d->capabilities & MD_CAP_PERCUSSION)) {   /* the kit's voices from the first key */
        return k < d->drum_voice_count && d->drum_voices[k].midi_note < 128u ? d->drum_voices[k].midi_note : -1;
    }
    return KEY0 + (int32_t)k + 12 * ((int32_t)st->oct - 3);
}
static void live_off(st_t *st, uint32_t k)
{
    if (st->key[k].kind == ST_KEY_NOTE || st->key[k].kind == ST_KEY_ENTRY)
        if (st->key[k].token) (void)md_session_note_off(S_(st), st->key[k].track, MD_SOURCE_PANEL, st->key[k].token);
    st->key[k].token = 0;
}
static int live_room(st_t *st, uint32_t t, int32_t note);
static void live_on(st_t *st, uint32_t k, uint32_t track, int32_t note, uint8_t vel, uint8_t kind)
{
    st->key[k].kind = kind;
    st->key[k].track = (uint8_t)track;
    st->key[k].key = (uint8_t)(note < 0 ? 0 : note);
    st->key[k].token = 0;
    if (note >= 0 && note < 128 && live_room(st, track, note))
        (void)md_session_note_on(S_(st), (uint8_t)track, MD_SOURCE_PANEL, (uint8_t)note, vel ? vel : 100, 0, &st->key[k].token);
}
/* may a live key sound on track t (studio.h: the budget)? Said when not */
static int live_room(st_t *st, uint32_t t, int32_t note)
{
    const st_budget_t *b = st->c.budget;
    if (!b || t >= MD_TRACKS || !b->live_cap[t]) return 1;
    const md_project_t *p = proj(st);
    uint32_t n = st->snap.pattern[t] < MD_PATTERNS_PER_TRACK ? st->snap.pattern[t] : 0u;
    const md_seq_pattern_t *q = &p->bank.pattern[t][n];
    uint32_t heard = st->running && !(st->snap.mute_mask >> t & 1u) && (!st->snap.solo_mask || (st->snap.solo_mask >> t & 1u));
    const md_instrument_desc_t *d = md_instrument_find(st->c.env->instruments, p->track[t].instrument);
    if (d && (d->capabilities & MD_CAP_PERCUSSION)) {
        uint32_t bar = st->snap.position.quarter / 4u, bit = 0, v;
        if (bar != st->live_bar) { st->live_bar = bar; st->live_drums = 0; }
        for (v = 0; v < d->drum_voice_count && v < MD_DRUM_VOICES; v++)
            if (d->drum_voices[v].midi_note == (uint32_t)note) { bit = 1u << v; break; }
        uint32_t mask = st->live_drums | bit | (heard && q->meta.mode == MD_PATTERN_DRUM ? drum_mask(q, 0) : 0u);
        if (pop16(mask) > cap_of(b->live_cap[t], b->sounds[t][n])) { say(st, "DRUMS: 6 SOUNDS A BAR (CPU)"); return 0; }
        st->live_drums = (uint16_t)(st->live_drums | bit);
        return 1;
    }
    uint32_t used = 0, i;
    if (heard)
        for (i = 0; i < q->meta.length && i < MD_STEPS_PER_PATTERN; i++)
            if (q->step[i].gate) { used = q->meta.mode == MD_PATTERN_CHORD ? 4u : 1u; break; }
    for (i = 0; i < ST_KEYS; i++)
        used += (st->key[i].kind == ST_KEY_NOTE || st->key[i].kind == ST_KEY_ENTRY) && st->key[i].token && st->key[i].track == t;
    for (i = 0; i < 128u; i++) used += midi_key[i].token && midi_key[i].track == t;
    if (used >= b->live_cap[t]) {
        static char msg[30];
        char *m = put_s(msg, TRACK_NAME[t]);
        m = put_s(m, ": ");
        m = put_u(m, b->live_cap[t]);
        put_s(m, " VOICES (CPU)");
        say(st, msg);
        return 0;
    }
    return 1;
}

/* ---- the step under the cursor ---- */
static md_step_t cur_step(const st_t *st) { return pat(st)->step[st->cursor % MD_STEPS_PER_PATTERN]; }
static int put_step(st_t *st, uint32_t index, md_step_t s)
{
    int status = md_edit_step(st->c.editor, st->track, st->pattern[st->track], index, &s);
    if (!status && s.gate) st->last[st->track] = s;
    return done(st, status);
}
static md_step_t sounding(const st_t *st, md_step_t s)   /* a rest made a note: the last one written */
{
    if (s.gate) return s;
    md_step_t n = st->last[st->track];   /* (the track's own: another's drum mask is no pitch) */
    if (!n.gate) n = (md_step_t){.payload = 60, .velocity = 100, .gate = 75, .probability = 100};
    if (pat(st)->meta.mode == MD_PATTERN_DRUM) n.payload = (uint16_t)(1u << st->drum_voice);
    else if (pat(st)->meta.mode == MD_PATTERN_CHORD && n.payload < 128u) n.payload |= (uint16_t)(MD_CHORD_MINOR << 8);
    if (pat(st)->meta.mode == MD_PATTERN_CHORD && n.gate > short_gate(pat(st))) n.gate = (uint8_t)short_gate(pat(st));
    else if (pat(st)->meta.mode == MD_PATTERN_MONO) n.payload &= 127u;
    n.flags &= (uint8_t)~MD_STEP_TIE;
    return n;
}
static void step_key(st_t *st, uint32_t index)
{
    const md_seq_pattern_t *p = pat(st);
    if (index >= p->meta.length) { say(st, "PAST THE LENGTH"); return; }
    seal(st);
    st->cursor = (uint8_t)index;
    md_step_t s = p->step[index];
    if (p->meta.mode == MD_PATTERN_DRUM) {
        uint16_t bit = (uint16_t)(1u << st->drum_voice);
        if (!s.gate) s = sounding(st, s);
        else s.payload ^= bit;
        if (!s.payload) s = (md_step_t){0};
    } else s = s.gate ? (md_step_t){0} : sounding(st, s);
    (void)put_step(st, index, s);
    seal(st);
}
static const md_param_desc_t *lock_param(const st_t *st, uint32_t *count)
{
    const md_instrument_desc_t *d = inst_desc(st, st->track);
    const md_param_desc_t *found = NULL;
    uint32_t n = 0;
    for (uint32_t i = 0; d && i < d->processor.param_count; i++) {
        const md_param_desc_t *pd = &d->processor.params[i];
        if (!(pd->flags & MD_PARAM_AUTOMATABLE) || (pd->flags & MD_PARAM_READ_ONLY)) continue;
        if (n == st->lock_param) found = pd;
        n++;
    }
    *count = n;
    return found;
}
static const md_lock_t *lock_at(const st_t *st, uint32_t index)
{
    const md_seq_bank_t *b = &proj(st)->bank;
    uint16_t at = (uint16_t)MD_LOCK_STEP(st->track, st->pattern[st->track], index);
    for (uint32_t i = 0; i < b->lock_count; i++) if (b->locks[i].step == at) return &b->locks[i];
    return NULL;
}
static void steps_knob(st_t *st, uint32_t k, int32_t d)
{
    const md_seq_pattern_t *p = pat(st);
    md_step_t s = cur_step(st);
    uint32_t mode = p->meta.mode, t = st->track, pn = st->pattern[t];
    switch (st->step_row) {
    case ST_ROW_NOTE:
        if (k == 0 && mode == MD_PATTERN_DRUM) {
            const md_instrument_desc_t *id = inst_desc(st, t);
            uint32_t n = id && id->drum_voice_count ? id->drum_voice_count : 1u;
            st->drum_voice = (uint8_t)clamp((int32_t)st->drum_voice + d, 0, (int32_t)(n < MD_DRUM_VOICES ? n : MD_DRUM_VOICES) - 1);
            return;
        }
        if (k == 1 && mode == MD_PATTERN_DRUM) {              /* the voice's hit on this step: right on, left off */
            uint16_t bit = (uint16_t)(1u << st->drum_voice);
            if (d > 0) { s = sounding(st, s); s.payload |= bit; }
            else if (s.gate) { s.payload &= (uint16_t)~bit; if (!s.payload) s = (md_step_t){0}; }
            (void)put_step(st, st->cursor, s);
            return;
        }
        s = sounding(st, s);
        if (k == 0) {
            int32_t root = (int32_t)(s.payload & 255u);
            s.payload = (uint16_t)((s.payload & 0xff00u) | (uint16_t)clamp(root + d, 0, 127));
        } else if (k == 1) s.gate = (uint8_t)clamp((int32_t)s.gate + 5 * d, 1, 200);
        else if (k == 2) s.velocity = (uint8_t)clamp((int32_t)s.velocity + 4 * d, 1, 127);
        else s.probability = (uint8_t)clamp((int32_t)s.probability + 5 * d, 0, 100);
        (void)put_step(st, st->cursor, s);
        return;
    case ST_ROW_CHORD:
        if (mode != MD_PATTERN_CHORD) return;
        s = sounding(st, s);
        if (k == 0) {
            int32_t q = clamp((int32_t)MD_CHORD_QUALITY(s.payload) + d, 0, MD_CHORD_COUNT - 1);
            s.payload = (uint16_t)((s.payload & ~(15u << 8)) | (uint32_t)q << 8);
        } else {
            uint16_t raise = MD_CHORD_RAISE(k);
            s.payload = (uint16_t)(d > 0 ? s.payload | raise : s.payload & ~raise);
        }
        (void)put_step(st, st->cursor, s);
        return;
    case ST_ROW_FLAGS: {
        static const uint8_t FLAG[3] = {MD_STEP_TIE, MD_STEP_SLIDE, MD_STEP_ACCENT};
        if (k > 2u || !s.gate) { if (!s.gate) say(st, "A REST HAS NO FLAGS"); return; }
        s.flags = (uint8_t)(d > 0 ? s.flags | FLAG[k] : s.flags & ~FLAG[k]);
        (void)put_step(st, st->cursor, s);
        return;
    }
    case ST_ROW_LOCK: {
        uint32_t n;
        const md_param_desc_t *pd;
        if (k == 0) { (void)lock_param(st, &n); st->lock_param = (uint8_t)clamp((int32_t)st->lock_param + d, 0, n ? (int32_t)n - 1 : 0); return; }
        if (!(pd = lock_param(st, &n))) { say(st, "NO PARAMETER TO LOCK"); return; }
        if (k == 2) { (void)done(st, md_edit_unlock(st->c.editor, t, pn, st->cursor)); return; }
        if (k != 1) return;
        const md_lock_t *l = lock_at(st, st->cursor);
        int32_t v;
        if (l && l->target == pd->id) v = l->value;
        else if (md_edit_param_get(st->c.editor, t, pd->id, &v)) v = pd->initial;
        v = clamp(v + d * step_of(pd), pd->min > -32768 ? pd->min : -32768, pd->max < 32767 ? pd->max : 32767);
        (void)done(st, md_edit_lock(st->c.editor, t, pn, st->cursor, pd->id, (int16_t)v));
        return;
    }
    case ST_ROW_PATTERN:
        if (k == 0) (void)done(st, md_edit_pattern(st->c.editor, t, pn, MD_PAT_LENGTH, clamp((int32_t)p->meta.length + d, 1, 64)));
        else if (k == 1) (void)done(st, md_edit_pattern(st->c.editor, t, pn, MD_PAT_SWING, clamp((int32_t)p->meta.swing + d, 50, 75)));
        else if (k == 2) (void)done(st, md_edit_pattern(st->c.editor, t, pn, MD_PAT_TRANSPOSE, clamp(p->meta.transpose + d, -48, 48)));
        else if (d) {
            int32_t m = clamp((int32_t)mode + (d > 0 ? 1 : -1), 0, 2);
            if (m != (int32_t)mode && !done(st, md_edit_mode(st->c.editor, t, pn, (uint32_t)m))) say(st, "MODE: THE PATTERN CLEARED");
        }
        if (st->cursor >= pat(st)->meta.length) st->cursor = (uint8_t)(pat(st)->meta.length - 1u);
        return;
    case ST_ROW_EDIT:
        if (k == 0) st->edit_op = (uint8_t)clamp((int32_t)st->edit_op + d, 0, N_OPS - 1);
        return;
    case ST_ROW_REC:
        if (st->rec) { say(st, "A PASS RUNS: REC ENDS IT"); return; }
        if (k == 0) st->rec_mode = (uint8_t)(d > 0);
        else if (k == 1) st->count_in = (uint8_t)clamp((int32_t)st->count_in + d, 0, 2);
        else if (k == 2) st->c.record->gate = (uint8_t)clamp((int32_t)st->c.record->gate + 5 * d, 5, 200);
        return;
    default: return;
    }
}
static void edit_op(st_t *st)
{
    md_editor_t *e = st->c.editor;
    uint32_t t = st->track, p = st->pattern[t];
    int status;
    seal(st);
    switch (st->edit_op) {
    case 0: status = md_edit_copy(e, t, p); if (!status) say(st, "COPIED"); break;
    case 1: status = md_edit_paste(e, t, p, MD_PASTE_DROP_LOCKS); if (!status) say(st, "PASTED"); break;
    case 2: status = md_edit_clear(e, t, p); if (!status) say(st, "CLEARED"); break;
    case 3: status = md_edit_half(e, t, p); if (!status) say(st, "HALVED"); break;
    case 4: status = md_edit_double(e, t, p); if (!status) say(st, "DOUBLED"); break;
    default: status = md_edit_undo(e); if (!status) say(st, "UNDONE (AGAIN: REDO)"); break;
    }
    if (status) say(st, status == MD_ERR_STATE && st->edit_op == 5 ? "NOTHING TO UNDO" : why(status));
    seal(st);
    if (st->cursor >= pat(st)->meta.length) st->cursor = (uint8_t)(pat(st)->meta.length - 1u);
}

/* ---- the sound pages ---- */
static void sound_choice(st_t *st, int32_t d)
{
    uint32_t t = st->track, now = 0, n = 0;
    md_instrument_t *const *c = st->c.choices[t];
    for (uint32_t k = 0; k < 3u; k++) if (c[k]) { if (c[k]->desc->processor.id == proj(st)->track[t].instrument) now = n; n++; }
    if (n < 2u) { say(st, "ONE INSTRUMENT HERE"); return; }
    int32_t want = clamp((int32_t)now + (d > 0 ? 1 : -1), 0, (int32_t)n - 1);
    if (want == (int32_t)now) return;
    const md_instrument_desc_t *next = NULL;
    for (uint32_t k = 0, i = 0; k < 3u; k++) if (c[k]) { if ((int32_t)i == want) next = c[k]->desc; i++; }
    const md_preset_t *pr = next->preset_count ? &next->presets[0] : NULL;
    seal(st);
    (void)done(st, md_edit_instrument(st->c.editor, t, next->processor.id, next->processor.settings_version,
                                      pr ? pr->settings : NULL, pr ? pr->settings_bytes : 0u, MD_REPLACE_CLEAR_PATTERNS));
    st->row = 0;
    seal(st);
}
static const uint8_t *sound_of(const st_t *st, uint32_t t) { return &proj(st)->sound[md_project_sound_offset(proj(st), t)]; }
/* the preset nearest the track's sound: the one with the fewest bytes different (of equals, one with the same first
 * byte: a patch number); *off the count, 0 when it is that preset */
static uint32_t preset_near(const st_t *st, const md_instrument_desc_t *id, uint32_t *off)
{
    const uint8_t *now = sound_of(st, st->track);
    uint32_t n = proj(st)->track[st->track].sound_bytes, best = 0, least = ~0u;
    for (uint32_t i = 0; i < id->preset_count; i++) {
        const md_preset_t *pr = &id->presets[i];
        uint32_t d = 0;
        for (uint32_t k = 0; k < n; k++) d += 2u * (k >= pr->settings_bytes || pr->settings[k] != now[k]) + (!k && pr->settings[0] != now[0]);
        if (d < least) { least = d; best = i; }
    }
    *off = least / 2u;
    return best;
}
static void sound_keep(st_t *st)                /* the track's sound is the one REC comes back to */
{
    const md_track_settings_t *tr = &proj(st)->track[st->track];
    uint32_t n = tr->sound_bytes > ST_SOUND_MAX ? 0u : tr->sound_bytes;
    st->kept[st->track].inst = tr->instrument;
    st->kept[st->track].n = (uint8_t)n;
    st->kept[st->track].mine_n = 0;
    memcpy(st->kept[st->track].found, sound_of(st, st->track), n);
}
static void sound_ready(st_t *st)               /* before an edit: kept, unless it is (another instrument: from its own) */
{
    const md_track_settings_t *tr = &proj(st)->track[st->track];
    if (st->kept[st->track].inst != tr->instrument || st->kept[st->track].n != tr->sound_bytes) sound_keep(st);
}
static void sound_forget(st_t *st) { for (uint32_t t = 0; t < MD_TRACKS; t++) st->kept[t].inst = 0; }
/* REC: the sound as found, or, when the track has that one, the player's own again. What the track has decides, so an
 * undo or an edit in between is taken as it is */
static void sound_swap(st_t *st)
{
    uint32_t t = st->track;
    sound_ready(st);
    uint32_t n = st->kept[t].n, own = memcmp(st->kept[t].found, sound_of(st, t), n) != 0;
    if (!own && (!st->kept[t].mine_n || !memcmp(st->kept[t].mine, st->kept[t].found, n))) { say(st, "THE SOUND AS IT WAS FOUND"); return; }
    if (own) { memcpy(st->kept[t].mine, sound_of(st, t), n); st->kept[t].mine_n = (uint8_t)n; }
    seal(st);
    int status = md_edit_sound(st->c.editor, t, proj(st)->track[t].sound_version, own ? st->kept[t].found : st->kept[t].mine, n);
    seal(st);
    if (!done(st, status)) say(st, own ? "AS IT WAS. REC: YOURS" : "YOURS AGAIN");
}
static uint32_t sound_twin(const st_t *st)      /* another track that plays the same instrument (MD_TRACKS: none) */
{
    uint32_t t = 0;
    while (t < MD_TRACKS && (t == st->track || proj(st)->track[t].instrument != proj(st)->track[st->track].instrument)) t++;
    return t;
}
static void sound_copy(st_t *st)                /* SEL + REC */
{
    uint8_t now[ST_SOUND_MAX];
    uint32_t t = sound_twin(st), n = proj(st)->track[st->track].sound_bytes;
    if (t >= MD_TRACKS || n > sizeof now) { say(st, "NO OTHER PART PLAYS THIS"); return; }
    memcpy(now, sound_of(st, st->track), n);        /* (the editor's own buffers move under an edit) */
    seal(st);
    if (!done(st, md_edit_sound(st->c.editor, t, proj(st)->track[st->track].sound_version, now, n))) say(st, t ? "SOUND COPIED TO LEAD" : "SOUND COPIED TO BASS");
    seal(st);
}
static void sound_preset(st_t *st, int32_t d)
{
    uint32_t t = st->track, off;
    const md_instrument_desc_t *id = inst_desc(st, t);
    if (!id || !id->preset_count) { say(st, "NO PRESETS"); return; }
    uint32_t near = preset_near(st, id, &off);
    int32_t want = clamp((int32_t)near + d, 0, (int32_t)id->preset_count - 1);
    if (want == (int32_t)near && !off) return;
    const md_preset_t *pr = &id->presets[want];
    sound_ready(st);
    seal(st);
    (void)done(st, md_edit_sound(st->c.editor, t, id->processor.settings_version, pr->settings, pr->settings_bytes));
    seal(st);
}

/* ---- transport, pages ---- */
static void rec_end(st_t *st, const char *what);
static void play(st_t *st)
{
    md_command_t c = {.kind = st->running ? MD_CMD_STOP : MD_CMD_START};
    if (!st->running && (st->save_now || st->load_now)) {   /* asked stopped, started before it was done */
        if (st->save_now) st->save_wait = 1;
        st->save_now = st->load_now = 0;
        say(st, st->save_wait ? "STOP TO SAVE" : "STOP TO LOAD");
    }
    if (st->running && st->entry) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; }
    if (st->running && st->rec) rec_end(st, "STOPPED: THE PASS WRITTEN");
    if (!st->running && (st->page == ST_SONG || st->arp_down)) {   /* the song, from the section edited */
        st->arp_used = 1;
        if (!proj(st)->song_count) { say(st, "NO SECTIONS: REC ADDS ONE"); return; }
        st->song_go = (uint8_t)(st->section + 1u);                /* when the song is in audio (st_draw) */
        return;
    }
    if (md_session_submit(S_(st), &c)) say(st, "THE RING IS FULL: AGAIN");
}
static void panic(st_t *st)
{
    md_command_t c = {.kind = MD_CMD_EVENT};
    c.event = (md_event_t){.kind = MD_EVENT_PANIC, .track = MD_ALL_TRACKS, .source = MD_SOURCE_NONE};
    for (uint32_t k = 0; k < ST_KEYS; k++) { st->key[k].token = 0; st->key[k].kind = ST_KEY_NONE; }
    for (uint32_t k = 0; k < 128u; k++) midi_key[k].token = 0;   /* (the panic ends them all) */
    (void)md_session_submit(S_(st), &c);
    say(st, "ALL SILENT");
}
static void go(st_t *st, uint32_t page)
{
    seal(st);
    if (st->entry && page != ST_STEPS) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; }
    if (st->rec && page != ST_STEPS) rec_end(st, "PASS ENDED");
    st->page = (uint8_t)page;
    st->row = 0;
}
static void select_track(st_t *st, uint32_t t)
{
    if (st->entry) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; }
    if (st->rec) rec_end(st, "PASS ENDED");
    st->track = (uint8_t)(t % MD_TRACKS);
    st->live_track = st->track;
    if (st->cursor >= pat(st)->meta.length) st->cursor = 0;
    st->view = (uint8_t)(st->cursor / 16u);
}
static void sound_page(st_t *st, uint32_t t)
{
    if (st->page == ST_SOUND && st->track == t && t == 3u) t = 4u;   /* LFO again: the effects box */
    go(st, ST_SOUND);
    select_track(st, t);
    sound_keep(st);
}
static void entry_toggle(st_t *st)
{
    if (st->entry) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; say(st, "STEP ENTRY OFF"); return; }
    seal(st);
    int status = md_record_entry(st->c.record, st->c.editor, st->track, st->pattern[st->track], st->cursor);
    if (done(st, status)) return;
    st->entry = 1;
    say(st, "STEP ENTRY: PLAY THE KEYS");
}
static void entry_follow(st_t *st)   /* the cursor where the recorder's went */
{
    if (!st->entry) return;
    st->cursor = st->c.record->cursor;
    st->view = (uint8_t)(st->cursor / 16u);
    if (st->c.record->rejected_count && st->c.record->rejected) {
        say(st, "NOT A CHORD IT KNOWS");
        st->c.record->rejected_count = 0;
    }
}

/* ---- a pass recorded while the band plays (REC on STEPS, running) ---- */
static md_position_t now_at(st_t *st)   /* the transport now (the snapshot read afresh: an input's own time) */
{
    md_session_snapshot_t s;
    if (!md_session_snapshot(S_(st), &s)) st->snap = s;
    return st->snap.position;
}
/* where track t's pattern had its visit 0: back from the next step by the visits to it (its index, of the
 * parity its visits have, so the swing's long and short steps fall where playback has them) */
static md_position_t origin_of(const st_t *st, uint32_t t)
{
    const md_pattern_meta_t *m = &proj(st)->bank.pattern[t][st->snap.pattern[t] & 3u].meta;
    uint32_t len = m->length ? m->length : 1u, v = st->snap.cursor[t] % len;
    if ((v & 1u) != (st->snap.odd[t] & 1u)) v += len;
    uint32_t back = (v / 2u) * 2u * md_step_straight_units(m->division) + (v & 1u) * md_step_span_units(m->division, m->swing, 0);
    md_position_t o = st->snap.next[t];
    uint32_t q = back / MD_UNITS_PER_QUARTER, u = back % MD_UNITS_PER_QUARTER;
    if (o.unit < u) { o.unit = (uint16_t)(o.unit + MD_UNITS_PER_QUARTER); q++; }
    o.unit = (uint16_t)(o.unit - u);
    o.quarter -= q;
    return o;
}
static void rec_end(st_t *st, const char *what)
{
    (void)md_record_stop(st->c.record, now_at(st));
    st->rec = 0;
    seal(st);
    say(st, what);
}
static void rec_arm(st_t *st)
{
    uint32_t t = st->track, n = st->pattern[t];
    md_position_t now = now_at(st), origin;
    seal(st);
    /* (requested is only the running launch's: stale after a stopped launch or a song's change; queued says) */
    if (st->snap.pattern[t] == n && !(st->snap.queued[t] && st->snap.requested[t] != n)) origin = origin_of(st, t);
    else {   /* another pattern plays there: this one is launched at the next bar line, its visit 0 there */
        if (done(st, md_edit_launch(st->c.editor, t, n, 0))) return;
        origin = (md_position_t){.quarter = (now.quarter / 4u + 1u) * 4u};
    }
    int status = md_record_arm(st->c.record, st->c.editor, (uint8_t)t, (uint8_t)n,
                               st->rec_mode ? MD_REC_REPLACE : MD_REC_OVERDUB, origin, now, st->count_in);
    if (done(st, status)) return;
    st->rec = 1;
    say(st, st->count_in ? "COUNT-IN: PLAY AFTER IT" : "REC FROM THE NEXT BAR");
}

/* ---- the song (ARP: SONG) ---- */
static uint32_t sec_value(uint8_t p) { return p < 4u ? p : p == MD_PATTERN_HOLD ? 4u : 5u; }   /* A..D HOLD REST */
static uint8_t sec_pattern(uint32_t v) { return (uint8_t)(v < 4u ? v : v == 4u ? MD_PATTERN_HOLD : MD_PATTERN_REST); }
static const char *sec_name(uint8_t p)
{
    static const char *const N[6] = {"A", "B", "C", "D", "HOLD", "REST"};
    return N[sec_value(p)];
}
static void song_section_clamp(st_t *st)
{
    uint32_t n = proj(st)->song_count;
    if (st->section >= n) st->section = (uint8_t)(n ? n - 1u : 0u);
}
static void song_op(st_t *st, uint32_t op)
{
    md_editor_t *e = st->c.editor;
    uint32_t n = proj(st)->song_count;
    int status;
    seal(st);
    switch (op) {
    case 0: status = md_edit_section_insert(e, n ? st->section + 1u : 0u); if (!status && n) st->section++; if (!status) say(st, n ? "ADDED: A COPY AFTER IT" : "THE FIRST SECTION"); break;
    case 1: status = md_edit_section_insert(e, n ? st->section : 0u); if (!status) say(st, "INSERTED BEFORE IT"); break;
    case 2: status = n ? md_edit_section_delete(e, st->section) : MD_ERR_RANGE; if (!status) say(st, "SECTION DELETED"); break;
    default: status = md_edit_undo(e); if (!status) say(st, "UNDONE (AGAIN: REDO)"); break;
    }
    if (status) say(st, status == MD_ERR_CAPACITY ? "32 SECTIONS: THE MOST" : status == MD_ERR_RANGE ? "NO SECTION" :
                        status == MD_ERR_STATE && op == 3u ? "NOTHING TO UNDO" : why(status));
    seal(st);
    song_section_clamp(st);
}
static void song_encoder(st_t *st, uint32_t id, int32_t d)
{
    md_editor_t *e = st->c.editor;
    const md_project_t *p = proj(st);
    uint32_t k = id >= ST_ENC_KNOB1 && id <= ST_ENC_KNOB4 ? id - ST_ENC_KNOB1 : 9u, n = p->song_count;
    if (id == ST_ENC_SELECT) { seal(st); st->section = (uint8_t)clamp((int32_t)st->section + d, 0, n ? (int32_t)n - 1 : 0); return; }
    if (st->row == ST_SONG_EDIT) {
        if (k == 0) st->song_op = (uint8_t)clamp((int32_t)st->song_op + d, 0, N_SONG_OPS - 1);
        return;
    }
    if (!n) { say(st, "NO SECTIONS: REC ADDS ONE"); return; }
    const md_section_t *s = &p->section[st->section];
    if (st->row == ST_SONG_MUTES) {
        if (id == ST_ENC_ALGORITHM) { (void)done(st, md_edit_song_loop(e, d > 0)); return; }
        if (k < 4u) (void)done(st, md_edit_section(e, st->section, MD_SEC_MUTE, d > 0 ? s->mute_mask | 1 << k : s->mute_mask & ~(1 << k)));
        return;
    }
    if (id == ST_ENC_ALGORITHM) (void)done(st, md_edit_section(e, st->section, MD_SEC_BARS, clamp((int32_t)s->bars + d, 1, 64)));
    else if (id == ST_ENC_PRESETS) (void)done(st, md_edit_section(e, st->section, MD_SEC_TRANSPOSE, clamp(s->transpose + d, -24, 24)));
    else if (k < 4u)
        (void)done(st, md_edit_section(e, st->section, MD_SEC_PATTERN + k, sec_pattern((uint32_t)clamp((int32_t)sec_value(s->pattern[k]) + d, 0, 5))));
}
static void song_key(st_t *st, uint32_t k)   /* a section: played next from the next bar line, or edited */
{
    if (k >= proj(st)->song_count) { say(st, "NO SUCH SECTION"); return; }
    seal(st);
    st->section = (uint8_t)k;
    if (!(st->running && st->snap.song_playing)) return;
    md_command_t c = {.kind = MD_CMD_SONG, .track = 1, .arg = MD_SONG_OP_LAUNCH, .value = k};
    if (md_session_submit(S_(st), &c)) say(st, "THE RING IS FULL: AGAIN");
    else say(st, "NEXT, FROM THE NEXT BAR");
}

/* ---- the project of what plays ---- */
static const md_effect_t *session_slot(const md_session_t *s, uint32_t slot)
{
    if (slot < MD_FX_SLOT_ECHO) return s->insert[slot / MD_MIX_INSERTS][slot % MD_MIX_INSERTS];
    if (slot == MD_FX_SLOT_ECHO) return s->bus[MD_MIX_BUS_ECHO];
    if (slot == MD_FX_SLOT_REVERB) return s->bus[MD_MIX_BUS_REVERB];
    return s->master;
}
static uint32_t base_row(uint32_t slot)   /* a project effect slot's row in the session's base table */
{
    if (slot < MD_FX_SLOT_ECHO) return MD_TRACKS + slot;
    if (slot == MD_FX_SLOT_ECHO) return MD_TRACKS * (1u + MD_MIX_INSERTS);
    if (slot == MD_FX_SLOT_REVERB) return MD_TRACKS * (1u + MD_MIX_INSERTS) + 1u;
    return MD_SESSION_SLOTS - 1u;
}
uint8_t st_pattern_of(const md_session_snapshot_t *snap, uint32_t t)   /* what plays: what is queued, once it lands */
{
    uint8_t n = snap->queued[t] && snap->requested[t] < MD_PATTERNS_PER_TRACK ? snap->requested[t] : snap->pattern[t];
    return n < MD_PATTERNS_PER_TRACK ? n : 0u;
}
int st_project_from(md_project_t *out, const md_project_env_t *env, const md_session_t *s, const md_session_capture_t *cap,
                    const st_sounds_t *sounds, const md_seq_bank_t *bank, const md_session_snapshot_t *snap)
{
    static uint8_t buf[MD_SETTINGS_EDIT_MAX];
    if (!out || !env || !s || !cap || !sounds || !bank || !snap) return MD_ERR_ARGUMENT;
    md_project_t *pp = out;
#define p (*pp)
    uint32_t ids[MD_TRACKS];
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_instrument_t *in = cap->choice[t] < 3u ? s->choice[t][cap->choice[t]] : NULL;
        if (!in) return MD_ERR_NOT_FOUND;
        ids[t] = in->desc->processor.id;
    }
    int status = md_project_init(&p, env, ids, 1);
    if (status) return status;
    /* the sounds: packed in track order */
    uint32_t used = 0;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_instrument_desc_t *d = s->choice[t][cap->choice[t]]->desc;
        const st_payload_t *src = &sounds->choice[t][cap->choice[t]];
        const uint8_t *data = src->data;
        uint32_t bytes = src->bytes, version = src->version;
        if (!data && d->preset_count) { data = d->presets[0].settings; bytes = d->presets[0].settings_bytes; version = d->processor.settings_version; }
        if (bytes > sizeof buf || used + bytes > MD_PROJECT_SOUND_POOL) return MD_ERR_CAPACITY;
        if (bytes) memcpy(buf, data, bytes);
        for (uint32_t i = 0; i < d->processor.param_count && i < MD_SESSION_MAX_PARAMS; i++)
            (void)md_sound_param_set(d, (uint16_t)version, buf, bytes, d->processor.params[i].id, cap->base[t][i]);   /* (a live control: not in it) */
        memcpy(&p.sound[used], buf, bytes);
        p.track[t].sound_version = (uint16_t)version;
        p.track[t].sound_bytes = (uint16_t)bytes;
        used += bytes;
        p.track[t].level = (uint16_t)cap->mix[t][MD_MIX_LEVEL - 1u];
        p.track[t].pan = (int16_t)cap->mix[t][MD_MIX_PAN - 1u];
        p.track[t].send[MD_MIX_BUS_ECHO] = (uint16_t)cap->mix[t][MD_MIX_ECHO_SEND - 1u];
        p.track[t].send[MD_MIX_BUS_REVERB] = (uint16_t)cap->mix[t][MD_MIX_REVERB_SEND - 1u];
        p.track[t].pattern = st_pattern_of(snap, t);
        p.track[t].flags = (uint8_t)((snap->mute_mask >> t & 1u ? MD_TRACK_MUTE : 0u) | (snap->solo_mask >> t & 1u ? MD_TRACK_SOLO : 0u));
    }
    for (uint32_t t = used; t < MD_PROJECT_SOUND_POOL; t++) p.sound[t] = 0;
    /* the effects, in slot order */
    used = 0;
    for (uint32_t slot = 0; slot < MD_FX_SLOTS; slot++) {
        const md_effect_t *fx = session_slot(s, slot);
        p.fx[slot] = (md_fx_slot_t){0};
        if (!fx) continue;
        const md_effect_desc_t *d = fx->desc;
        const st_payload_t *src = &sounds->slot[slot];
        if (!src->data || src->bytes > sizeof buf || used + src->bytes > MD_PROJECT_FX_POOL) return MD_ERR_CAPACITY;
        memcpy(buf, src->data, src->bytes);
        for (uint32_t i = 0; i < d->processor.param_count && i < MD_SESSION_MAX_PARAMS; i++)
            (void)md_effect_settings_set(d, src->version, buf, src->bytes, d->processor.params[i].id, cap->base[base_row(slot)][i]);
        memcpy(&p.fx_payload[used], buf, src->bytes);
        uint32_t bypassed = slot < MD_FX_SLOT_ECHO ? cap->bypass[slot / MD_MIX_INSERTS][slot % MD_MIX_INSERTS] :
                            slot == MD_FX_SLOT_MASTER ? cap->master_bypass : 0u;
        p.fx[slot] = (md_fx_slot_t){.id = d->processor.id, .version = src->version, .flags = (uint16_t)(bypassed ? MD_FX_BYPASS : 0u),
                                    .bytes = src->bytes};
        used += src->bytes;
    }
    for (uint32_t i = used; i < MD_PROJECT_FX_POOL; i++) p.fx_payload[i] = 0;
    p.bank = *bank;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {   /* PERFORM ties the lead to a new key as SLIDE whatever plays it: on an */
        if (s->choice[t][cap->choice[t]]->desc->capabilities & MD_CAP_SLIDE) continue;   /* instrument with no slide, */
        for (uint32_t n = 0; n < MD_PATTERNS_PER_TRACK; n++)                                 /* a note (PR #22 review) */
            for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++) p.bank.pattern[t][n].step[k].flags &= (uint8_t)~MD_STEP_SLIDE;
    }
    p.bpm_q8 = snap->bpm_q8;
#undef p
    return md_project_validate(out, env);
}

/* ---- storage (M5-02, decision 013): the project in the module's primary bank, stopped only ---- */
#define LOAD_ASK_MS 4000u
static uint32_t unsaved(const st_t *st) { return md_edit_revision(st->c.editor) != st->saved_rev; }
static uint32_t slots(const st_t *st) { return st->c.host->bank_load_n && st->c.host->bank_save_n ? ST_SLOTS : 1u; }
/* slot s's image into buf: 0, -1 none there, -2 there but not a whole one (its CRC, its length) */
static int slot_read(st_t *st, uint32_t s, uint8_t *buf)
{
    const st_host_t *H = st->c.host;
    if (!s) return H->bank_load && !H->bank_load(buf, MD_PROJECT_BYTES) ? 0 : -1;
    if (s >= slots(st)) return -1;
    int n = H->bank_load_n(s + ST_SLOT_BANK, buf, 0);
    if (n < 0) return -1;
    return n == (int)MD_PROJECT_BYTES && H->bank_load_n(s + ST_SLOT_BANK, buf, MD_PROJECT_BYTES) == n ? 0 : -2;
}
static void slot_scan(st_t *st, uint32_t s)
{
    uint8_t *buf = md_edit_spare(st->c.editor);   /* (free between edits) */
    int r = slot_read(st, s, buf);
    st->slot_name[s][0] = 0;
    if (!r) r = md_project_peek(buf, MD_PROJECT_BYTES, st->slot_name[s]);
    st->slot_state[s] = r == -1 ? ST_SLOT_EMPTY : r == MD_OK ? ST_SLOT_OK : r == MD_ERR_VERSION ? ST_SLOT_NEWER : ST_SLOT_BAD;
    st->banks_free = st->c.host->bank_free ? (uint8_t)st->c.host->bank_free() : 0u;
}
static void projects_open(st_t *st)
{
    if (!st->c.host->bank_load) { say(st, "NO PROJECT STORAGE HERE"); return; }
    for (uint32_t s = 0; s < slots(st); s++) slot_scan(st, s);
    st->projects_back = st->page;
    st->projects_row = st->row;
    go(st, ST_PROJECTS);
    st->pick = st->slot;
    st->load_ask = 0;
}
static void projects_close(st_t *st)
{
    st->load_ask = 0;
    go(st, st->projects_back < ST_PROJECTS ? st->projects_back : ST_LIVE);
    st->row = st->projects_row;
}
/* asked again within LOAD_ASK_MS: a question answered by the same press on the same slot */
static int asked(st_t *st, uint32_t kind, uint32_t now, const char *q)
{
    if (st->load_ask == kind && st->ask_slot == st->pick && now - st->load_ask_t < LOAD_ASK_MS) { st->load_ask = 0; return 1; }
    st->load_ask = (uint8_t)kind;
    st->ask_slot = st->pick;
    st->load_ask_t = now;
    say(st, q);
    return 0;
}
static void slot_line(char *t, const st_t *st, uint32_t s)   /* "3 OXYGENE" */
{
    char *q = put_u(t, s + 1u);
    *q++ = ' ';
    *q = 0;
    uint32_t k = st->slot_state[s];
    put_upper(q, k == ST_SLOT_EMPTY ? "(EMPTY)" : k == ST_SLOT_NEWER ? "(NEWER ORRERY)" : k == ST_SLOT_BAD ? "(DAMAGED)" :
                 st->slot_name[s][0] ? st->slot_name[s] : "(NO NAME)", 20);
}
static void save_ask(st_t *st, uint32_t s)
{
    if (!st->c.host->bank_save) { say(st, "NO PROJECT STORAGE HERE"); return; }
    if (st->rec || st->entry) { say(st, "END THE PASS, THEN SAVE"); return; }
    st->io_slot = (uint8_t)s;
    if (st->running) { st->save_wait = 1; say(st, "STOP TO SAVE"); return; }
    st->save_now = 1;                    /* this frame says it, the next saves (the save holds the loop ~0.1 s) */
    say(st, "SAVING");
}
static void load_ask(st_t *st, uint32_t now, uint32_t s)
{
    if (!st->c.host->bank_load) { say(st, "NO PROJECT STORAGE HERE"); return; }
    if (st->running || st->rec || st->entry) { say(st, "STOP TO LOAD"); return; }
    if (st->slot_state[s] == ST_SLOT_EMPTY) { say(st, "NOTHING SAVED THERE"); return; }
    if (unsaved(st) && !asked(st, ST_ASK_LOAD, now, "UNSAVED: REC AGAIN TO LOAD")) return;
    st->load_ask = 0;
    st->io_slot = (uint8_t)s;
    st->save_wait = 0;
    st->load_now = 1;
    say(st, "LOADING");
}
/* stopped now, as audio last said and nothing of ours to start it on the way (a save or load done then would erase
 * the flash under a playing band: the dock's erase holds the interrupts) */
static int stopped_now(st_t *st)
{
    md_session_snapshot_t n;
    if (md_session_snapshot(S_(st), &n)) return 0;
    st->snap = n;
    st->running = n.running;
    return !n.running && !st->rec && !st->entry && !st->song_go;
}
static void save_do(st_t *st)
{
    const uint8_t *image;
    if (!stopped_now(st)) { st->save_wait = 1; say(st, "STOP TO SAVE"); return; }
    seal(st);
    int status = md_edit_image(st->c.editor, &image);
    if (status) { say(st, "NOT SAVED: NOT VALID"); return; }
    uint32_t s = st->io_slot;
    if (s >= slots(st)) s = 0;
    if (s ? st->c.host->bank_save_n(s + ST_SLOT_BANK, image, MD_PROJECT_BYTES) : st->c.host->bank_save(image, MD_PROJECT_BYTES)) {
        say(st, s && st->slot_state[s] == ST_SLOT_EMPTY ? "NOT SAVED: THE DOCK IS FULL" : "NOT SAVED: SAVE AGAIN");
        return;                                         /* dirty stays */
    }
    st->slot = (uint8_t)s;
    if (st->c.host->bank_free) st->banks_free = (uint8_t)st->c.host->bank_free();
    st->slot_state[s] = ST_SLOT_OK;
    memcpy(st->slot_name[s], proj(st)->name, sizeof st->slot_name[s]);
    st->slot_name[s][MD_PROJECT_NAME_BYTES - 1u] = 0;
    st->saved_rev = md_edit_revision(st->c.editor);
    memcpy(st->macro_saved, proj(st)->macro, sizeof st->macro_saved);   /* REC on LIVE comes back to these */
    say(st, "SAVED");
}
static void load_do(st_t *st)
{
    md_editor_t *e = st->c.editor;
    if (!stopped_now(st)) { say(st, "STOP TO LOAD"); return; }
    seal(st);
    uint8_t *buf = md_edit_load_buffer(e);
    if (!buf) { say(st, "NOT LOADED: AGAIN"); return; }
    uint32_t s = st->io_slot < slots(st) ? st->io_slot : 0u;
    if (slot_read(st, s, buf)) { say(st, "NONE SAVED (OR DAMAGED)"); return; }   /* none, or its CRC */
    int status = md_edit_load(e, MD_PROJECT_BYTES);
    if (status == ST_ERR_BUDGET && st->c.budget && st->c.budget->why) { say(st, st->c.budget->why); return; }
    if (status == MD_ERR_VERSION) { say(st, "SAVED BY A NEWER ORRERY"); return; }
    if (status) { say(st, "SAVED ONE DAMAGED: KEPT"); return; }
    st->slot = (uint8_t)s;
    st->saved_rev = md_edit_revision(e);
    memcpy(st->macro_saved, proj(st)->macro, sizeof st->macro_saved);
    for (uint32_t t = 0; t < MD_TRACKS; t++) st->pattern[t] = proj(st)->track[t].pattern;
    song_section_clamp(st);
    sound_forget(st);
    say(st, "LOADED: UNDO GOES BACK");
}

static void erase(st_t *st, uint32_t now)
{
    uint32_t s = st->pick;
    if (!s) { say(st, "SLOT 1 STAYS: SAVE OVER IT"); return; }
    if (st->slot_state[s] == ST_SLOT_EMPTY) { say(st, "EMPTY ALREADY"); return; }
    if (st->running || st->rec || st->entry) { say(st, "STOP TO ERASE"); return; }
    if (!asked(st, ST_ASK_ERASE, now, "ERASE IT? SEL+REC AGAIN")) return;
    if (!stopped_now(st)) { say(st, "STOP TO ERASE"); return; }
    seal(st);
    if (st->c.host->bank_save_n(s + ST_SLOT_BANK, md_edit_spare(st->c.editor), 0)) { say(st, "NOT ERASED: AGAIN"); return; }
    slot_scan(st, s);
    if (s == st->slot) st->saved_rev = md_edit_revision(st->c.editor) - 1u;   /* (saved nowhere now: the * shows) */
    say(st, "ERASED: ITS BANK IS FREE");
}
/* the name's letter at name_at, one of NAME_SET (a name in another alphabet is first spaces there) */
static const char NAME_SET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.";
static void name_turn(st_t *st, int32_t d)
{
    char n[MD_PROJECT_NAME_BYTES];
    const char *o = proj(st)->name;
    uint32_t len = 0, at = st->name_at, k = 0, set = sizeof NAME_SET - 1u;
    for (uint32_t i = 0; i < MD_PROJECT_NAME_BYTES - 1u && o[i]; i++)
        if ((uint8_t)o[i] < 0x80u) n[len++] = o[i];
        else if ((uint8_t)o[i] >= 0xc0u) n[len++] = ' ';   /* (a letter's lead byte: one space; the rest dropped) */
    n[len] = 0;
    while (len <= at) n[len++] = ' ';
    n[len] = 0;
    while (k < set && NAME_SET[k] != (n[at] >= 'a' && n[at] <= 'z' ? n[at] - 32 : n[at])) k++;
    if (k == set) k = 0;
    n[at] = NAME_SET[(uint32_t)(((int32_t)k + d) % (int32_t)set + (int32_t)set) % set];
    while (len && n[len - 1u] == ' ') n[--len] = 0;     /* (no trailing spaces) */
    if (md_edit_name(st->c.editor, n)) say(st, "NAME: NOT IN THIS ALPHABET");
}

void st_init(st_t *st, const st_config_t *config)
{
    memset(st, 0, sizeof *st);
    st->c = *config;
    st->page = ST_LIVE;
    st->back = ST_STEPS;
    st->oct = 3;
    for (uint32_t t = 0; t < MD_TRACKS; t++) st->last[t] = (md_step_t){.payload = 60, .velocity = 100, .gate = 75, .probability = 100};
    for (uint32_t t = 0; t < MD_TRACKS; t++) st->pattern[t] = proj(st)->track[t].pattern;
    memset(st->led_sent, 0xff, sizeof st->led_sent);
    memset(st->pad_sent, 0xff, sizeof st->pad_sent);
    memset(st->xbtn_sent, 0xff, sizeof st->xbtn_sent);
    st->saved_rev = md_edit_revision(st->c.editor);   /* as made: nothing to lose yet */
    memcpy(st->macro_saved, proj(st)->macro, sizeof st->macro_saved);
}
void st_enter(st_t *st)
{
    st->cleared = 0;
    if (!md_session_snapshot(S_(st), &st->snap))   /* each track's pages on the pattern that plays */
        for (uint32_t t = 0; t < MD_TRACKS; t++) st->pattern[t] = st_pattern_of(&st->snap, t);
    memset(st->led_sent, 0xff, sizeof st->led_sent);
    memset(st->pad_sent, 0xff, sizeof st->pad_sent);
    memset(st->xbtn_sent, 0xff, sizeof st->xbtn_sent);
    st->sel_down = st->fx_down = st->home_down = st->oct_up_down = st->arp_down = 0;
    sound_forget(st);
    song_section_clamp(st);
    for (uint32_t k = 0; k < ST_KEYS; k++) st->key[k].kind = ST_KEY_NONE, st->key[k].token = 0;
}
void st_leave(st_t *st)
{
    for (uint32_t k = 0; k < ST_KEYS; k++) { live_off(st, k); st->key[k].kind = ST_KEY_NONE; }
    if (st->entry) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; }
    if (st->rec) rec_end(st, "");
    st->song_go = 0;
    st->save_wait = st->save_now = st->load_now = st->load_ask = 0;
    (void)md_session_submit(S_(st), &(md_command_t){.kind = MD_CMD_SONG, .arg = MD_SONG_OP_OFF});
    (void)md_session_submit(S_(st), &(md_command_t){.kind = MD_CMD_EVENT, .event = {.kind = MD_EVENT_SOURCE_RELEASE,
        .track = MD_ALL_TRACKS, .source = MD_SOURCE_PANEL}});
    for (uint32_t k = 0; k < 128u; k++)
        if (midi_key[k].token) { (void)md_session_note_off(S_(st), midi_key[k].track, MD_SOURCE_MIDI_BASE, midi_key[k].token); midi_key[k].token = 0; }
    if (st->c.smk & 2u)                                 /* the pads idle again: PERFORM lights its own */
        for (uint32_t i = 0; i < 8u; i++) if (st->pad_sent[i]) { st->c.host->led(ST_LED_PAD(i), 0); st->pad_sent[i] = 0; }
    seal(st);
}

/* ---- keys ---- */
static void key_down(st_t *st, uint32_t k, int32_t vel)
{
    if (k >= ST_KEYS) return;
    live_off(st, k);                                    /* (a press without its release: the note it left) */
    st->key[k].kind = ST_KEY_NONE;
    if (st->sel_down) {                                 /* the modifier map */
        st->sel_used = 1;
        st->key[k].kind = ST_KEY_MOD;
        const md_project_t *p = proj(st);
        if (k < 5u) (void)done(st, md_edit_mute(st->c.editor, k, !(p->track[k].flags & MD_TRACK_MUTE)));
        else if (k < 10u) (void)done(st, md_edit_solo(st->c.editor, k - 5u, !(p->track[k - 5u].flags & MD_TRACK_SOLO)));
        else if (k < 26u) {
            uint32_t t = (k - 10u) / 4u, n = (k - 10u) % 4u;
            if (st->rec && t == st->c.record->track) rec_end(st, "PASS ENDED: A LAUNCH");
            if (!done(st, md_edit_launch(st->c.editor, t, n, 0))) st->pattern[t] = (uint8_t)n;
        }
        return;
    }
    if (st->entry || st->rec) {                         /* step entry or a pass: the note and its sound */
        int32_t note = key_note(st, k, st->track);
        live_on(st, k, st->track, note, (uint8_t)vel, ST_KEY_ENTRY);
        if (note >= 0) (void)done(st, md_record_note_on(st->c.record, MD_SOURCE_PANEL, (uint8_t)note, vel ? (uint8_t)vel : 100, now_at(st)));
        return;
    }
    if (st->page == ST_SONG && k < 16u) { st->key[k].kind = ST_KEY_STEP; song_key(st, k); return; }
    if (st->page == ST_STEPS && k < 16u) { st->key[k].kind = ST_KEY_STEP; step_key(st, st->view * 16u + k); return; }
    live_on(st, k, st->live_track, key_note(st, k, st->live_track), (uint8_t)vel, ST_KEY_NOTE);
}
static void key_up(st_t *st, uint32_t k)
{
    if (k >= ST_KEYS) return;
    if (st->key[k].kind == ST_KEY_ENTRY && (st->entry || st->rec)) {
        (void)done(st, md_record_note_off(st->c.record, MD_SOURCE_PANEL, st->key[k].key, now_at(st)));
        entry_follow(st);
    }
    live_off(st, k);
    st->key[k].kind = ST_KEY_NONE;
}
void st_midi_note(st_t *st, uint8_t key, uint8_t velocity)
{
    uint32_t t = st->entry || st->rec ? st->track : st->live_track;
    key &= 127u;
    if (midi_key[key].token) {
        (void)md_session_note_off(S_(st), midi_key[key].track, MD_SOURCE_MIDI_BASE, midi_key[key].token);
        midi_key[key].token = 0;
    }
    if (velocity && live_room(st, t, key)) {
        midi_key[key].track = (uint8_t)t;
        (void)md_session_note_on(S_(st), (uint8_t)t, MD_SOURCE_MIDI_BASE, key, velocity, 0, &midi_key[key].token);
    }
    if (!st->entry && !st->rec) return;
    if (velocity) (void)done(st, md_record_note_on(st->c.record, MD_SOURCE_MIDI_BASE, key, velocity, now_at(st)));
    else { (void)done(st, md_record_note_off(st->c.record, MD_SOURCE_MIDI_BASE, key, now_at(st))); entry_follow(st); }
}

/* ---- an SMK-37 (M4-07): its pads and faders ---- */
void st_pad(st_t *st, uint32_t pad, uint8_t velocity)
{
    if (pad >= ST_PADS || !velocity) return;           /* (they act on the hit) */
    st->load_ask = 0;                                   /* a question is asked of the next press: a pad is one */
    if (st->page == ST_STEPS && (st->entry || st->rec)) { say(st, "PADS WAIT FOR THE PASS"); return; }   /* (its keys
                                                        * are its notes; an edit now would join its undo) */
    if (st->page == ST_STEPS) { step_key(st, st->view * 16u + pad); return; }
    if (st->page == ST_SONG) { song_key(st, pad); return; }
    md_editor_t *e = st->c.editor;
    const md_project_t *p = proj(st);
    uint32_t t = st->track;
    seal(st);
    if (pad < 5u) (void)done(st, md_edit_mute(e, pad, !(p->track[pad].flags & MD_TRACK_MUTE)));
    else if (pad == 5u) {                               /* everyone back: no mute, no solo */
        for (uint32_t k = 0; k < MD_TRACKS; k++) {   /* (the project fetched afresh: an edit moves it) */
            if (proj(st)->track[k].flags & MD_TRACK_MUTE) (void)done(st, md_edit_mute(e, k, 0));
            if (proj(st)->track[k].flags & MD_TRACK_SOLO) (void)done(st, md_edit_solo(e, k, 0));
        }
    } else if (pad == 6u) { if (!done(st, md_edit_undo(e))) say(st, "UNDONE (AGAIN: REDO)"); }
    else if (pad == 7u) play(st);
    else if (pad < 12u) {
        if (st->rec && t == st->c.record->track) rec_end(st, "PASS ENDED: A LAUNCH");
        if (!done(st, md_edit_launch(e, t, pad - 8u, 0))) st->pattern[t] = (uint8_t)(pad - 8u);
    } else if (pad == 12u) (void)done(st, md_edit_solo(e, t, !(p->track[t].flags & MD_TRACK_SOLO)));
    else if (pad < 15u) select_track(st, t + (pad == 13u ? MD_TRACKS - 1u : 1u));
    else { go(st, ST_STEPS); select_track(st, t); }    /* the edited track's steps: the pads are its steps there */
    seal(st);
}
#define FADER_MOVE_MS 600u                              /* a fader still a while: the next touch is another move */
void st_fader(st_t *st, uint32_t fader, uint32_t value)   /* one move: one undo */
{
    static const uint8_t TRACK[4] = {2, 0, 3, 4};       /* strings, bass, drums, the effects box (PERFORM's) */
    static uint8_t last = 0xffu;
    static uint32_t last_t;
    if (fader >= 4u) return;
    if (st->entry || st->rec) { say(st, "FADERS WAIT FOR THE PASS"); return; }   /* (it would join the pass's undo) */
    uint32_t now = st->c.host->ms();
    if (fader != last || now - last_t > FADER_MOVE_MS) seal(st);
    last = (uint8_t)fader;
    last_t = now;
    (void)done(st, md_edit_mix(st->c.editor, TRACK[fader], MD_MIX_LEVEL, (int32_t)((value & 127u) * 32767u / 127u)));
}

/* ---- encoders ---- */
static uint32_t page_rows(const st_t *st)
{
    switch (st->page) {
    case ST_SOUND: { const md_instrument_desc_t *d = inst_desc(st, st->track); return rows_of(d ? &d->processor : NULL); }
    case ST_INSERTS: { const md_effect_desc_t *d = fx_desc(st, MD_FX_SLOT_INSERT(st->track, st->ins_slot)); return rows_of(d ? &d->processor : NULL); }
    case ST_RETURNS: { const md_effect_desc_t *d = fx_desc(st, st->bus ? MD_FX_SLOT_REVERB : MD_FX_SLOT_ECHO); return rows_of(d ? &d->processor : NULL) + 1u; }
    case ST_SONG: return ST_SONG_ROWS;
    default: return 1u;
    }
}
static int step_row_used(const st_t *st, uint32_t row) { return row != ST_ROW_CHORD || pat(st)->meta.mode == MD_PATTERN_CHORD; }
static void next_row(st_t *st)
{
    seal(st);
    if (st->page == ST_STEPS) {
        do st->step_row = (uint8_t)((st->step_row + 1u) % ST_STEP_ROWS); while (!step_row_used(st, st->step_row));
        return;
    }
    st->row = (uint8_t)((st->row + 1u) % page_rows(st));
}
static void encoder(st_t *st, uint32_t id, int32_t d)
{
    if (!d) return;
    md_editor_t *e = st->c.editor;
    const md_project_t *p = proj(st);
    if (st->fx_down && (id == ST_ENC_KNOB1 || id == ST_ENC_KNOB2)) {   /* the master sweep from any page */
        st->fx_used = 1;
        const md_effect_desc_t *m = fx_desc(st, MD_FX_SLOT_MASTER);
        if (!m) { say(st, "NO MASTER FILTER"); return; }
        if (p->fx[MD_FX_SLOT_MASTER].flags & MD_FX_BYPASS) (void)md_edit_bypass(e, MD_FX_SLOT_MASTER, 0);
        turn_param(st, &m->processor, id == ST_ENC_KNOB1 ? 1u : 2u, st->track, MD_TARGET_MASTER_FILTER, d);
        return;
    }
    uint32_t k = id >= ST_ENC_KNOB1 && id <= ST_ENC_KNOB4 ? id - ST_ENC_KNOB1 : 9u;
    switch (st->page) {
    case ST_PROJECTS:
        if (id == ST_ENC_SELECT || id == ST_ENC_PRESETS) { st->pick = (uint8_t)clamp((int32_t)st->pick + d, 0, (int32_t)slots(st) - 1); st->load_ask = 0; }
        else if (k == 0u) st->name_at = (uint8_t)clamp((int32_t)st->name_at + d, 0, MD_PROJECT_NAME_BYTES - 2);
        else if (k == 1u) name_turn(st, d);
        return;
    case ST_SOUND: {
        const md_instrument_desc_t *idesc = inst_desc(st, st->track);
        if (id == ST_ENC_SELECT) { seal(st); st->row = (uint8_t)clamp((int32_t)st->row + d, 0, (int32_t)page_rows(st) - 1); }
        else if (id == ST_ENC_ALGORITHM) sound_choice(st, d);
        else if (id == ST_ENC_PRESETS) sound_preset(st, d);
        else if (k < 4u && idesc) {
            sound_ready(st);
            turn_param(st, &idesc->processor, row_param(&idesc->processor, st->row, k), st->track, MD_TARGET_INSTRUMENT, d);
        }
        return;
    }
    case ST_STEPS:
        if (id == ST_ENC_SELECT) {
            seal(st);
            int32_t len = pat(st)->meta.length;
            st->cursor = (uint8_t)((((int32_t)st->cursor + d) % len + len) % len);
            st->view = (uint8_t)(st->cursor / 16u);
            if (st->entry) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; entry_toggle(st); }
        } else if (id == ST_ENC_ALGORITHM)
            (void)done(st, md_edit_pattern(e, st->track, st->pattern[st->track], MD_PAT_DIVISION, clamp((int32_t)pat(st)->meta.division + d, 0, MD_DIV_8TH_T)));
        else if (id == ST_ENC_PRESETS) {
            seal(st);
            if (st->entry) { (void)md_record_stop(st->c.record, st->snap.position); st->entry = 0; }
            if (st->rec) rec_end(st, "PASS ENDED");
            st->pattern[st->track] = (uint8_t)clamp((int32_t)st->pattern[st->track] + d, 0, MD_PATTERNS_PER_TRACK - 1);
            if (st->cursor >= pat(st)->meta.length) st->cursor = 0;
            st->view = (uint8_t)(st->cursor / 16u);
        } else if (k < 4u) steps_knob(st, k, d);
        return;
    case ST_SONG: song_encoder(st, id, d); return;
    case ST_LIVE:
        if (id == ST_ENC_SELECT) { st->live_track = (uint8_t)clamp((int32_t)st->live_track + d, 0, MD_TRACKS - 1); return; }
        if (id == ST_ENC_ALGORITHM) {
            int32_t bpm = clamp((int32_t)(p->bpm_q8 / 256u) + d, 40, 240);
            (void)done(st, md_edit_tempo(e, (uint16_t)(bpm * 256)));
            return;
        }
        if (id == ST_ENC_PRESETS) {                   /* the track SELECT picks: its level */
            k = st->live_track;
            (void)done(st, md_edit_mix(e, k, MD_MIX_LEVEL, clamp((int32_t)p->track[k].level + d * 328, 0, 32767)));
        } else if (k < MD_MACROS)                     /* the four macros, five a click as PERFORM's */
            (void)done(st, md_edit_macro(e, k, clamp((int32_t)p->macro[k] + 5 * d, -MD_MACRO_MAX, MD_MACRO_MAX)));
        return;
    case ST_MIX:
        if (id == ST_ENC_SELECT) { seal(st); select_track(st, (uint32_t)clamp((int32_t)st->track + d, 0, MD_TRACKS - 1)); return; }
        if (k < 4u) {
            const md_param_desc_t *pd = &md_mixer_track_params[k];
            int32_t v;
            if (md_edit_param_get(e, st->track, (uint16_t)(MD_TARGET_MIXER | pd->id), &v)) return;
            (void)done(st, md_edit_mix(e, st->track, pd->id, clamp(v + d * 328, pd->min, pd->max)));
        }
        return;
    case ST_INSERTS: {
        uint32_t slot = MD_FX_SLOT_INSERT(st->track, st->ins_slot);
        const md_effect_desc_t *fd = fx_desc(st, slot);
        if (id == ST_ENC_SELECT) { seal(st); select_track(st, (uint32_t)clamp((int32_t)st->track + d, 0, MD_TRACKS - 1)); st->row = 0; }
        else if (id == ST_ENC_ALGORITHM) { seal(st); st->ins_slot = (uint8_t)clamp((int32_t)st->ins_slot + d, 0, MD_MIX_INSERTS - 1); st->row = 0; }
        else if (id == ST_ENC_PRESETS) {
            if (!fd) { say(st, "NONE: THE GRAPH IS FIXED"); return; }
            (void)done(st, md_edit_bypass(e, slot, d < 0));
        } else if (k < 4u) {
            if (!fd) { say(st, "NONE: THE GRAPH IS FIXED"); return; }
            turn_param(st, &fd->processor, st->row * 4u + k, st->track, st->ins_slot ? MD_TARGET_INSERT_2 : MD_TARGET_INSERT_1, d);
        }
        return;
    }
    case ST_RETURNS: {
        uint32_t slot = st->bus ? MD_FX_SLOT_REVERB : MD_FX_SLOT_ECHO;
        const md_effect_desc_t *fd = fx_desc(st, slot);
        uint32_t rows = page_rows(st);
        if (id == ST_ENC_SELECT) { seal(st); st->bus = (uint8_t)clamp((int32_t)st->bus + d, 0, 1); st->row = 0; return; }
        if (st->row == rows - 1u) {                    /* the sends to it */
            if (id == ST_ENC_PRESETS) k = 4u;
            if (k >= MD_TRACKS) return;
            uint32_t param = st->bus ? MD_MIX_REVERB_SEND : MD_MIX_ECHO_SEND;
            (void)done(st, md_edit_mix(e, k, param, clamp((int32_t)p->track[k].send[st->bus] + d * 328, 0, 32767)));
            return;
        }
        if (k < 4u && fd) turn_param(st, &fd->processor, st->row * 4u + k, st->track, st->bus ? MD_TARGET_REVERB : MD_TARGET_ECHO, d);
        return;
    }
    case ST_MASTER: {
        const md_effect_desc_t *m = fx_desc(st, MD_FX_SLOT_MASTER);
        if (!m) { say(st, "NO MASTER FILTER"); return; }
        if (id == ST_ENC_PRESETS) { (void)done(st, md_edit_bypass(e, MD_FX_SLOT_MASTER, d < 0)); return; }
        if (k < 3u) {
            static const uint8_t ORDER[3] = {1, 2, 0};   /* cutoff, resonance, type (the descriptor's 0) */
            turn_param(st, &m->processor, ORDER[k], st->track, MD_TARGET_MASTER_FILTER, d);
        }
        return;
    }
    default: return;
    }
}

int st_ui(st_t *st, uint32_t kind, uint32_t id, int32_t arg)
{
    uint32_t now = st->c.host->ms();
    if (st->arp_down && !((kind == ST_EV_BTN_DOWN || kind == ST_EV_BTN_UP) && id == ST_BTN_ARP) && kind != ST_EV_KEY_UP)
        st->arp_used = 1;                                /* ARP held with another control: no SONG on its release */
    switch (kind) {
    case ST_EV_KEY_DOWN: key_down(st, id, arg); return 0;
    case ST_EV_KEY_UP: key_up(st, id); return 0;
    case ST_EV_ENC: encoder(st, id, arg); return 0;
    case ST_EV_BTN_DOWN:
        if (st->home_down && id != ST_BTN_HOME) st->home_used = 1;   /* a chord with HOME is not HOME's press */
        if (id != ST_BTN_SAVE && id != ST_BTN_SEL && id != ST_BTN_REC) st->load_ask = 0;   /* a question: asked of the next press */
        switch (id) {
        case ST_BTN_HOME: st->home_down = 1; st->home_used = 0; st->home_t = now; return 0;
        case ST_BTN_PLAY: if (st->home_down) panic(st); else play(st); return 0;
        case ST_BTN_EDIT: sound_page(st, 2); return 0;
        case ST_BTN_GLO: sound_page(st, 1); return 0;
        case ST_BTN_ENV: sound_page(st, 0); return 0;
        case ST_BTN_LFO: sound_page(st, 3); return 0;
        case ST_BTN_SEQ:
            if (st->page == ST_STEPS) select_track(st, st->track + 1u);
            else { go(st, ST_STEPS); select_track(st, st->track); }
            seal(st);
            return 0;
        case ST_BTN_FX: st->fx_down = 1; st->fx_used = 0; return 0;
        case ST_BTN_SEL: st->sel_down = 1; st->sel_used = st->sel_live = 0; st->sel_t = now ? now : 1; return 0;
        case ST_BTN_REC:
            if (st->page == ST_PROJECTS) {
                if (st->sel_down) { st->sel_used = 1; erase(st, now); }
                else load_ask(st, now, st->pick);
                return 0;
            }
            if (st->page == ST_SOUND || (st->sel_down && st->sel_live && st->page == ST_LIVE)) {   /* (SEL held opened LIVE) */
                if (st->sel_down) { st->sel_used = 1; sound_copy(st); } else sound_swap(st);
                return 0;
            }
            if (st->page == ST_SONG) { song_op(st, st->row == ST_SONG_EDIT ? st->song_op : 0u); return 0; }
            if (st->page == ST_LIVE) {                  /* the macros back to what was saved (or made) */
                for (uint32_t k = 0; k < MD_MACROS; k++) (void)md_edit_macro(st->c.editor, k, st->macro_saved[k]);
                say(st, "MACROS AS SAVED");
                return 0;
            }
            if (st->page != ST_STEPS) { say(st, "REC: STEPS, SONG OR SOUND"); return 0; }
            if (st->rec) { rec_end(st, "PASS WRITTEN: EDIT ROW UNDO"); return 0; }
            if (st->step_row == ST_ROW_EDIT && !st->entry) edit_op(st);
            else if (st->running && !st->entry) rec_arm(st);
            else entry_toggle(st);
            return 0;
        case ST_BTN_ARP:
            if (st->entry) { (void)done(st, md_record_rest(st->c.record)); entry_follow(st); return 0; }
            st->arp_down = 1; st->arp_used = 0;
            return 0;
        case ST_BTN_SAVE:
            if (st->sel_down) { st->sel_used = 1; if (st->page == ST_PROJECTS) projects_close(st); else projects_open(st); }
            else if (st->page != ST_PROJECTS) save_ask(st, st->slot);
            else if (st->pick == st->slot || st->slot_state[st->pick] == ST_SLOT_EMPTY ||
                     asked(st, ST_ASK_OVERWRITE, now, "SAVE OVER IT? SAVE AGAIN")) save_ask(st, st->pick);
            return 0;
        case ST_BTN_LEFT: case ST_BTN_RIGHT: encoder(st, ST_ENC_SELECT, id == ST_BTN_LEFT ? -1 : 1); return 0;
        case ST_BTN_KNOB_BANK:
            if (st->page == ST_LIVE) go(st, st->back);
            else { st->back = st->page; go(st, ST_LIVE); }
            return 0;
        case ST_BTN_OCT_DOWN:
            if (st->entry) { seal(st); (void)done(st, md_edit_undo(st->c.editor)); return 0; }
            if (st->page == ST_STEPS) { if (st->view) st->view--; else say(st, "THE FIRST SIXTEEN"); return 0; }
            if (st->oct > 1u) st->oct--;
            return 0;
        case ST_BTN_OCT_UP:
            if (st->entry) { (void)done(st, md_record_tie(st->c.record)); entry_follow(st); return 0; }
            if (st->page == ST_STEPS) {
                if ((st->view + 1u) * 16u < pat(st)->meta.length) st->view++; else say(st, "THE LAST SIXTEEN");
                return 0;
            }
            if (st->oct < 6u) st->oct++;
            return 0;
        default: return 0;
        }
    case ST_EV_BTN_UP:
        switch (id) {
        case ST_BTN_HOME: {
            int leave = st->home_down && !st->home_used;
            st->home_down = 0;
            return leave;
        }
        case ST_BTN_SEL:
            if (st->sel_down && !st->sel_used) {
                if (st->page == ST_PROJECTS) projects_close(st);
                else if (st->page == ST_LIVE) go(st, st->back);
                else next_row(st);
            }
            st->sel_down = 0;
            return 0;
        case ST_BTN_ARP:
            if (st->arp_down && !st->arp_used) { go(st, ST_SONG); song_section_clamp(st); }
            st->arp_down = 0;
            return 0;
        case ST_BTN_FX:
            if (st->fx_down && !st->fx_used) {
                uint32_t pg = st->page >= ST_MIX && st->page <= ST_MASTER ? (st->page == ST_MASTER ? ST_MIX : st->page + 1u) : ST_MIX;
                go(st, pg);
            }
            st->fx_down = 0;
            return 0;
        default: return 0;
        }
    default: return 0;
    }
}

/* ---- the screen ---- */
static void head(st_t *st)
{
    char t[32], *q;
    const md_project_t *p = proj(st);
    block(B_HEAD1);
    q = put_s(t, "STUDIO ");
    q = put_s(q, st->page == ST_SOUND || st->page == ST_STEPS ? TRACK_NAME[st->track] : PAGE_NAME[st->page]);
    if (st->page == ST_SOUND) put_s(q, " SOUND");
    else if (st->page == ST_STEPS) { q = put_s(q, " "); *q++ = (char)('A' + st->pattern[st->track]); *q = 0; }
    text(st, 4, 2, 150, t, C_ACC);
    q = t;
    if (unsaved(st)) *q++ = '*';
    q = put_u(q, p->bpm_q8 / 256u);
    uint32_t state = st->rec ? st->c.record->state : 0u;
    put_s(q, state == MD_REC_COUNT_IN ? " COUNT" : state >= MD_REC_PASS ? " REC" : st->rec ? " ARMED" :
             st->entry ? " ENTRY" : st->running ? " RUN" : " BPM");
    text(st, 150, 2, 86, t, st->rec || st->entry ? C_RED : st->running ? C_ACC : C_GREY);
    block(B_HEAD2);
    if (st->msg_t && st->c.host->ms() - st->msg_t < MSG_MS) { text(st, 4, 24, 232, st->msg, C_CREAM); return; }
    st->msg_t = 0;
    if (st->running && st->snap.song_playing) {   /* the song: its section, bar, and what comes next */
        q = put_s(t, "SECTION ");
        q = put_u(q, st->snap.song_current + 1u);
        q = put_s(q, " BAR ");
        q = put_u(q, st->snap.song_bar + 1u);
        q = put_s(q, "/");
        q = put_u(q, st->snap.song_bars);
        if (st->snap.song_next == MD_SONG_NONE) put_s(q, "  END");
        else { q = put_s(q, st->snap.song_launched ? "  NEXT! " : "  NEXT "); put_u(q, st->snap.song_next + 1u); }
        text(st, 4, 24, 232, t, C_CREAM);
        return;
    }
    /* bar and beat; the edited track's pattern, and what it is going to */
    uint32_t qn = st->snap.position.quarter;
    q = put_s(t, "BAR ");
    q = put_u(q, qn / 4u + 1u);
    q = put_s(q, ".");
    q = put_u(q, qn % 4u + 1u);
    q = put_s(q, " ");
    q = put_s(q, TRACK_NAME[st->live_track]);
    q = put_s(q, " ");
    *q++ = (char)('A' + (st->snap.pattern[st->live_track] & 3u));
    if (st->snap.requested[st->live_track] != st->snap.pattern[st->live_track] && st->snap.requested[st->live_track] < 4u) {
        q = put_s(q, ">"); *q++ = (char)('A' + st->snap.requested[st->live_track]);
    }
    *q = 0;
    text(st, 4, 24, 150, t, C_CREAM);
    text(st, 160, 24, 76, md_edit_can_undo(st->c.editor) ? "EDITED" : "", C_GREY);
}
static void steps_body(st_t *st)
{
    const md_seq_pattern_t *p = pat(st);
    const md_step_t s = cur_step(st);
    char a[12], b[12], c[12], d[12];
    uint32_t mode = p->meta.mode;
    switch (st->step_row) {
    case ST_ROW_NOTE:
        if (mode == MD_PATTERN_DRUM) {
            const md_instrument_desc_t *id = inst_desc(st, st->track);
            const char *vn = id && st->drum_voice < id->drum_voice_count ? id->drum_voices[st->drum_voice].name : "?";
            put_upper(a, vn, 7);
            knob(st, 0, "VOICE", a, 0, C_WHITE);
            knob(st, 1, "HIT", s.gate && (s.payload >> st->drum_voice & 1u) ? "ON" : "OFF", 0, C_WHITE);
        } else {
            put_note(a, s.gate ? (int32_t)(s.payload & 255u) : -1);
            knob(st, 0, mode == MD_PATTERN_CHORD ? "ROOT" : "PITCH", a, 0, s.gate ? C_WHITE : C_GREY);
            if (s.gate) { char *q = put_u(b, s.gate); put_s(q, "%"); } else put_s(b, "REST");
            knob(st, 1, "GATE", b, (uint8_t)(s.gate / 2u), s.gate ? C_WHITE : C_GREY);
        }
        put_u(c, s.velocity);
        knob(st, 2, "VELO", s.gate ? c : "--", (uint8_t)(s.velocity * 100u / 127u), s.gate ? C_WHITE : C_GREY);
        { char *q = put_u(d, s.probability); put_s(q, "%"); }
        knob(st, 3, "CHANCE", s.gate ? d : "--", s.probability, s.gate ? C_WHITE : C_GREY);
        break;
    case ST_ROW_CHORD:
        knob(st, 0, "QUALITY", s.gate ? QUAL_NAME[MD_CHORD_QUALITY(s.payload) % MD_CHORD_COUNT] : "--", 0, C_WHITE);
        for (uint32_t i = 1; i < 4u; i++) {
            static const char *const UP[4] = {"", "2ND UP", "3RD UP", "4TH UP"};
            knob(st, i, UP[i], s.gate && (s.payload & MD_CHORD_RAISE(i)) ? "OCTAVE" : "-", 0, C_WHITE);
        }
        break;
    case ST_ROW_FLAGS:
        knob(st, 0, "TIE", s.flags & MD_STEP_TIE ? "ON" : "OFF", 0, s.gate ? C_WHITE : C_GREY);
        knob(st, 1, "SLIDE", s.flags & MD_STEP_SLIDE ? "ON" : "OFF", 0, s.gate ? C_WHITE : C_GREY);
        knob(st, 2, "ACCENT", s.flags & MD_STEP_ACCENT ? "ON" : "OFF", 0, s.gate ? C_WHITE : C_GREY);
        knob_none(st, 3);
        break;
    case ST_ROW_LOCK: {
        uint32_t n;
        const md_param_desc_t *pd = lock_param(st, &n);
        const md_lock_t *l = lock_at(st, st->cursor);
        if (pd) put_upper(a, pd->name, 8); else put_s(a, "NONE");
        knob(st, 0, "PARAM", a, 0, C_WHITE);
        if (l && pd && l->target == pd->id) value_text(b, pd, l->value);
        else if (l) put_s(b, "OTHER");
        else put_s(b, "--");
        knob(st, 1, "VALUE", b, l && pd ? bar_of(pd, l->value) : 0, l ? C_WHITE : C_GREY);
        knob(st, 2, "CLEAR", l ? "TURN" : "-", 0, C_GREY);
        put_u(d, proj(st)->bank.lock_count);
        knob(st, 3, "LOCKS", d, (uint8_t)(proj(st)->bank.lock_count * 100u / MD_MAX_LOCKS), C_GREY);
        break;
    }
    case ST_ROW_PATTERN:
        put_u(a, p->meta.length);
        knob(st, 0, "LENGTH", a, (uint8_t)(p->meta.length * 100u / 64u), C_WHITE);
        { char *q = put_u(b, p->meta.swing); put_s(q, "%"); }
        knob(st, 1, "SWING", b, (uint8_t)((p->meta.swing - 50u) * 4u), C_WHITE);
        put_i(c, p->meta.transpose, 1);
        knob(st, 2, "TRANSP", c, 0, C_WHITE);
        knob(st, 3, "MODE", MODE_NAME[mode % 3u], 0, C_WHITE);
        break;
    case ST_ROW_REC:
        knob(st, 0, "PASS", st->rec_mode ? "REPLACE" : "OVERDUB", 0, C_WHITE);
        put_u(a, st->count_in);
        knob(st, 1, "COUNT", st->count_in ? a : "NONE", (uint8_t)(st->count_in * 50u), C_WHITE);
        { char *q = put_u(b, st->c.record->gate); put_s(q, "%"); }
        knob(st, 2, "GATE", b, (uint8_t)(st->c.record->gate / 2u), C_WHITE);
        knob(st, 3, "STATE", st->rec ? (st->c.record->state == MD_REC_COUNT_IN ? "COUNT" : "REC") : st->entry ? "ENTRY" : "-",
             0, st->rec || st->entry ? C_RED : C_GREY);
        break;
    default:
        knob(st, 0, "DO (REC)", OP_NAME[st->edit_op % N_OPS], 0, C_ACC);
        knob_none(st, 1); knob_none(st, 2); knob_none(st, 3);
        break;
    }
    block(B_ROW);
    {
        char t[30], *q = put_s(t, ROW_NAME[st->step_row]);
        q = put_s(q, "  STEP ");
        q = put_u(q, st->cursor + 1u);
        q = put_s(q, "/");
        q = put_u(q, p->meta.length);
        q = put_s(q, " ");
        put_s(q, DIV_NAME[p->meta.division % 7u]);
        text(st, 4, 120, 232, t, st->entry ? C_ACC : C_CREAM);
    }
    block(B_BODY);
    uint32_t playing = st->running && st->snap.pattern[st->track] == st->pattern[st->track];
    uint32_t head_at = (st->snap.cursor[st->track] + p->meta.length - 1u) % p->meta.length;
    for (uint32_t i = 0; i < 16u; i++) {
        uint32_t index = st->view * 16u + i;
        int32_t x = 6 + (int32_t)(i % 8u) * 29, y = 146 + (int32_t)(i / 8u) * 34;
        char t[8];
        if (index >= p->meta.length) { text(st, x + 3, y + 1, 21, " ", C_GREY); continue; }
        const md_step_t *ps = &p->step[index];
        if (!ps->gate) put_s(t, "-");
        else if (mode == MD_PATTERN_DRUM) { uint32_t n = 0; for (uint32_t v = 0; v < 16u; v++) n += ps->payload >> v & 1u; put_u(t, n); }
        else if (ps->flags & MD_STEP_TIE) put_s(t, "~");
        else put_s(t, NOTE_NAME[(ps->payload & 255u) % 12u]);
        text(st, x + 3, y + 1, 21, t, ps->gate ? C_CREAM : C_GREY);
        if (index == st->cursor) frame(st, x, y - 1, C_ACC);
        else if (playing && index == head_at) frame(st, x, y - 1, C_WHITE);
    }
    block(B_HINT);
    text(st, 4, 222, 232, st->entry ? "ARP REST  OCT+ TIE  OCT- UNDO" : st->rec ? "PLAY THE KEYS  REC ENDS IT" :
                          "SEL ROW  ALGO DIV  PRESET PAT", C_GREY);
}
static void row_line(st_t *st, const char *what, uint32_t row, uint32_t rows)
{
    char t[30], *q = put_s(t, what);
    q = put_s(q, "  ROW ");
    q = put_u(q, row + 1u);
    q = put_s(q, "/");
    put_u(q, rows);
    block(B_ROW);
    text(st, 4, 120, 232, t, C_CREAM);
}
static void params_row(st_t *st, const md_processor_desc_t *d, uint32_t t, uint16_t space)
{
    for (uint32_t k = 0; k < 4u; k++) knob_param(st, k, d, row_param(d, st->row, k), t, space, d && d->row_count ? d->rows[st->row % d->row_count].skip : 0u);
}
static void body(st_t *st)
{
    const md_project_t *p = proj(st);
    char t[32], *q;
    switch (st->page) {
    case ST_SOUND: {
        const md_instrument_desc_t *d = inst_desc(st, st->track);
        params_row(st, d ? &d->processor : NULL, st->track, MD_TARGET_INSTRUMENT);
        if (d && d->processor.row_count) put_upper(t, d->processor.rows[st->row % d->processor.row_count].name, 14);
        else put_upper(t, d ? d->processor.name : "?", 14);
        row_line(st, t, st->row, page_rows(st));
        block(B_BODY);
        t[0] = 0;
        if (d && d->preset_count) {                     /* its number and name; * changed, "FROM" far from it */
            uint32_t off, at = preset_near(st, d, &off), n = p->track[st->track].sound_bytes;
            q = put_u(t, at + 1u);
            q = put_s(q, off * 2u > n ? " FROM " : " ");
            put_upper(q, d->presets[at].name, 16);
            if (off) { while (*q) q++; put_s(q, " *"); }
        }
        text(st, 4, 150, 232, t, C_CREAM);
        text(st, 4, 172, 232, sound_twin(st) < MD_TRACKS ? "REC AS FOUND  SEL+REC COPY" : "REC AS FOUND", C_GREY);
        block(B_HINT);
        text(st, 4, 222, 232, "SEL ROW ALGO INSTR PRE SOUND", C_GREY);
        return;
    }
    case ST_STEPS: steps_body(st); return;
    case ST_LIVE:
    case ST_MIX: {
        uint32_t mix = st->page == ST_MIX;
        if (mix) {
            for (uint32_t k = 0; k < 4u; k++) {
                const md_param_desc_t *pd = &md_mixer_track_params[k];
                int32_t v = 0;
                (void)md_edit_param_get(st->c.editor, st->track, (uint16_t)(MD_TARGET_MIXER | pd->id), &v);
                char val[10];
                value_text(val, pd, v);
                static const char *const N[4] = {"LEVEL", "PAN", "ECHO", "REVERB"};
                knob(st, k, N[k], val, bar_of(pd, v), C_WHITE);
            }
        } else
            for (uint32_t k = 0; k < MD_MACROS; k++) {   /* the macros: 0 the project's own */
                static const char *const M[MD_MACROS] = {"INTENS", "MOVE", "BRIGHT", "SPACE"};
                char val[10];
                int32_t m = p->macro[k];
                put_i(val, m, 1);
                knob(st, k, M[k], val, (uint8_t)(50 + m), m == st->macro_saved[k] ? C_WHITE : C_ACC);
            }
        block(B_ROW);
        if (mix) { q = put_s(t, "MIX  "); put_s(q, TRACK_NAME[st->track]); }
        else {
            q = put_s(t, TRACK_NAME[st->live_track]);
            q = put_s(q, " ");
            q = put_u(q, p->track[st->live_track].level * 100u / 32767u);
            q = put_s(q, "%  TEMPO ");
            put_u(q, p->bpm_q8 / 256u);
        }
        text(st, 4, 120, 232, t, C_CREAM);
        block(B_BODY);
        if (st->sel_down) {
            text(st, 4, 146, 232, "KEYS 1-5 MUTE  6-10 SOLO", C_ACC);
            text(st, 4, 166, 232, "11-26: PATTERNS A-D OF", C_ACC);
            text(st, 4, 186, 232, "BASS LEAD STRINGS DRUMS", C_ACC);
        } else
            for (uint32_t k = 0; k < MD_TRACKS; k++) {
                int32_t x = 4 + (int32_t)k * 47;
                uint16_t c = k == (mix ? st->track : st->live_track) ? C_ACC : C_CREAM;
                q = put_s(t, TRACK_NAME[k]);
                if (q - t > 5) t[5] = 0;
                text(st, x, 150, 45, t, c);
                q = t; *q++ = (char)('A' + (st->snap.pattern[k] & 3u)); *q = 0;
                text(st, x, 170, 45, t, C_GREY);
                text(st, x, 190, 45, p->track[k].flags & MD_TRACK_MUTE ? "MUTE" : p->track[k].flags & MD_TRACK_SOLO ? "SOLO" : "", C_ACC);
            }
        block(B_HINT);
        text(st, 4, 222, 232, mix ? "SELECT TRACK  FX NEXT PAGE" : "SEL TRK ALGO BPM PRE LEVEL", C_GREY);
        return;
    }
    case ST_INSERTS: {
        uint32_t slot = MD_FX_SLOT_INSERT(st->track, st->ins_slot);
        const md_effect_desc_t *d = fx_desc(st, slot);
        params_row(st, d ? &d->processor : NULL, st->track, st->ins_slot ? MD_TARGET_INSERT_2 : MD_TARGET_INSERT_1);
        q = put_s(t, TRACK_NAME[st->track]);
        q = put_s(q, st->ins_slot ? " INSERT 2" : " INSERT 1");
        row_line(st, t, st->row, page_rows(st));
        block(B_BODY);
        if (d) {
            q = put_upper(t, d->processor.name, 12);
            put_s(q, p->fx[slot].flags & MD_FX_BYPASS ? "  BYPASSED" : "  ON");
        } else put_s(t, "EMPTY: THE GRAPH IS FIXED");
        text(st, 4, 150, 232, t, d ? C_CREAM : C_GREY);
        block(B_HINT);
        text(st, 4, 222, 232, "SEL TRACK  ALGO SLOT  PRE ON", C_GREY);
        return;
    }
    case ST_RETURNS: {
        uint32_t slot = st->bus ? MD_FX_SLOT_REVERB : MD_FX_SLOT_ECHO, rows = page_rows(st);
        const md_effect_desc_t *d = fx_desc(st, slot);
        if (st->row == rows - 1u)
            for (uint32_t k = 0; k < 4u; k++) {
                char val[10];
                value_text(val, &md_mixer_track_params[2], p->track[k].send[st->bus]);
                knob(st, k, TRACK_NAME[k], val, (uint8_t)(p->track[k].send[st->bus] * 100u / 32767u), C_WHITE);
            }
        else params_row(st, d ? &d->processor : NULL, st->track, st->bus ? MD_TARGET_REVERB : MD_TARGET_ECHO);
        row_line(st, st->row == rows - 1u ? (st->bus ? "SENDS TO REVERB" : "SENDS TO ECHO") : (st->bus ? "REVERB" : "ECHO"), st->row, rows);
        block(B_BODY);
        text(st, 4, 150, 232, d ? "" : "NO RETURN HERE", C_GREY);
        block(B_HINT);
        text(st, 4, 222, 232, "SELECT ECHO/REVERB  SEL ROW", C_GREY);
        return;
    }
    case ST_SONG: {
        uint32_t n = p->song_count;
        const md_section_t *s = n ? &p->section[st->section] : NULL;
        for (uint32_t k = 0; k < 4u; k++) {
            if (st->row == ST_SONG_EDIT) { if (k) knob_none(st, k); else knob(st, 0, "DO (REC)", SONG_OP[st->song_op % N_SONG_OPS], 0, C_ACC); }
            else if (!s) knob(st, k, TRACK_NAME[k], "-", 0, C_GREY);
            else if (st->row == ST_SONG_MUTES) knob(st, k, TRACK_NAME[k], s->mute_mask >> k & 1u ? "MUTED" : "PLAYS", 0, s->mute_mask >> k & 1u ? C_GREY : C_WHITE);
            else knob(st, k, TRACK_NAME[k], sec_name(s->pattern[k]), 0, C_WHITE);
        }
        block(B_ROW);
        q = put_s(t, SONG_ROW[st->row % ST_SONG_ROWS]);
        if (st->row == ST_SONG_MUTES) put_s(q, p->loop ? "  ALGO: LOOPS" : "  ALGO: ENDS");
        else if (s && st->row == ST_SONG_SECTION) {
            q = put_s(q, " ");
            q = put_u(q, st->section + 1u);
            q = put_s(q, "/");
            q = put_u(q, n);
            q = put_s(q, "  ");
            q = put_u(q, s->bars);
            q = put_s(q, " BARS ");
            put_i(q, s->transpose, 1);
        }
        text(st, 4, 120, 232, t, C_CREAM);
        block(B_BODY);
        if (!n) text(st, 4, 146, 232, "NO SECTIONS: REC ADDS ONE", C_GREY);
        uint32_t first = st->section >= 2u ? st->section - 2u : 0u;
        if (n > 4u && first + 4u > n) first = n - 4u;
        for (uint32_t i = 0; i < 4u && first + i < n; i++) {   /* four sections about the one edited */
            uint32_t at = first + i;
            const md_section_t *x = &p->section[at];
            int playing = st->running && st->snap.song_playing;
            q = put_s(t, playing && st->snap.song_current == at ? ">" : playing && st->snap.song_next == at ? "*" : " ");
            if (at < 9u) q = put_s(q, " ");
            q = put_u(q, at + 1u);
            q = put_s(q, " ");
            for (uint32_t k = 0; k < 4u; k++) {
                char c = x->pattern[k] < 4u ? (char)('A' + x->pattern[k]) : x->pattern[k] == MD_PATTERN_HOLD ? 'H' : '-';
                if ((x->mute_mask >> k & 1u) && c >= 'A') c = (char)(c - 'A' + 'a');   /* muted: small */
                *q++ = ' '; *q++ = c;
            }
            q = put_s(q, "  ");
            if (x->bars < 10u) q = put_s(q, " ");
            q = put_u(q, x->bars);
            q = put_s(q, " BARS ");
            put_i(q, x->transpose, 1);
            text(st, 4, 146 + (int32_t)i * 18, 232, t, at == st->section ? C_ACC : C_CREAM);
        }
        block(B_HINT);
        text(st, 4, 222, 232, st->running ? "KEYS 1-16: PLAY THAT NEXT" : "PLAY THE SONG  REC ADD", C_GREY);
        return;
    }
    case ST_MASTER: {
        const md_effect_desc_t *d = fx_desc(st, MD_FX_SLOT_MASTER);
        static const uint8_t ORDER[3] = {1, 2, 0};
        for (uint32_t k = 0; k < 3u; k++) knob_param(st, k, d ? &d->processor : NULL, ORDER[k], st->track, MD_TARGET_MASTER_FILTER, 0);
        knob_none(st, 3);
        block(B_ROW);
        text(st, 4, 120, 232, !d ? "NO MASTER FILTER" : p->fx[MD_FX_SLOT_MASTER].flags & MD_FX_BYPASS ? "MASTER  BYPASSED" : "MASTER  ON", C_CREAM);
        block(B_BODY);
        text(st, 4, 150, 232, "FX HELD + KNOB1/2 ANYWHERE", C_GREY);
        block(B_HINT);
        text(st, 4, 222, 232, "PRESETS BYPASS", C_GREY);
        return;
    }
    case ST_PROJECTS: {
        char v[4];
        put_u(v, st->name_at + 1u);
        knob(st, 0, "AT", v, (uint8_t)(st->name_at * 100u / (MD_PROJECT_NAME_BYTES - 2u)), C_WHITE);
        v[0] = p->name[st->name_at] > ' ' ? p->name[st->name_at] : '_';
        v[1] = 0;
        knob(st, 1, "LETTER", v, 0, C_WHITE);
        knob_none(st, 2);
        if (st->c.host->bank_free) { put_u(v, st->banks_free); knob(st, 3, "FREE", v, 0, C_GREY); }
        else knob_none(st, 3);
        block(B_ROW);                                   /* the project's name, its letter in brackets */
        q = t;
        for (uint32_t i = 0, end = 0; i < MD_PROJECT_NAME_BYTES - 1u && (i <= st->name_at || !end); i++) {
            char c = end || !p->name[i] ? ' ' : p->name[i];
            end |= !p->name[i];
            if (end && i > st->name_at) break;
            if (i == st->name_at) { *q++ = '['; *q++ = c; *q++ = ']'; }
            else *q++ = c;
        }
        *q = 0;
        text(st, 4, 120, 232, t, C_CREAM);
        block(B_BODY);                                  /* four slots about the one chosen; > chosen, * this one's */
        uint32_t n = slots(st), first = st->pick ? st->pick - 1u : 0u;
        if (first + 4u > n) first = n > 4u ? n - 4u : 0u;
        for (uint32_t s = first; s < first + 4u && s < n; s++) {
            t[0] = s == st->pick ? '>' : ' ';
            t[1] = s == st->slot ? '*' : ' ';
            slot_line(t + 2, st, s);
            text(st, 4, (int32_t)(142u + (s - first) * 19u), 232, t, s == st->pick ? C_ACC : st->slot_state[s] == ST_SLOT_OK ? C_CREAM : C_GREY);
        }
        block(B_HINT);
        text(st, 4, 222, 232, "SAVE  REC LOAD  SEL+REC ERASE", C_GREY);
        return;
    }
    default: return;
    }
}
static void lights(st_t *st)
{
    const st_host_t *H = st->c.host;
    uint8_t want[14 + ST_KEYS];
    memset(want, 0, sizeof want);
    if (st->page == ST_SOUND) want[st->track == 2u ? ST_BTN_EDIT : st->track == 1u ? ST_BTN_GLO : st->track == 0u ? ST_BTN_ENV : ST_BTN_LFO] = 1;
    if (st->page == ST_STEPS) want[ST_BTN_SEQ] = 1;
    if (st->page >= ST_MIX && st->page <= ST_MASTER) want[ST_BTN_FX] = 1;
    want[ST_BTN_SAVE] = st->page == ST_PROJECTS;
    want[ST_BTN_SEL] = (uint8_t)(st->page == ST_LIVE || st->sel_down);
    want[ST_BTN_PLAY] = st->running;
    want[ST_BTN_REC] = (uint8_t)(st->entry || (st->rec && (st->c.record->state != MD_REC_COUNT_IN || st->snap.position.unit < MD_UNITS_PER_QUARTER / 2u)));
    if (st->page == ST_SONG) want[ST_BTN_ARP] = 1;
    const md_project_t *p = proj(st);
    if (st->sel_down) {
        for (uint32_t t = 0; t < MD_TRACKS; t++) {
            want[14 + t] = (uint8_t)!!(p->track[t].flags & MD_TRACK_MUTE);
            want[14 + 5 + t] = (uint8_t)!!(p->track[t].flags & MD_TRACK_SOLO);
        }
        for (uint32_t t = 0; t < 4u; t++) want[14 + 10 + t * 4u + (st->snap.pattern[t] & 3u)] = 2;
    } else if (st->page == ST_SONG) {
        uint32_t n = proj(st)->song_count, playing = st->running && st->snap.song_playing;
        for (uint32_t i = 0; i < 16u && i < n; i++) {
            uint32_t on = 1u;
            if (playing && i == st->snap.song_current) on = 2u;
            else if (playing && i == st->snap.song_next && st->snap.song_launched)
                on = st->snap.position.unit < MD_UNITS_PER_QUARTER / 2u ? 2u : 0u;   /* asked for: it blinks */
            want[14 + i] = (uint8_t)on;
        }
    } else if (st->page == ST_STEPS) {
        const md_seq_pattern_t *ps = pat(st);
        uint32_t playing = st->running && st->snap.pattern[st->track] == st->pattern[st->track];
        uint32_t head_at = (st->snap.cursor[st->track] + ps->meta.length - 1u) % ps->meta.length;
        for (uint32_t i = 0; i < 16u; i++) {
            uint32_t index = st->view * 16u + i;
            if (index >= ps->meta.length) continue;
            uint32_t on = ps->step[index].gate != 0;
            if (playing && index == head_at) on = on ? 0 : 2;   /* the playhead: a lit step goes dark, a rest glows */
            want[14 + i] = (uint8_t)on;
        }
    }
    for (uint32_t i = 0; i < sizeof want; i++) {
        if (i == ST_BTN_HOME) continue;                 /* the host's */
        if (st->led_sent[i] == want[i]) continue;
        H->led(i, want[i]);
        st->led_sent[i] = want[i];
    }
    if (!st->c.smk) return;
    uint8_t x[4] = {st->page == ST_LIVE, 0, 2, 2};      /* KNOB BANK lit on LIVE; < > a glow: they always step */
    for (uint32_t i = 0; i < 4u; i++)
        if (st->xbtn_sent[i] != x[i]) { H->led(ST_LED_XBTN(ST_BTN_KNOB_BANK + i), x[i]); st->xbtn_sent[i] = x[i]; }
    if (!(st->c.smk & 2u)) return;
    uint8_t pads[8] = {0};                              /* the top row: pads 9..16 */
    if (st->page == ST_STEPS) {
        const md_seq_pattern_t *ps = pat(st);
        uint32_t playing = st->running && st->snap.pattern[st->track] == st->pattern[st->track];
        uint32_t head_at = (st->snap.cursor[st->track] + ps->meta.length - 1u) % ps->meta.length;
        for (uint32_t i = 0; i < 8u; i++) {
            uint32_t index = st->view * 16u + 8u + i;
            if (index >= ps->meta.length) continue;
            pads[i] = playing && index == head_at ? 1u : ps->step[index].gate ? 2u : 0u;   /* the playhead amber */
        }
    } else if (st->page == ST_SONG) {
        uint32_t playing = st->running && st->snap.song_playing;
        for (uint32_t i = 0; i < 8u && 8u + i < p->song_count; i++) pads[i] = playing && 8u + i == st->snap.song_current ? 1u : 2u;
    } else {
        uint32_t t = st->track, waits = st->snap.queued[t] ? st->snap.requested[t] : 0xffu;
        for (uint32_t n = 0; n < 4u; n++)               /* the patterns: amber the one playing, blue the one waiting
                                                         * for the bar line; stopped, blue the one that will play */
            pads[n] = st->running && st->snap.pattern[t] == n ? 1u : n == waits || (!st->running && p->track[t].pattern == n) ? 2u : 0u;
        pads[4] = (p->track[t].flags & MD_TRACK_SOLO) ? 1u : 0u;
    }
    for (uint32_t i = 0; i < 8u; i++)
        if (st->pad_sent[i] != pads[i]) { H->led(ST_LED_PAD(i), pads[i]); st->pad_sent[i] = pads[i]; }
}
void st_draw(st_t *st, uint32_t full)
{
    const st_host_t *H = st->c.host;
    if (!md_session_snapshot(S_(st), &st->snap)) st->running = st->snap.running;
    (void)md_session_pending(S_(st));
    uint32_t pending = md_edit_pump(st->c.editor);
    if (st->rec && !st->snap.running) rec_end(st, "STOPPED: THE PASS WRITTEN");   /* (a song that ended, too) */
    if (st->rec) {
        (void)md_record_tick(st->c.record, st->snap.position);
        if (st->c.record->state == MD_REC_OFF) { st->rec = 0; seal(st); say(st, "PASS WRITTEN: EDIT ROW UNDO"); }
    }
    if (st->save_now) st->save_now = 2;              /* (said this frame: done the next) */
    else if (st->load_now) st->load_now = 2;
    if (st->save_wait && !st->running && !st->rec && !st->entry) { st->save_wait = 0; st->save_now = 1; say(st, "STOPPED: SAVING"); }
    if (st->song_go && !(pending & MD_PENDING_BANK) && !(md_session_pending(S_(st)) & 1u)) {
        uint8_t selected[MD_TRACKS];   /* the project's patterns: a song that played before left its own playing */
        for (uint32_t t = 0; t < MD_TRACKS; t++) selected[t] = proj(st)->track[t].pattern;
        md_command_t c = {.kind = MD_CMD_SONG, .arg = MD_SONG_OP_START, .value = md_song_start_value(st->song_go - 1u, selected, MD_TRACKS)};
        if (!md_session_submit(S_(st), &c)) st->song_go = 0;
    }
    if (st->sel_down && !st->sel_used && !st->rec && st->page != ST_PROJECTS && H->ms() - st->sel_t >= SEL_HOLD_MS) {   /* held: LIVE
                                                     * (not in a pass; not on PROJECTS, where SEL is held for its chords) */
        st->sel_used = 1;
        if (st->page != ST_LIVE) { st->sel_live = st->page == ST_SOUND; st->back = st->page; go(st, ST_LIVE); }
    }
    if (st->c.lcd_idle_running && st->running) { st->stale = 1; lights(st); return; }
    if (st->stale) { st->stale = 0; full = 1; }
    st->items = 0;
    for (uint32_t b = 0; b < B_BLOCKS; b++) block_hash[b] = 2166136261u;
    head(st);
    body(st);
    paint(st, full);
    lights(st);
    if (st->save_now == 2) { st->save_now = 0; save_do(st); }   /* after SAVING is on the screen */
    if (st->load_now == 2) { st->load_now = 0; load_do(st); }
}
