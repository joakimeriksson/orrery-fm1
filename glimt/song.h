/* SPDX-License-Identifier: GPL-3.0-only */
/* PLAY-ALONG: a whole backing on a timeline, in the scene SONG, for the lead to be practised over. It is data, sent as a
 * piece is (upload.h; tools/glimt_piece.py makes the file) and kept by SAVE behind the scenes in GLIMT's one bank (memory.h).
 *
 * The file, "ARG2". Little endian; a time is in sixteenths, and where it says so 1/256 of one more:
 *   0 "ARG2"  4 FNV-1a of what follows  8 size (2)  10 version 1  11 zero  12 name (12, zeros after it)
 *   24 the lead's sound  25 the held bass's  26 v[21]  47 mix[6]  53 how far the strings and the line open, the line's gain
 *   and the held bass's, each 64ths of whole  57 its sixteenths (2)  59 where its first bar line is, 0 to 15  60 where the lead comes in (2)
 *   62 how many of each: sections 1, patterns 1, chords 2, drums 2, bells 2, slides 1, sweeps 1, reeds 1, cues 1 (74: they begin)
 * sections  at 2, name 8: each lasts to the next. The whole of it is not one of them
 * patterns  16 bytes each, a bar of any track
 * tracks    the line, the held bass, the snare, the ticks: for every bar its pattern, 255 none. Bar 0 is the one before the first
 *           bar line. The basses: 0 nothing new (the line: a rest), 1 the line holds on, the held one ends, 24 to 108 a note.
 *           Snare and ticks: how hard, 0 to 100
 * chords    at 2, five keys, 0 none, 128 more: the voice that carries it. A key that stays is not struck again
 * drums     at 2 (32768 more: a roll's), key 1, how hard 1 (to 127)
 * bells     at 2 (32768 more: a roll's), 1/256 1, partials 1; each partial: pitch 2 (key and 1/256), left 1, right 1, decay 1
 * slides    at 2, hertz 2, fall 1, seconds 1, how loud 1, pan 1: city_slide()
 * sweeps    at 2, 1/256 1, points 1, from one to the next 2 (1/65536 of a sixteenth); each point: pitch 2, how loud 1
 * reeds     at 2, key 1, 0 ends it        cues      at 2, text 8
 * and last, if the song has sounds of its own, how many (1) and their records (patch.h)
 * Loudness and decay in a byte are 1/24 octave a step under 255; 0 is none. Every table is in order of time.
 *
 * Nothing of a file is used before all of it is here and good: it comes into the slot that does not play, and the audio
 * changes over between two blocks. The audio only reads. Time is counted in samples, and what is left of a sixteenth goes
 * on over the end of a section, so that a section goes round for hours without drifting. */
enum { SONG_HEAD = 74, SONG_MAX = 5400, SONG_TRACKS = 4, SONG_CUE = 8, SONG_LONG = 15 * 44100 };   /* a sixteenth: this over the tempo */
_Static_assert(MD_SAMPLE_RATE == 44100u, "SONG_LONG");
typedef struct {
    uint8_t f[SONG_MAX];                         /* the file */
    uint32_t size, sum;                          /* size 0: none */
    uint32_t steps, anchor, entry, bars, sections, patterns, chords, drums, bells, slides, sweeps, reeds, cues;
    const uint8_t *sec, *pat, *track, *chord, *drum, *bell, *slide, *sweep, *reed, *cue, *patch;
    uint8_t held_at[256], line_at[256];          /* at the start of the whole and of each section: the held bass's key, and the line's if a note of it goes on there */
} song_t;
static song_t songs[2];
static volatile uint32_t song_next, song_now;    /* the slot to play, and the one the audio has */
static volatile uint32_t song_part, song_loop, song_over, song_show;   /* part: 0 the whole of it; over: the loop_ask that ended by itself; show: 0 stopped, 1 to 4 the count, else its sixteenth + 16 */
static uint32_t song_u16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t song_u32(const uint8_t *p) { return song_u16(p) | song_u16(p + 2) << 16; }
static uint32_t song_sum(const uint8_t *p, uint32_t n) { uint32_t s = 2166136261u; while (n--) s = (s ^ *p++) * 16777619u; return s; }
static int32_t song_loud(uint32_t c)             /* a byte to Q15 */
{
    static const uint16_t T[24] = {32767, 31834, 30928, 30048, 29192, 28361, 27554, 26769, 26007, 25267, 24547, 23849,
                                   23170, 22510, 21870, 21247, 20642, 20055, 19484, 18929, 18390, 17867, 17358, 16864};
    return c ? T[(255u - c) % 24u] >> ((255u - c) / 24u) : 0;
}
static uint32_t song_key(uint32_t k)             /* a key's step, from 12 */
{
    uint32_t b = drum_hz((int32_t)k) * 380u;
    return k < 36u ? b >> (3u - k / 12u) : b << (k / 12u - 3u);
}
static uint32_t song_inc(uint32_t pitch) { uint32_t k = pitch >> 8, a = song_key(k); return a + ((song_key(k + 1u) - a) >> 8) * (pitch & 255u); }

