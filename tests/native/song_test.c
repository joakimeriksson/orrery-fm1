/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/song.c module/seq.c core/transport.c core/instrument.c core/router.c tests/native/fake_processors.c
#include "core/song.h"
#include "core/router.h"
#include "fake_processors.h"
#include "test.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* 105 BPM at 44.1 kHz: 25200 samples a quarter, 21 samples every 8 units, so every position this test uses
 * (steps, swings and gates on multiples of 8 units) is an exact sample in any run. */
#define BPM 105u
#define UNITS(sample) ((sample) / 21u * 8u)
#define BAR MD_UNITS_PER_BAR
#define LOCK_TARGET (MD_TARGET_INSTRUMENT | 1u)
#define BASE 40
#define LOG_MAX 8192u

typedef struct { uint32_t units; md_seq_event_t e; } row_t;
typedef struct { row_t row[LOG_MAX]; uint32_t count; } log_t;
typedef struct { uint32_t units; uint8_t track; uint16_t key; } onset_t;   /* key: a pitch, or 1000 + a drum voice */
typedef struct {
    md_seq_bank_t bank;
    md_seq_t seq;
    md_transport_t clock;
    md_song_t song;
    md_router_t *router;
    uint32_t token, start_units, sample, ended, advanced, partition;   /* partition: fixed block length, 0 random */
} fixture_t;

static md_note_token_t allocate(void *c)
{
    fixture_t *f = c;
    if (f->router) return md_router_next_token(f->router);
    if (!++f->token) f->token++;
    return f->token;
}
static int base(void *c, uint8_t track, uint16_t target, int32_t *v) { (void)c; (void)track; (void)target; *v = BASE; return MD_OK; }

static void pattern(md_seq_bank_t *b, uint32_t t, uint32_t p, uint8_t mode, uint8_t length, uint8_t division, uint8_t swing,
                    uint16_t first, uint8_t gate)
{
    md_seq_pattern_t *x = &b->pattern[t][p];
    x->meta = (md_pattern_meta_t){.length = length, .division = division, .swing = swing, .mode = mode};
    for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++) {
        uint16_t payload = mode == MD_PATTERN_DRUM ? (uint16_t)(1u << (k % 3u)) : (uint16_t)(first + k % 7u);
        x->step[k] = (md_step_t){.payload = payload, .velocity = 100, .gate = gate, .probability = 100};
    }
}
/* the bank every test plays: five tracks of two patterns each, lengths and divisions that do not divide a bar */
static void bank(md_seq_bank_t *b)
{
    memset(b, 0, sizeof *b);
    b->seed = 0x50a6u;
    for (uint32_t i = 0; i < 3u; i++) b->global_owner[i] = MD_AUTOMATION_UNOWNED;
    for (uint32_t t = 0; t < MD_TRACKS; t++)
        for (uint32_t p = 0; p < MD_PATTERNS_PER_TRACK; p++) pattern(b, t, p, MD_PATTERN_MONO, 4, MD_DIV_16TH, 50, 60, 50);
    pattern(b, 0, 0, MD_PATTERN_MONO, 3, MD_DIV_16TH, 55, 40, 50);   /* bass: three swung sixteenths */
    pattern(b, 0, 1, MD_PATTERN_MONO, 5, MD_DIV_8TH_T, 50, 50, 75);  /* five eighth triplets */
    pattern(b, 1, 0, MD_PATTERN_MONO, 7, MD_DIV_32ND, 50, 60, 50);   /* lead: seven thirty-seconds */
    pattern(b, 1, 1, MD_PATTERN_MONO, 4, MD_DIV_QUARTER, 50, 70, 190);   /* four long quarters */
    pattern(b, 2, 0, MD_PATTERN_CHORD, 2, MD_DIV_HALF, 50, 48, 150); /* chords: halves that overlap */
    pattern(b, 2, 1, MD_PATTERN_CHORD, 3, MD_DIV_8TH, 60, 52, 190);
    pattern(b, 3, 0, MD_PATTERN_DRUM, 16, MD_DIV_16TH, 50, 0, 50);
    pattern(b, 3, 1, MD_PATTERN_DRUM, 6, MD_DIV_8TH_T, 50, 0, 50);
    pattern(b, 4, 0, MD_PATTERN_DRUM, 5, MD_DIV_16TH, 60, 0, 50);
}
static md_section_t section(uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3, uint8_t bars, int8_t transpose, uint8_t mute)
{
    return (md_section_t){.pattern = {p0, p1, p2, p3}, .bars = bars, .transpose = transpose, .mute_mask = mute};
}
#define H MD_PATTERN_HOLD
#define R MD_PATTERN_REST
static md_section_t SONG[5];
static void song(void)
{
    SONG[0] = section(0, 0, 0, 0, 2, 0, 0);
    SONG[1] = section(1, H, 1, H, 1, 5, 0);
    SONG[2] = section(H, 1, R, 0, 3, -3, 8);   /* the drums muted: they keep their phase */
    SONG[3] = section(0, H, H, 1, 1, 0, 0);    /* the chords HOLD a rest: still resting */
    SONG[4] = section(H, 0, 0, H, 2, 2, 1);    /* the bass muted, holding */
}

