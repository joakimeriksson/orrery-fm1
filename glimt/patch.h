/* SPDX-License-Identifier: GPL-3.0-only */
/* A scene's own CS-80 sounds: the lead's, the sequenced bass's (SEQ), the held bass's (HELD) and the strings' (STR), each a sound
 * that is there already and what the player changed of it. patch_ui.h edits them, memory.h and a song keep them. An edited sound
 * belongs to the one it was made from: another sound picked in its place plays as it is, and the edits wait for the first to come back.
 *
 * Kept, one is a few bytes, for GLIMT's one bank is nearly full with the scenes and a long song:
 *   part 1 (0 lead .. 3 strings)  pick 1  base 1  n 1  then n times: field 1, value 1, the fields rising
 * pick: the sound HELD or STR has instead of the scene's, + 1; 0 the scene's. base: the sound the edits are of, 255 none.
 * A field is its place in md_cs80_patch_t, then BODY, REACH, AIR (halved), and the wave bass's four. tools/glimt_piece.py reads
 * the names below: FIELD(name, number, top, how it is shown). A layer's are layer I's; II's are 26 on. */
#ifndef GLIMT_PATCH_H
#define GLIMT_PATCH_H
#include <string.h>
#include "instruments/cs80.h"
#include "instruments/wave_bass.h"
#define PATCH_FN __attribute__((minsize, noinline))      /* main-loop code, called from many places: once, and small */
enum { PART_LEAD, PART_SEQ, PART_HELD, PART_STR, PARTS };
#define WAVE_BASS 120u                           /* K_LOW: not a CS-80 sound but instruments/wave_bass.h. (Saved: it keeps its number) */
enum { F_LAYER = 26, F_BRILL = 57, F_RESO = 58, F_GLIDE = 61, F_VIBRATO = 65, F_BODY = 107, F_REACH, F_AIR, F_WAVE, FIELDS = F_WAVE + 4 };
_Static_assert(offsetof(md_cs80_patch_t, brill) == F_BRILL && offsetof(md_cs80_patch_t, porta) == F_GLIDE && offsetof(md_cs80_patch_t, at_vco) == F_VIBRATO &&
               offsetof(md_cs80_patch_t, mix) == 89 && offsetof(md_cs80_patch_t, kb_lh) == 96 && sizeof(md_cs80_patch_t) == F_BODY, "the fields' numbers");
