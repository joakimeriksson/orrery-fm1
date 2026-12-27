/* SPDX-License-Identifier: GPL-3.0-only */
/* PLAY-ALONG's main loop side (song.h): the scene a song brings, its sections, and what the screen says. */
static uint32_t song_running(void)
{
    if (accompany && song_over == loop_ask) accompany = 0;   /* it came to its end */
    return accompany && kept.now.v[K_SCENE] == SONG;
}
static const song_t *song_ui(void) { return songs[song_next].size ? &songs[song_next] : 0; }
static take_t song_take(const song_t *s)         /* the scene it is made with */
{
    take_t t = {.own = CS_ALWAYS};
    for (uint32_t i = 0; i < K_KEPT; i++) t.v[i] = s->f[26u + i];
    t.v[K_SCENE] = SONG;
    for (uint32_t i = 0; i < MIXES; i++) t.mix[i] = s->f[47u + i];
    t.cs[MD_CS80_SOUND - 1] = s->f[24];
    t.cs[MD_CS80_LEVEL - 1] = 100;
    t.cs[MD_CS80_TOUCH_BRILL - 1] = (uint8_t)lead_open(s->f[24]);
    for (uint32_t l = 0; l < LINES; l++) for (uint32_t i = 0; i < STEPS; i++) t.p.line[l][i] = '.';
    return t;
}
static int take_ok(const take_t *t, uint32_t n);
static int song_good(song_t *s, uint32_t size)   /* a file, all of it */
{
    if (!song_open(s, size)) return 0;
    take_t t = song_take(s);
    if (take_ok(&t, SONG)) return 1;
    s->size = 0;
    return 0;
}
static void song_part_to(int32_t by)             /* another section; one that plays starts there, with its count */
{
    const song_t *s = song_ui();
    if (!s) return;
    int32_t n = (int32_t)s->sections + 1;
    song_part = (uint32_t)(((int32_t)song_part + by) % n + n) % (uint32_t)n;
    if (song_running()) loop_ask++;
    drawn = ~0u;
}
static const char *song_title(uint32_t part)
{
    static char t[9];
    const song_t *s = song_ui();
    if (!s) return "NO SONG YET";
    if (!part || part > s->sections) return "WHOLE SONG";
    for (uint32_t i = 0; i < 8u; i++) t[i] = (char)s->sec[10u * (part - 1u) + 2u + i];
    t[8] = 0;
    return t;
}
static const char *song_hint(void)               /* the bottom line: the count, then bar and beat, and what the player does */
{
    static char t[48];
    const song_t *s = song_ui();
    uint32_t at = song_show;
    char *p = t;
    if (!s) return "NO SONG YET";
    if (!at) return song_title(song_part);
    if (at < 16u) { (void)number(word(t, "COUNT  "), (int32_t)at); return t; }
    at -= 16u;
    /* bars as the music has them: what comes before the first bar line is bar 0; a section counts from its own first */
    uint32_t grid = at + 16u - s->anchor, bar = grid / 16u;
    if (song_part && song_part <= s->sections) {
        uint32_t first = (song_u16(s->sec + 10u * (song_part - 1u)) + 16u - s->anchor) / 16u;
        bar = bar < first ? 1u : bar - first + 1u;
    }
    p = word(number(p, (int32_t)bar), ".");
    p = word(number(p, (int32_t)(grid % 16u / 4u) + 1), "  ");
    const uint8_t *c = 0;
    for (uint32_t i = 0; i < s->cues && song_u16(s->cue + 10u * i) <= at; i++) c = s->cue + 10u * i + 2u;
    if (at < s->entry) (void)number(word(p, "LEAD IN "), (int32_t)((s->entry - at + 15u) / 16u));
    else if (c) { for (uint32_t i = 0; i < SONG_CUE && c[i]; i++) *p++ = (char)c[i]; *p = 0; }
    else (void)word(p, song_title(song_part));
    return t;
}