static int setup(fixture_t *f, const md_section_t *s, uint8_t count, uint8_t loop)
{
    bank(&f->bank);
#ifdef SONG_TEST_BLOCK
    f->partition = SONG_TEST_BLOCK;   /* every run at one block length (a check by hand, not in the suite) */
#else
    f->partition = 0;
#endif
    if (md_seq_init(&f->seq, &f->bank, (md_seq_callbacks_t){f, allocate, base})) return 1;
    if (md_transport_init(&f->clock, BPM * 256u)) return 1;
    return md_song_init(&f->song, s, count, loop) != MD_OK;
}
/* start where the song is `bar` bars and `unit` units into `section`: the transport at that song position */
static int start(fixture_t *f, uint8_t section, uint32_t bar, uint32_t unit)
{
    uint32_t units = (md_song_section_bar(&f->song, section) + bar) * BAR + unit;
    md_position_t at = {.quarter = units / MD_UNITS_PER_QUARTER, .unit = (uint16_t)(units % MD_UNITS_PER_QUARTER)};
    f->start_units = units;
    f->ended = f->advanced = f->sample = 0;
    static const uint8_t selected[MD_TRACKS] = {0};
    int status = md_song_start(&f->song, &f->seq, at, section, bar, unit, selected);
    if (status) return status;
    return md_transport_start(&f->clock, at);
}
/* play until the song position `until` (units), in blocks of random lengths */
static int run(fixture_t *f, uint32_t until, log_t *log, uint32_t seed)
{
    uint32_t sample = f->sample;
    while (f->start_units + UNITS(sample) < until) {
        seed = seed * 1664525u + 1013904223u;
        uint32_t n = f->partition ? f->partition : 1u + (seed >> 24);
        /* the last block ends at `until` (rounded up to a sample), so a check there sees that very moment */
        uint32_t left = (until - f->start_units + 7u) / 8u * 21u - sample;   /* `until` is on the grid here */
        if (n > left) n = left;
        int status = md_song_block(&f->song, &f->seq, &f->clock);
        if (status < 0) return status;
        if (status & MD_SONG_ENDED) f->ended++;
        if (status & MD_SONG_ADVANCED) f->advanced++;
        if ((status = md_seq_begin(&f->seq, &f->clock, n))) return status;
        md_seq_event_t e;
        while ((status = md_seq_next(&f->seq, &e)) > 0) {
            uint32_t at = sample + e.timed.offset;
            if (at % 21u) return MD_ERR_STATE;                     /* nothing off this test's grid */
            if (log) {
                if (log->count >= LOG_MAX) return MD_ERR_CAPACITY;
                log->row[log->count++] = (row_t){f->start_units + UNITS(at), e};
            }
            /* the router hears the chords' track only (the fakes take no drum hits) */
            if (f->router && e.timed.event.track == 2 && (status = md_router_event(f->router, &e.timed.event)) &&
                status != MD_ERR_CAPACITY) return status;            /* four voices: a chord and the live note do not all fit */
        }
        if (status < 0) return status;
        if ((status = md_transport_advance(&f->clock, n))) return status;
        sample += n;
        f->sample = sample;
    }
    return MD_OK;
}

