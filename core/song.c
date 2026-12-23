/* SPDX-License-Identifier: GPL-3.0-only */
#include "core/song.h"
#include <stddef.h>
#include <string.h>

static int zero(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    for (uint32_t i = 0; i < n; i++) if (b[i]) return 0;
    return 1;
}
static int section_valid(const md_section_t *s)
{
    for (uint32_t t = 0; t < MD_PROJECT_TRACKS; t++)
        if (s->pattern[t] >= MD_PATTERNS_PER_TRACK && s->pattern[t] != MD_PATTERN_HOLD && s->pattern[t] != MD_PATTERN_REST)
            return 0;
    return s->bars && s->bars <= 64u && s->transpose >= -48 && s->transpose <= 48 && s->mute_mask <= 15u && !s->flags &&
           zero(s->reserved, sizeof s->reserved);
}
int md_song_init(md_song_t *g, const md_section_t *sections, uint8_t count, uint8_t loop)
{
    if (!g || !sections) return MD_ERR_ARGUMENT;
    if (!count || count > MD_MAX_SECTIONS || loop > 1u) return MD_ERR_RANGE;
    for (uint32_t i = 0; i < count; i++) if (!section_valid(&sections[i])) return MD_ERR_RANGE;
    *g = (md_song_t){.section = sections, .count = count, .loop = loop, .next = MD_SONG_NONE, .request = MD_SONG_NONE};
    return MD_OK;
}
uint32_t md_song_section_bar(const md_song_t *g, uint8_t section)
{
    uint32_t bar = 0;
    for (uint32_t i = 0; g && i < section && i < g->count; i++) bar += g->section[i].bars;
    return bar;
}
uint32_t md_song_bars(const md_song_t *g) { return g ? md_song_section_bar(g, g->count) : 0u; }

/* a + bars (positions wrap with the quarter count) */
static md_position_t bar_line(md_position_t origin, uint32_t bars)
{
    return (md_position_t){.quarter = origin.quarter + 4u * bars, .unit = origin.unit};
}
static int32_t compare(md_position_t a, md_position_t b)   /* <0, 0, >0 (positions within half the wrap) */
{
    int32_t d = (int32_t)(a.quarter - b.quarter);
    return d ? d : (int32_t)a.unit - (int32_t)b.unit;
}
static uint8_t silent(const md_section_t *s, uint32_t t, uint8_t rest)
{
    return (uint8_t)(((rest >> t) & 1u) || (t < MD_PROJECT_TRACKS && ((s->mute_mask >> t) & 1u)));
}
/* the tracks resting in section s entered from a section in which `rest` rested (HOLD keeps a rest) */
static uint8_t rests(const md_section_t *s, uint8_t rest)
{
    uint8_t r = 0;
    for (uint32_t t = 0; t < MD_PROJECT_TRACKS; t++) {
        uint8_t p = s->pattern[t];
        if (p == MD_PATTERN_REST || (p == MD_PATTERN_HOLD && ((rest >> t) & 1u))) r |= (uint8_t)(1u << t);
    }
    return r;
}
/* Ask the sequencer for every track's change at the boundary into g->next (or the end). */
static int ask(md_song_t *g, md_seq_t *seq)
{
    for (uint8_t t = 0; t < MD_TRACKS; t++) {
        md_seq_change_t c = {.at = g->boundary, .pattern = MD_PATTERN_HOLD};
        if (g->next == MD_SONG_NONE) {
            c.silent = 1;                                   /* the end: everything released */
            c.transpose = t < MD_PROJECT_TRACKS ? g->section[g->current].transpose : 0;
        } else {
            const md_section_t *s = &g->section[g->next];
            if (t < MD_PROJECT_TRACKS) {
                uint8_t p = s->pattern[t];
                c.pattern = p == MD_PATTERN_REST ? MD_PATTERN_HOLD : p;
                c.silent = silent(s, t, g->next_rest);
                c.transpose = s->transpose;
            }
        }
        int status = md_seq_change(seq, t, &c);
        if (status) return status;
    }
    return MD_OK;
}
/* The section after `current` in the song's order, and where it starts. */
static void follow(md_song_t *g)
{
    g->next_bar = g->end_bar = g->start_bar + g->section[g->current].bars;
    g->boundary = bar_line(g->origin, g->next_bar);
    g->next = g->current + 1u < g->count ? (uint8_t)(g->current + 1u) : g->loop ? 0u : MD_SONG_NONE;
    g->next_rest = g->next == MD_SONG_NONE ? 0u : rests(&g->section[g->next], g->rest);
    g->launched = 0;
}

