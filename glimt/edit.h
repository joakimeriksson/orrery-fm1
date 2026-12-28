/* SPDX-License-Identifier: GPL-3.0-only */
/* A scene's own music on the panel: STEPS (its bass line, drum and snare, two bars of sixteenths) and CHORDS (what PLAY goes
 * round). ARP goes BEAT, STEPS, CHORDS. An edit is heard at once and is the scene's, as a knob's is (memory.h); SEL held is
 * the shift: SEL + REC undoes the last eight edits of the notes, SEL + ARP clears the line, or the chords.
 *
 * REC on STEPS: the first sixteen keys are the bar's steps, OCT its two bars. REC on CHORDS: every key is a chord's; when
 * the last finger is up the chord goes to the cursor and the cursor moves on. */
#define SYMBOLS 15u
static const char MARK[LINES][SYMBOLS + 1] = {".-05789abcdefgh", ".XxFfrK", ".SsrCc"};
static const char *const MARK_NAME[LINES][SYMBOLS] = {
    {"REST", "HOLD", "ROOT", "FIFTH", "7TH", "OCT", "9TH", "NOTE 1", "NOTE 2", "NOTE 3", "NOTE 4", "NOTE 5", "NOTE 6", "NOTE 7", "NOTE 8"},
    {"REST", "HARD", "SOFT", "LOW", "LOW S", "ROLL", "BIG"}, {"REST", "HARD", "SOFT", "ROLL", "CRASH", "CR S"}};
static const char *const LINE_NAME[LINES] = {"BASS", "DRUM", "SNARE"};
/* a line's own level, wherever it is kept */
static uint8_t *line_level(uint32_t l) { return l == LOW ? &kept.now.mix[MIX_SEQ] : &kept.now.v[l == DRUM ? K_DRUM : K_SNARE]; }
static void line_level_send(uint32_t l) { if (l == LOW) mix_send(MIX_SEQ); else kept_send(l == DRUM ? K_DRUM : K_SNARE); }
static uint32_t line_at, cursor, chord_at, by_key;   /* by_key: STEPS, REC */
static uint8_t brush[LINES] = {2, 1, 2};         /* the last mark written on each line: what a key puts */
static pat_t undo[8];
static uint32_t undo_n, undo_w, edit_id;         /* edit_id: a knob turned on is one edit */