/* ---- an independent model of where the notes fall: closed-form onsets, section by section ---- */
static const int8_t MAJOR[4] = {0, 4, 7, 12};
static uint32_t onset(const md_pattern_meta_t *m, uint32_t n)
{
    uint32_t straight = md_step_straight_units(m->division), span0 = md_step_span_units(m->division, m->swing, 0);
    return n / 2u * 2u * straight + (n & 1u) * span0;
}
static uint32_t model(const fixture_t *f, const md_section_t *s, uint8_t count, uint8_t loop, uint32_t until,
                      onset_t *out, uint32_t max)
{
    uint32_t n = 0;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        uint8_t pat = 0, resting = 0;   /* every track starts on pattern 0, from the song's first bar */
        uint32_t origin = 0, bar = 0;
        for (uint32_t k = 0; bar * BAR < until; k = k + 1u < count ? k + 1u : 0u) {
            if (k == 0 && bar && !loop) break;
            const md_section_t *x = &s[k];
            uint8_t e = t < MD_PROJECT_TRACKS ? x->pattern[t] : H;
            if (e == R) resting = 1;
            else if (e != H) { resting = 0; pat = e; origin = bar * BAR; }
            uint32_t from = bar * BAR, to = (bar + x->bars) * BAR;
            int quiet = resting || (t < MD_PROJECT_TRACKS && ((x->mute_mask >> t) & 1u));
            const md_seq_pattern_t *p = &f->bank.pattern[t][pat];
            for (uint32_t v = 0;; v++) {
                uint32_t at = origin + onset(&p->meta, v);
                if (at >= to || at >= until) break;
                if (at < from || quiet) continue;
                const md_step_t *st = &p->step[v % p->meta.length];
                int8_t tr = t < MD_PROJECT_TRACKS ? x->transpose : 0;
                if (p->meta.mode == MD_PATTERN_DRUM) {
                    for (uint16_t b = 0; b < 14u; b++)
                        if ((st->payload >> b) & 1u && n < max) out[n++] = (onset_t){at, (uint8_t)t, (uint16_t)(1000u + b)};
                } else if (p->meta.mode == MD_PATTERN_MONO) {
                    if (n < max) out[n++] = (onset_t){at, (uint8_t)t, (uint16_t)(st->payload + p->meta.transpose + tr)};
                } else {
                    for (uint32_t i = 0; i < 4u; i++)
                        if (n < max) out[n++] = (onset_t){at, (uint8_t)t, (uint16_t)((st->payload & 255u) + MAJOR[i] + tr)};
                }
            }
            bar += x->bars;
        }
    }
    return n;
}
static uint32_t until_units = UINT32_MAX;   /* onsets() counts those before it (a run's last block goes past) */
static uint32_t onsets(const log_t *log, uint32_t from, onset_t *out, uint32_t max)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < log->count && n < max; i++) {
        const md_event_t *e = &log->row[i].e.timed.event;
        if (log->row[i].units < from || log->row[i].units >= until_units) continue;
        if (e->kind == MD_EVENT_NOTE_ON) out[n++] = (onset_t){log->row[i].units, e->track, e->data.note.key};
        else if (e->kind == MD_EVENT_HIT) out[n++] = (onset_t){log->row[i].units, e->track, (uint16_t)(1000u + e->data.hit.voice)};
    }
    return n;
}
static int before(const onset_t *a, const onset_t *b)
{
    if (a->units != b->units) return a->units < b->units;
    if (a->track != b->track) return a->track < b->track;
    return a->key < b->key;
}
static void sort(onset_t *x, uint32_t n)
{
    for (uint32_t i = 1; i < n; i++)
        for (uint32_t j = i; j && before(&x[j], &x[j - 1u]); j--) { onset_t s = x[j]; x[j] = x[j - 1u]; x[j - 1u] = s; }
}
static int same(onset_t *a, uint32_t na, onset_t *b, uint32_t nb)
{
    sort(a, na);
    sort(b, nb);
    for (uint32_t i = 0; i < na && i < nb; i++)
        if (a[i].units != b[i].units || a[i].track != b[i].track || a[i].key != b[i].key) {
            fprintf(stderr, "onset %u: %u t%u k%u against %u t%u k%u\n", (unsigned)i, (unsigned)a[i].units,
                    (unsigned)a[i].track, (unsigned)a[i].key, (unsigned)b[i].units, (unsigned)b[i].track, (unsigned)b[i].key);
            return 0;
        }
    if (na != nb) fprintf(stderr, "%u onsets against %u\n", (unsigned)na, (unsigned)nb);
    return na == nb;
}

static fixture_t F, G;
static uint32_t trace_onsets, seek_points;
static log_t LA, LB;
static onset_t OA[4096], OB[4096];