/* Where a track is `bars` bars and `units` units after its pattern started there with visit 0: the visits made
 * before that moment, the step it is inside, and how far ahead the next step starts. Swing keeps a pair's
 * length (2 straight steps), and every division's pair divides a bar except the whole-bar step's (two bars). */
static void phase(const md_pattern_meta_t *m, uint32_t bars, uint32_t units, uint64_t *visits, uint8_t *cursor,
                  uint32_t *ahead, uint32_t *since)
{
    uint32_t span0 = md_step_span_units(m->division, m->swing, 0), pair = 2u * md_step_straight_units(m->division);
    uint32_t length = m->length, pairs_mod, r;
    uint64_t pairs;
    if (MD_UNITS_PER_BAR % pair == 0) {
        uint32_t per_bar = MD_UNITS_PER_BAR / pair;
        pairs = (uint64_t)bars * per_bar + units / pair;
        r = units % pair;
        pairs_mod = ((bars % length) * (per_bar % length) + (units / pair) % length) % length;
    } else {                                            /* one pair in two bars */
        pairs = bars / 2u;
        r = (bars % 2u) * MD_UNITS_PER_BAR + units;
        pairs_mod = (bars / 2u) % length;
    }
    uint32_t extra = r ? 1u + (r > span0) : 0u;          /* the pair's steps that started before the moment */
    *visits = 2u * pairs + extra;
    *cursor = (uint8_t)((2u * pairs_mod + extra) % length);
    *ahead = !r ? 0u : r <= span0 ? span0 - r : pair - r;
    *since = r > span0 ? r - span0 : r;                  /* how long ago the step it is inside started */
}
/* Was track t silent (resting or muted) at song unit u (pass 0)? */
static int silent_at(const md_song_t *g, uint32_t t, uint32_t u)
{
    uint8_t rest = 0;
    uint32_t bar = 0;
    for (uint32_t k = 0; k < g->count; k++) {
        rest = rests(&g->section[k], rest);
        bar += g->section[k].bars;
        if (u < bar * MD_UNITS_PER_BAR) return silent(&g->section[k], t, rest);
    }
    return 0;
}