static uint32_t mark_of(uint32_t l, char c) { for (uint32_t i = 0; MARK[l][i]; i++) if (MARK[l][i] == c) return i; return SYMBOLS; }
static uint32_t marks(uint32_t l) { uint32_t n = 0; while (MARK[l][n]) n++; return n; }
static int pat_ok(const pat_t *p)
{
    for (uint32_t l = 0; l < LINES; l++) for (uint32_t i = 0; i < STEPS; i++) if (mark_of(l, p->line[l][i]) == SYMBOLS) return 0;
    for (uint32_t i = 0; i < CHORDS; i++) {
        if (p->ch[i].beats > 16u || (p->ch[i].beats && !p->ch[i].key[0])) return 0;
        for (uint32_t k = 0; k < 4u; k++) if (p->ch[i].key[k] > 127u) return 0;
    }
    return 1;
}
static void pat_send(void)
{
    uint32_t any[LINES] = {0}, big = 0, low = has[LOW];
    for (uint32_t l = 0; l < LINES; l++) for (uint32_t i = 0; i < STEPS; i++) {
        char c = kept.now.p.line[l][i];
        live.line[l][i] = c;
        any[l] |= c != '.' && c != '-';
        big |= c == 'K';
    }
    for (uint32_t i = 0; i < CHORDS; i++) live.ch[i] = kept.now.p.ch[i];
    FENCE();
    for (uint32_t l = 0; l < LINES; l++) has[l] = (uint8_t)any[l];
    big_beat = (uint8_t)big;
    if (low != has[LOW] && root >= 0 && !accompany) drone_to(root);   /* the line is the bass now, or the drone is */
}
static void edit_push(uint32_t id)
{
    if (id && id == edit_id) return;
    edit_id = id;
    undo[undo_w++ % 8u] = kept.now.p;
    if (undo_n < 8u) undo_n++;
}
static void edit_done(void) { pat_send(); touch(); drawn = ~0u; }
static uint32_t chords(void) { uint32_t n = 0; while (n < CHORDS && kept.now.p.ch[n].beats) n++; return n; }
static void key_lamps(void) { if (by_key) for (uint32_t i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), i < 16u && kept.now.p.line[line_at][cursor / 16u * 16u + i] != '.'); }
static void edit_end(void)
{
    if (by_key) { by_key = 0; for (uint32_t i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), 0); }
    if (chording) { chording = 0; chord_off(); for (uint32_t i = 0; i < PLACES; i++) if (down[i] == 2u) down[i] = 0; fingers = chord_new = 0; }
    drawn = ~0u;
}
static void edit_start(void)                     /* another scene */
{
    edit_end();
    undo_n = edit_id = cursor = chord_at = 0;
    if (kept.now.v[K_SCENE] == NIGHT_FALL && EDITING) page = PG_BEAT;
}
static void edit_page(void)
{
    edit_id = 0;
    page = page == PG_BEAT ? PG_STEPS : page == PG_STEPS ? PG_CHORDS : PG_BEAT;
    if (EDITING && kept.now.v[K_SCENE] == NIGHT_FALL) { page = PG_BEAT; say_it("ITS NOTES ARE FIXED"); }
}
static void edit_undo(void)
{
    if (!undo_n) { say_it("NOTHING TO UNDO"); return; }
    kept.now.p = undo[--undo_w % 8u];
    undo_n--;
    edit_id = 0;
    if (chord_at > chords()) chord_at = chords();
    edit_done(); key_lamps(); say_it("UNDONE");
}
static void edit_clear(void)
{
    if (!EDITING) return;
    edit_push(0);
    if (page == PG_STEPS) for (uint32_t i = 0; i < STEPS; i++) kept.now.p.line[line_at][i] = '.';
    else { for (uint32_t i = 0; i < CHORDS; i++) kept.now.p.ch[i] = (chord_t){{0}, 0}; chord_at = 0; if (accompany) accompany = 0; }
    edit_done(); key_lamps(); say_it("CLEARED");
}
static void edit_rec(void)
{
    uint32_t on = !(by_key || chording);
    edit_end();
    if (!on) return;
    if (page == PG_STEPS) { by_key = 1; key_lamps(); }
    else { accompany = 0; chord_off(); fingers = 0; chording = 1; }
}
static void step_write(uint32_t at, uint32_t m)
{
    uint8_t *own = line_level(line_at);
    kept.now.p.line[line_at][at] = MARK[line_at][m];
    if (m) brush[line_at] = (uint8_t)m;
    if (m && !*own) { *own = line_at == LOW ? 110 : 70; line_level_send(line_at); }   /* a scene that had none */
    edit_done(); key_lamps();
}
static int edit_key(uint32_t k)                  /* 1: it was a step's */
{
    if (!by_key) return 0;
    if (k >= 16u) return 1;
    cursor = cursor / 16u * 16u + k;
    edit_push(0);
    step_write(cursor, kept.now.p.line[line_at][cursor] == '.' ? brush[line_at] : 0u);
    return 1;
}
static void edit_cursor(int32_t by)
{
    edit_id = 0;
    if (page == PG_STEPS) { cursor = (cursor + (uint32_t)by) % STEPS; key_lamps(); }
    else { int32_t n = (int32_t)chords(), v = (int32_t)chord_at + by; n = n < (int32_t)CHORDS ? n : (int32_t)CHORDS - 1; chord_at = (uint32_t)(v < 0 ? 0 : v > n ? n : v); }
    drawn = ~0u;
}
static void chord_take(void)                     /* the last finger is up: the lowest four notes that were pressed */
{
    chord_t c = {{0}, kept.now.p.ch[chord_at].beats};
    uint32_t m = 0;
    for (uint32_t k = 1; k < 128u && m < 4u; k++) for (uint32_t i = 0; i < PLACES; i++) if (chord[i] == k + 1u) { c.key[m++] = (uint8_t)k; break; }
    if (!m) return;
    if (!c.beats) c.beats = chord_at ? kept.now.p.ch[chord_at - 1u].beats : 8u;
    edit_push(0);
    kept.now.p.ch[chord_at] = c;
    if (chord_at + 1u < CHORDS) chord_at++;
    edit_done();
}
static int32_t edit_get(uint32_t kind)
{
    const chord_t *c = &kept.now.p.ch[chord_at];
    uint32_t top = 0;
    for (uint32_t i = 0; i < 4u; i++) if (c->key[i] > top) top = c->key[i];
    switch (kind) {
    case E_CH: return kept.lead_ch;
    case E_NONE: return 0;
    case E_LINE: return (int32_t)line_at;
    case E_STEP: return (int32_t)mark_of(line_at, kept.now.p.line[line_at][cursor]);
    case E_LEVEL: return *line_level(line_at);
    case E_BEATS: return c->beats;
    case E_COUNT: return (int32_t)chords();
    case E_TOP: return (int32_t)top;
    default: return c->key[0];
    }
}
static void chord_top(chord_t *c, int32_t by)    /* an inversion: the lowest note an octave up, or the highest one down */
{
    uint32_t n = 0, from, to;
    while (n < 4u && c->key[n]) n++;
    if (n < 2u) return;
    from = by > 0 ? c->key[0] : c->key[n - 1u];
    if (by > 0 ? from > 84u : from < 36u) return;
    to = by > 0 ? from + 12u : from - 12u;
    for (uint32_t i = 0; i < n; i++) if (c->key[i] == to) return;
    c->key[by > 0 ? 0u : n - 1u] = (uint8_t)to;
    for (uint32_t i = 1; i < n; i++) for (uint32_t j = i; j && c->key[j] < c->key[j - 1u]; j--) { uint8_t x = c->key[j]; c->key[j] = c->key[j - 1u]; c->key[j - 1u] = x; }
}
static void edit_turn(const knob_t *q, int32_t clicks)
{
    chord_t *c = &kept.now.p.ch[chord_at];
    int32_t v = edit_get(q->kind) + clicks * q->step, hi = q->hi;
    uint32_t n = chords();
    if (q->kind == E_STEP) hi = (int32_t)marks(line_at) - 1;
    if (q->kind == E_LEVEL && line_at != LOW) hi = 100;
    v = v < q->lo ? q->lo : v > hi ? hi : v;
    if (q->kind == E_LINE) { line_at = (uint32_t)v; edit_id = 0; key_lamps(); drawn = ~0u; return; }
    if (q->kind == E_LEVEL) { *line_level(line_at) = (uint8_t)v; fader_caught = 0; by_hand = 1; line_level_send(line_at); by_hand = 0; touch(); drawn = ~0u; return; }
    if (q->kind == E_STEP) { edit_push(1u + line_at * STEPS + cursor); step_write(cursor, (uint32_t)v); return; }
    if (q->kind == E_COUNT) {                    /* fewer: the last ones go; more: the last one again */
        if (!n) { say_it("REC, THEN PLAY ONE"); return; }
        edit_push(200);
        if (v < 1) v = 1;
        for (uint32_t i = 0; i < CHORDS; i++) if (i >= (uint32_t)v) kept.now.p.ch[i] = (chord_t){{0}, 0}; else if (i >= n) kept.now.p.ch[i] = kept.now.p.ch[n - 1u];
        if (chord_at > (uint32_t)v) chord_at = (uint32_t)v;
        if (chord_at >= CHORDS) chord_at = CHORDS - 1u;
        edit_done();
        return;
    }
    if (!c->beats) { say_it("REC, THEN PLAY ONE"); return; }
    if (q->kind == E_BEATS) { edit_push(210 + chord_at); c->beats = (uint8_t)v; }
    else if (q->kind == E_TOP) { edit_push(220 + chord_at); while (clicks) { chord_top(c, clicks); clicks += clicks < 0 ? 1 : -1; } }
    else {                                       /* KEY: all of the chords, a semitone a click */
        int32_t lo = 127, top = 0;
        for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < 4u; k++) { int32_t x = kept.now.p.ch[i].key[k]; if (x && x < lo) lo = x; if (x > top) top = x; }
        if (lo + clicks < 24 || top + clicks > 96) return;
        edit_push(230);
        for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < 4u; k++) if (kept.now.p.ch[i].key[k]) kept.now.p.ch[i].key[k] = (uint8_t)(kept.now.p.ch[i].key[k] + clicks);
    }
    edit_done();
}
/* ---- its screen */
static char *number(char *p, int32_t v);
static char *word(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *note_name(char *p, uint32_t key)
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return number(word(p, N[key % 12u]), (int32_t)(key / 12u) - 1);
}
static void edit_text(char *t, uint32_t kind, int32_t v)   /* a knob's value; at most 15 letters */
{
    if (kind == E_LINE) (void)word(t, LINE_NAME[line_at]);
    else if (kind == E_STEP) (void)word(t, MARK_NAME[line_at][v]);
    else if (kind == E_CH && !v) (void)word(t, "OFF");
    else if ((kind == E_TOP || kind == E_KEY) && v) (void)note_name(t, (uint32_t)v);
    else (void)number(t, v);
}
static int32_t edit_bar(const knob_t *q, int32_t v)
{
    int32_t hi = q->kind == E_STEP ? (int32_t)marks(line_at) - 1 : q->kind == E_LEVEL && line_at != LOW ? 100 : q->hi;
    int32_t w = (v - q->lo) * 52 / (hi - q->lo);
    return w < 0 ? 0 : w;
}
static const char *edit_hint(void)
{
    static char t[40];
    char *p = t;
    if (page == PG_STEPS) {
        if (by_key) return "KEYS: STEPS  OCT: BAR";
        p = word(number(word(p, "STEP "), (int32_t)cursor + 1), "  ");
        (void)word(p, kept.now.v[K_LOW] == WAVE_BASS ? "WAVE BASS" : md_cs80_name(kept.now.v[K_LOW]));
        return t;
    }
    p = word(number(p, (int32_t)chord_at + 1), chording ? " PLAY A CHORD " : "  ");
    if (!chording) for (uint32_t k = 0; k < 4u; k++) if (kept.now.p.ch[chord_at].key[k]) p = word(note_name(p, kept.now.p.ch[chord_at].key[k]), " ");
    return t;
}
static void edit_draw(int32_t high)              /* on the canvas: 240 by `high` */
{
    const uint16_t gold = HB_RGB(240, 176, 72), dim = HB_RGB(58, 56, 72), text = HB_RGB(236, 226, 204), dark = HB_RGB(28, 27, 38);
    if (page == PG_STEPS) {
        uint32_t half = cursor / 16u * 16u, runs = accompany || root >= 0;
        int32_t row = high / 3;
        for (uint32_t l = 0; l < LINES; l++) for (uint32_t i = 0; i < 16u; i++) {
            int32_t x = 8 + 14 * (int32_t)i, y = row * (int32_t)l + 1, h = row - 5, k;
            uint32_t m = mark_of(l, kept.now.p.line[l][half + i]), now = runs && step_now == half + i;
            if (l == line_at && half + i == cursor) H->cv_rect(x - 1, y - 1, 14, h + 4, text);
            H->cv_rect(x, y, 12, h + 2, now ? dim : i % 4u ? HB_RGB(18, 18, 26) : dark);
            if (!m) continue;
            if (l == LOW) k = m == 1u ? 0 : 3 + (int32_t)(m - 2u) * (h - 4) / 12;
            else k = m == 1u || m == 6u || (l == SNARE && m == 4u) ? h : h / 2;
            if (l == LOW && m == 1u) H->cv_rect(x, y + h / 2, 12, 3, dim);       /* held on */
            else { H->cv_rect(x + 1, y + h + 1 - k, 10, k, l == line_at ? gold : text); if (l && MARK[l][m] == 'r') H->cv_rect(x + 5, y, 2, h + 2, dark); }
        }
    } else {
        for (uint32_t i = 0; i < CHORDS; i++) {
            const chord_t *c = &kept.now.p.ch[i];
            int32_t x = 6 + 29 * (int32_t)i, y;
            if (i == chord_at) H->cv_rect(x - 1, 1, 27, high - 2, text);
            H->cv_rect(x, 2, 25, high - 4, loop_at == i + 1u ? dim : dark);
            if (c->beats) for (uint32_t k = 0; k < 4u; k++) if (c->key[k]) {     /* its notes on a stave of three octaves and a half */
                y = high - 8 - ((int32_t)c->key[k] - 34) * (high - 14) / 42;
                H->cv_rect(x + 3, y < 3 ? 3 : y > high - 7 ? high - 7 : y, 19, 3, gold);
            }
        }
    }
}