static int test_polymetric_trace(void)
{
    song();
    /* two passes of the looping song, every block a random length */
    CHECK(setup(&F, SONG, 5, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    uint32_t until = 2u * md_song_bars(&F.song) * BAR;
    until_units = until;
    LA.count = 0;
    CHECK(run(&F, until, &LA, 7) == MD_OK);
    CHECK(F.advanced == 2u * 5u - 1u && F.ended == 0);
    uint32_t na = onsets(&LA, 0, OA, 4096), nb = model(&F, SONG, 5, 1, until, OB, 4096);
    CHECK(na > 200u && same(OA, na, OB, nb));
    trace_onsets = na;
    /* another partition, the same notes */
    CHECK(setup(&G, SONG, 5, 1) == 0 && start(&G, 0, 0, 0) == MD_OK);
    LB.count = 0;
    CHECK(run(&G, until, &LB, 12345) == MD_OK);
    CHECK(onsets(&LB, 0, OB, 4096) == na && same(OA, na, OB, na));
    until_units = UINT32_MAX;
    return 0;
}

/* HOLD keeps the step: the lead's seven-step pattern goes on through section 1 where it was */
static int test_hold_phase(void)
{
    song();
    CHECK(setup(&F, SONG, 5, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 3u * BAR, &LA, 3) == MD_OK);
    /* the first lead note in section 1 (bar 2) is step 2 * 32 % 7 = 1, transposed by 5: a fresh pattern would be 0 */
    for (uint32_t i = 0; i < LA.count; i++) {
        const md_event_t *e = &LA.row[i].e.timed.event;
        if (e->kind != MD_EVENT_NOTE_ON || e->track != 1 || LA.row[i].units < 2u * BAR) continue;
        CHECK(LA.row[i].units == 2u * BAR && e->data.note.key == 60 + 64 % 7 + 5);
        break;
    }
    return 0;
}

/* REST releases the chords at the bar line, a live note on that track stays, and HOLD after it still rests */
static int test_rest_releases(void)
{
    song();
    static md_router_t router;
    static md_instrument_t inst[MD_TRACKS];
    static fake_instrument_state_t state[MD_TRACKS];
    md_instrument_t *tracks[MD_TRACKS];
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        CHECK(md_instrument_init(&inst[t], &FAKE_INSTRUMENT, &state[t], sizeof state[t], MD_SAMPLE_RATE) == MD_OK);
        tracks[t] = &inst[t];
    }
    CHECK(md_router_init(&router, tracks) == MD_OK);
    CHECK(setup(&F, SONG, 5, 1) == 0);
    /* section 1's chord: one a bar, gate 150 %, so it crosses into the REST (the fakes have four voices) */
    F.bank.pattern[2][1].meta = (md_pattern_meta_t){.length = 1, .division = MD_DIV_BAR, .swing = 50, .mode = MD_PATTERN_CHORD};
    F.bank.pattern[2][1].step[0].gate = 150;
    F.router = &router;
    CHECK(start(&F, 0, 0, 0) == MD_OK);
    md_event_t live = {.kind = MD_EVENT_NOTE_ON, .track = 2, .source = MD_SOURCE_PANEL, .token = md_router_next_token(&router)};
    live.data.note.key = 30;
    live.data.note.velocity = 90;
    CHECK(md_router_event(&router, &live) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 3u * BAR - 8u, &LA, 5) == MD_OK);
    CHECK(state[2].voice_count == 4u);                                 /* the live note and the bar-long chord's three */
    CHECK(run(&F, 3u * BAR + 8u, &LA, 6) == MD_OK);
    uint32_t releases = 0;
    for (uint32_t i = 0; i < LA.count; i++) {
        const md_event_t *e = &LA.row[i].e.timed.event;
        if (e->track == 2 && e->kind == MD_EVENT_SOURCE_RELEASE && LA.row[i].units == 3u * BAR) releases++;
    }
    CHECK(releases == 1u && state[2].voice_count == 1u);               /* only the live note is left */
    LA.count = 0;
    CHECK(run(&F, 7u * BAR, &LA, 8) == MD_OK);                          /* sections 2 and 3: resting */
    for (uint32_t i = 0; i < LA.count; i++)
        CHECK(!(LA.row[i].units < 7u * BAR && LA.row[i].e.timed.event.track == 2 &&
                LA.row[i].e.timed.event.kind == MD_EVENT_NOTE_ON));
    CHECK(run(&F, 7u * BAR + 8u, &LA, 9) == MD_OK);                     /* section 4 plays it again from step 0 */
    uint32_t ons = 0;
    for (uint32_t i = 0; i < LA.count; i++) {
        const md_event_t *e = &LA.row[i].e.timed.event;
        if (e->track == 2 && e->kind == MD_EVENT_NOTE_ON) { CHECK(LA.row[i].units == 7u * BAR); ons++; }
    }
    CHECK(ons == 4u);
    F.router = NULL;
    return 0;
}

/* A pattern change at the bar line releases the old notes before the new ones start, at the same sample */
static int test_change_during_held_notes(void)
{
    song();
    CHECK(setup(&F, SONG, 5, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 2u * BAR + 8u, &LA, 11) == MD_OK);
    int released = -1, started = -1;
    for (uint32_t i = 0; i < LA.count; i++) {
        const row_t *r = &LA.row[i];
        if (r->units != 2u * BAR || r->e.timed.event.track != 2) continue;   /* chords: pattern 0 to 1 at bar 2 */
        if (r->e.timed.event.kind == MD_EVENT_SOURCE_RELEASE && released < 0) released = (int)i;
        if (r->e.timed.event.kind == MD_EVENT_NOTE_ON && started < 0) started = (int)i;
    }
    CHECK(released >= 0 && started > released);
    /* into HOLD the chord sounding over the line is not released there: its notes end when their gate does */
    static md_section_t held[2];
    held[0] = section(0, 0, 1, 0, 1, 0, 0);
    held[1] = section(H, H, H, H, 1, 0, 0);
    CHECK(setup(&F, held, 2, 0) == 0 && start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 2u * BAR, &LA, 12) == MD_OK);
    uint32_t late_offs = 0;
    for (uint32_t i = 0; i < LA.count; i++) {
        const row_t *r = &LA.row[i];
        if (r->e.timed.event.track != 2) continue;
        CHECK(!(r->units == BAR && r->e.timed.event.kind == MD_EVENT_SOURCE_RELEASE));
        /* the last chord of bar 0 starts 4800 + 4800 * 60 / 50 - 9600 = 5760 before the line, gate 9120 */
        if (r->e.timed.event.kind == MD_EVENT_NOTE_OFF && r->units == BAR - 9600u + 5760u + 9120u) late_offs++;
    }
    CHECK(late_offs == 4u);
    return 0;
}

