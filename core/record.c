/* SPDX-License-Identifier: GPL-3.0-only */
#include "core/record.h"
#include <string.h>

/* the sequencer's chord tones (module/seq.c plays these; tests/native/record_test.c checks the two agree) */
static const uint8_t TONES[MD_CHORD_COUNT][4] = {
    {0, 4, 7, 12}, {0, 3, 7, 12}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 2, 7, 12}, {0, 5, 7, 12}, {0, 7, 12, 19},
    {0, 3, 10, 14}, {0, 4, 7, 14}};
#define NO_GROUP 0xffu   /* a key pressed outside a pass: its release is expected, nothing is written */

static uint32_t classes(const uint8_t *d, uint32_t n)
{
    uint32_t pcs = 0;
    for (uint32_t i = 0; i < n; i++) pcs |= 1u << (d[i] % 12u);
    return pcs;
}
int md_record_chord(const uint8_t *keys, uint32_t count, uint16_t *payload)
{
    if (!keys || !payload) return MD_ERR_ARGUMENT;
    uint8_t k[MD_REC_CHORD];
    uint32_t n = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (keys[i] > 127u) return MD_ERR_RANGE;
        uint32_t at = 0;
        while (at < n && k[at] < keys[i]) at++;
        if (at < n && k[at] == keys[i]) continue;          /* the same key twice */
        if (n == MD_REC_CHORD) return MD_ERR_UNSUPPORTED;   /* five different keys */
        memmove(&k[at + 1u], &k[at], n - at);
        k[at] = keys[i];
        n++;
    }
    if (n < 2u) return MD_ERR_UNSUPPORTED;
    uint8_t d[MD_REC_CHORD];
    for (uint32_t j = 0; j < n; j++) d[j] = (uint8_t)(k[j] - k[0]);
    /* the first quality and the fewest raised tones (lowest mask) whose sounded notes hold every key played, with
     * exactly the quality's pitch classes: a triad sounds its quality's fourth tone too */
    for (uint32_t q = 0; q < MD_CHORD_COUNT; q++) {
        if (classes(d, n) != classes(TONES[q], 4)) continue;
        for (uint32_t mask = 0; mask < 8u; mask++) {
            uint8_t sounded[4];
            for (uint32_t i = 0; i < 4u; i++) sounded[i] = (uint8_t)(TONES[q][i] + (i && (mask >> (i - 1u) & 1u) ? 12u : 0u));
            uint32_t all = 1;
            for (uint32_t j = 1; j < n && all; j++) {
                uint32_t hit = 0;
                for (uint32_t i = 1; i < 4u; i++) hit |= sounded[i] == d[j];
                all = hit;
            }
            if (!all) continue;
            uint32_t raise = 0;
            for (uint32_t i = 1; i < 4u; i++) if (mask >> (i - 1u) & 1u) raise |= MD_CHORD_RAISE(i);
            *payload = (uint16_t)(k[0] | q << 8 | raise);
            return MD_OK;
        }
    }
    return MD_ERR_UNSUPPORTED;
}

/* ---- the grid: visits as the sequencer plays them (swing keeps a pair's length) ---- */
static uint32_t straight(const md_pattern_meta_t *m) { return md_step_straight_units(m->division); }
static uint32_t onset(const md_pattern_meta_t *m, uint32_t n)
{
    return n / 2u * 2u * straight(m) + (n & 1u) * md_step_span_units(m->division, m->swing, 0);
}
static uint32_t nearest(const md_pattern_meta_t *m, uint32_t u)   /* exactly halfway: the later */
{
    uint32_t pair = 2u * straight(m), s0 = md_step_span_units(m->division, m->swing, 0), p = u / pair, r = u % pair;
    if (r < s0) return 2u * p + (2u * r >= s0);
    return 2u * p + 1u + (2u * (r - s0) >= pair - s0);
}
/* units from the origin to p; 0 when p is not after it */
static int units(const md_record_t *r, md_position_t p, uint32_t *u)
{
    int32_t d = (int32_t)(p.quarter - r->origin.quarter);
    if (p.unit >= MD_UNITS_PER_QUARTER || p.reserved) return MD_ERR_RANGE;
    if (d < 0 || (d == 0 && p.unit < r->origin.unit)) { *u = 0; return MD_OK; }
    if (d > 400000) return MD_ERR_RANGE;                     /* hours: the uint32 unit count's reach */
    *u = (uint32_t)d * MD_UNITS_PER_QUARTER + p.unit - r->origin.unit;
    return MD_OK;
}