/* ---- the check. Main loop */
static int song_name_ok(const uint8_t *p, uint32_t n)
{
    uint32_t end = 0;
    for (uint32_t i = 0; i < n; i++) { if (!p[i]) end = 1; else if (end || p[i] < 32u || p[i] > 95u) return 0; }
    return p[0] != 0;
}
static int song_note(uint32_t k) { return k >= 24u && k <= 108u; }
static uint32_t song_cell(const song_t *s, uint32_t track, uint32_t t)   /* what a track has at a sixteenth */
{
    uint32_t i = t + 16u - s->anchor, p = s->track[track * s->bars + (i >> 4)];
    return p == 255u ? 0 : s->pat[16u * p + (i & 15u)];
}
static int song_pitch(uint32_t p) { return p >= 12u << 8 && p < 134u << 8; }
static int song_open(song_t *s, uint32_t size)   /* 1: good, and its tables are found */
{
    const uint8_t *f = s->f, *p = f + SONG_HEAD, *const end = f + size;
    uint32_t was = 0, n;
    s->size = 0;
    if (size < SONG_HEAD || size > SONG_MAX || song_u32(f) != 0x32475241u || song_u16(f + 8) != size || f[10] != 1u || f[11] ||
        song_u32(f + 4) != song_sum(f + 8, size - 8u) || !song_name_ok(f + 12, 12u) || f[23]) return 0;
    if (f[24] >= MD_CS80_SOUNDS || f[25] >= MD_CS80_SOUNDS) return 0;
    s->steps = song_u16(f + 57); s->anchor = f[59]; s->entry = song_u16(f + 60);
    if (s->steps < 16u || s->steps > 6000u || s->anchor > 15u || s->entry >= s->steps) return 0;
    s->bars = ((s->steps + 15u - s->anchor) >> 4) + 1u;
    s->sections = f[62]; s->patterns = f[63]; s->chords = song_u16(f + 64); s->drums = song_u16(f + 66); s->bells = song_u16(f + 68);
    s->slides = f[70]; s->sweeps = f[71]; s->reeds = f[72]; s->cues = f[73];
#define TAKE(at, bytes) do { if ((uint32_t)(end - p) < (bytes)) return 0; at = p; p += (bytes); } while (0)
#define IN_ORDER(t) do { uint32_t t_ = (t); if (t_ < was || t_ >= s->steps) return 0; was = t_; } while (0)
    TAKE(s->sec, 10u * s->sections);
    for (uint32_t i = 0; i < s->sections; i++) {
        const uint8_t *q = s->sec + 10u * i;
        if (i && song_u16(q) <= was) return 0;
        IN_ORDER(song_u16(q));
        if (!song_name_ok(q + 2, 8u)) return 0;
    }
    TAKE(s->pat, 16u * s->patterns);
    TAKE(s->track, SONG_TRACKS * s->bars);
    for (uint32_t i = 0; i < SONG_TRACKS * s->bars; i++) {
        if (s->track[i] == 255u) continue;
        if (s->track[i] >= s->patterns) return 0;
        for (uint32_t k = 0; k < 16u; k++) { uint32_t v = s->pat[16u * s->track[i] + k]; if (i < 2u * s->bars ? v > 1u && !song_note(v) : v > 100u) return 0; }
    }
    was = 0; TAKE(s->chord, 7u * s->chords);
    for (uint32_t i = 0; i < s->chords; i++) {
        if (i && song_u16(s->chord + 7u * i) <= was) return 0;
        IN_ORDER(song_u16(s->chord + 7u * i));
        for (uint32_t k = 2; k < 7u; k++) { uint32_t v = s->chord[7u * i + k]; if (v && !song_note(v & 127u)) return 0; }
    }
    was = 0; TAKE(s->drum, 4u * s->drums);
    for (uint32_t i = 0; i < s->drums; i++) {
        const uint8_t *q = s->drum + 4u * i;
        IN_ORDER(song_u16(q) & 32767u);
        if (q[2] < 24u || q[2] > 72u || !q[3] || q[3] > 127u) return 0;
    }
    was = 0; s->bell = p;
    for (uint32_t i = 0; i < s->bells; i++) {
        const uint8_t *q, *r;
        TAKE(q, 4u);
        n = (song_u16(q) & 32767u) << 8 | q[2];
        if (n < was || n >= s->steps << 8 || !q[3] || q[3] > DECK_RINGS) return 0;
        was = n;
        TAKE(r, 5u * q[3]);
        for (uint32_t k = 0; k < q[3]; k++) if (!song_pitch(song_u16(r + 5u * k)) || !r[5u * k + 4u]) return 0;
    }
    was = 0; TAKE(s->slide, 8u * s->slides);
    for (uint32_t i = 0; i < s->slides; i++) {
        const uint8_t *q = s->slide + 8u * i;
        IN_ORDER(song_u16(q));
        if (song_u16(q + 2) < 20u || song_u16(q + 2) > 12000u || !q[5] || q[5] > 30u) return 0;
    }
    was = 0; s->sweep = p;
    for (uint32_t i = 0; i < s->sweeps; i++) {   /* one at a time: each ends before the next */
        const uint8_t *q, *r;
        TAKE(q, 6u);
        n = song_u16(q) << 8 | q[2];
        if (n < was || n >= s->steps << 8 || q[3] < 2u || song_u16(q + 4) < 4096u) return 0;
        was = n + ((q[3] - 1u) * song_u16(q + 4) >> 8);
        TAKE(r, 3u * q[3]);
        for (uint32_t k = 0; k < q[3]; k++) if (!song_pitch(song_u16(r + 3u * k))) return 0;
    }
    was = 0; TAKE(s->reed, 3u * s->reeds);
    for (uint32_t i = 0; i < s->reeds; i++) { IN_ORDER(song_u16(s->reed + 3u * i)); n = s->reed[3u * i + 2u]; if (n && !song_note(n)) return 0; }
    was = 0; TAKE(s->cue, 10u * s->cues);
    for (uint32_t i = 0; i < s->cues; i++) { IN_ORDER(song_u16(s->cue + 10u * i)); if (!song_name_ok(s->cue + 10u * i + 2u, 8u)) return 0; }
#undef TAKE
#undef IN_ORDER
    panel_t sounds;
    s->patch = p;
    if (panel_get(p, end, &sounds) != end) return 0;
    for (uint32_t t = 0, i = 0, held = 0, line_key = 0; t < s->steps; t++) {   /* once, here: the audio has no time to look back */
        uint32_t h = song_cell(s, 1, t), l = song_cell(s, 0, t);
        if (h) held = h == 1u ? 0 : h;
        if (l != 1u) line_key = l;
        if (!t) { s->held_at[0] = (uint8_t)held; s->line_at[0] = 0; }
        if (i < s->sections && song_u16(s->sec + 10u * i) == t) { i++; s->held_at[i] = (uint8_t)held; s->line_at[i] = (uint8_t)(l == 1u ? line_key : 0); }
    }
    s->sum = song_u32(f + 4);
    s->size = size;                              /* (its levels are looked at by song_good) */
    return 1;
}