_Static_assert((int)MD_WAVE_LEVEL == (int)MD_CS80_LEVEL, "the mixer sends one to both");
typedef struct { uint8_t on, base, v[FIELDS]; } slot_t;                  /* all zero: nothing edited */
typedef struct { slot_t s[PARTS]; uint8_t pick[PARTS]; } panel_t;        /* all bytes: they are compared as such */
_Static_assert(sizeof(panel_t) == PARTS * (FIELDS + 3), "no holes");
enum { SH_PLAIN, SH_MID, SH_FEET, SH_WAVE, SH_LFO, SH_CHORUS, SH_SWITCH, SH_AIR };   /* MID: 64 is 0 */
typedef struct { const char *name; uint8_t id, hi, show; } field_t;
typedef struct { const char *name; field_t f[4]; } field_row_t;
#define FIELD(name, id, hi, show) {name, id, hi, show}
#define LAYER_ROWS 7u                            /* the first of ROWS are a layer's: twice, I and II */
static const field_row_t FIELD_ROWS[] = {
    {"OSC", {FIELD("FEET", 0, 5, SH_FEET), FIELD("WAVE", 1, 2, SH_WAVE), FIELD("WIDTH", 2, 127, SH_PLAIN), FIELD("PWM", 3, 127, SH_PLAIN)}},
    {"SOURCE", {FIELD("PWM SPD", 4, 127, SH_PLAIN), FIELD("NOISE", 5, 127, SH_PLAIN), FIELD("SINE", 6, 127, SH_PLAIN), FIELD("LEVEL", 8, 127, SH_PLAIN)}},
    {"FILTERS", {FIELD("HP", 9, 127, SH_PLAIN), FIELD("HP RES", 10, 127, SH_PLAIN), FIELD("LP", 11, 127, SH_PLAIN), FIELD("LP RES", 12, 127, SH_PLAIN)}},
    {"FILTER ENV", {FIELD("F START", 13, 127, SH_MID), FIELD("F PEAK", 14, 127, SH_MID), FIELD("F ATT", 15, 127, SH_PLAIN), FIELD("F DEC", 16, 127, SH_PLAIN)}},
    {"FILTER END", {FIELD("F REL", 17, 127, SH_PLAIN), FIELD("VCF LEV", 7, 127, SH_PLAIN), {0}, {0}}},
    {"LEVEL ENV", {FIELD("ATTACK", 18, 127, SH_PLAIN), FIELD("DECAY", 19, 127, SH_PLAIN), FIELD("SUSTAIN", 20, 127, SH_PLAIN), FIELD("RELEASE", 21, 127, SH_PLAIN)}},
    {"TOUCH", {FIELD("VEL BRI", 22, 127, SH_PLAIN), FIELD("VEL LEV", 23, 127, SH_PLAIN), FIELD("AT BRI", 24, 127, SH_PLAIN), FIELD("AT LEV", 25, 127, SH_PLAIN)}},
    {"LAYERS", {FIELD("MIX", 89, 127, SH_MID), FIELD("DETUNE", 60, 127, SH_MID), FIELD("BRILL", 57, 127, SH_MID), FIELD("RESO", 58, 127, SH_MID)}},
    {"OUTPUT", {FIELD("VOLUME", 59, 127, SH_PLAIN), FIELD("DRIFT", 90, 127, SH_PLAIN), FIELD("GLIDE", 61, 127, SH_PLAIN), FIELD("GLISS", 62, 1, SH_SWITCH)}},
    {"LFO", {FIELD("SPEED", 52, 127, SH_PLAIN), FIELD("SHAPE", 53, 5, SH_LFO), FIELD("PITCH", 54, 127, SH_PLAIN), FIELD("FILTER", 55, 127, SH_PLAIN)}},
    {"LFO + TOUCH", {FIELD("TREM", 56, 127, SH_PLAIN), FIELD("AT SPD", 64, 127, SH_PLAIN), FIELD("AT VIB", 65, 127, SH_PLAIN), FIELD("AT FILT", 66, 127, SH_PLAIN)}},
    {"KEYBOARD", {FIELD("LOW BRI", 93, 127, SH_MID), FIELD("HI BRI", 94, 127, SH_MID), FIELD("LOW LEV", 95, 127, SH_MID), FIELD("HI LEV", 96, 127, SH_MID)}},
    {"RING MOD", {FIELD("RING", 67, 127, SH_PLAIN), FIELD("R SPEED", 68, 127, SH_PLAIN), FIELD("R DEPTH", 69, 127, SH_PLAIN), FIELD("R ATT", 70, 127, SH_PLAIN)}},
    {"RING, CHORUS", {FIELD("R DEC", 71, 127, SH_PLAIN), FIELD("CHORUS", 72, 3, SH_CHORUS), FIELD("C SPEED", 73, 127, SH_PLAIN), FIELD("C DEPTH", 74, 127, SH_PLAIN)}},
    {"BODY", {FIELD("BODY", 107, 127, SH_PLAIN), FIELD("REACH", 108, 24, SH_PLAIN), FIELD("AIR", 109, 200, SH_AIR), FIELD("BEND", 63, 127, SH_PLAIN)}},
    {"AUTO TOUCH", {FIELD("WAIT", 75, 127, SH_PLAIN), FIELD("RISE", 76, 127, SH_PLAIN), FIELD("TO", 77, 127, SH_PLAIN), FIELD("FALL", 78, 127, SH_PLAIN)}},
    {"WAVE BASS", {FIELD("BRIGHT", 110, 127, SH_MID), FIELD("LENGTH", 111, 127, SH_MID), FIELD("SPREAD", 112, 127, SH_PLAIN), FIELD("PUNCH", 113, 127, SH_PLAIN)}}};