static const md_seq_pattern_t *armed(const md_record_t *r)
{
    return &md_edit_project(r->editor)->bank.pattern[r->track][r->pattern];
}
/* a chord's last gate at most: chord_gate_max percent of the shorter swung span (a step's parity follows the
 * visits, so any step may be the short one); otherwise 200 */
static uint32_t chord_top(const md_record_t *r)
{
    if (r->meta.mode != MD_PATTERN_CHORD || !r->chord_gate_max) return 200u;
    uint32_t sw = r->meta.swing >= 50u && r->meta.swing <= 75u ? r->meta.swing : 50u;
    uint32_t top = r->chord_gate_max * 2u * (100u - sw) / 100u;
    return top < 1u ? 1u : top > 200u ? 200u : top;
}
static void reject(md_record_t *r, const md_rec_group_t *g, int status)
{
    r->rejected++;
    r->last_error = status;
    r->rejected_count = g->count;
    memcpy(r->rejected_keys, g->keys, sizeof r->rejected_keys);
}
static int put(md_record_t *r, uint32_t first, uint32_t count, const md_step_t *steps)
{
    int status = md_edit_steps(r->editor, r->track, r->pattern, first, count, steps);
    if (status) { r->last_error = status; return status; }
    r->written++;
    return MD_OK;
}
static int payload_of(md_record_t *r, const md_rec_group_t *g, uint16_t *payload)
{
    if (r->meta.mode == MD_PATTERN_CHORD) {
        int status = md_record_chord(g->keys, g->count, payload);
        if (status) reject(r, g, status);
        return status;
    }
    if (g->count != 1u) { reject(r, g, MD_ERR_UNSUPPORTED); return MD_ERR_UNSUPPORTED; }   /* mono: one note */
    *payload = g->keys[0];
    return MD_OK;
}
static int drum_voice(const md_record_t *r, uint8_t key)
{
    const md_project_t *p = md_edit_project(r->editor);
    const md_instrument_desc_t *d = md_instrument_find(r->editor->env.instruments, p->track[r->track].instrument);
    for (uint32_t v = 0; d && v < d->drum_voice_count && v < MD_DRUM_VOICES; v++)
        if (d->drum_voices[v].midi_note == key) return (int)v;
    return -1;
}

/* ---- a pass ---- */
static uint32_t pass_last(const md_record_t *r) { return r->first + r->meta.length; }   /* one past */
/* The longest end a note can be written with, as playback plays it (module/seq.c): a gate reaches at most the next
 * step's start unless that step is a tie, so a note goes on through tied steps; a rest or (mono) a note after it
 * cuts it. *counted: whether an end past the cap is input lost (counted in `truncated`); a mono note cut where the
 * track's next note starts is what was played, not lost. */