int md_song_start(md_song_t *g, md_seq_t *seq, md_position_t at, uint8_t section, uint32_t bar, uint32_t unit,
                  const uint8_t selected[MD_TRACKS])
{
    if (!g || !g->section || !seq || !seq->bank || !selected) return MD_ERR_ARGUMENT;
    for (uint32_t t = 0; t < MD_TRACKS; t++) if (selected[t] >= MD_PATTERNS_PER_TRACK) return MD_ERR_RANGE;
    if (section >= g->count || bar >= g->section[section].bars || unit >= MD_UNITS_PER_BAR || at.reserved ||
        at.unit >= MD_UNITS_PER_QUARTER) return MD_ERR_RANGE;
    uint32_t start = md_song_section_bar(g, section), song_units = (start + bar) * MD_UNITS_PER_BAR + unit;
    /* the song's first bar: at minus the song position, on a bar line */
    uint32_t at_units = at.unit, quarters = song_units / MD_UNITS_PER_QUARTER, rem = song_units % MD_UNITS_PER_QUARTER;
    if (at_units < rem) { at_units += MD_UNITS_PER_QUARTER; quarters++; }
    md_position_t origin = {.quarter = at.quarter - quarters, .unit = (uint16_t)(at_units - rem)};
    if (origin.unit || origin.quarter % 4u) return MD_ERR_RANGE;
    md_song_t s = *g;
    for (uint32_t t = 0; t < MD_TRACKS; t++) s.initial[t] = selected[t];
    s.origin = origin;
    s.current = section;
    s.start_bar = start;
    s.rest = 0;
    for (uint32_t k = 0; k <= section; k++) s.rest = rests(&g->section[k], s.rest);
    md_seq_place_t place[MD_TRACKS];
    const md_section_t *now = &g->section[section];
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        uint32_t origin_bar = 0;
        uint8_t pattern = s.initial[t];
        if (t < MD_PROJECT_TRACKS && !((s.rest >> t) & 1u)) {
            for (uint32_t k = section + 1u; k-- > 0;) {      /* the section this track's pattern started in */
                uint8_t p = g->section[k].pattern[t];
                if (p == MD_PATTERN_HOLD) continue;
                pattern = p;
                origin_bar = md_song_section_bar(g, (uint8_t)k);
                break;
            }
        }
        const md_pattern_meta_t *m = &seq->bank->pattern[t][pattern].meta;
        uint32_t ahead, since;
        md_seq_place_t *p = &place[t];
        *p = (md_seq_place_t){.pattern = pattern, .silent = silent(now, t, s.rest),
                              .transpose = t < MD_PROJECT_TRACKS ? now->transpose : 0};
        phase(m, start + bar - origin_bar, unit, &p->visits, &p->cursor, &ahead, &since);
        /* Between two steps' starts: inside the one before (visits > 0 then). Its lock was applied only if the
         * track was not silent when it started (a step can start in an earlier section only when it is longer
         * than a bar: the whole-bar step swung). */
        p->inside = ahead > 0 && !silent_at(g, t, song_units - since);
        if (md_position_add(at, ahead, &p->next)) return MD_ERR_RANGE;
    }
    int status = md_seq_start(seq, at);
    for (uint8_t t = 0; !status && t < MD_TRACKS; t++) status = md_seq_place(seq, t, &place[t]);
    if (status) return status;
    s.playing = 1;
    s.ended = 0;
    s.request = MD_SONG_NONE;
    follow(&s);
    *g = s;
    status = ask(g, seq);
    if (status) g->playing = 0;
    return status;
}

static int take(md_song_t *g, md_seq_t *seq, uint8_t section, uint32_t line);
int md_song_block(md_song_t *g, md_seq_t *seq, const md_transport_t *clock)
{
    if (!g || !seq || !clock) return MD_ERR_ARGUMENT;
    /* strictly past: a line at this block's start is made by the sequencer in this block, after this call */
    if (!g->playing || compare(clock->position, g->boundary) <= 0) return 0;
    if (g->next == MD_SONG_NONE) {
        g->playing = 0;
        g->ended = 1;
        g->request = MD_SONG_NONE;
        return MD_SONG_ENDED;
    }
    g->current = g->next;
    g->start_bar = g->next_bar;
    g->rest = g->next_rest;
    follow(g);
    int status;
    if (g->request != MD_SONG_NONE) {   /* a launch asked for at the line just made */
        uint8_t section = g->request;
        g->request = MD_SONG_NONE;
        status = take(g, seq, section, g->request_bar);
    } else if ((status = ask(g, seq))) g->playing = 0;
    return status ? status : MD_SONG_ADVANCED;
}

/* Ask for `section` at bar `line` (0: the end of the section playing). */
static int take(md_song_t *g, md_seq_t *seq, uint8_t section, uint32_t line)
{
    uint32_t end = g->end_bar;   /* (not the table's bars: the section playing may have been cut or deleted since) */
    if (line && line < end) end = line;
    g->next_bar = end;
    g->boundary = bar_line(g->origin, end);
    g->next = section;
    g->next_rest = rests(&g->section[section], g->rest);
    g->launched = 1;
    int status = ask(g, seq);
    if (status) g->playing = 0;
    return status;
}
int md_song_launch(md_song_t *g, md_seq_t *seq, const md_transport_t *clock, uint8_t section, uint32_t at_bar)
{
    if (!g || !seq || !clock) return MD_ERR_ARGUMENT;
    if (!g->playing) return MD_ERR_STATE;
    if (section >= g->count || at_bar > 1u) return MD_ERR_RANGE;
    /* the next bar line strictly after the clock, counted from the song's first bar */
    uint32_t line = at_bar ? (uint32_t)(clock->position.quarter - g->origin.quarter) / 4u + 1u : 0u;
    if (compare(clock->position, g->boundary) >= 0) {   /* the change at the line is not made yet: after it */
        g->request = section;
        g->request_bar = line;
        return MD_OK;
    }
    g->request = MD_SONG_NONE;
    return take(g, seq, section, line);
}