#define FIELD_ROWS_N (sizeof FIELD_ROWS / sizeof FIELD_ROWS[0])
#define CS_ROWS (LAYER_ROWS + FIELD_ROWS_N - 1u)                         /* what a CS-80 sound has on the panel: II's again, and not the wave bass's */
PATCH_FN static const field_t *field_find(uint32_t id)    /* 0: no field the player has */
{
    if (id >= F_LAYER && id < 2u * F_LAYER) id -= F_LAYER;
    for (uint32_t r = 0; r < FIELD_ROWS_N; r++) for (uint32_t k = 0; k < 4u; k++)
        if (FIELD_ROWS[r].f[k].name && FIELD_ROWS[r].f[k].id == id) return &FIELD_ROWS[r].f[k];
    return 0;
}
static const uint8_t WAVE_IDS[4] = {MD_WAVE_BRIGHT, MD_WAVE_LENGTH, MD_WAVE_DETUNE, MD_WAVE_PUNCH};
PATCH_FN static void slot_base(uint32_t base, uint8_t *v)                         /* a sound as it is made */
{
    memset(v, 0, FIELDS);
    if (base == WAVE_BASS) { memset(v + F_WAVE, 64, 4); return; }
    md_cs80_sound_t t;
    md_cs80_sound(base, &t);
    memcpy(v, &t.patch, sizeof t.patch);
    v[F_BODY] = t.body; v[F_REACH] = t.reach; v[F_AIR] = (uint8_t)(t.air / 2);
}
PATCH_FN static void slot_sound(const slot_t *s, md_cs80_sound_t *to)             /* for the engine */
{
    md_cs80_sound(s->base, to);
    memcpy(&to->patch, s->v, sizeof to->patch);
    to->body = s->v[F_BODY]; to->reach = s->v[F_REACH];
    if (s->v[F_AIR] != to->air / 2) to->air = (int16_t)(s->v[F_AIR] * 2);
}
PATCH_FN static void slot_tidy(slot_t *s)                 /* one that is its base again is none */
{
    uint8_t v[FIELDS];
    slot_base(s->base, v);
    if (!s->on || !memcmp(v, s->v, FIELDS)) memset(s, 0, sizeof *s);
}
/* a part's record; its bytes, or 0 where `room` is too small */
PATCH_FN static uint32_t slot_put(uint8_t *to, uint32_t room, uint32_t part, const panel_t *p)
{
    const slot_t *s = &p->s[part];
    uint8_t v[FIELDS];
    uint32_t n = 4;
    if (room < 4u) return 0;
    if (s->on) slot_base(s->base, v);
    for (uint32_t i = 0; s->on && i < FIELDS; i++) if (s->v[i] != v[i]) {
        if (room < n + 2u) return 0;
        to[n++] = (uint8_t)i; to[n++] = s->v[i];
    }
    to[0] = (uint8_t)part; to[1] = p->pick[part]; to[2] = s->on ? s->base : 255u; to[3] = (uint8_t)((n - 4u) / 2u);
    return n;
}
/* the record at p into its part of *to; what follows it, or 0: not one that could have been made here */
PATCH_FN static const uint8_t *slot_get(const uint8_t *p, const uint8_t *end, panel_t *to)
{
    if (end - p < 4) return 0;
    uint32_t part = p[0], pick = p[1], base = p[2], n = p[3], was = 0;
    if (part >= PARTS || pick > MD_CS80_SOUNDS || (pick && part < PART_HELD) || (uint32_t)(end - p) < 4u + 2u * n) return 0;
    if (base == 255u ? n != 0 : base >= MD_CS80_SOUNDS && !(base == WAVE_BASS && part == PART_SEQ)) return 0;
    slot_t s = {0};
    if (base != 255u) { s.on = 1; s.base = (uint8_t)base; slot_base(base, s.v); }
    for (p += 4; n--; p += 2) {
        const field_t *f = field_find(p[0]);
        if (!f || p[1] > f->hi || p[0] < was || (p[0] >= F_WAVE) != (base == WAVE_BASS)) return 0;
        was = p[0] + 1u;
        s.v[p[0]] = p[1];
    }
    slot_tidy(&s);
    to->s[part] = s;
    to->pick[part] = (uint8_t)pick;
    return p;
}
/* what follows a song or a piece: how many, then the records. Where they end, or 0 */
PATCH_FN static const uint8_t *panel_get(const uint8_t *p, const uint8_t *end, panel_t *to)
{
    memset(to, 0, sizeof *to);
    if (p == end) return p;
    uint32_t n = *p++;
    int last = -1;
    if (!n || n > PARTS) return 0;
    while (n--) { if (p == end || p[0] <= last) return 0; last = p[0]; if (!(p = slot_get(p, end, to))) return 0; }
    return p;
}
PATCH_FN static int panel_same(const panel_t *a, const panel_t *b) { return !memcmp(a, b, sizeof *a); }

/* ---- to the audio. The main loop writes `staged`, then counts up; render() takes it between two blocks, after the ring's
 * events. (Caught half written, each byte is good by itself, and the count makes it come again whole) */
static md_cs80_sound_t staged[PARTS];
static volatile uint32_t stage_n[PARTS], stage_on[PARTS];
static volatile int32_t stage_open;              /* the lead's OPEN with it */
static volatile uint32_t wave_want, cs_away;     /* the line is the wave bass's; the lead's CS-80 plays another part's sound (the PATCH page) */
#endif