/* the parameter a track's notes sound with: the last lock or restore at or before the note */
static int32_t in_force(const log_t *log, uint8_t track, uint32_t units)
{
    int32_t v = BASE;
    for (uint32_t i = 0; i < log->count && log->row[i].units <= units; i++) {
        const md_event_t *e = &log->row[i].e.timed.event;
        if (e->kind == MD_EVENT_PARAM && e->track == track && e->data.param.id == LOCK_TARGET) v = e->data.param.value;
    }
    return v;
}
/* Seek: from anywhere, the same notes and parameters as playing from the first bar, with chance and locks */
static int test_seek(void)
{
    song();
    static const struct { uint8_t section; uint32_t bar, unit; } at[] = {
        {0, 0, 0}, {0, 1, 0}, {0, 0, 1320}, {0, 1, 9600 + 8}, {1, 0, 0}, {1, 0, 3200 * 2 + 1600},
        {2, 0, 0}, {2, 1, 17000}, {2, 2, 38392}, {3, 0, 600}, {4, 0, 0}, {4, 1, 25600},
    };
    CHECK(setup(&F, SONG, 5, 0) == 0);
    for (uint32_t k = 0; k < 64u; k++) {   /* chance on every third step; a lock on two steps of the bass */
        F.bank.pattern[0][1].step[k].probability = k % 3u ? 100 : 55;
        F.bank.pattern[1][0].step[k].probability = k % 3u == 1u ? 45 : 100;
    }
    F.bank.locks[0] = (md_lock_t){.step = (0 * 4 + 0) * 64 + 2, .target = LOCK_TARGET, .value = 9};
    F.bank.locks[1] = (md_lock_t){.step = (0 * 4 + 1) * 64 + 1, .target = LOCK_TARGET, .value = 7};
    F.bank.lock_count = 2;
    G.bank = F.bank;
    uint32_t until = md_song_bars(&F.song) * BAR;
    CHECK(start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, until, &LA, 21) == MD_OK);
    for (uint32_t i = 0; i < sizeof at / sizeof at[0]; i++) {
        CHECK(md_seq_init(&G.seq, &F.bank, (md_seq_callbacks_t){&G, allocate, base}) == MD_OK);
        CHECK(md_transport_init(&G.clock, BPM * 256u) == MD_OK);
        CHECK(md_song_init(&G.song, SONG, 5, 0) == MD_OK);
        CHECK(start(&G, at[i].section, at[i].bar, at[i].unit) == MD_OK);
        LB.count = 0;
        CHECK(run(&G, until, &LB, 100u + i) == MD_OK);
        uint32_t from = G.start_units;
        uint32_t na = onsets(&LA, from, OA, 4096), nb = onsets(&LB, from, OB, 4096);
        if (!same(OA, na, OB, nb)) { fprintf(stderr, "seek %u\n", (unsigned)i); return 1; }
        for (uint32_t j = 0; j < nb; j++)
            if (OB[j].track == 0) CHECK(in_force(&LA, 0, OB[j].units) == in_force(&LB, 0, OB[j].units));
        CHECK(in_force(&LA, 0, from) == in_force(&LB, 0, from));
        seek_points++;
    }
    /* a step longer than a bar (whole-bar, swung 75 %: 1.5 bars), started under a mute and running on into a HOLD
     * section that is not muted: its lock was never applied, so seek must not apply it either */
    static md_section_t long_step[2];
    long_step[0] = section(2, 0, 0, 0, 1, 0, 1);
    long_step[1] = section(H, H, H, H, 2, 0, 0);
    CHECK(setup(&F, long_step, 2, 0) == 0);
    pattern(&F.bank, 0, 2, MD_PATTERN_MONO, 2, MD_DIV_BAR, 75, 40, 50);
    F.bank.locks[0] = (md_lock_t){.step = (0 * 4 + 2) * 64 + 0, .target = LOCK_TARGET, .value = 5};
    F.bank.lock_count = 1;
    CHECK(start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 3u * BAR, &LA, 81) == MD_OK);
    CHECK(md_seq_init(&G.seq, &F.bank, (md_seq_callbacks_t){&G, allocate, base}) == MD_OK);
    CHECK(md_transport_init(&G.clock, BPM * 256u) == MD_OK && md_song_init(&G.song, long_step, 2, 0) == MD_OK);
    CHECK(start(&G, 1, 0, 9600) == MD_OK && !G.seq.track[0].relock);   /* bar 1.25: inside step 0, which began muted */
    LB.count = 0;
    CHECK(run(&G, 3u * BAR, &LB, 82) == MD_OK);
    CHECK(in_force(&LA, 0, BAR + 9600u) == BASE && in_force(&LB, 0, BAR + 9600u) == BASE);
    uint32_t na = onsets(&LA, BAR + 9600u, OA, 4096), nb = onsets(&LB, BAR + 9600u, OB, 4096);
    CHECK(na && same(OA, na, OB, nb));
    seek_points++;
    return 0;
}

