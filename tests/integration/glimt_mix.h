/* SPDX-License-Identifier: GPL-3.0-only */
/* GLIMT's mix (glimt/mixer.h): each fader moves its own part and no other, mutes, pickup, and scenes from before it. */
static int64_t power(const int32_t *b) { int64_t s = 0; for (int i = 0; i < 512; i++) s += (int64_t)b[i] * b[i]; return s; }
static void fader(uint32_t i, uint32_t v) { midi(0xB0, 70 + i, v); }
static void bank_to(uint32_t r) { page = PG_PLAY; press_btn(HB_BTN_FADER_BANK); assert(page == PG_MIX); while (row != r) press_btn(HB_BTN_FADER_BANK); }
static void full(uint32_t n)                     /* a scene in FULL, by hand, the same way each time */
{
    all_off(); blocks(600); scene_load(n); blocks(3);
    press_btn(HB_BTN_PLAY); blocks(20); part = part_ask = FULL; part_hand = 1; part_age = 0; blocks(600);
}
/* the sound of one part alone at a level: its own bus where there is one, else everything with the others muted */
static int64_t part_power(uint32_t scene_n, uint32_t c, int32_t v, uint32_t also_mute)
{
    const knob_t *k = &FADER[c];
    int64_t s = 0;
    full(scene_n);
    if (k->kind == K_DRONE || k->kind == K_BACK || k->kind >= M_FIRST || k->kind < K_KEPT) level_to(k, v);
    muted = also_mute;
    blocks(800);
    for (int b = 0; b < 1500; b++) {
        int32_t buf[512] = {0};
        weather(now_ms()); render(buf, 256); samples += 256;
        s += c == C_SEQ ? power(seq) : c == C_BED ? power(bass) : c == C_STR ? 0 : power(buf);
    }
    return s;
}
static void mix_test(const hb_host_t *host)
{
    smk = 1; page = PG_PLAY;
    /* LAST FLIGHT's two basses: each moves alone. (BASS moved neither the line nor, at 0, left it playing.) */
    int64_t s0 = part_power(7, C_SEQ, 0, 0), s25 = part_power(7, C_SEQ, 25, 0), s100 = part_power(7, C_SEQ, 100, 0);
    printf("sequence at 0, 25, 100: %lld %lld %lld\n", (long long)s0, (long long)s25, (long long)s100);
    assert(!s0 && s25 * 14 < s100 && s25 * 18 > s100);                    /* four times the level */
    int64_t d0 = part_power(7, C_BED, 0, 0), d25 = part_power(7, C_BED, 25, 0), d100 = part_power(7, C_BED, 100, 0);
    printf("held bass at 0, 25, 100: %lld %lld %lld\n", (long long)d0, (long long)d25, (long long)d100);
    assert(!d0 && d25 * 10 < d100 && d25 * 22 > d100);
    full(7); level_to(&FADER[C_BED], 0); blocks(800); { int64_t s = 0; for (int b = 0; b < 700; b++) { blocks(1); s += power(seq); } assert(s > s100 / 4); }   /* the line goes on */
    /* every other part, alone: more of its fader is more of it, none of it is none, and its mute too */
    static const struct { uint8_t c, scene; } PART[] = {{C_STR, 0}, {C_DRUM, 3}, {C_SNR, 1}, {C_TIC, 7}, {C_ROLL, 7}, {C_BELL, 12}, {C_SWEEP, 12}, {C_WIND, 0}, {C_REED, 0}};
    const uint32_t ALL = (1u << C_ECHO) - 1u;    /* every sound */
    for (uint32_t i = 0; i < sizeof PART / sizeof PART[0]; i++) {
        uint32_t c = PART[i].c, others = ALL & ~(1u << c);
        int64_t p[4];
        for (uint32_t k = 0; k < 4u; k++) {
            full(PART[i].scene);
            for (uint32_t v = K_RAIN; v <= K_THUNDER; v++) { kept.now.v[v] = 0; kept_send(v); }
            kept.now.v[K_RUMBLE] = 0; kept_send(K_RUMBLE);
            level_to(&FADER[c], k == 0 ? 0 : k == 1 ? 25 : 100);
            muted = k == 3 ? ALL : others;
            blocks(3500); p[k] = 0;              /* the echoes, the hall and what still rang are gone */
            dice = 0x1D872B41u; fall_dice = 77u; night.rng = 9u; night.next_fall = 100u; t_slide = now_ms();   /* the same bells and tones each time */
            for (int b = 0; b < 172 * 26; b++) { int32_t buf[512] = {0}; weather(now_ms()); render(buf, 256); samples += 256; p[k] += power(buf); }
        }
        printf("%s: at 0 %lld, 25 %lld, 100 %lld, muted %lld\n", FADER[c].name, (long long)p[0], (long long)p[1], (long long)p[2], (long long)p[3]);
        assert(p[1] > 1000000 && p[2] > p[1] * 4 && p[0] < p[1] / 20 && p[3] < p[1] / 20);
    }
    /* strings, the lead and the four returns: a fade, not a step */
    full(0); midi(0x90, 76, 100); blocks(200);
    for (uint32_t c = 0; c < 2u; c++) {
        muted = 1u << c;
        fade_t *f = c ? &f_str : &f_lead;
        blocks(1); assert(f->was == 4096 && f->now == 3896); blocks(30); assert(!f->now);
        muted = 0; blocks(1); assert(f->now == 200); blocks(30); assert(f->now == 4096);
    }
    /* the backing's master leaves the lead: all of the rest gone, the lead as it was */
    level_to(&FADER[C_ECHO], 0); level_to(&FADER[C_HALL], 0); level_to(&FADER[C_SEND], 0); blocks(4000);
    level_to(&FADER[C_BAND], 0); blocks(4000);
    { int64_t a = 0, z = 0; for (int b = 0; b < 200; b++) { int32_t buf[512] = {0}; render(buf, 256); samples += 256; a += power(buf); }
      muted = 1u << C_LEAD; blocks(4000); for (int b = 0; b < 200; b++) { int32_t buf[512] = {0}; render(buf, 256); samples += 256; z += power(buf); }
      printf("the lead with no backing: %lld, and muted %lld\n", (long long)a, (long long)z); assert(a > 1000000000 && z < a / 1000000); }
    midi(0x80, 76, 0); all_off(); blocks(100);
    /* rows, pickup and mutes from the panel */
    scene_load(7); blocks(3); assert(!muted);
    bank_to(0); assert(page == PG_MIX); fader_at[1] = -1; int32_t v = kept.now.v[K_BACK];
    fader(1, 127); assert(kept.now.v[K_BACK] == v);       /* far away: nothing */
    fader(1, 60); fader(1, (uint32_t)(v * 127 / 200)); assert(fader_caught & 2u); fader(1, 127); assert(kept.now.v[K_BACK] == 200);
    fader(1, 0); assert(kept.now.v[K_BACK] == 0);          /* caught: it follows a jump */
    press_btn(HB_BTN_FADER_BANK); assert(row == 1 && !fader_caught); v = kept.now.v[K_SNARE]; fader(1, 1); assert(kept.now.v[K_SNARE] == v);
    fader(1, 127); assert(kept.now.v[K_SNARE] == 100);     /* it went past the level: caught */
    enc(HB_ENC_KNOB2, -2); assert(kept.now.v[K_SNARE] == 90 && !fader_caught);   /* K6: from where it is */
    uint32_t was = kept.now.v[K_SCENE];
    midi(0x99, 38, 100); midi(0x89, 38, 0); assert(muted == 1u << C_TIC && kept.now.v[K_SCENE] == was); draw(0); midi(0x99, 38, 100); assert(!muted);
    midi(0x99, 50, 100); blocks(3); assert(strip_target == 7 * 256); midi(0x89, 50, 0);   /* the ribbon pads as ever */
    midi(0x99, 39, 100); press_btn(HB_BTN_EDIT); assert(muted); midi(0x99, 36, 100); blocks(2); assert(scene == 0 && !muted);   /* off the page: scenes */
    for (uint32_t c = 0; c < CHANNELS; c++) {
        bank_to(c / 4u); scene_load(3); level_to(&FADER[c], 3); blocks(3); fader_caught = 15u; take_t t = kept.now; fader(c % 4u, 64); blocks(3);
        assert(knob_get(&FADER[c]) == (64 * FADER[c].hi + 63) / 127 && take_ok(&kept.now, 3));
        uint32_t differ = 0; for (uint32_t i = 0; i < sizeof t; i++) differ += ((uint8_t *)&t)[i] != ((uint8_t *)&kept.now)[i];
        assert(differ == 1u);                     /* one value of the scene, no other */
        kept.now = t; take_send(); blocks(2);
    }
    page = PG_SKY; press_btn(HB_BTN_GLO); assert(page == PG_MIX && row == 0); for (int i = 0; i < 4; i++) press_btn(HB_BTN_GLO); assert(page == PG_SKY);
    /* the lead held through all of it, with a rapid hand on everything */
    midi(0x90, 72, 100); blocks(20); uint32_t r = 5;
    for (int i = 0; i < 4000; i++) { r = r * 1664525u + 1013904223u; fader(r >> 30, r >> 20 & 127u); if (i % 7 == 0) press_btn(HB_BTN_FADER_BANK); if (i % 11 == 0) midi(0x99, 36 + (r >> 18 & 3u), 90); if (i % 3 == 0) blocks(1); assert(take_ok(&kept.now, 3)); }
    assert(gates(&cs_state) == 1 && !lost); midi(0x80, 72, 0); blocks(5); assert(!gates(&cs_state));
    /* kept by SAVE, over a restart; a mute is not */
    scene_load(7); blocks(3); level_to(&FADER[C_SEQ], 70); level_to(&FADER[C_BAND], 80); mute(0); take_t mine_was = kept.now;
    press_btn(HB_BTN_SAVE); f_rec_n = 0; restart(host); smk = 1; assert(!muted); scene_load(7); blocks(3); check_heard(7, &mine_was); assert(level[MIX_SEQ] == 70 && level[MIX_BAND] == 80 && line_state.level == 70);
    /* the bank and the record of before: every scene has the balance it had */
    enum { OLD = offsetof(take_t, mix) };
    store_t w = {.magic = STORE_MAGIC, .count = 14, .size = OLD};
    memcpy(f_bank, &w, 8);
    for (uint32_t i = 0; i < 14; i++) { take_t t = original(i); t.v[K_DRONE] = (uint8_t)(i * 10); t.v[K_SLIDES] = 33; memcpy(f_bank + 8 + i * OLD, &t, OLD); }
    memcpy(f_bank + 8 + 14 * OLD, "SILVER SKY\0", UP_NAME); f_bank_n = 8 + 14 * OLD + UP_NAME; f_rec_n = 0; restart(host); smk = 1;
    assert(!strcmp(scene_name(UPLOAD), "SILVER SKY"));
    for (uint32_t i = 0; i < 14; i++) {
        scene_load(i); blocks(3);
        assert(kept.now.v[K_DRONE] == i * 10 && kept.now.mix[MIX_SEQ] == (SCENES[i].held ? i ? 130 : 0 : i * 10) && kept.now.mix[MIX_BELL] == 33 && kept.now.mix[MIX_BAND] == 100);
        assert(line_state.level == kept.now.mix[MIX_SEQ]);
    }
    scene_load(7); level_to(&FADER[C_STR], 55); kept.now.mix[0] = 1; save(); f_rec_n = 6 + OLD; restart(host); smk = 1;
    assert(scene == 7 && kept.now.v[K_BACK] == 55 && kept.now.mix[MIX_SEQ] == 130);
    bank_writes = f_bank_n = f_rec_n = 0; restart(host); smk = 0; page = PG_PLAY;
}