static uint32_t cap_of(const md_record_t *r, const md_rec_group_t *g, int *counted)
{
    const md_pattern_meta_t *m = &r->meta;
    *counted = 1;
    /* wrapped: step 0 as this pass plays it (an odd length swings it the other way every other loop), no ties into
     * the pass's notes */
    if (g->wrapped) return onset(m, g->visit) + onset(m, r->first + 1u) - onset(m, r->first);
    if (g->limit < pass_last(r)) {
        if (m->mode == MD_PATTERN_CHORD) return onset(m, g->limit - 1u) + 2u * straight(m);   /* chords overlap */
        *counted = 0;
        return onset(m, g->limit);
    }
    return r->end;                                           /* the pass's end: the loop's step 0 is not this note */
}
static uint32_t last_of(const md_record_t *r, const md_rec_group_t *g)   /* the last step the note can tie into */
{
    if (g->wrapped) return g->visit;
    return (g->limit < pass_last(r) ? g->limit : pass_last(r)) - 1u;
}
static int write_group(md_record_t *r, md_rec_group_t *g)
{
    uint16_t payload;
    int status = payload_of(r, g, &payload), counted;
    if (status) return MD_OK;                                /* refused and counted: nothing written */
    const md_pattern_meta_t *m = &r->meta;
    uint32_t end = onset(m, g->visit) + (g->off - g->on), cap = cap_of(r, g, &counted), s = straight(m);
    if (end > cap) { end = cap; r->truncated += (uint32_t)counted; }
    uint32_t last = last_of(r, g), i = g->visit;
    /* held into the next step by a gate's percent at least: tie it (less is rounded away, to the next start) */
    while (i < last && end > onset(m, i + 1u) && (end - onset(m, i + 1u)) * 100u >= s) i++;
    if (i < last && end > onset(m, i + 1u)) end = onset(m, i + 1u);
    md_step_t steps[MD_STEPS_PER_PATTERN];
    uint32_t count = i - g->visit + 1u, gate = (end - onset(m, i)) * 100u / s, first = g->wrapped ? 0u : g->visit - r->first;
    /* a step the note goes on from reaches the next step's start (its own span, swung: up to 150 %), so the note
     * lasts to there even if a later note takes the step after */
    for (uint32_t j = 0; j < count; j++) {
        uint32_t span = onset(m, g->visit + j + 1u) - onset(m, g->visit + j), held = (span * 100u + s - 1u) / s;
        steps[j] = (md_step_t){.payload = payload, .velocity = g->velocity, .gate = (uint8_t)(held > 150u ? 150u : held),
                               .probability = 100, .flags = j ? MD_STEP_TIE : 0u};
    }
    uint32_t top = chord_top(r);
    steps[count - 1u].gate = (uint8_t)(gate < 1u ? 1u : gate > top ? top : gate);
    if ((status = put(r, first, count, steps))) return status;
    /* a tie left on the step after the note (an older note's) would tie onto this one: that step starts afresh */
    uint32_t after = (first + count) % m->length;
    if (count >= m->length) return MD_OK;
    md_step_t next = armed(r)->step[after];
    if (!next.gate || !(next.flags & MD_STEP_TIE)) return MD_OK;
    next.flags &= (uint8_t)~MD_STEP_TIE;
    status = md_edit_steps(r->editor, r->track, r->pattern, after, 1, &next);
    if (status) r->last_error = status;
    return status;
}
/* expect: its keys still down, their releases expected (written at its cap) */
static void free_group(md_record_t *r, uint32_t gi, int expect)
{
    for (uint32_t k = 0; k < MD_REC_KEYS; k++)
        if (r->key[k].used && r->key[k].group == gi) {
            if (expect) r->key[k].group = NO_GROUP;
            else r->key[k].used = 0;
        }
    r->group[gi] = (md_rec_group_t){0};
}
static int finish(md_record_t *r)
{
    for (uint32_t gi = 0; gi < MD_REC_GROUPS; gi++) if (r->group[gi].used) return MD_OK;
    memset(r->key, 0, sizeof r->key);
    r->state = MD_REC_OFF;
    return md_edit_group(r->editor, 0);
}
static int begin_pass(md_record_t *r)
{
    int status = md_edit_group(r->editor, 1);
    if (status) return status;
    r->state = MD_REC_PASS;
    if (r->mode != MD_REC_REPLACE) return MD_OK;
    static const md_step_t rests[MD_STEPS_PER_PATTERN];   /* the pattern's steps, its locks kept */
    status = md_edit_steps(r->editor, r->track, r->pattern, 0, r->meta.length, rests);
    if (status) r->last_error = status;
    return status;
}

int md_record_tick(md_record_t *r, md_position_t now)
{
    if (!r) return MD_ERR_ARGUMENT;
    if (r->state < MD_REC_COUNT_IN) return MD_OK;
    uint32_t u;
    int status = units(r, now, &u);
    if (status) return status;
    if (r->state == MD_REC_COUNT_IN && u >= r->window && (status = begin_pass(r))) return status;
    if (r->state == MD_REC_PASS && u >= r->end) r->state = MD_REC_TAIL;
    if (r->state < MD_REC_PASS) return MD_OK;
    for (uint32_t gi = 0; gi < MD_REC_GROUPS; gi++) {
        md_rec_group_t *g = &r->group[gi];
        int counted;
        uint32_t cap = g->used && g->held ? cap_of(r, g, &counted) : 0u;
        /* held as long as its cap allows, counted from its own press (the cap is from its quantized start) */
        if (!g->used || !g->held || (u > g->on ? u - g->on : 0u) < cap - onset(&r->meta, g->visit)) continue;
        g->off = g->on + (cap - onset(&r->meta, g->visit)) + (uint32_t)counted;   /* still held at its longest */
        write_group(r, g);
        free_group(r, gi, 1);
    }
    return r->state == MD_REC_TAIL ? finish(r) : MD_OK;
}

