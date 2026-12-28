/* SPDX-License-Identifier: GPL-3.0-only */
/* A piece from the computer (tools/glimt_piece.py makes the file, fm1-dock's tools/dock.py send brings it): its name, sounds,
 * levels, bass, drums and chords, all of them, to the last scene, UPLOAD. It plays at once and is the player's to change;
 * SAVE keeps it, name and all. Nothing of it is used before the whole file is here and every value is one a knob could leave.
 *   0 "ARG1"  4 FNV-1a of what follows  8 name, zeros after it  20 the lead's sound  21 v[]  then line[][], then the chords;
 *   and if it has sounds of its own, how many (1) and their records (patch.h) */
enum { UP_V = 21, UP_LINE = UP_V + K_KEPT, UP_CH = UP_LINE + LINES * STEPS, UP_SIZE = UP_CH + CHORDS * 5 };
static uint8_t up_state;                         /* 0 nothing, 1 it comes, 2 it is here */
static uint32_t up_got, up_size;                 /* up_size: of what comes */
static uint8_t *up_to(void) { return songs[song_next ^ 1u].f; }   /* a piece too: its first four bytes say which it is, not its size */
static uint32_t up_u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int up_take(void)
{
    const uint8_t *f = up_to();
    uint32_t sum = 2166136261u, end = 0;
    panel_t p;
    if (up_size < UP_SIZE) return 2;
    for (uint32_t i = 8; i < up_size; i++) sum = (sum ^ f[i]) * 16777619u;
    if (up_u32(f) != 0x31475241u || up_u32(f + 4) != sum) return 2;
    for (uint32_t i = 0; i < UP_NAME; i++) {     /* capitals and the like, then zeros, the last one always */
        if (!f[8 + i]) end = 1;
        else if (end || i == UP_NAME - 1u || f[8 + i] < 32u || f[8 + i] > 95u) return 2;
    }
    if (!f[8] || f[20] >= MD_CS80_SOUNDS) return 2;
    take_t t = original(UPLOAD);
    t.cs[MD_CS80_SOUND - 1] = f[20];
    t.cs[MD_CS80_TOUCH_BRILL - 1] = (uint8_t)lead_open(f[20]);
    for (uint32_t i = 0; i < K_KEPT; i++) t.v[i] = f[UP_V + i];
    t.v[K_SCENE] = UPLOAD;
    for (uint32_t l = 0; l < LINES; l++) for (uint32_t i = 0; i < STEPS; i++) t.p.line[l][i] = (char)f[UP_LINE + l * STEPS + i];
    for (uint32_t i = 0; i < CHORDS; i++) {
        for (uint32_t k = 0; k < 4u; k++) t.p.ch[i].key[k] = f[UP_CH + i * 5u + k];
        t.p.ch[i].beats = f[UP_CH + i * 5u + 4u];
    }
    mix_old(&t, UPLOAD);                         /* (its file has the levels of before the mix) */
    if (!take_ok(&t, UPLOAD) || panel_get(f + UP_SIZE, f + up_size, &p) != f + up_size) return 2;
    for (uint32_t i = 0; i < UP_NAME; i++) up_name[i] = (char)f[8 + i];
    patch_yours();
    if (kept.now.v[K_SCENE] == UPLOAD) { kept.now = t; now_p = p; } else { mine[UPLOAD] = t; mine_p[UPLOAD] = p; }
    came = t; came_p = p; came_new = 1;
    scene_load(UPLOAD);
    say_it("SAVE KEEPS IT");
    H->log("glimt: a piece came");
    return 0;
}
static int up_song(void)                         /* all of it is here: checked, then the audio changes over to it */
{
    uint32_t spare = song_next ^ 1u;
    if (!song_good(&songs[spare], up_size)) return 2;
    patch_yours();
    accompany = 0;
    song_part = 0;
    FENCE();
    song_next = spare;
    take_t t = original(SONG);
    if (kept.now.v[K_SCENE] == SONG) { kept.now = t; now_p = original_p(SONG); } else { mine[SONG] = t; mine_p[SONG] = original_p(SONG); }
    scene_load(SONG);
    say_it("SAVE KEEPS IT");
    H->log("glimt: a song came");
    return 0;
}
static int data(const uint8_t *p, uint32_t n)    /* the main loop's */
{
    if (!n) return 1;
    if (p[0] == HB_FILE_BEGIN) {
        up_state = 0; up_got = 0;
        if (n != 9u) return 1;
        up_size = up_u32(p + 1);
        if (up_size < SONG_HEAD || up_size > SONG_MAX || song_now != song_next) return 1;   /* (the slot is the audio's until it has changed over) */
        songs[song_next ^ 1u].size = 0;
        up_state = 1;
        return 0;
    }
    if (p[0] == HB_FILE_DATA && up_state == 1u && n > 5u) {
        uint32_t at = up_u32(p + 1), m = n - 5u;
        if (at > up_got || at > up_size || m > up_size - at) return 1;
        uint8_t *to = up_to();
        for (uint32_t i = 0; i < m; i++) to[at + i] = p[5 + i];   /* (a chunk whose answer was lost comes again) */
        if (at + m > up_got) up_got = at + m;
        return 0;
    }
    if (p[0] != HB_FILE_END) return 1;
    if (up_state == 2u) return 0;
    if (up_state != 1u || up_got != up_size) return 1;
    int bad = up_to()[3] == '1' ? up_take() : up_song();
    up_state = bad ? 0 : 2;
    return bad;
}
