/* SPDX-License-Identifier: GPL-3.0-only */
/* PLAY-ALONG (glimt/song.h): the file, the transport, and what SAVE keeps. */
static uint8_t song_file[SONG_MAX + 8];
static uint32_t song_file_n;
static void song_sum_to(uint8_t *f, uint32_t n) { uint32_t s = song_sum(f + 8, n - 8); for (int i = 0; i < 4; i++) f[4 + i] = (uint8_t)(s >> 8 * i); }
static uint32_t song_read(const char *path, uint8_t *f) { FILE *in = fopen(path, "rb"); assert(in); uint32_t n = (uint32_t)fread(f, 1, SONG_MAX + 1, in); fclose(in); return n; }
static uint32_t due(uint32_t from, uint32_t to)  /* the line's notes between two sixteenths, from the file itself */
{
    uint32_t n = 0; for (uint32_t t = from; t < to; t++) n += song_cell(song, 0, t) > 1u; return n;
}
static uint32_t blocks_of(uint32_t sixteenths) { return (uint32_t)((uint64_t)sixteenths * SONG_LONG / (uint32_t)tempo / 256u); }
static uint32_t cs_gates(void) { return gates(&cs_state); }
static void song_test(const hb_host_t *host, const char *path)
{
    uint8_t *f = song_file, g[SONG_MAX + 8];
    uint32_t n = song_file_n = song_read(path, f), refused = 0, taken = 0;
    smk = 1; all_off(); blocks(4);
    /* none yet: the scene says so */
    scene_load(SONG); blocks(3); page = PG_PLAY; assert(!strcmp(hint_text(), "NO SONG YET")); press_btn(HB_BTN_PLAY); assert(!accompany && !strcmp(say, "NO SONG YET"));
    press_btn(HB_BTN_RIGHT); draw(1); scene_load(3); blocks(3);
    assert(!send_piece(f, n, 200)); blocks(2);
    assert(kept.now.v[K_SCENE] == SONG && song->size == n && unsaved() && !strcmp(scene_name(SONG), "HARBOUR"));
    take_t made = kept.now; check_heard(SONG, &made); assert(same(&made, &(take_t){0}) == 0 && line_state.level == made.mix[MIX_SEQ] && drone_state.sound == f[25]);
    const uint32_t steps = song->steps;

    /* the whole of it: four beats, every note once, then it stops by itself */
    song_loop = 0; uint32_t clicks = song_clicks, strikes = song_strikes, rings = 0, was_i;
    press_btn(HB_BTN_PLAY); assert(song_running());
    say = 0; blocks(3); assert(song_show == 4 && !strcmp(hint_text(), "COUNT  4") && city.wires == 0);
    midi(0x90, 45, 90); midi(0x90, 76, 90); blocks(2); assert(down[AT_MIDI + 45] == 1 && cs_gates() == 2 && root < 0);   /* the whole keyboard is the lead's */
    midi(0x80, 45, 0);
    was_i = 0;
    for (uint32_t b = 0; b < blocks_of(steps + 16) + 40 && accompany; b++) {
        blocks(1); if (song_on && song_bell_i != was_i) { assert(song_bell_i > was_i); rings += song_bell_i - was_i; was_i = song_bell_i; }
        if (b % 40 == 0) draw(0);
    }
    printf("song: %u bytes, %u sixteenths, %u strikes, %u bells, %u chords\n", n, steps, song_strikes - strikes, rings, song->chords);
    assert(!accompany && !song_on && song_clicks - clicks == 4u && song_strikes - strikes == due(0, steps) && rings == song->bells);
    assert(!gates(&back_state) && !gates(&drone_state) && !gates(&line_state) && cs_gates() == 1 && !lost);   /* the held lead note goes on */
    /* it can be started again, and stopped under the count and in the middle */
    press_btn(HB_BTN_PLAY); blocks(20); assert(song_show && song_show < 16u); press_btn(HB_BTN_PLAY); blocks(1); assert(!song_show && !song_on);

    /* a section goes round: no second count, the same notes each time, everything in its place at its start */
    press_btn(HB_BTN_RIGHT); press_btn(HB_BTN_RIGHT); press_btn(HB_BTN_RIGHT); assert(song_part == 3 && !strcmp(song_title(3), "LEAD"));
    press_btn(HB_BTN_SEQ); assert(song_loop == 1 && part_hand != 2);
    uint32_t a = song_u16(song->sec + 20), z = song_u16(song->sec + 30), round = due(a, z);
    clicks = song_clicks; strikes = song_strikes; press_btn(HB_BTN_PLAY); blocks((int)blocks_of(16) + 3);
    assert(song_at == (int32_t)a && gates(&back_state) >= 3 && song_bed && deck.reed_to);
    for (uint32_t k = 1; k <= 4; k++) {
        while (song_at != (int32_t)z - 1) blocks(1);
        assert(song_strikes - strikes == k * round);
        while (song_at != (int32_t)a) blocks(1);
    }
    assert(song_clicks - clicks == 4u && song_strikes - strikes == 4u * round + (song_cell(song, 0, a) > 1u));
    /* another section while it plays: the count again, no note of the old one left, the lead held */
    press_btn(HB_BTN_LEFT); blocks(2); assert(song_part == 2 && song_show == 4 && !gates(&back_state) && !gates(&line_state) && cs_gates() == 1);
    for (int i = 0; i < 60; i++) { press_btn(i & 1 ? HB_BTN_LEFT : HB_BTN_RIGHT); if (i % 3 == 0) press_btn(HB_BTN_PLAY); if (i % 5 == 0) press_btn(HB_BTN_SEQ); blocks(i % 7); }
    if (!song_running()) press_btn(HB_BTN_PLAY);
    blocks(4); assert(cs_gates() == 1 && !lost);
    midi(0x99, 50, 100); blocks(40); assert(strip_pitch); midi(0x89, 50, 0); midi(0x80, 76, 0); blocks(400);
    assert(!strip_pitch && !cs_gates());
    /* in every section the parts at its start are those of the whole song there */
    for (uint32_t s = 1; s <= song->sections; s++) {
        uint8_t keys[5]; uint32_t bed, at = song_u16(song->sec + 10u * (s - 1u));
        song_loop = 1; song_part = 0; accompany = 1; loop_ask++; while (song_at != (int32_t)at || song_first) blocks(1);
        memcpy(keys, song_keys, 5); bed = song_bed; uint32_t bell = song_bell_i, reed = deck.reed_to != 0;
        song_part = s; loop_ask++; blocks(1); while (song_at != (int32_t)at) blocks(1);
        assert(!memcmp(keys, song_keys, 5) && bed == song_bed && bell == song_bell_i && reed == (deck.reed_to != 0));
    }
    all_off(); blocks(4); assert(!song_on);

    /* two hours of a repeat, and slower and faster: not a sample gained or lost */
    for (uint32_t r = 0; r < 3u; r++) {
        uint32_t sp = r == 0 ? 113 : r == 1 ? 57 : 177, laps = 0; int32_t was = -1;
        tempo = (int32_t)sp; song_loop = 1; song_part = 3; accompany = 1; loop_ask++;
        uint64_t frames = 0, now16;
        uint32_t nn[3] = {256, 256, 64};
        uint32_t whole = 2u * 3600u * 44100u / nn[r];
        for (uint32_t b = 0; b < whole; b++) { (void)song_move(nn[r]); frames += nn[r]; if (song_at < was) laps++; was = song_at; }
        now16 = (frames - nn[r]) * sp / SONG_LONG;       /* (the last block began then) */
        assert((uint64_t)laps * (z - a) + (uint64_t)(song_at - (int32_t)a) + 16u == now16);
        printf("two hours at %u: %u rounds, in place\n", sp, laps);
        accompany = 0; (void)song_move(256); memset(&deck, 0, sizeof deck);
    }
    tempo = kept.now.v[K_TEMPO]; blocks(2000);

    /* bells begin at their own frame, wherever the blocks fall */
    { const uint8_t *q = song->bell; song_part = 0; song_loop = 0; accompany = 1; loop_ask++; uint64_t frames = 0; uint32_t i = 0, seen = 0;
      for (; i < 8; frames += 256) {
          deck_t d0 = deck; for (uint32_t k = 0; k < DECK_RINGS; k++) deck.ring[k].env = 0;
          (void)d0; (void)song_move(256);
          uint32_t got = 0; for (uint32_t k = 0; k < DECK_RINGS; k++) if (deck.ring[k].env) { got++;
              int64_t want = (((int64_t)(song_u16(q) & 32767u) + 16) * 256 + q[2]) * SONG_LONG / 256 / tempo, at = (int64_t)frames + deck.ring[k].wait;
              assert(at - want >= -1 && at - want <= 256 && (!deck.ring[k].wait || at - want <= 1)); }
          if (got) { assert(got == q[3]); q += 4u + 5u * q[3]; i++; seen++; }
      }
      accompany = 0; (void)song_move(256); assert(seen == 8); }

    /* the mixer over a song: each of the deck's faders */
    static const struct { uint8_t c, part; } PART[] = {{C_BELL, 1}, {C_ROLL, 3}, {C_SWEEP, 3}, {C_REED, 3}};
    for (uint32_t i = 0; i < 4u; i++) {
        int64_t p[2] = {0};
        for (uint32_t k = 0; k < 2u; k++) {
            kept.now = made; take_send(); level_to(&FADER[PART[i].c], 100); song_part = PART[i].part; song_loop = 1;
            muted = k ? 0xFFFu : 0xFFFu & ~(1u << PART[i].c); accompany = 0; blocks(3000); accompany = 1; loop_ask++; blocks((int)blocks_of(20));
            for (uint32_t b = 0; b < blocks_of(120); b++) { blocks(1); p[k] += power(decked); }
        }
        printf("song's %s: %lld, muted %lld\n", FADER[PART[i].c].name, (long long)p[0], (long long)p[1]); assert(p[0] > 1000000 && p[1] == 0);
    }
    muted = 0; kept.now = made; take_send(); blocks(3);

    /* a transfer that breaks off, or is damaged, while it plays: it plays on */
    song_part = 0; accompany = 1; loop_ask++; blocks(900); uint32_t slot = song_now, ask = loop_ask;
    uint8_t b[HB_DATA_MAX] = {HB_FILE_BEGIN, (uint8_t)n, (uint8_t)(n >> 8)}, end = HB_FILE_END;
    assert(!hb_module.data(b, 9)); b[0] = HB_FILE_DATA; b[1] = b[2] = 0; memcpy(b + 5, f, 300); assert(!hb_module.data(b, 305)); blocks(5);
    assert(hb_module.data(&end, 1) == 1); b[1] = 200; b[2] = 2; assert(hb_module.data(b, 105) == 1);      /* a hole */
    memcpy(g, f, n); g[n / 2] ^= 4; assert(send_piece(g, n, 128) == 2); assert(send_piece(f, n - 1, 128) == 2);
    memcpy(g, f, n); g[10] = 2; song_sum_to(g, n); assert(send_piece(g, n, 128) == 2);                    /* a format to come */
    assert(send_piece(g, SONG_MAX + 1, 128) == 1 && song_running() && song_now == slot && song->size == n && loop_ask == ask && song_on);
    /* every byte wrong in turn, the sum right: refused, or a song that can be played. The sanitizers watch */
    uint32_t r = 9;
    for (uint32_t i = 8; i < n; i++) for (uint32_t k = 0; k < 3u; k++) {
        r = r * 1664525u + 1013904223u; memcpy(g, f, n); g[i] = k == 0 ? 255 : k == 1 ? (uint8_t)(g[i] + 1) : (uint8_t)(r >> 24); song_sum_to(g, n);
        if (send_piece(g, n, 507)) { refused++; continue; }
        taken++; press_btn(HB_BTN_PLAY); song_loop = 1; if ((i + k) % 4u == 0) { song_part = 1 + r % 4u; loop_ask++; }
        tempo = 180; blocks(120 + (int)(r >> 28) * 8); draw(1); assert(!lost);
    }
    for (uint32_t m = 0; m < n; m += 7) { memcpy(g, f, n); if (m >= 12) { g[8] = (uint8_t)m; g[9] = (uint8_t)(m >> 8); song_sum_to(g, m); } assert(send_piece(g, m, 507)); }
    printf("damaged songs: %u refused, %u played\n", refused, taken);
    all_off(); blocks(3);

    /* kept: the song and its scene behind the others, over a power cycle; what was not saved is not said to be */
    scene_load(0); blocks(2); assert(!send_piece(f, n, 200)); blocks(2); level_to(&FADER[C_STR], 41); mute(2); take_t mine_t = kept.now;
    restart(host); assert(!song_ui() && scene == SONG && !strcmp(scene_name(SONG), "SONG"));   /* (its levels came back with the record, no song: the made ones) */
    { take_t o = original(SONG); check_heard(SONG, &o); }
    smk = 1; assert(!send_piece(f, n, 200)); blocks(2); level_to(&FADER[C_STR], 41); mine_t = kept.now; uint32_t writes = bank_writes;
    press_btn(HB_BTN_SAVE); assert(bank_writes == writes + 1u && !unsaved() && f_bank_n == SCENES_END + n);
    f_rec_n = 0; restart(host); smk = 1; assert(song_ui() && song->size == n && !unsaved() && !memcmp(song->f, f, n));
    scene_load(SONG); blocks(3); check_heard(SONG, &mine_t); assert(!muted && !strcmp(scene_name(SONG), "HARBOUR"));
    press_btn(HB_BTN_PLAY); blocks((int)blocks_of(60)); assert(song_running() && song_strikes);
    back_to(); assert(!same(&kept.now, &mine_t) && same(&kept.now, &made)); back_to(); check_heard(SONG, &mine_t);
    /* another one over it, not saved, then the power goes: the saved one, with its own levels */
    memcpy(g, f, n); g[12] = 'N'; g[26 + K_BACK] = 99; song_sum_to(g, n); assert(!send_piece(g, n, 200)); blocks(2); assert(kept.now.v[K_BACK] == 99); save(); restart(host);
    assert(!strcmp(scene_name(SONG), "HARBOUR") && kept.now.v[K_BACK] == 41);
    /* a song damaged in the flash: the scenes are good all the same */
    kept.now.v[K_BACK] = 40; press_btn(HB_BTN_SAVE); f_bank[SCENES_END + 200] ^= 1; f_rec_n = 0; restart(host); assert(!song_ui() && store.s[7].v[K_TEMPO] == SCENES[7].v[K_TEMPO] && !strcmp(scene_name(UPLOAD), "SILVER SKY"));
    printf("the bank: %u bytes of scenes, room for a song of %u\n", (unsigned)SCENES_END, (unsigned)SONG_MAX);
    all_off(); blocks(10); smk = 0;
}