int md_record_arm(md_record_t *r, md_editor_t *e, uint8_t track, uint8_t pattern, uint8_t mode, md_position_t origin,
                  md_position_t now, uint32_t count_in_bars)
{
    if (!r || !e) return MD_ERR_ARGUMENT;
    if (track >= MD_TRACKS || pattern >= MD_PATTERNS_PER_TRACK || (mode != MD_REC_OVERDUB && mode != MD_REC_REPLACE) ||
        count_in_bars > 8u || origin.unit >= MD_UNITS_PER_QUARTER || origin.reserved) return MD_ERR_RANGE;
    if (r->state >= MD_REC_COUNT_IN && r->editor) return MD_ERR_STATE;   /* a pass is running: stop it first */
    uint8_t chord_gate_max = r->chord_gate_max;
    *r = (md_record_t){.editor = e, .track = track, .pattern = pattern, .mode = mode, .origin = origin, .gate = 75};
    r->chord_gate_max = chord_gate_max;
    r->meta = armed(r)->meta;
    /* the count-in: from the next bar line (this one if on it) */
    uint32_t q = now.quarter;
    if (now.unit || q % 4u) q = q - q % 4u + 4u;
    md_position_t from = {.quarter = q + 4u * count_in_bars};
    uint32_t u;
    int status = units(r, from, &u);
    if (status) return status;
    /* the pass: the first visit of step 0 at or after it */
    uint32_t L = r->meta.length, k = u / (L * straight(&r->meta));
    k = k ? k - 1u : 0u;
    while (onset(&r->meta, k * L) < u) k++;
    r->first = k * L;
    r->start = onset(&r->meta, r->first);
    r->end = onset(&r->meta, r->first + L);
    uint32_t before = r->first ? onset(&r->meta, r->first - 1u) : 0u;
    r->window = r->first ? before + (r->start - before + 1u) / 2u : 0u;   /* nearer step 0 than the step before */
    r->state = MD_REC_COUNT_IN;
    return md_record_tick(r, now);
}

int md_record_entry(md_record_t *r, md_editor_t *e, uint8_t track, uint8_t pattern, uint8_t cursor)
{
    if (!r || !e) return MD_ERR_ARGUMENT;
    if (track >= MD_TRACKS || pattern >= MD_PATTERNS_PER_TRACK) return MD_ERR_RANGE;
    if (r->state >= MD_REC_COUNT_IN && r->editor) return MD_ERR_STATE;
    uint8_t chord_gate_max = r->chord_gate_max;
    *r = (md_record_t){.editor = e, .track = track, .pattern = pattern, .mode = MD_REC_STEP_ENTRY, .gate = 75};
    r->chord_gate_max = chord_gate_max;
    r->meta = armed(r)->meta;
    if (cursor >= r->meta.length) return MD_ERR_RANGE;
    r->cursor = cursor;
    r->state = MD_REC_ENTRY;
    return MD_OK;
}
static int entry_put(md_record_t *r, const md_step_t *s)
{
    int status = put(r, r->cursor, 1, s);
    if (status) return status;
    md_edit_seal(r->editor);   /* every step entered its own undo point */
    r->cursor = (uint8_t)((r->cursor + 1u) % armed(r)->meta.length);
    return MD_OK;
}
int md_record_rest(md_record_t *r)
{
    if (!r) return MD_ERR_ARGUMENT;
    if (r->state != MD_REC_ENTRY) return MD_ERR_STATE;
    static const md_step_t rest;
    return entry_put(r, &rest);
}
int md_record_tie(md_record_t *r)
{
    if (!r) return MD_ERR_ARGUMENT;
    if (r->state != MD_REC_ENTRY) return MD_ERR_STATE;
    if (r->meta.mode == MD_PATTERN_DRUM) return MD_ERR_UNSUPPORTED;
    const md_seq_pattern_t *p = armed(r);
    md_step_t s = p->step[r->cursor ? r->cursor - 1u : p->meta.length - 1u];
    if (!s.gate) return MD_ERR_STATE;                        /* nothing before it to tie */
    s.flags = (uint8_t)((s.flags & ~MD_STEP_SLIDE) | MD_STEP_TIE);
    s.gate = (uint8_t)(r->gate < chord_top(r) ? r->gate : chord_top(r));
    return entry_put(r, &s);
}
static int entry_write(md_record_t *r, md_rec_group_t *g)
{
    md_step_t s = {.velocity = g->velocity, .gate = (uint8_t)(r->gate < chord_top(r) ? r->gate : chord_top(r)), .probability = 100};
    if (r->meta.mode == MD_PATTERN_DRUM) {
        if (!g->hits) return MD_OK;                          /* only unmapped keys: counted, nothing to enter */
        s.payload = g->hits;
    } else if (payload_of(r, g, &s.payload)) return MD_OK;   /* refused and counted: the cursor stays */
    return entry_put(r, &s);
}

