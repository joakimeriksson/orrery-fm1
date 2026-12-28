/* SPDX-License-Identifier: GPL-3.0-only */
/* PATCH (glimt/patch.h, patch_ui.h): the four parts' own CS-80 sounds, what keeps them, a song's, and the wave bass. */
static md_cs80_state_t *const PART_STATE[PARTS] = {&cs_state, &line_state, &drone_state, &back_state};
static void patch_open(uint32_t part)            /* the page on a part, its first row */
{
    page = PG_ROOM; press_btn(HB_BTN_EDIT); press_btn(HB_BTN_EDIT); assert(page == PG_PATCH);
    enc(HB_ENC_ALGORITHM, (int32_t)part - (int32_t)patch_part); assert(patch_part == part);
    enc(HB_ENC_SELECT, -(int32_t)patch_row); draw(1); blocks(2);
}
static void field_to(uint32_t id, uint32_t v)    /* a field by its number, with the encoders */
{
    for (uint32_t r = 0; r < patch_rows(); r++, enc(HB_ENC_SELECT, 1)) for (uint32_t k = 0; k < 4u; k++) {
        const knob_t *q = patch_knob(k);
        if (q->kind != P_FIELD || q->id != id) continue;
        int32_t by = (int32_t)v - patch_get(id);
        assert(by % q->step == 0);
        enc(HB_ENC_KNOB1 + k, by / q->step); assert(patch_get(id) == (int32_t)v);
        return;
    }
    assert(!"no such field");
}
static const uint8_t *patch_bytes(uint32_t part) { return (const uint8_t *)&PART_STATE[part]->patch; }
static void patch_heard(void)                    /* each instrument has the sound that is on the panel */
{
    if (audition) { page = PG_ROOM; draw(1); }
    blocks(3);
    for (uint32_t p = 0; p < PARTS; p++) {
        if (part_sound(p) == WAVE_BASS) { for (uint32_t i = 0; i < 4u; i++) assert(wave_state.v[WAVE_IDS[i] - 1] == part_get(p, F_WAVE + i)); assert(wave_now); continue; }
        for (uint32_t i = 0; i < F_BODY; i++) {
            if (!field_find(i)) continue;
            uint32_t own = p == PART_LEAD ? lead_own(i) : 0;
            assert((own ? shown[own] : patch_bytes(p)[i]) == (int32_t)part_get(p, i));
        }
        assert(PART_STATE[p]->sound == part_sound(p) && PART_STATE[p]->reach == part_get(p, F_REACH));
    }
}
static void bass_bank(const hb_host_t *host) { bank_writes = f_bank_n = f_rec_n = 0; restart(host); }
static int64_t line_power(uint32_t n) { int64_t s = 0; while (n--) { blocks(1); s += power(seq); } return s; }
static void patch_test(const hb_host_t *host)
{
    smk = 0; bass_bank(host);
    /* the table: every field once, and all of the panel but what this CS-80 has not (CS-1's delay, reverb, phaser, unison, drive and equalizer) */
    { uint8_t n[FIELDS] = {0}; uint32_t none = 0;
      for (uint32_t r = 0; r < FIELD_ROWS_N; r++) for (uint32_t k = 0; k < 4u; k++) if (FIELD_ROWS[r].f[k].name) n[FIELD_ROWS[r].f[k].id]++;
      for (uint32_t i = 0; i < FIELDS; i++) { assert(n[i] <= 1u); if (!n[i] && !(i >= F_LAYER && i < 2u * F_LAYER)) none++; else assert(field_find(i)); }
      printf("patch: %u fields on the panel, %u of CS-1's are not in this engine\n", (unsigned)(FIELDS - none), (unsigned)none); assert(none == 22u); }
    /* every sound there is lies within the fields' ranges, and goes through a slot unchanged */
    for (uint32_t i = 0; i < MD_CS80_SOUNDS; i++) {
        slot_t s = {.on = 1, .base = (uint8_t)i}; md_cs80_sound_t a, b;
        slot_base(i, s.v); md_cs80_sound(i, &a); slot_sound(&s, &b); assert(!memcmp(&a.patch, &b.patch, sizeof a.patch) && a.body == b.body && a.reach == b.reach && a.air == b.air);
        for (uint32_t k = 0; k < FIELDS; k++) if (field_find(k)) assert(s.v[k] <= field_find(k)->hi);
        slot_tidy(&s); assert(!s.on);
    }
    /* the four parts, one field each: only that one's instrument changes; the scene remembers */
    scene_load(7); blocks(3); patch_heard(); assert(!unsaved());
    static const uint8_t F[PARTS] = {11, F_LAYER + 1, 12, 0}, V[PARTS] = {33, 2, 90, 4};
    static uint8_t before[PARTS][F_BODY];
    for (uint32_t p = 0; p < PARTS; p++) memcpy(before[p], patch_bytes(p), F_BODY);
    for (uint32_t p = 0; p < PARTS; p++) {
        patch_open(p);
        uint32_t v = V[p] == before[p][F[p]] ? V[p] - 1u : V[p];
        if (field_find(F[p])->hi > 24 && (v ^ before[p][F[p]]) & 1u) v++;
        field_to(F[p], v); assert(strstr(patch_title(), " *"));
        patch_heard();
        for (uint32_t q = 0; q < PARTS; q++) for (uint32_t i = 0; i < F_BODY; i++)
            assert(patch_bytes(q)[i] == (q <= p && i == F[q] ? part_get(q, i) : before[q][i]));
    }
    assert(unsaved()); panel_t four = now_p;
    scene_load(1); patch_heard(); assert(!memcmp(&now_p, &(panel_t){0}, sizeof now_p));
    scene_load(7); patch_heard(); assert(panel_same(&now_p, &four));
    /* another sound for a part plays as it is made; the first one again, and the edits are there */
    patch_open(PART_LEAD); enc(HB_ENC_PRESETS, 1); assert(!part_slot(PART_LEAD)); patch_heard(); patch_open(PART_LEAD); enc(HB_ENC_PRESETS, -1);
    assert(part_slot(PART_LEAD)); patch_heard(); assert(cs_state.patch.ch[0].lp_cut == part_get(PART_LEAD, 11));
    patch_open(PART_HELD); enc(HB_ENC_PRESETS, 5); assert(now_p.pick[PART_HELD]); patch_heard(); patch_open(PART_HELD); enc(HB_ENC_PRESETS, -5); assert(!now_p.pick[PART_HELD]); patch_heard();
    /* the keys play the part that is open, and the lead again when the page is left */
    patch_open(PART_HELD); assert(audition == PART_HELD + 1u && !memcmp(&cs_state.patch, &drone_state.patch, sizeof cs_state.patch)); 
    patch_open(PART_LEAD); assert(!audition && cs_state.patch.ch[0].lp_cut == part_get(PART_LEAD, 11) && cs_state.touch_brill == kept.now.cs[MD_CS80_TOUCH_BRILL - 1]);
    /* REC compares, SEL + REC undoes a whole turn, SEL + ARP clears, and that can be undone */
    { uint32_t a = part_get(PART_LEAD, 9); page = PG_ROOM; patch_open(PART_LEAD); field_to(9, a < 60 ? a + 20 : a - 20); uint32_t b = part_get(PART_LEAD, 9);
      press_btn(HB_BTN_REC); assert(part_get(PART_LEAD, 9) == a && !strcmp(say, "AS YOU FOUND IT")); patch_heard(); press_btn(HB_BTN_EDIT); press_btn(HB_BTN_EDIT);
      press_btn(HB_BTN_EDIT); assert(page == PG_PATCH); }
    patch_open(PART_LEAD); { uint32_t a = part_get(PART_LEAD, 9), t = a < 60 ? a + 20 : a - 20; field_to(9, t); press_btn(HB_BTN_REC); assert(part_get(PART_LEAD, 9) == a); press_btn(HB_BTN_REC); assert(part_get(PART_LEAD, 9) == t);
      field_to(10, part_get(PART_LEAD, 10) ^ 2u); shifted(HB_BTN_REC); shifted(HB_BTN_REC); assert(part_get(PART_LEAD, 9) == a && page == PG_PATCH && !strcmp(say, "UNDONE")); }
    { panel_t was = now_p; shifted(HB_BTN_ARP); assert(!now_p.s[PART_LEAD].on && now_p.s[PART_SEQ].on && page == PG_PATCH); patch_heard(); shifted(HB_BTN_REC); assert(panel_same(&was, &now_p)); patch_heard(); }
    /* the lead's BRILL is one value, here and on PLAY */
    patch_open(PART_LEAD); field_to(F_BRILL, part_get(PART_LEAD, F_BRILL) ^ 1u); assert(kept.now.own & CS_BIT(MD_CS80_BRILLIANCE) && shown[MD_CS80_BRILLIANCE] == (int32_t)part_get(PART_LEAD, F_BRILL));

    /* SAVE, the power, SEL + SAVE */
    four = now_p; take_t t7 = kept.now;
    press_btn(HB_BTN_SAVE); assert(!unsaved()); uint32_t with = f_bank_n; f_rec_n = 0; restart(host);
    scene_load(7); patch_heard(); assert(panel_same(&now_p, &four) && same(&kept.now, &t7) && !unsaved());
    patch_open(PART_SEQ); field_to(F_LAYER + 1, 0); assert(unsaved()); back_to(); assert(panel_same(&now_p, &four) && !strcmp(say, "THE SAVED ONE")); patch_heard();
    back_to(); assert(!memcmp(&now_p, &(panel_t){0}, sizeof now_p) && !strcmp(say, "AS IT WAS MADE") && unsaved()); patch_heard(); back_to(); patch_heard();
    printf("patch: four edited sounds are %u bytes of the bank, %u\n", with - (unsigned)SCENES_END, with);
    /* the bank as a GLIMT before this one leaves it: the same without its end; and a damaged end takes nothing else with it */
    { static uint8_t keep[sizeof f_bank]; memcpy(keep, f_bank, with);
      f_bank_n = (uint32_t)SCENES_END; f_rec_n = 0; restart(host); scene_load(7); assert(same(&kept.now, &t7) && !now_p.s[0].on); patch_heard();
      for (uint32_t i = (uint32_t)SCENES_END; i < with; i++) { memcpy(f_bank, keep, with); f_bank[i] ^= 0x90; f_bank_n = with; f_rec_n = 0; restart(host); scene_load(7); assert(same(&kept.now, &t7)); patch_heard(); }
      memcpy(f_bank, keep, with); f_bank_n = with; f_rec_n = 0; restart(host); }

    /* a random hand: whatever it turns, the instruments follow, and what is kept comes back the same */
    uint32_t r = 5;
    for (uint32_t i = 0; i < 6000u; i++) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        uint32_t a = r >> 8 & 15u; int32_t n = (int32_t)(r >> 16 & 31u) - 15;
        if (page != PG_PATCH) patch_open(r >> 12 & 3u);
        if (a < 8u) ui(HB_EV_ENC | (HB_ENC_KNOB1 + (a & 3u)), n);
        else if (a < 10u) ui(HB_EV_ENC | HB_ENC_SELECT, n);
        else if (a == 10u) ui(HB_EV_ENC | HB_ENC_ALGORITHM, n);
        else if (a == 11u) ui(HB_EV_ENC | HB_ENC_PRESETS, n % 4);
        else if (a == 12u) press_btn(HB_BTN_REC);
        else if (a == 13u) shifted(HB_BTN_REC);
        else if (a == 14u && !(r >> 21 & 7u)) shifted(HB_BTN_ARP);
        else if (a == 15u && !(r >> 21 & 3u)) scene_load(r >> 24 & 7u);
        if (i % 97u == 0) press_btn(HB_BTN_PLAY);
        if (i % 3u == 0) draw(0);
        blocks((int)(i % 3u));
        if (i % 50u == 0) patch_heard();
        if (i % 500u == 0) { uint8_t b[4 + 2 * FIELDS]; panel_t q = {0};
            for (uint32_t p = 0; p < PARTS; p++) { uint32_t k = slot_put(b, sizeof b, p, &now_p); assert(k && slot_get(b, b + k, &q) == b + k && (k < 6u || !slot_get(b, b + k - 1, &(panel_t){0}))); }
            assert(panel_same(&q, &now_p)); }
    }
    assert(!lost); all_off(); blocks(20);

    /* the wave bass: past the last sound, at its own level, and gone at once when another is picked */
    bass_bank(host); scene_load(7); blocks(3); kept.now.v[K_LOW] = MD_CS80_SOUNDS - 1; page = PG_ROOM; patch_open(PART_SEQ); enc(HB_ENC_PRESETS, 1);
    assert(kept.now.v[K_LOW] == WAVE_BASS && patch_wave() && patch_rows() == 1u && !strcmp(low_name(kept.now.v[K_LOW]), "WAVE BASS")); enc(HB_ENC_PRESETS, 3); assert(kept.now.v[K_LOW] == WAVE_BASS); draw(1);
    patch_heard(); assert(part_sound(PART_HELD) < MD_CS80_SOUNDS);
    press_btn(HB_BTN_PLAY); blocks(4); press_btn(HB_BTN_SEQ); press_btn(HB_BTN_SEQ); assert(part_ask == FULL); blocks(4000); int64_t loud = line_power(1500), low; printf("wave bass: %lld, line gates %u, open %d, part %u, now %u\n", (long long)loud, gates(&line_state), (int)wave_open, (unsigned)part, (unsigned)wave_now); assert(loud > 0 && !gates(&line_state) && wave_open == 4096);
    level_to(&FADER[C_SEQ], 0); blocks(200); low = line_power(1500); assert(low * 1000 < loud);
    level_to(&FADER[C_SEQ], 100); patch_open(PART_SEQ); field_to(F_WAVE, 20); assert(wave_state.v[MD_WAVE_BRIGHT - 1] == 20 && now_p.s[PART_SEQ].base == WAVE_BASS);
    press_btn(HB_BTN_SAVE); f_rec_n = 0; restart(host); scene_load(7); patch_heard(); assert(wave_state.v[MD_WAVE_BRIGHT - 1] == 20 && !unsaved());
    press_btn(HB_BTN_PLAY); blocks(700); patch_open(PART_SEQ); enc(HB_ENC_PRESETS, -1); blocks(2); assert(!wave_now); for (uint32_t i = 0; i < MD_WAVE_VOICES; i++) assert(!wave_state.voice[i].on);
    all_off(); blocks(4); patch_heard();
}
static void patch_song_test(const hb_host_t *host, const char *dir)
{
    static uint8_t g[SONG_MAX + 8], f[SONG_MAX + 8]; char path[512]; uint32_t n, refused = 0, taken = 0;
    bass_bank(host);
    snprintf(path, sizeof path, "%s/patched.glimt", dir); n = song_read(path, f);
    assert(!send_piece(f, n, 200)); blocks(3); assert(kept.now.v[K_SCENE] == SONG && song->size == n); patch_heard();
    panel_t its = now_p; assert(its.s[0].on && its.s[1].on && its.s[1].base == WAVE_BASS && its.s[2].on && its.s[3].on && its.pick[3] == 1u + part_sound(PART_STR));
    assert(cs_state.patch.ch[0].feet == 3 && cs_state.patch.ch[1].wave == 1 && cs_state.patch.lfo_vco == 12 && cs_state.patch.detune == 70 && wave_state.v[MD_WAVE_BRIGHT - 1] == 74);
    song_part = 0; press_btn(HB_BTN_PLAY); blocks((int)blocks_of(100)); assert(song_on); all_off(); blocks(4);
    /* saved with the song, once: the bank has no second copy; one that the player turns further is there */
    press_btn(HB_BTN_SAVE); assert(!unsaved() && f_bank_n == SCENES_END + n);
    patch_open(PART_LEAD); field_to(20, part_get(PART_LEAD, 20) ^ 2u); assert(unsaved()); press_btn(HB_BTN_SAVE); assert(f_bank_n > SCENES_END + n);
    panel_t mine_now = now_p; f_rec_n = 0; restart(host); scene_load(SONG); assert(panel_same(&now_p, &mine_now) && song->size == n && !unsaved()); patch_heard();
    back_to(); assert(panel_same(&now_p, &its)); patch_heard();
    /* another song: none of the old one's sounds */
    song_file_n = song_read(getenv("GLIMT_SONG"), song_file); assert(!send_piece(song_file, song_file_n, 200)); blocks(3); assert(!memcmp(&now_p, &(panel_t){0}, sizeof now_p)); patch_heard(); assert(!send_piece(f, n, 200)); blocks(3);
    /* every byte of the sounds wrong in turn: refused, or a sound that can be played */
    for (uint32_t i = (uint32_t)(song->patch - song->f); i < n; i++) for (uint32_t k = 0; k < 4u; k++) {
        static const uint8_t X[4] = {1, 0x40, 0x80, 0xFF}; memcpy(g, f, n); g[i] ^= X[k]; song_sum_to(g, n);
        int bad = send_piece(g, n, 200); refused += bad == 2; taken += !bad; assert(bad == 2 || !bad); blocks(3); patch_heard(); }
    memcpy(g, f, n); g[8] = (uint8_t)(n - 1); g[9] = (uint8_t)((n - 1) >> 8); song_sum_to(g, n - 1); assert(send_piece(g, n - 1, 200) == 2);
    printf("a song's sounds: %u damaged ones refused, %u can be played\n", refused, taken); assert(refused > 50);
    /* a piece with sounds */
    snprintf(path, sizeof path, "%s/patched-piece.glimt", dir); n = song_read(path, f); assert(n > UP_SIZE);
    assert(!send_piece(f, n, 64)); blocks(3); assert(kept.now.v[K_SCENE] == UPLOAD && now_p.s[PART_SEQ].on && now_p.s[PART_STR].on); patch_heard(); its = now_p;
    back_to(); assert(panel_same(&now_p, &its)); press_btn(HB_BTN_SAVE); f_rec_n = 0; restart(host); scene_load(UPLOAD); assert(panel_same(&now_p, &its)); patch_heard();
    assert(send_piece(f, n - 1, 64) == 2);
    /* the longest song and every sound of the scenes turned: it does not fit, says so, and the bank stays as it was */
    snprintf(path, sizeof path, "%s/full.glimt", dir); n = song_read(path, g); assert(n > SONG_MAX - 12u); assert(!send_piece(g, n, 200)); blocks(3); press_btn(HB_BTN_SAVE); assert(!unsaved());
    static uint8_t keep[sizeof f_bank]; uint32_t kept_n = f_bank_n, writes = bank_writes; memcpy(keep, f_bank, kept_n);
    for (uint32_t s = 0; s < 4u; s++) { scene_load(s); for (uint32_t p = 0; p < PARTS; p++) { patch_open(p); for (uint32_t row_n = 0; row_n < 8u; row_n++, enc(HB_ENC_SELECT, 1)) for (uint32_t k = 0; k < 4u; k++) enc(HB_ENC_KNOB1 + k, patch_get(patch_knob(k)->id) ? -1 : 1); } }
    patch_heard(); panel_t p3 = now_p; press_btn(HB_BTN_SAVE); assert(!strcmp(say, "FULL: NOT SAVED") && unsaved() && bank_writes == writes && f_bank_n == kept_n && !memcmp(keep, f_bank, kept_n)); assert(panel_same(&p3, &now_p));
    bass_bank(host);
}
