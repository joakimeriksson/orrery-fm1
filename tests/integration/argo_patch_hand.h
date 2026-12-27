/* SPDX-License-Identifier: GPL-3.0-only */
/* PATCH under a player's hand: what is edited, compared and undone in an order nobody planned. After argo_patch.h. */
static void row_with(uint32_t id)                /* the page on the row that has the field */
{
    for (uint32_t r = 0; r < patch_rows(); r++, enc(HB_ENC_SELECT, 1)) for (uint32_t k = 0; k < 4u; k++) if (patch_knob(k)->kind == P_FIELD && patch_knob(k)->id == id) return;
    assert(!"no such field");
}
static uint32_t off_by(uint32_t part, uint32_t id, uint32_t by) { uint32_t v = part_get(part, id); return v < 60u ? v + by : v - by; }
/* HELD keeps its edits whatever SEQ does, also in a scene that gives both one sound */
static void hand_held(const hb_host_t *host)
{
    uint32_t follow = 0;
    for (uint32_t n = 0; n < SCENE_N; n++) {
        if (n == SONG || n == UPLOAD || n == NIGHT_FALL) continue;
        bass_bank(host); scene_load(n); blocks(3); patch_open(PART_HELD);
        uint32_t was = part_sound(PART_HELD), to = off_by(PART_HELD, 11, 20); follow += !SCENES[n].held;
        field_to(11, to); patch_open(PART_SEQ); enc(HB_ENC_PRESETS, 1); patch_heard();
        assert(part_slot(PART_HELD) && part_sound(PART_HELD) == was && drone_state.patch.ch[0].lp_cut == to);
        patch_open(PART_SEQ); enc(HB_ENC_PRESETS, 100); assert(patch_wave()); patch_heard(); assert(drone_state.patch.ch[0].lp_cut == to);
        press_btn(HB_BTN_SAVE); f_rec_n = 0; restart(host); scene_load(n); patch_heard(); assert(drone_state.patch.ch[0].lp_cut == to);
    }
    assert(follow > 1u);
    /* its last edit taken back, it is the scene's again: SEQ's */
    bass_bank(host); scene_load(0); blocks(3); assert(!SCENES[0].held); patch_open(PART_HELD); uint32_t v = part_get(PART_HELD, 11);
    field_to(11, off_by(PART_HELD, 11, 20)); patch_open(PART_HELD); field_to(11, v); assert(!now_p.s[PART_HELD].on && !now_p.pick[PART_HELD]);
    patch_open(PART_HELD); field_to(11, off_by(PART_HELD, 11, 20)); shifted(HB_BTN_ARP); assert(!now_p.pick[PART_HELD]); patch_heard();
}
/* REC only listens: the player's own is back whichever way it ends */
static void hand_compare(const hb_host_t *host)
{
    for (uint32_t way = 0; way < 8u; way++) {
        bass_bank(host); scene_load(7); blocks(3); patch_open(PART_LEAD);
        uint32_t a = part_get(PART_LEAD, 9), t = off_by(PART_LEAD, 9, 20), b = part_get(PART_LEAD, F_BRILL), u = off_by(PART_LEAD, F_BRILL, 7);
        field_to(9, t); patch_open(PART_LEAD); field_to(F_BRILL, u); page = PG_ROOM; draw(1); patch_open(PART_LEAD);
        field_to(10, off_by(PART_LEAD, 10, 20)); uint32_t r = part_get(PART_LEAD, 10); panel_t mine_now = now_p;
        press_btn(HB_BTN_REC); assert(part_get(PART_LEAD, 10) != r);
        if (way == 0) enc(HB_ENC_ALGORITHM, 1);
        if (way == 1) press_btn(HB_BTN_FX);
        if (way == 2) { press_btn(HB_BTN_FX); enc(HB_ENC_KNOB1, 1); }
        if (way == 3) { press_btn(HB_BTN_SAVE); assert(!unsaved()); f_rec_n = 0; restart(host); scene_load(7); }
        if (way == 4) { scene_load(1); scene_load(7); }
        if (way == 5) { field_to(9, off_by(PART_LEAD, 9, 6)); shifted(HB_BTN_REC); shifted(HB_BTN_REC); }
        if (way == 6) { enc(HB_ENC_PRESETS, 1); shifted(HB_BTN_REC); shifted(HB_BTN_REC); }
        if (way == 7) press_btn(HB_BTN_REC);
        draw(1); assert(panel_same(&now_p, &mine_now) && part_get(PART_LEAD, 10) == r && part_get(PART_LEAD, F_BRILL) == u); patch_heard(); (void)a; (void)b;
    }
    /* undo while it plays the first one: the last edit is undone, no other */
    bass_bank(host); scene_load(7); patch_open(PART_LEAD); uint32_t a = part_get(PART_LEAD, 9), r = part_get(PART_LEAD, 10); field_to(9, off_by(PART_LEAD, 9, 20)); uint32_t t = part_get(PART_LEAD, 9);
    field_to(10, off_by(PART_LEAD, 10, 20)); press_btn(HB_BTN_REC); shifted(HB_BTN_REC); assert(part_get(PART_LEAD, 9) == t && part_get(PART_LEAD, 10) == r);
    /* a song that comes in the middle is not touched by what was compared */
    press_btn(HB_BTN_REC); assert(part_get(PART_LEAD, 9) == a); assert(!send_piece(song_file, song_file_n, 200)); blocks(3); draw(1); assert(!now_p.s[PART_LEAD].on && kept.now.v[K_SCENE] == SONG); patch_heard();
}
/* each part has its own "as you found it", also when undo has gone back to that part */
static void hand_parts(const hb_host_t *host)
{
    bass_bank(host); scene_load(7); blocks(3); patch_open(PART_LEAD);
    uint32_t a = part_get(PART_LEAD, 9), t = off_by(PART_LEAD, 9, 20); field_to(9, t);
    enc(HB_ENC_ALGORITHM, 1); assert(patch_part == PART_SEQ); enc(HB_ENC_SELECT, -(int32_t)patch_row); field_to(9, off_by(PART_SEQ, 9, 20));
    shifted(HB_BTN_REC); assert(patch_part == PART_SEQ && !now_p.s[PART_SEQ].on); field_to(9, off_by(PART_SEQ, 9, 20)); enc(HB_ENC_ALGORITHM, -1); enc(HB_ENC_ALGORITHM, 1);
    shifted(HB_BTN_REC); enc(HB_ENC_SELECT, -(int32_t)patch_row); field_to(11, off_by(PART_SEQ, 11, 20)); enc(HB_ENC_ALGORITHM, -1); assert(patch_part == PART_LEAD);
    enc(HB_ENC_SELECT, -(int32_t)patch_row); field_to(10, off_by(PART_LEAD, 10, 20)); enc(HB_ENC_ALGORITHM, 1); shifted(HB_BTN_REC); assert(patch_part == PART_LEAD && part_get(PART_LEAD, 9) == t);
    press_btn(HB_BTN_REC); assert(!strcmp(say, "AS YOU FOUND IT") && part_get(PART_LEAD, 9) == a); patch_heard();
}
/* what the lead's undo and compare leave alone: the values of the other pages */
static void hand_level(const hb_host_t *host)
{
    bass_bank(host); scene_load(7); blocks(3); patch_open(PART_LEAD); field_to(9, off_by(PART_LEAD, 9, 20));
    cs_param(MD_CS80_LEVEL, 80); cs_param(MD_CS80_TOUCH_BRILL, 33); shifted(HB_BTN_REC);
    assert(!now_p.s[PART_LEAD].on && kept.now.cs[MD_CS80_LEVEL - 1] == 80 && kept.now.cs[MD_CS80_TOUCH_BRILL - 1] == 33); patch_heard(); assert(cs_state.touch_brill == 33);
    /* but another sound brings its own OPEN, and undo the one before */
    patch_open(PART_LEAD); uint32_t was = part_sound(PART_LEAD); enc(HB_ENC_PRESETS, 3); shifted(HB_BTN_REC);
    assert(part_sound(PART_LEAD) == was && kept.now.cs[MD_CS80_LEVEL - 1] == 80 && kept.now.cs[MD_CS80_TOUCH_BRILL - 1] == 33); patch_heard(); assert(cs_state.touch_brill == 33);
}
/* a click of a filter's knob on a held note is not heard as a step: no more in a block than BRILL's */
static void hand_steps(const hb_host_t *host)
{
    static const uint8_t ID[4] = {11, 9, F_BRILL, 11};
    for (uint32_t w = 0; w < 4u; w++) {
        bass_bank(host); scene_load(7); blocks(3); patch_open(PART_LEAD); row_with(ID[w]);
        uint32_t k = 0; while (patch_knob(k)->id != ID[w]) k++;
        enc(HB_ENC_KNOB1 + k, -20); if (w == 3u) enc(HB_ENC_KNOB1 + k, patch_get(ID[w]) ? 1 : 0);
        midi(0x90, 69, 100); press_all(127); blocks(700);
        md_cs80_voice_t *q = 0; for (uint32_t i = 0; i < MD_CS80_VOICES; i++) if (cs_state.voice[i].gate) q = &cs_state.voice[i];
        assert(q);
        md_cs80_filter_t *f = w == 1u ? &q->c[0].hp : &q->c[0].lp;
        int32_t from = f->key >> 14, at = from, most = 0, base = 0;
        if (w == 3u) { slot_t s = {.base = (uint8_t)part_sound(PART_LEAD)}; slot_base(s.base, s.v); base = s.v[11]; }   /* onto the value of the sound as made */
        ui(HB_EV_ENC | (HB_ENC_KNOB1 + k), w == 3u ? (base - patch_get(11)) / 2 : 1);
        for (uint32_t b = 0; b < 700u; b++) { int32_t o[512] = {0}; render(o, 32); samples += 32; int32_t n = f->key >> 14, d = n > at ? n - at : at - n; if (d > most) most = d; at = n; }
        printf("a click, field %u: %d/16 semitones in all, %d at once\n", (unsigned)ID[w], (int)(at - from), (int)most);
        assert(w == 3u || (at > from + 8 && most <= 4)); if (w < 2u) assert(at - from >= 28);
        if (w == 3u) assert(!now_p.s[PART_LEAD].on && 3 * most <= (at > from ? at - from : from - at) + 12);
        all_off(); blocks(20);
    }
}
static void patch_hand_test(const hb_host_t *host) { smk = 0; hand_held(host); hand_compare(host); hand_parts(host); hand_level(host); hand_steps(host); bass_bank(host); }