/* The end: looping wraps with HOLD carrying over the line; not looping silences everything once */
static int test_loop_and_end(void)
{
    static md_section_t two[2];
    two[0] = section(H, 0, 0, 0, 1, 0, 0);
    two[1] = section(1, H, R, H, 1, 0, 0);
    CHECK(setup(&F, two, 2, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 6u * BAR, &LA, 31) == MD_OK);
    until_units = 6u * BAR;
    uint32_t na = onsets(&LA, 0, OA, 4096), nb = model(&F, two, 2, 1, 6u * BAR, OB, 4096);
    until_units = UINT32_MAX;
    CHECK(same(OA, na, OB, nb));
    /* not looping: one ENDED, everything released at the last bar line, nothing after */
    CHECK(setup(&F, two, 2, 0) == 0 && start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 4u * BAR, &LA, 32) == MD_OK);
    CHECK(F.ended == 1u && !F.song.playing);
    uint32_t released = 0;
    for (uint32_t i = 0; i < LA.count; i++) {
        const row_t *r = &LA.row[i];
        CHECK(r->units <= 2u * BAR || (r->e.timed.event.kind != MD_EVENT_NOTE_ON && r->e.timed.event.kind != MD_EVENT_HIT));
        if (r->units == 2u * BAR && r->e.timed.event.kind == MD_EVENT_SOURCE_RELEASE) released |= 1u << r->e.timed.event.track;
        CHECK(!(r->units == 2u * BAR && r->e.timed.event.kind == MD_EVENT_NOTE_ON));
    }
    CHECK(released == 0x1bu);   /* every track but the chords, which were resting already */
    na = onsets(&LA, 0, OA, 4096);
    nb = model(&F, two, 2, 0, 4u * BAR, OB, 4096);
    CHECK(same(OA, na, OB, nb));
    return 0;
}