/* ---- the audio */
static deck_t deck;
static const song_t *song = &songs[0];
static uint32_t song_on, song_seen, song_frac, song_first, song_last, song_from, song_line_on, song_bed, song_click, song_clicks;
static int32_t song_at;                          /* its sixteenth; under song_first: the count. song_from: the section it plays, 0 the whole */
static const uint8_t *song_bell;                 /* the next one */
static uint32_t song_bell_i, song_strikes;       /* strikes: the line's, counted for the tests */
static uint8_t song_keys[5];
static void song_chord(const uint8_t *keys)      /* 0: all of it ends */
{
    for (uint32_t k = 0; k < 5u; k++) {
        uint32_t c = keys ? keys[k] : 0;
        if (((c ^ song_keys[k]) & 127u) == 0) continue;
        if (song_keys[k]) loop_note(TO_STRINGS, LOOP_TOKEN + k, 0, 0);
        song_keys[k] = (uint8_t)c;
        if (c) loop_note(TO_STRINGS, LOOP_TOKEN + k, c & 127u, c > 127u ? 104 : 56);
    }
}
static void song_held(uint32_t key)              /* the held bass; 0 ends it */
{
    if (song_bed == key) return;
    if (song_bed) loop_note(TO_DRONE, DRONE_TOKEN, 0, 0);
    song_bed = key;
    if (key) loop_note(TO_DRONE, DRONE_TOKEN, key, 80);
}
static void song_line_off(void)
{
    if (song_line_on) loop_note(TO_LINE, LINE_TOKEN, 0, 0);
    song_line_on = 0;
}
static void song_stop(void)                      /* the backing's notes end; the lead's, and what rings, do not */
{
    song_chord(0); song_held(0); song_line_off();
    deck_reed(&deck, 0);
    song_on = song_show = 0;
}
/* at a section's start: the parts that were sounding there already, and where the bells go on */
static void song_restore(uint32_t t)
{
    const uint8_t *q = 0;
    uint32_t v = 0;
    for (uint32_t i = 0; i < song->chords && song_u16(song->chord + 7u * i) <= t; i++) q = song->chord + 7u * i + 2u;
    song_chord(q);
    song_held(song->held_at[song_from]);
    song_line_off();
    if (song->line_at[song_from]) { loop_note(TO_LINE, LINE_TOKEN, song->line_at[song_from], 84); song_line_on = 1; }
    for (uint32_t i = 0; i < song->reeds && song_u16(song->reed + 3u * i) <= t; i++) v = song->reed[3u * i + 2u];
    deck_reed(&deck, v ? song_key(v) : 0);
    song_bell = song->bell;
    for (song_bell_i = 0; song_bell_i < song->bells && (song_u16(song_bell) & 32767u) < t; song_bell_i++) song_bell += 4u + 5u * song_bell[3];
}
static uint32_t song_early(void) { return (song->anchor - song_first) & 3u; }   /* sixteenths from its start to the first beat: the count comes that much later */
static void song_step(void)                      /* a sixteenth begins */
{
    if (++song_at >= (int32_t)song_last) {
        if (!song_loop) { song_stop(); song_over = song_seen; return; }
        song_at = (int32_t)song_first;
    }
    if (song_at < (int32_t)song_first) {         /* the count: four beats, on the music's own */
        uint32_t left = (uint32_t)((int32_t)(song_first + song_early()) - song_at);
        if (left % 4u == 0) { song_click = 2600u; song_clicks++; song_show = left / 4u; }
        return;
    }
    uint32_t t = (uint32_t)song_at, v;
    song_show = t + 16u;
    if (t == song_first) song_restore(t);
    else {
        for (uint32_t i = 0; i < song->chords; i++) { uint32_t a = song_u16(song->chord + 7u * i); if (a > t) break; if (a == t) song_chord(song->chord + 7u * i + 2u); }
        if ((v = song_cell(song, 1, t))) song_held(v == 1u ? 0 : v);
        for (uint32_t i = 0; i < song->reeds; i++) if (song_u16(song->reed + 3u * i) == t) deck_reed(&deck, song->reed[3u * i + 2u] ? song_key(song->reed[3u * i + 2u]) : 0);
    }
    v = song_cell(song, 0, t);
    if (v != 1u) song_line_off();
    if (v > 1u) {
        loop_note(TO_LINE, LINE_TOKEN, v, (t + 16u - song->anchor) % 4u ? 84 : 100);
        song_line_on = 1; song_strikes++;
    }
    holds = t + 1u < song_last && song_cell(song, 0, t + 1u) == 1u;
    if ((v = song_cell(song, 2, t))) city_snare(&city, snare_at() * 380 * (int32_t)v / 100);
    if ((v = song_cell(song, 3, t))) { int32_t a = ticks_at() * 8 * (int32_t)v; city_tic(&city, a > 48000 ? 48000 : a); }
    for (uint32_t i = 0; i < song->drums; i++) {
        const uint8_t *q = song->drum + 4u * i;
        uint32_t a = song_u16(q);
        if ((a & 32767u) > t) break;
        if ((a & 32767u) < t) continue;
        int32_t amp = (a >> 15 ? rolls_at() : drums_at()) * 200 * q[3] / 127;
        uint32_t hz = song_key(q[2]) / 380u;
        if (!amp) continue;
        city_drum(&city, hz, amp);
        city_tom(&city, hz >> 7, hz >> 8, amp / 2);
    }
    for (uint32_t i = 0; i < song->slides; i++) {
        const uint8_t *q = song->slide + 8u * i;
        if (song_u16(q) == t && slide_level) city_slide(&city, song_u16(q + 2), q[4], q[5], song_loud(q[6]) * slide_level / 100, q[7] * 128);
    }
}
/* the bells that begin in this block, each at its own frame; and where the sweep is at the block's end */
static void song_spans(uint32_t n)
{
    uint32_t tick = (uint32_t)song_at, beat = (uint32_t)tempo;
    for (; song_bell_i < song->bells; song_bell_i++) {
        const uint8_t *q = song_bell;
        uint32_t a = song_u16(q), wait = 0, due;
        if ((a & 32767u) > tick || (a & 32767u) >= song_last) break;
        due = q[2] * (uint32_t)SONG_LONG >> 8;
        if ((a & 32767u) == tick && due > song_frac) { wait = (due - song_frac) / beat; if (wait >= n) break; }
        for (uint32_t k = 0; k < q[3]; k++) {
            const uint8_t *r = q + 4u + 5u * k;
            deck_ring(&deck, song_inc(song_u16(r)), song_loud(r[2]), song_loud(r[3]), (song_loud(r[4]) + 4) >> 3, wait, a >> 15);
        }
        song_bell += 4u + 5u * q[3];
    }
    uint32_t end = song_frac + n * beat, inc = deck.sweep_now;
    int32_t loud = 0;
    uint32_t at = ((tick + end / SONG_LONG) << 16) + (((end % SONG_LONG) << 12) / (SONG_LONG / 4) << 2);   /* 1/65536 of a sixteenth */
    const uint8_t *q = song->sweep;
    for (uint32_t i = 0; i < song->sweeps; i++, q += 6u + 3u * q[3]) {
        uint32_t from = song_u16(q) << 16 | (uint32_t)q[2] << 8, gap = song_u16(q + 4), k;
        if (at < from) break;
        if ((k = (at - from) / gap) + 1u >= q[3]) continue;
        const uint8_t *a = q + 6u + 3u * k;
        int32_t part = (int32_t)(((at - from) % gap << 8) / gap), x = song_loud(a[2]), y = song_loud(a[5]);
        uint32_t u = song_inc(song_u16(a)), w = song_inc(song_u16(a + 3));
        inc = u + (uint32_t)(((int32_t)(w - u) >> 8) * part);
        loud = x + (((y - x) * part) >> 8);
        break;
    }
    deck.sweep_was = deck.swell_now ? deck.sweep_now : inc;
    deck.sweep_now = inc;
    deck.swell_now = loud;
}
static int song_move(uint32_t n)                 /* once a block, before the parts render; 1: the scene is SONG */
{
    if (song_now != song_next) { if (song_on) song_stop(); song_now = song_next; song = &songs[song_now]; }
    uint32_t want = accompany && scene == SONG && song->size && song_over != loop_ask;
    if (song_on && (!want || song_seen != loop_ask)) song_stop();
    deck.swell_was = deck.swell_now; deck.swell_now = 0;
    if (scene != SONG) {                         /* a scene's reed: the top of its chord */
        uint32_t m = tone_n, k = m ? tones[m - 1u] : 0;
        while (k && k < 60u) k += 12u;
        deck_reed(&deck, root >= 0 && k ? song_key(k) : 0);
        return 0;
    }
    line_gain = song->size ? song->f[55] * 64 : 4096; line_open = song->size && song->f[54] < 64u ? song->f[54] * 64 : 4096;
    bass_gain = song->size ? song->f[56] * 64 : 4096; str_open = song->size && song->f[53] < 64u ? song->f[53] * 64 : 4096;
    str_gain = 4096; surge = 0;
    if (!want) return 1;
    if (!song_on) {
        uint32_t p = song_part;
        if (p > song->sections) p = 0;
        song_first = p ? song_u16(song->sec + 10u * (p - 1u)) : 0;
        song_last = p && p < song->sections ? song_u16(song->sec + 10u * p) : song->steps;
        song_from = p;
        song_at = (int32_t)(song_first + song_early()) - 17;
        song_frac = SONG_LONG;
        song_on = 1; song_seen = loop_ask;
    }
    if (song_frac >= SONG_LONG) { song_frac -= SONG_LONG; song_step(); }
    if (!song_on) return 1;
    if (song_line_on && !holds && song_frac >= SONG_LONG * 5u / 8u) song_line_off();
    if (song_at >= (int32_t)song_first) song_spans(n);
    song_frac += n * (uint32_t)tempo;
    return 1;
}
static void song_count_add(int32_t *out, uint32_t n)   /* the count's click: past every fader, for the player */
{
    for (uint32_t i = 0; i < n && song_click; i++, song_click--) {
        int32_t v = song_click % 50u < 25u ? (int32_t)song_click : -(int32_t)song_click;
        out[2u * i] += v; out[2u * i + 1u] += v;
    }
}