static md_rec_key_t *find_key(md_record_t *r, uint8_t source, uint8_t key)
{
    for (uint32_t k = 0; k < MD_REC_KEYS; k++)
        if (r->key[k].used && r->key[k].source == source && r->key[k].key == key) return &r->key[k];
    return NULL;
}
static md_rec_key_t *new_key(md_record_t *r, uint8_t source, uint8_t key, uint8_t group)
{
    for (uint32_t k = 0; k < MD_REC_KEYS; k++)
        if (!r->key[k].used) { r->key[k] = (md_rec_key_t){1, source, key, group}; return &r->key[k]; }
    r->overflow++;
    return NULL;
}
static int add_key(md_rec_group_t *g, uint8_t key, uint8_t velocity)
{
    for (uint32_t i = 0; i < g->count; i++) if (g->keys[i] == key) goto held;
    if (g->count == MD_REC_CHORD) return MD_ERR_CAPACITY;
    g->keys[g->count++] = key;
held:
    if (velocity > g->velocity) g->velocity = velocity;
    g->held++;
    return MD_OK;
}

int md_record_note_off(md_record_t *r, uint8_t source, uint8_t key, md_position_t at)
{
    if (!r) return MD_ERR_ARGUMENT;
    if (r->state == MD_REC_OFF) return MD_ERR_STATE;
    md_rec_key_t *k = find_key(r, source, key);
    if (!k) { if (r->meta.mode != MD_PATTERN_DRUM || r->state == MD_REC_ENTRY) r->unmatched++; return md_record_tick(r, at); }
    uint8_t gi = k->group;
    k->used = 0;
    if (gi == NO_GROUP) return md_record_tick(r, at);
    md_rec_group_t *g = &r->group[gi];
    if (g->held) g->held--;
    if (r->state == MD_REC_ENTRY) {
        if (g->held) return MD_OK;
        int status = entry_write(r, g);
        free_group(r, gi, 0);
        return status;
    }
    uint32_t u;
    int status = units(r, at, &u);
    if (status) return status;
    if (u > g->off) g->off = u;
    if (!g->held) {
        status = write_group(r, g);
        free_group(r, gi, 0);
        if (status) return status;
    }
    return md_record_tick(r, at);
}