/* odd songs (glimt_songs.py): what a review of the first version found */
static uint32_t song_bad;
#define SONG_CHECK(ok, ...) do { if (!(ok)) { printf("WRONG: " __VA_ARGS__); puts(""); song_bad++; } } while (0)
static uint32_t song_send(const char *dir, const char *name)
{
    char path[512]; (void)snprintf(path, sizeof path, "%s/%s.glimt", dir, name);
    uint32_t n = song_read(path, song_file); all_off(); blocks(30); int answer = send_piece(song_file, n, 200); blocks(3); say = 0;
    return (uint32_t)answer;
}
static void song_play(uint32_t p, uint32_t loop) { all_off(); blocks(30); song_part = p; song_loop = loop; page = PG_PLAY; press_btn(HB_BTN_PLAY); say = 0; blocks(1); }
static void song_odd_test(const hb_host_t *host, const char *dir, const char *piece)
{
    char was[16];
    smk = 1; song_bad = 0;
    /* the count is on the beat, four of it, whatever sixteenth the song or a section starts on; bars are the music's */
    assert(!song_send(dir, "offbeat"));
    for (uint32_t p = 0; p <= song->sections; p++) {
        uint32_t clicks = 0, k = song_clicks; int32_t last = -1, last_at = -99; song_play(p, 0);
        while (song_at < (int32_t)song_first + 20) {
            if (song_clicks != k) { clicks++; k = song_clicks; last_at = song_at; SONG_CHECK((song_at + 64 - (int32_t)song->anchor) % 4 == 0, "part %u: a click off the beat, at %d", p, song_at); }
            if (song_at != last && song_at >= (int32_t)song_first) {
                last = song_at; uint32_t g = (uint32_t)song_at + 16u - song->anchor;
                uint32_t bar = g / 16u - (p ? (song_first + 16u - song->anchor) / 16u - 1u : 0);
                (void)snprintf(was, sizeof was, "%u.%u ", bar, g % 16u / 4u + 1u);
                SONG_CHECK(!strncmp(hint_text(), was, strlen(was)), "part %u at %d: says %s, is %s", p, song_at, hint_text(), was);
            }
            blocks(1);
        }
        SONG_CHECK(clicks == 4 && last_at < (int32_t)song_first && last_at >= (int32_t)song_first - 4, "part %u: %u clicks, the last at %d", p, clicks, last_at);
    }
    /* a section that starts inside a held note of the line has it, and every time round */
    song_play(2, 1);
    for (int k = 0; k < 3; k++) { while (song_at != 43) blocks(1); SONG_CHECK(song_line_on && gates(&line_state) == 1, "round %d: no bass at the section's start", k); while (song_at != 74) blocks(1); }
    all_off(); blocks(30); assert(!gates(&line_state));
    /* SEL + SAVE with nothing saved: the song as it came, and the piece too; never another one's levels */
    assert(!song_send(dir, "offbeat")); { take_t made = kept.now; level_to(&FADER[C_STR], 41); scene_back(); SONG_CHECK(same(&kept.now, &made), "back to tempo %d, not %d", kept.now.v[K_TEMPO], made.v[K_TEMPO]); }
    upload_again(piece); { take_t came = kept.now; level_to(&FADER[C_STR], 41); scene_back(); SONG_CHECK(same(&kept.now, &came), "the piece not saved is gone"); scene_back(); SONG_CHECK(same(&kept.now, &came), "the piece not saved is gone the second time");
      level_to(&FADER[C_STR], 41); take_t mine_t = kept.now; press_btn(HB_BTN_SAVE); level_to(&FADER[C_STR], 60); scene_back(); SONG_CHECK(same(&kept.now, &mine_t), "the piece saved is not what comes back"); }
    /* STEPS and CHORDS are not a song's */
    for (uint32_t p = PG_STEPS; p <= PG_CHORDS; p++) { scene_load(7); page = p; scene_load(SONG); blocks(2); SONG_CHECK(!EDITING, "%s stays open", PAGE_NAME[p]); }
    /* a song of a piece's size is a song */
    SONG_CHECK(!song_send(dir, "piece-sized") && kept.now.v[K_SCENE] == SONG && song->steps == 64, "a song of %u bytes refused", (unsigned)UP_SIZE);
    /* the longest one: its last section, from its start, sixteenth by sixteenth like the whole */
    assert(!song_send(dir, "long") && song->steps == 6000); song_play(2, 1); while (song_at != 5984) blocks(1); SONG_CHECK(song_line_on && !song_bed, "the long song's end: line %u, held %u, cell %u, part %u of %u", song_line_on, song_bed, song_cell(song, 0, 5984), song_part, song->sections);
    all_off(); blocks(30); (void)host; assert(!song_bad); smk = 0;
}