static uint8_t find(const uint8_t *tags, uint8_t count, uint8_t tag)
{
    for (uint32_t j = 0; j < count; j++) if (tags[j] == tag) return (uint8_t)j;
    return MD_SONG_NONE;
}
/* A table edited while the song plays (decision 012): the section playing goes on to its end. With tags (the
 * editor's, distinct), every section is found again by its tag: the one playing keeps playing as the section it is
 * now (an edit to it heard the next time round), a launch or a request follows its section, and if the section
 * playing was deleted, the first of the ones after it that is left plays next. Without tags, by place. */
int md_song_retable(md_song_t *g, md_seq_t *seq, const md_section_t *sections, const uint8_t *tags, uint8_t count,
                    uint8_t loop)
{
    if (!g || !seq || !sections) return MD_ERR_ARGUMENT;
    if (!count || count > MD_MAX_SECTIONS || loop > 1u) return MD_ERR_RANGE;
    for (uint32_t i = 0; i < count; i++) if (!section_valid(&sections[i])) return MD_ERR_RANGE;
    const uint8_t *old = g->tag;
    uint8_t had = g->count, follow = MD_SONG_NONE, gone = 0;
    if (g->playing && old && tags) {
        uint8_t now = g->current < had ? find(tags, count, old[g->current]) : MD_SONG_NONE;
        if (now == MD_SONG_NONE) {   /* the one playing was deleted: the next left after it (round, if it loops) */
            gone = 1;
            for (uint32_t i = 1; i < had && follow == MD_SONG_NONE; i++) {
                uint32_t k = g->current + i;
                if (k >= had && !loop) break;
                follow = find(tags, count, old[k % had]);
            }
            now = follow == MD_SONG_NONE ? (uint8_t)(count - 1u) : follow ? (uint8_t)(follow - 1u) : (uint8_t)(count - 1u);
        }
        g->current = now;
        if (g->launched && g->next != MD_SONG_NONE) {
            g->next = g->next < had ? find(tags, count, old[g->next]) : MD_SONG_NONE;
            if (g->next == MD_SONG_NONE) g->launched = 0;
        }
        if (g->request != MD_SONG_NONE) g->request = g->request < had ? find(tags, count, old[g->request]) : MD_SONG_NONE;
    }
    g->section = sections;
    g->tag = tags;
    g->count = count;
    g->loop = loop;
    if (g->request != MD_SONG_NONE && g->request >= count) g->request = MD_SONG_NONE;
    if (!g->playing) return MD_OK;
    if (g->current >= count) g->current = (uint8_t)(count - 1u);
    if (gone && !g->launched) g->next = follow;
    else if (!(g->launched && g->next != MD_SONG_NONE && g->next < count))
        g->next = g->current + 1u < count ? (uint8_t)(g->current + 1u) : loop ? 0u : MD_SONG_NONE;
    g->next_rest = g->next == MD_SONG_NONE ? 0u : rests(&g->section[g->next], g->rest);
    int status = ask(g, seq);
    if (status) g->playing = 0;
    return status;
}
int md_song_stop(md_song_t *g, md_seq_t *seq)
{
    if (!g || !seq) return MD_ERR_ARGUMENT;
    int status = md_seq_song_off(seq);
    if (status) return status;
    g->playing = 0;
    g->request = MD_SONG_NONE;
    return MD_OK;
}