int md_record_note_on(md_record_t *r, uint8_t source, uint8_t key, uint8_t velocity, md_position_t at)
{
    if (!r) return MD_ERR_ARGUMENT;
    if (!velocity) return md_record_note_off(r, source, key, at);   /* MIDI's note-off */
    if (r->state == MD_REC_OFF) return MD_ERR_STATE;
    if (key > 127u || velocity > 127u) return MD_ERR_RANGE;
    if (find_key(r, source, key)) {                          /* pressed again before it was let go */
        int status = md_record_note_off(r, source, key, at);
        if (status) return status;
    }
    int drum = r->meta.mode == MD_PATTERN_DRUM;
    if (r->state == MD_REC_ENTRY) {                          /* one entry: everything held together */
        md_rec_group_t *g = &r->group[0];
        g->used = 1;
        if (drum) {
            if (!new_key(r, source, key, 0)) return MD_ERR_CAPACITY;   /* counted; no hit kept for it */
            int v = drum_voice(r, key);
            if (v < 0) r->unmapped++;
            else {
                g->hits |= (uint16_t)(1u << v);
                if (velocity > g->velocity) g->velocity = velocity;
            }
            g->held++;
            return MD_OK;
        }
        if (add_key(g, key, velocity)) { r->overflow++; return MD_ERR_CAPACITY; }
        if (!new_key(r, source, key, 0)) { g->held--; return MD_ERR_CAPACITY; }
        return MD_OK;
    }
    int status = md_record_tick(r, at);
    if (status) return status;
    if (r->state != MD_REC_PASS) {                          /* the count-in, or after the pass */
        r->ignored++;
        if (!drum) new_key(r, source, key, NO_GROUP);
        return MD_OK;
    }
    uint32_t u;
    if ((status = units(r, at, &u))) return status;
    uint32_t n = nearest(&r->meta, u);
    if (n < r->first) n = r->first;
    int wrapped = n >= pass_last(r);
    if (drum) {
        int v = drum_voice(r, key);
        if (v < 0) { r->unmapped++; return MD_OK; }
        uint32_t k = wrapped ? 0u : n - r->first;
        md_step_t s = armed(r)->step[k];
        if (!s.gate) s = (md_step_t){.gate = 100, .probability = 100};
        s.payload |= (uint16_t)(1u << v);
        if (velocity > s.velocity) s.velocity = velocity;
        s.flags &= (uint8_t)~(MD_STEP_TIE | MD_STEP_SLIDE);
        return put(r, k, 1, &s);
    }
    /* a chord: join the one begun within half a straight step */
    if (r->meta.mode == MD_PATTERN_CHORD)
        for (uint32_t gi = 0; gi < MD_REC_GROUPS; gi++) {
            md_rec_group_t *g = &r->group[gi];
            uint32_t apart = u > g->on ? u - g->on : g->on - u;   /* sources' stamps may arrive out of order */
            if (!g->used || !g->held || 2u * apart >= straight(&r->meta)) continue;
            if (!new_key(r, source, key, (uint8_t)gi)) return MD_ERR_CAPACITY;
            if (add_key(g, key, velocity)) { find_key(r, source, key)->used = 0; r->overflow++; return MD_ERR_CAPACITY; }
            return MD_OK;
        }
    uint32_t gi = 0;
    while (gi < MD_REC_GROUPS && r->group[gi].used) gi++;
    if (gi == MD_REC_GROUPS) { r->overflow++; return MD_ERR_CAPACITY; }
    if (!new_key(r, source, key, (uint8_t)gi)) return MD_ERR_CAPACITY;
    for (uint32_t o = 0; o < MD_REC_GROUPS; o++) {           /* a note starting ends the ties of those before it */
        md_rec_group_t *g = &r->group[o];
        if (g->used && !g->wrapped && g->visit < n && n < g->limit) g->limit = n;
    }
    md_rec_group_t *g = &r->group[gi];
    *g = (md_rec_group_t){.used = 1, .wrapped = (uint8_t)wrapped, .on = u, .off = u, .visit = n, .limit = pass_last(r)};
    add_key(g, key, velocity);
    return MD_OK;
}

int md_record_release_source(md_record_t *r, uint8_t source, md_position_t at)
{
    if (!r) return MD_ERR_ARGUMENT;
    for (uint32_t k = 0; k < MD_REC_KEYS; k++)
        if (r->key[k].used && r->key[k].source == source) {
            int status = md_record_note_off(r, source, r->key[k].key, at);
            if (status) return status;
        }
    return MD_OK;
}

/* Always ends the pass and closes its undo point, whatever `now` is (a bad position extends no note). The caller
 * stops the recorder whenever recording ends: disarm, transport stop, a pattern or project change. */
int md_record_stop(md_record_t *r, md_position_t now)
{
    if (!r) return MD_ERR_ARGUMENT;
    if (r->state == MD_REC_ENTRY || r->state == MD_REC_COUNT_IN) {   /* an entry not let go is not entered */
        memset(r->key, 0, sizeof r->key);
        memset(r->group, 0, sizeof r->group);
        r->state = MD_REC_OFF;
        return MD_OK;
    }
    if (r->state == MD_REC_OFF) return MD_OK;
    uint32_t u = 0;
    int status = units(r, now, &u);
    for (uint32_t gi = 0; gi < MD_REC_GROUPS; gi++) {
        md_rec_group_t *g = &r->group[gi];
        if (!g->used) continue;
        if (!status && g->held && u > g->off) g->off = u;
        write_group(r, g);
        free_group(r, gi, 0);
    }
    int closed = finish(r);
    return status ? status : closed;
}