/* Launch: at the next bar line, or when the section ends; a second request replaces the first */
static int test_launch(void)
{
    static md_section_t three[3];
    three[0] = section(0, 0, 0, 0, 4, 0, 0);
    three[1] = section(1, 1, 1, 1, 4, 0, 0);
    three[2] = section(0, 1, 0, 1, 2, 12, 0);
    CHECK(setup(&F, three, 3, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    CHECK(md_song_launch(&F.song, &F.seq, &F.clock, 2, 1) == MD_OK);   /* at bar 0: the next line is bar 1 */
    LA.count = 0;
    CHECK(run(&F, BAR + BAR / 2u, &LA, 41) == MD_OK);                   /* section 2 came in at bar 1 */
    CHECK(F.song.current == 2 && F.song.start_bar == 1u);
    CHECK(md_song_launch(&F.song, &F.seq, &F.clock, 1, 1) == MD_OK);   /* then 1 at bar 2 ... */
    CHECK(md_song_launch(&F.song, &F.seq, &F.clock, 0, 0) == MD_OK);   /* ... replaced: 0 at the section's end */
    CHECK(F.song.next == 0 && F.song.next_bar == 3u);
    CHECK(run(&F, 3u * BAR + BAR / 2u, &LA, 42) == MD_OK);   /* the song's books turn at the first block past the line */
    CHECK(F.song.current == 0 && F.song.start_bar == 3u && F.song.next == 1 && F.song.next_bar == 7u);
    /* the lead's first note at bar 1 is section 2's: pattern 1, an octave up */
    for (uint32_t i = 0; i < LA.count; i++) {
        const md_event_t *e = &LA.row[i].e.timed.event;
        if (e->kind == MD_EVENT_NOTE_ON && e->track == 1 && LA.row[i].units == BAR) CHECK(e->data.note.key == 70 + 12);
    }
    CHECK(md_song_stop(&F.song, &F.seq) == MD_OK && md_song_launch(&F.song, &F.seq, &F.clock, 1, 1) == MD_ERR_STATE);
    return 0;
}

static int test_refusals(void)
{
    song();
    md_section_t bad = SONG[0];
    CHECK(md_song_init(&F.song, SONG, 0, 1) == MD_ERR_RANGE);
    CHECK(md_song_init(&F.song, SONG, 33, 1) == MD_ERR_RANGE);
    CHECK(md_song_init(&F.song, SONG, 5, 2) == MD_ERR_RANGE);
    bad.bars = 0;
    CHECK(md_song_init(&F.song, &bad, 1, 0) == MD_ERR_RANGE);
    bad = SONG[0];
    bad.pattern[1] = 4;
    CHECK(md_song_init(&F.song, &bad, 1, 0) == MD_ERR_RANGE);
    bad = SONG[0];
    bad.mute_mask = 16;
    CHECK(md_song_init(&F.song, &bad, 1, 0) == MD_ERR_RANGE);
    CHECK(setup(&F, SONG, 5, 1) == 0);
    static const uint8_t sel[MD_TRACKS] = {0}, bad_sel[MD_TRACKS] = {0, 4};
    CHECK(md_song_start(&F.song, &F.seq, (md_position_t){0}, 5, 0, 0, sel) == MD_ERR_RANGE);   /* no section 5 */
    CHECK(md_song_start(&F.song, &F.seq, (md_position_t){0}, 0, 2, 0, sel) == MD_ERR_RANGE);   /* section 0 has 2 bars */
    CHECK(md_song_start(&F.song, &F.seq, (md_position_t){0}, 0, 0, BAR, sel) == MD_ERR_RANGE);
    CHECK(md_song_start(&F.song, &F.seq, (md_position_t){.quarter = 1}, 0, 0, 0, sel) == MD_ERR_RANGE);   /* off the bar line */
    CHECK(md_song_start(&F.song, &F.seq, (md_position_t){0}, 0, 0, 0, bad_sel) == MD_ERR_RANGE);
    CHECK(md_song_start(&F.song, &F.seq, (md_position_t){0}, 0, 0, 0, NULL) == MD_ERR_ARGUMENT);
    CHECK(md_song_launch(&F.song, &F.seq, &F.clock, 1, 1) == MD_ERR_STATE);
    md_seq_change_t c = {.pattern = 4};
    CHECK(md_seq_change(&F.seq, 0, &c) == MD_ERR_RANGE);
    c = (md_seq_change_t){.pattern = H, .transpose = 49};
    CHECK(md_seq_change(&F.seq, 0, &c) == MD_ERR_RANGE);
    md_seq_place_t p = {.pattern = 0, .cursor = 3};
    CHECK(md_seq_place(&F.seq, 0, &p) == MD_ERR_RANGE);                 /* the bass's pattern 0 has three steps */
    return 0;
}

/* Review B1: a line on a block start. Fixed block lengths that divide a bar's samples (100800) put every line on
 * one: the trace is still the model's, a launch asked at a line waits for it, and the end is made there. */
static int test_block_aligned(void)
{
    song();
    static const uint32_t lengths[] = {252, 200, 105, 256, 7};
    for (uint32_t i = 0; i < sizeof lengths / sizeof lengths[0]; i++) {
        CHECK(setup(&F, SONG, 5, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
        F.partition = lengths[i];
        uint32_t until = 2u * md_song_bars(&F.song) * BAR;
        until_units = until;
        LA.count = 0;
        CHECK(run(&F, until, &LA, 1) == MD_OK);
        uint32_t na = onsets(&LA, 0, OA, 4096), nb = model(&F, SONG, 5, 1, until, OB, 4096);
        until_units = UINT32_MAX;
        if (!same(OA, na, OB, nb)) { fprintf(stderr, "block length %u\n", (unsigned)lengths[i]); return 1; }
        CHECK(F.advanced == 9u);
    }
    /* a launch asked when the clock is on a line not made yet: it waits, and counts from the section there */
    static md_section_t three[3];
    three[0] = section(0, 0, 0, 0, 1, 0, 0);
    three[1] = section(1, 1, 1, 1, 2, 0, 0);
    three[2] = section(0, 1, 0, 1, 1, 12, 0);
    CHECK(setup(&F, three, 3, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    F.partition = 252;
    LA.count = 0;
    CHECK(run(&F, BAR, &LA, 1) == MD_OK);                         /* the clock is on bar 1, its change waiting */
    CHECK(F.clock.position.quarter == 4u && F.clock.position.unit == 0 && F.song.current == 0);
    CHECK(md_song_launch(&F.song, &F.seq, &F.clock, 2, 1) == MD_OK && F.song.request == 2);
    CHECK(run(&F, 3u * BAR, &LA, 1) == MD_OK);
    /* bar 1 is section 1 (what was waiting there), and section 2 came in at bar 2, the next line after the ask */
    uint32_t lead_bar1 = 0, lead_bar2 = 0;
    for (uint32_t i = 0; i < LA.count; i++) {
        const md_event_t *e = &LA.row[i].e.timed.event;
        if (e->kind != MD_EVENT_NOTE_ON || e->track != 1) continue;
        if (LA.row[i].units == BAR) lead_bar1 = e->data.note.key;
        if (LA.row[i].units == 2u * BAR) lead_bar2 = e->data.note.key;
    }
    CHECK(lead_bar1 == 70u && lead_bar2 == 70u + 12u);
    CHECK(F.song.current == 2 && F.song.start_bar == 2u);
    /* the end on a block start: made there, reported once */
    CHECK(setup(&F, three, 3, 0) == 0 && start(&F, 0, 0, 0) == MD_OK);
    F.partition = 200;
    LA.count = 0;
    CHECK(run(&F, 5u * BAR, &LA, 1) == MD_OK);
    CHECK(F.ended == 1u);
    for (uint32_t i = 0; i < LA.count; i++)
        CHECK(LA.row[i].units < 4u * BAR || (LA.row[i].e.timed.event.kind != MD_EVENT_NOTE_ON &&
                                              LA.row[i].e.timed.event.kind != MD_EVENT_HIT));
    return 0;
}

/* Review S1: a start after the song has played is the same as a first start */
static int test_restart(void)
{
    song();
    CHECK(setup(&F, SONG, 5, 1) == 0 && start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, 4u * BAR, &LA, 51) == MD_OK);
    uint32_t na = onsets(&LA, 0, OA, 4096);
    CHECK(run(&F, 8u * BAR + BAR / 2u, NULL, 52) == MD_OK);         /* sections 3 and 4 leave other patterns selected */
    CHECK(md_seq_stop(&F.seq) == MD_OK && md_transport_stop(&F.clock) == MD_OK);
    CHECK(start(&F, 0, 0, 0) == MD_OK);
    LB.count = 0;
    CHECK(run(&F, 4u * BAR, &LB, 51) == MD_OK);
    uint32_t nb = onsets(&LB, 0, OB, 4096);
    CHECK(same(OA, na, OB, nb));
    return 0;
}

/* Review S2: switched off, the song's silence and transpose go with it */
static int test_song_off(void)
{
    song();
    CHECK(setup(&F, SONG, 5, 1) == 0 && start(&F, 2, 0, 0) == MD_OK);   /* section 2: chords rest, drums muted, -3 */
    CHECK(run(&F, md_song_section_bar(&F.song, 2) * BAR + BAR / 2u, NULL, 61) == MD_OK);
    CHECK(F.seq.track[2].silent && F.seq.track[3].silent && F.seq.track[0].transpose == -3);
    CHECK(md_song_stop(&F.song, &F.seq) == MD_OK && !F.song.playing);
    for (uint32_t t = 0; t < MD_TRACKS; t++) CHECK(!F.seq.track[t].silent && !F.seq.track[t].transpose && !F.seq.track[t].changing);
    LA.count = 0;
    CHECK(run(&F, (md_song_section_bar(&F.song, 2) + 1u) * BAR, &LA, 62) == MD_OK);
    uint32_t chords = 0, hits = 0;
    for (uint32_t i = 0; i < LA.count; i++) {
        const md_event_t *e = &LA.row[i].e.timed.event;
        chords += e->kind == MD_EVENT_NOTE_ON && e->track == 2;
        hits += e->kind == MD_EVENT_HIT && e->track == 3;
    }
    CHECK(chords && hits && F.advanced == 0);
    return 0;
}

/* Review S3: at a section line, the old pattern's release comes before the new first step's lock */
static int test_transition_order(void)
{
    static md_section_t two[2];
    two[0] = section(0, 0, 0, 0, 1, 0, 0);
    two[1] = section(1, 0, 0, 0, 1, 0, 0);
    CHECK(setup(&F, two, 2, 0) == 0);
    F.bank.locks[0] = (md_lock_t){.step = (0 * 4 + 1) * 64 + 0, .target = LOCK_TARGET, .value = 3};
    F.bank.lock_count = 1;
    CHECK(start(&F, 0, 0, 0) == MD_OK);
    LA.count = 0;
    CHECK(run(&F, BAR + 8u, &LA, 71) == MD_OK);
    int release = -1, lock = -1, on = -1;
    for (uint32_t i = 0; i < LA.count; i++) {
        const row_t *r = &LA.row[i];
        if (r->units != BAR || r->e.timed.event.track != 0) continue;
        if (r->e.timed.event.kind == MD_EVENT_SOURCE_RELEASE && release < 0) release = (int)i;
        if (r->e.timed.event.kind == MD_EVENT_PARAM && r->e.timed.event.data.param.value == 3) lock = (int)i;
        if (r->e.timed.event.kind == MD_EVENT_NOTE_ON) on = (int)i;
    }
    CHECK(release >= 0 && lock > release && on > lock);
    CHECK(LA.row[release].e.priority == MD_SEQ_FLUSH);
    return 0;
}

int main(void)
{
    RUN(test_polymetric_trace);
    RUN(test_hold_phase);
    RUN(test_rest_releases);
    RUN(test_change_during_held_notes);
    RUN(test_seek);
    RUN(test_loop_and_end);
    RUN(test_launch);
    RUN(test_refusals);
    RUN(test_block_aligned);
    RUN(test_restart);
    RUN(test_song_off);
    RUN(test_transition_order);
    printf("song: %u onsets of two passes match the model; %u seek points match playing from the first bar\n",
           (unsigned)trace_onsets, (unsigned)seek_points);
    return 0;
}
