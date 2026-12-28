/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define HB_DESC const hb_module_t hb_module
#include "glimt/glimt.c"
static uint32_t samples;
static uint32_t now_ms(void) { return samples * 10 / 441; }
/* a flash of one record and one bank, kept over a restart */
static uint8_t f_rec[240], f_bank[HB_BANK_MAX];
static uint32_t f_rec_n, f_bank_n, bank_writes, bank_broken;
static int f_load(void *p, uint32_t n) { if (n != f_rec_n) return 1; memcpy(p, f_rec, n); return 0; }
static void f_save(const void *p, uint32_t n) { assert(n <= 240); memcpy(f_rec, p, n); f_rec_n = n; }
static int f_bank_load(uint32_t i, void *p, uint32_t n) { assert(i == 1); if (!f_bank_n) return -1; memcpy(p, f_bank, n < f_bank_n ? n : f_bank_n); return (int)f_bank_n; }
static int f_bank_save(uint32_t i, const void *p, uint32_t n) { assert(i == 1); if (bank_broken) return -1; memcpy(f_bank, p, n); f_bank_n = n; bank_writes++; return 0; }
static uint32_t lamps, cv_w, cv_h, long_text;
static void f_led(uint32_t id, uint32_t on) { if (id >= 14 && id < 41) lamps = on ? lamps | 1u << (id - 14) : lamps & ~(1u << (id - 14)); }
static uint32_t f_sense(void) { return 0xFFFFFu; }
static void f_midi(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; }
static void f_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { (void)c; assert(x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= 240 && y + h <= 240); }
static void f_text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t mid) { (void)big; (void)fg; (void)mid; assert(x >= 0 && y >= 0 && x + w <= 240); if (w == 56 && strlen(s) > 7) long_text++; }
static void f_cv(int32_t w, int32_t h, uint16_t c) { (void)c; cv_w = (uint32_t)w; cv_h = (uint32_t)h; }
static void f_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { (void)c; assert(x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= (int32_t)cv_w && y + h <= (int32_t)cv_h); }
static void f_blit(int32_t x, int32_t y) { assert(x >= 0 && y + (int32_t)cv_h <= 240); }
static void log_line(const char *s) { (void)s; }
static void blocks(int n)
{
    while (n--) {
        int32_t buf[512] = {0};
        weather(now_ms());
        render(buf, 256);
        samples += 256;
    }
}
static void play_button(void)
{
    ui(HB_EV_BTN_DOWN | HB_BTN_PLAY, 0);
    ui(HB_EV_BTN_UP | HB_BTN_PLAY, 0);
}
static void rec(void)
{
    ui(HB_EV_BTN_DOWN | HB_BTN_REC, 0);
    ui(HB_EV_BTN_UP | HB_BTN_REC, 0);
}
static void press_btn(uint32_t b) { ui(HB_EV_BTN_DOWN | b, 0); ui(HB_EV_BTN_UP | b, 0); }
static void back_to(void)                        /* SEL held, SAVE */
{
    ui(HB_EV_BTN_DOWN | HB_BTN_SEL, 0);
    press_btn(HB_BTN_SAVE);
    ui(HB_EV_BTN_UP | HB_BTN_SEL, 0);
    blocks(2);
}
static void restart(const hb_host_t *host)             /* the RAM of the scenes gone, the flash as it is */
{
    release();
    blocks(2);
    memset(&kept, 0x55, sizeof kept); memset(mine, 0x55, sizeof mine); memset(&store, 0x55, sizeof store);
    save_failed = 0; ring_w = ring_r = 0;
    assert(!init(host));
    blocks(2);
}
static void turn(uint32_t button, uint32_t knob, int32_t clicks) { page = PG_ROOM; press_btn(button); ui(HB_EV_ENC | (HB_ENC_KNOB1 + knob), clicks); blocks(2); }
static void check_heard(uint32_t n, const take_t *t)   /* what plays is what the take says */
{
    assert(scene == n && kept.now.v[K_SCENE] == n && same(&kept.now, t));
    assert(kept_rain == t->v[K_RAIN] && hall_level == t->v[K_HALL] && echo_level == t->v[K_ECHO] && tempo == t->v[K_TEMPO]);
    assert(cs_state.sound == t->cs[0] && cs_state.level == t->cs[1]);
    for (uint32_t id = 1; id <= MD_CS80_SETTINGS_BYTES; id++) if (t->own & CS_BIT(id)) assert(shown[id] == t->cs[id - 1]);
}
static void memory_test(hb_host_t *host)
{
    take_t a, b, o;
    scene_load(0); blocks(3);
    o = original(0);
    check_heard(0, &o); assert(!unsaved());
    for (uint32_t n = 0; n < SCENE_N; n++) { take_t t = original(n); assert(take_ok(&t, n)); scene_load(n); blocks(3); check_heard(n, &t); }
    assert(!unsaved());                          /* looking through them changes nothing */
    scene_load(0); blocks(2);
    turn(HB_BTN_GLO, 1, 5);                      /* rain */
    turn(HB_BTN_EDIT, 0, 7);                     /* the lead's brilliance, which its sound sets */
    turn(HB_BTN_EDIT, 3, -4);                    /* and level, which no sound sets */
    a = kept.now;
    assert(a.v[K_RAIN] == 50 && a.cs[MD_CS80_LEVEL - 1] == 84 && a.own & CS_BIT(MD_CS80_BRILLIANCE) && unsaved());
    /* two scenes on without a block between: nothing of the one leaks into the other */
    scene_load(1); scene_load(2); blocks(3);
    o = original(2); check_heard(2, &o);
    ui(HB_EV_ENC | HB_ENC_PRESETS, 3); blocks(2);
    b = kept.now;
    assert(b.own == CS_ALWAYS);                  /* a new sound: its own brilliance and so on */
    turn(HB_BTN_LFO, 0, -4);                     /* TOUCH: the player's, in every scene */
    assert(same(&b, &kept.now) && kept.touch == 80);
    scene_load(0); blocks(3); check_heard(0, &a); assert(cs_state.touch == 80);
    scene_load(2); blocks(3); check_heard(2, &b);
    /* not saved: the one that plays is in the record, the others are gone */
    samples += 44100 * 3; if (dirty && now_ms() - t_save > 2000u) save(); restart(host);
    check_heard(2, &b); assert(cs_state.touch == 80 && unsaved());
    scene_load(0); blocks(3); o = original(0); check_heard(0, &o);
    /* saved: all of them stay */
    turn(HB_BTN_GLO, 1, 5); a = kept.now;
    assert(!bank_writes); press_btn(HB_BTN_SAVE);
    uint32_t f_bank_was = f_bank_n;
    assert(bank_writes == 1 && !unsaved() && !strcmp(say, "ALL SCENES SAVED"));
    restart(host); check_heard(0, &a); assert(!unsaved());
    scene_load(2); blocks(3); check_heard(2, &b);
    /* back: to the saved one, then to the one that was made, then the saved one again; the page stays */
    turn(HB_BTN_FX, 2, -5); assert(!same(&b, &kept.now));
    back_to(); check_heard(2, &b); assert(page == PG_ROOM && !strcmp(say, "THE SAVED ONE"));
    back_to(); o = original(2); check_heard(2, &o); assert(!strcmp(say, "AS IT WAS MADE") && unsaved());
    back_to(); check_heard(2, &b);
    assert(bank_writes == 1);
    /* a save that fails says so, and what is in hand stays */
    turn(HB_BTN_FX, 2, -5); o = kept.now; bank_broken = 1;
    press_btn(HB_BTN_SAVE); assert(unsaved() && !strcmp(say, "NOT SAVED")); check_heard(2, &o);
    bank_broken = 0; press_btn(HB_BTN_SAVE); assert(!unsaved());
    /* a bank of fewer scenes with fewer values, one scene of it out of range, then no bank of ours at all */
    {
        enum { LESS = sizeof(take_t) - 2 };
        store_t w = {.magic = STORE_MAGIC, .count = 3, .size = LESS};
        take_t bad = original(1);
        bad.v[K_TEMPO] = 200;
        memcpy(f_bank, &w, 8); memcpy(f_bank + 8, &a, LESS); memcpy(f_bank + 8 + LESS, &bad, LESS); memcpy(f_bank + 8 + 2 * LESS, &b, LESS);
        f_bank_n = 8 + 3 * LESS; f_rec_n = 0;
        restart(host); check_heard(0, &a);
        scene_load(1); blocks(3); o = original(1); check_heard(1, &o);
        scene_load(2); blocks(3); check_heard(2, &b);
        scene_load(9); blocks(3); o = original(9); check_heard(9, &o);
        enum { OLD = offsetof(take_t, p) };      /* the banks of before STEPS and CHORDS: their knobs, the made notes */
        w.count = 11; w.size = OLD; memcpy(f_bank, &w, 8);
        for (uint32_t i = 0; i < 11; i++) { take_t t = i ? original(i) : a; memcpy(f_bank + 8 + i * OLD, &t, OLD); }
        f_bank_n = 8 + 11 * OLD; f_rec_n = 0; restart(host); check_heard(0, &a);
        f_bank[0] ^= 1; f_rec_n = 0; restart(host); o = original(0); check_heard(0, &o); assert(!unsaved());
        f_bank_n = 0; restart(host); check_heard(0, &o);
    }
    printf("scene memory: a take %u bytes, the bank %u, the record %u\n", (unsigned)sizeof(take_t), (unsigned)f_bank_was, (unsigned)sizeof kept);
}
static void shifted(uint32_t b) { ui(HB_EV_BTN_DOWN | HB_BTN_SEL, 0); press_btn(b); ui(HB_EV_BTN_UP | HB_BTN_SEL, 0); }
static void enc(uint32_t e, int32_t n) { ui(HB_EV_ENC | e, n); blocks(2); }
static uint32_t gates(const md_cs80_state_t *s) { uint32_t n = 0; for (int i = 0; i < MD_CS80_VOICES; i++) n += s->voice[i].gate; return n; }
static void edit_test(hb_host_t *host)
{
    take_t o;
    /* every scene but EMPTY, NIGHT FALL and UPLOAD goes round its chords by itself, and stops */
    for (uint32_t n = 0; n < SCENE_N; n++) {
        if (n == 9 || n == NIGHT_FALL || n >= UPLOAD) continue;
        scene_load(n); blocks(3);
        press_btn(HB_BTN_PLAY); blocks(4);
        assert(loop_at == 1 && root >= 28 && root < 40 && tone_n >= 3);
        midi(0x90, 50, 90); blocks(1); assert(down[AT_MIDI + 50] == 1); midi(0x80, 50, 0);   /* the lead's, the whole keyboard */
        uint32_t beats_n = 0, seen_n = 0, was = 1;
        for (uint32_t i = 0; i < CHORDS; i++) { beats_n += SCENES[n].ch[i].beats; seen_n |= 1u << i; if (!SCENES[n].ch[i].beats) { seen_n ^= 1u << i; break; } }
        uint32_t left = beats_n * 60u * 44100u / 256u / SCENES[n].v[K_TEMPO], got = 1;
        for (uint32_t i = 0; i < left + 2u; i++) { blocks(1); got |= 1u << (loop_at - 1u); was = loop_at; }
        assert(got == seen_n && was == 1 && !lost);
        if (SCENES[n].start) assert(part_ask == BUILD); else assert(part_ask == FULL);
        press_btn(HB_BTN_PLAY); blocks(4);
        assert(!loop_at && root < 0 && !gates(&back_state) && !gates(&drone_state));
    }
    scene_load(7); blocks(3); press_btn(HB_BTN_PLAY); press_btn(HB_BTN_SEQ);   /* a part by hand: they stop going by themselves */
    blocks(6000); assert(part_ask == BUILD && loop_at);
    all_off(); blocks(4); assert(!loop_at && !accompany && root < 0);
    /* EMPTY: a line and chords from nothing */
    scene_load(9); blocks(3);
    page = PG_PLAY; press_btn(HB_BTN_PLAY); assert(!accompany && !strcmp(say, "NO CHORDS YET"));
    press_btn(HB_BTN_ARP); assert(page == PG_BEAT); press_btn(HB_BTN_ARP); assert(page == PG_STEPS);
    uint32_t booms_was = ask_boom; press_btn(HB_BTN_REC); assert(by_key && ask_boom == booms_was);
    uint32_t lead = ring_w;
    ui(HB_EV_KEY_DOWN | 0, 90); ui(HB_EV_KEY_UP | 0, 0); ui(HB_EV_KEY_DOWN | 4, 90); ui(HB_EV_KEY_UP | 4, 0);
    ui(HB_EV_KEY_DOWN | 20, 90); ui(HB_EV_KEY_UP | 20, 0);
    press_btn(HB_BTN_OCT_UP); ui(HB_EV_KEY_DOWN | 2, 90); ui(HB_EV_KEY_UP | 2, 0);
    assert(kept.octave == 2 && !memcmp(kept.now.p.line[LOW], "0...0.............0.............", 32) && ring_w - lead == 1u && kept.now.mix[MIX_SEQ] == 110);   /* (the bass's level) */
    ui(HB_EV_KEY_DOWN | 2, 90); assert(kept.now.p.line[LOW][18] == '.');
    shifted(HB_BTN_REC); assert(kept.now.p.line[LOW][18] == '0' && page == PG_STEPS && !strcmp(say, "UNDONE"));
    draw(0); assert(lamps == 1u << 2);
    press_btn(HB_BTN_REC); assert(!by_key && !lamps);
    enc(HB_ENC_KNOB1, 1); enc(HB_ENC_SELECT, -18); assert(line_at == DRUM && cursor == 0);
    enc(HB_ENC_KNOB2, 3); enc(HB_ENC_KNOB2, 3); assert(kept.now.p.line[DRUM][0] == 'K' && big_beat && boom_level == 70);
    shifted(HB_BTN_REC); assert(kept.now.p.line[DRUM][0] == '.' && !big_beat);      /* the whole turn is one edit */
    enc(HB_ENC_KNOB2, 1); enc(HB_ENC_KNOB3, 1); assert(line_state.sound == 72);
    press_btn(HB_BTN_ARP); assert(page == PG_CHORDS);
    press_btn(HB_BTN_REC); assert(chording);
    midi(0x90, 72, 90); midi(0x90, 45, 90); midi(0x90, 60, 90); midi(0x90, 64, 90); midi(0x90, 48, 90); blocks(2);
    midi(0x80, 45, 0); midi(0x80, 72, 0); midi(0x80, 60, 0); midi(0x80, 64, 0); assert(!kept.now.p.ch[0].beats); midi(0x80, 48, 0);
    assert(kept.now.p.ch[0].beats == 8 && !memcmp(kept.now.p.ch[0].key, (uint8_t[]){45, 48, 60, 64}, 4) && chord_at == 1);
    midi(0x90, 41, 90); midi(0x90, 57, 90); midi(0x80, 41, 0); midi(0x80, 57, 0); blocks(2);
    assert(chord_at == 2 && chords() == 2);
    press_btn(HB_BTN_REC); blocks(20); assert(!chording && !gates(&back_state) && root < 0);
    enc(HB_ENC_SELECT, -1); enc(HB_ENC_KNOB1, -4); assert(kept.now.p.ch[1].beats == 4);
    enc(HB_ENC_KNOB3, 1); assert(kept.now.p.ch[1].key[0] == 53 && kept.now.p.ch[1].key[1] == 57);
    enc(HB_ENC_KNOB4, 2); assert(kept.now.p.ch[0].key[0] == 47 && kept.now.p.ch[1].key[1] == 59);
    enc(HB_ENC_KNOB2, 2); assert(chords() == 4 && kept.now.p.ch[3].beats == 4);
    enc(HB_ENC_KNOB2, -9); assert(chords() == 1); shifted(HB_BTN_REC); assert(chords() == 2);
    press_btn(HB_BTN_PLAY); blocks(4); assert(loop_at == 1 && root == 35 && has[LOW] && !gates(&drone_state) && line_on);
    press_btn(HB_BTN_ARP); press_btn(HB_BTN_ARP); assert(page == PG_STEPS); enc(HB_ENC_KNOB1, -1);
    shifted(HB_BTN_ARP); blocks(60); assert(!has[LOW] && gates(&drone_state) == 1 && !line_on);   /* no line: the drone is the bass */
    shifted(HB_BTN_REC); blocks(60); assert(has[LOW] && !gates(&drone_state));
    for (int i = 0; i < 20; i++) shifted(HB_BTN_REC);
    assert(!strcmp(say, "NOTHING TO UNDO"));
    shifted(HB_BTN_PLAY); assert(latch && accompany); shifted(HB_BTN_PLAY); assert(!latch);
    /* kept by the scene, by SAVE and over a restart; SEL + SAVE brings the made one */
    o = kept.now; scene_load(3); blocks(3); scene_load(9); blocks(3); assert(same(&o, &kept.now) && !undo_n);
    press_btn(HB_BTN_SAVE); restart(host); check_heard(9, &o); assert(!memcmp(&live, &o.p, sizeof live));
    back_to(); o = original(9); check_heard(9, &o); assert(!has[DRUM] && !live.ch[0].beats);
    /* chords from the hand still work with a line written into the scene */
    scene_load(NIGHT_FALL); press_btn(HB_BTN_ARP); press_btn(HB_BTN_ARP); press_btn(HB_BTN_ARP); assert(page < PG_STEPS);
    take_t bad = original(1); bad.p.line[1][3] = 'q'; assert(!take_ok(&bad, 1));
    bad = original(1); bad.p.ch[2].beats = 17; assert(!take_ok(&bad, 1));
    /* turned as wildly as a hand can, while it plays: always a take that is good */
    uint32_t r = 7;
    for (int i = 0; i < 6000; i++) {
        r = r * 1664525u + 1013904223u;
        uint32_t a = r >> 28, b = r >> 20 & 15u;
        if (a < 6) ui(HB_EV_ENC | (HB_ENC_KNOB1 + b % 4u), (int32_t)(r >> 12 & 7u) - 3);
        else if (a < 8) ui(HB_EV_ENC | HB_ENC_SELECT, (int32_t)(b % 5u) - 2);
        else if (a < 11) { ui(HB_EV_KEY_DOWN | b, 90); if (r & 256u) blocks(1); ui(HB_EV_KEY_UP | b, 0); }
        else if (a == 11) press_btn(HB_BTN_REC);
        else if (a == 12) press_btn(b == 3 ? HB_BTN_EDIT : HB_BTN_ARP);
        else if (a == 13) press_btn(HB_BTN_PLAY);
        else if (a == 14) shifted(b & 1u ? HB_BTN_REC : HB_BTN_ARP);
        else if (b < 3) ui(HB_EV_ENC | HB_ENC_ALGORITHM, 1);
        blocks(1);
        if (i % 5 == 0) draw(0);
        assert(take_ok(&kept.now, kept.now.v[K_SCENE]));
    }
    assert(!long_text);
    all_off(); blocks(30); assert(root < 0 && !gates(&back_state) && !gates(&drone_state) && !gates(&cs_state));
}
/* a keyboard that senses opens its notes by the hand alone, from its first pressure on; one that does not, by the curve */
static int32_t opened(void) { int32_t m = 0; for (int i = 0; i < MD_CS80_VOICES; i++) if (cs_state.voice[i].gate && cs_state.voice[i].at_eff > m) m = cs_state.voice[i].at_eff; return m; }
/* night.h: nothing with the knobs at 0; each part sounds, within bounds, in any spans; and dies away again */
static void night_test(void)
{
    static const uint8_t KEYS[4] = {45, 52, 57, 60};
    for (uint32_t part = 0; part < 4u; part++) {
        night_t s, twin;
        int64_t sum = 0, end = 0;
        int32_t most = 0;
        night_init(&s);
        for (uint32_t b = 0; b < 12000u; b++) {
            int32_t x[512] = {0}, y[512] = {0};
            uint32_t on = b < 10000u;
            s.rain = on && part == 1u ? 100 : 0; s.thunder = on && part == 2u ? 100 : 0; s.glass = s.moves = on && part == 3u ? 100 : 0;
            night_tick(&s, 256, KEYS, 4, bell_inc);
            twin = s;
            night_render_add(&s, x, 256);
            night_render_add(&twin, y, 100); night_render_add(&twin, y + 200, 156);
            assert(!memcmp(x, y, sizeof x));
            for (uint32_t i = 0; i < 512u; i++) {
                int32_t a = x[i] < 0 ? -x[i] : x[i];
                if (a > most) most = a;
                if (b < 10000u) sum += a; else if (b >= 11900u) end += a;
            }
        }
        printf("night %u: largest %d\n", part, most);
        assert(part ? sum > 100000 && most > 200 && most < 32768 : !sum && !most);
        assert(end < 512 * 100 * 8);
    }
}
/* LAST FLIGHT by itself: FULL's line is the bass, held back in BUILD; one roll and one cymbal a round, not more */
static void drive_test(void)
{
    all_off(); scene_load(7); blocks(3); press_btn(HB_BTN_PLAY);
    uint32_t b = 0, rolls = 0, was = 0;
    for (; b < 172u * 60u && part != FULL; b++) { blocks(1); if (part == BUILD && part_age) assert(line_open < 1000 && line_gain <= 6000); }
    assert(part == FULL);
    for (b = 0; b < 172u * 34u; b++) { blocks(1); if (turned && !was) rolls++; was = turned; }
    assert(rolls == 4u && line_open == 1300 && line_gain == 10500 && bass_gain == 1400);   /* a roll each fourth bar, 8.5 seconds */
    press_btn(HB_BTN_PLAY); blocks(20); assert(!turned || root >= 0);
    all_off(); blocks(20);
}
/* CHARIOTS: its pulse is there from the first bar, muted, and its lead is the piano */
static void pulse_test(void)
{
    uint32_t b, heard = 0;
    all_off(); scene_load(1); blocks(3); press_btn(HB_BTN_PLAY);
    for (b = 0; b < 172u * 8u; b++) { blocks(1); assert(part == QUIET); heard += line_on != 0; }
    assert(heard > 172u && line_open <= 280 && shown[MD_CS80_SOUND] == 74);
    press_btn(HB_BTN_PLAY); all_off(); blocks(20);
}
/* the great drum: the same in any spans, rounded within bounds however thickly it is struck, and silent again */
static void vast_test(void)
{
    static city_t s, twin;
    int32_t most = 0;
    city_init(&s);
    for (uint32_t b = 0; b < 1400u; b++) {
        int32_t x[512] = {0}, y[512] = {0};
        if (b < 300u && b % 20u == 0) city_drum(&s, b % 40u ? 110u * 256u : 82u * 256u, 25400);
        twin = s;
        city_render_add(&s, x, 256);
        city_render_add(&twin, y, 77); city_render_add(&twin, y + 154, 179);
        assert(!memcmp(x, y, sizeof x));
        for (uint32_t i = 0; i < 512u; i++) { int32_t v = x[i] < 0 ? -x[i] : x[i]; if (v > most) most = v; if (b >= 1390u) assert(v < 8); }
    }
    printf("great drum: largest %d\n", (int)most);
    assert(most > 13000 && most < 32000);
}
/* the deep tones: in any spans, within bounds, silent again; and an opening scene goes from them to the big hit by itself */
static void opening_test(void)
{
    night_breath_t s, twin;
    int32_t most = 0;
    night_breath_init(&s);
    for (uint32_t b = 0; b < 4000u; b++) {
        int32_t x[512] = {0}, y[512] = {0};
        uint32_t inc = b < 3000u ? bell_inc(b < 1500u ? 38 : 43) >> 1 : 0;
        twin = s;
        night_breath_add(&s, x, 256, inc, 8000);
        night_breath_add(&twin, y, 77, inc, 8000); night_breath_add(&twin, y + 154, 179, inc, 8000);
        assert(!memcmp(x, y, sizeof x));
        for (uint32_t i = 0; i < 512u; i++) { int32_t v = x[i] < 0 ? -x[i] : x[i]; if (v > most) most = v; if (b >= 3990u) assert(!v); }
    }
    assert(most > 4000 && most < 20000);
    all_off(); scene_load(12); blocks(3); press_btn(HB_BTN_PLAY);
    uint32_t hits = 0, surged = 0, b = 0;
    int32_t was = 0;
    assert(part_ask == QUIET);
    for (; b < 172u * 60u && !hits; b++) {
        blocks(1);
        if (surge > 2000) surged = 1;
        if (part != FULL) assert(!night.glass || part == BUILD || filling);
        if (city.second && !was) hits++;
        was = (int32_t)city.second;
    }
    assert(hits == 1u && surged && b > 172u * 40u && b < 172u * 52u);
    blocks(200); assert(part == FULL);
    press_btn(HB_BTN_PLAY); all_off(); blocks(20);
}
static void feel_test(void)
{
    all_off(); scene_load(9); blocks(200); feels = 0;
    assert(!kept.automatic);                                                           /* nobody asked: only a hand opens */
    midi(0x93, 76, 90); blocks(900); assert(opened() < 400);
    midi(0xB3, 1, 127); blocks(60); assert(opened() > 30000); midi(0xB3, 1, 0); midi(0x83, 76, 0); blocks(300);
    page = PG_TOUCH; press_btn(HB_BTN_LFO); assert(kept.automatic == 1); blocks(3);
    midi(0x93, 76, 90); blocks(700); assert(opened() > 8000);                          /* no pressure: the curve */
    midi(0xD3, 0, 0); blocks(1200); assert(opened() < 400);                             /* the held note is the hand's now */
    midi(0xD3, 127, 0); blocks(60); assert(opened() > 30000); midi(0xD3, 0, 0); midi(0x83, 76, 0); blocks(300);
    midi(0x93, 76, 90); blocks(700); assert(opened() < 400); midi(0x83, 76, 0); blocks(300);
    midi(0x92, 76, 90); blocks(700); assert(opened() > 8000); midi(0x82, 76, 0); blocks(300);   /* another keyboard: still the curve */
    midi(0xA2, 60, 5); midi(0x92, 76, 90); blocks(700); assert(opened() < 400);
    midi(0xA2, 76, 127); blocks(60); assert(opened() > 30000); all_off(); blocks(300);
    page = PG_TOUCH; press_btn(HB_BTN_LFO); assert(!kept.automatic); blocks(3);
}
static void channel_test(hb_host_t *host)
{
    scene_load(0); blocks(3); page = PG_TOUCH; heard = 0;
    press_btn(HB_BTN_EDIT); assert(page == PG_PLAY); press_btn(HB_BTN_EDIT); assert(page == PG_PATCH); press_btn(HB_BTN_EDIT); assert(page == PG_SETUP && !strcmp(setup_hint(), "PLAY A MIDI KEY"));
    midi(0x91, 50, 90); assert(down[AT_MIDI + 50] == 2 && !strcmp(setup_hint(), "LAST KEY: CH 2"));   /* OFF: by the split */
    enc(HB_ENC_KNOB1, 2); blocks(20);            /* turned while a key is down: it does not hang */
    assert(kept.lead_ch == 2 && !fingers && !down[AT_MIDI + 50]); midi(0x81, 50, 0);
    enc(HB_ENC_KNOB2, 3); draw(0); all_off(); blocks(100);
    /* the same note on both: a chord's and the lead's, each with its own end and pressure */
    midi(0x90, 45, 80); midi(0x90, 52, 80); midi(0x91, 45, 90); midi(0x91, 72, 90); blocks(30);
    assert(down[AT_MIDI + 45] == 2 && down[AT_LEAD + 45] == 1 && fingers == 2 && root == 33 && gates(&cs_state) == 2);
    midi(0xA1, 45, 100); midi(0xA0, 45, 30); blocks(2); assert(pressure[AT_LEAD + 45] == 100 && pressure[AT_MIDI + 45] == 0);
    midi(0xD0, 90, 0); blocks(2); assert(!cs_state.channel_pressure);
    midi(0xD1, 90, 0); blocks(2); assert(cs_state.channel_pressure == 90); midi(0xD1, 0, 0);
    midi(0x81, 45, 0); blocks(2); assert(fingers == 2 && gates(&cs_state) == 1);
    midi(0x80, 45, 0); midi(0x80, 52, 0); blocks(2); assert(!fingers && gates(&back_state) >= 2);   /* the chord stays */
    ui(HB_EV_KEY_DOWN | 0, 90); assert(down[AT_KEYS] == 2); ui(HB_EV_KEY_UP | 0, 0);              /* the unit's own keys: by the split */
    midi(0xB1, 64, 127); midi(0x91, 72, 0); assert(waiting[AT_LEAD + 72]);
    enc(HB_ENC_KNOB1, 1); blocks(4); assert(kept.lead_ch == 3 && !gates(&cs_state)); midi(0xB1, 64, 0);
    kept.automatic = 1; save(); restart(host); assert(kept.lead_ch == 3 && kept.automatic == 1);      /* the player's: it stays */
    kept.chosen = 0; save(); restart(host); assert(kept.lead_ch == 3 && !kept.automatic && kept.chosen);   /* an older record's: off, once */
    page = PG_SETUP; smk = 1; enc(HB_ENC_KNOB1, -2); assert(!kept.lead_ch); enc(HB_ENC_KNOB1, 1); assert(kept.lead_ch == 2);
    enc(HB_ENC_KNOB1, -1); assert(!kept.lead_ch); smk = 0; enc(HB_ENC_KNOB1, 1); assert(kept.lead_ch == 1); enc(HB_ENC_KNOB1, 40); assert(kept.lead_ch == 16);
    enc(HB_ENC_KNOB1, -40); assert(!kept.lead_ch); all_off(); blocks(4);
}
/* a piece sent as dock.py sends it: refused when damaged, played when whole, kept by SAVE, and older banks still good */
static int send_piece(const uint8_t *f, uint32_t n, uint32_t chunk)
{
    uint8_t b[HB_DATA_MAX] = {HB_FILE_BEGIN, (uint8_t)n, (uint8_t)(n >> 8)};
    int bad = hb_module.data(b, 9);
    for (uint32_t at = 0; !bad && at < n; at += chunk) {
        uint32_t m = n - at < chunk ? n - at : chunk;
        b[0] = HB_FILE_DATA; b[1] = (uint8_t)at; b[2] = (uint8_t)(at >> 8); b[3] = b[4] = 0; memcpy(b + 5, f + at, m);
        bad = hb_module.data(b, 5 + m); if (!bad) assert(!hb_module.data(b, 5 + m));
    }
    b[0] = HB_FILE_END;
    return bad ? bad : hb_module.data(b, 1);
}
static void sum_piece(uint8_t *f) { uint32_t s = 2166136261u; for (uint32_t i = 8; i < UP_SIZE; i++) s = (s ^ f[i]) * 16777619u; for (int i = 0; i < 4; i++) f[4 + i] = (uint8_t)(s >> 8 * i); }
static void upload_test(const hb_host_t *host, const char *path)
{
    uint8_t f[UP_SIZE + 1], g[UP_SIZE];
    FILE *in = fopen(path, "rb"); assert(in && fread(f, 1, sizeof f, in) == UP_SIZE); fclose(in);
    take_t flight = original(7), was = kept.now;
    memcpy(g, f, UP_SIZE); g[60] ^= 1; assert(send_piece(g, UP_SIZE, 64) == 2);
    memcpy(g, f, UP_SIZE); g[UP_V + K_TEMPO] = 250; sum_piece(g); assert(send_piece(g, UP_SIZE, 64) == 2);
    memcpy(g, f, UP_SIZE); g[UP_LINE] = '!'; sum_piece(g); assert(send_piece(g, UP_SIZE, 64) == 2);
    memcpy(g, f, UP_SIZE); g[20] = MD_CS80_SOUNDS; sum_piece(g); assert(send_piece(g, UP_SIZE, 64) == 2);
    assert(send_piece(f, UP_SIZE - 1, 64) == 2 && send_piece(f, 40, 64) == 1 && same(&kept.now, &was) && !up_name[0]);
    uint8_t e = HB_FILE_END; assert(hb_module.data(&e, 1) == 1);
    assert(!send_piece(f, UP_SIZE, 64)); blocks(3);
    assert(kept.now.v[K_SCENE] == UPLOAD && !strcmp(scene_name(UPLOAD), "SILVER SKY") && unsaved());
    take_t t = kept.now; check_heard(UPLOAD, &t);
    assert(!hb_module.data(&e, 1));              /* the end asked again */
    press_btn(HB_BTN_PLAY); blocks(700); assert(root >= 0); press_btn(HB_BTN_PLAY); blocks(3);
    scene_load(7); blocks(3); check_heard(7, &flight); scene_load(UPLOAD); blocks(3); check_heard(UPLOAD, &t);
    assert(!send_piece(f, UP_SIZE, 200)); check_heard(UPLOAD, &t);   /* once more over itself */
    press_btn(HB_BTN_SAVE); assert(!unsaved()); f_rec_n = 0; restart(host);
    assert(!strcmp(scene_name(UPLOAD), "SILVER SKY") && !unsaved()); scene_load(UPLOAD); blocks(3); check_heard(UPLOAD, &t);
    /* the bank of thirteen scenes from before this one */
    uint16_t c = UPLOAD; memcpy(f_bank + 4, &c, 2); f_bank_n = 8 + UPLOAD * sizeof(take_t); f_rec_n = 0; restart(host);
    assert(!strcmp(scene_name(UPLOAD), "UPLOAD")); take_t o = original(UPLOAD); scene_load(UPLOAD); blocks(3); check_heard(UPLOAD, &o);
}
#include "glimt_mix.h"
static void upload_again(const char *path);
#include "glimt_song.h"
#include "glimt_patch.h"
#include "glimt_patch_hand.h"
static void upload_again(const char *path) { uint8_t f[UP_SIZE]; FILE *in = fopen(path, "rb"); assert(in && fread(f, 1, sizeof f, in) == UP_SIZE); fclose(in); assert(!send_piece(f, UP_SIZE, 64)); blocks(2); }
int main(void)
{
    hb_host_t host = {.ms=now_ms,.load=f_load,.save=f_save,.bank_load_n=f_bank_load,.bank_save_n=f_bank_save,.log=log_line,.led=f_led,.sense_keys=f_sense,.midi_send=f_midi,.fill=f_fill,.text=f_text,.cv_begin=f_cv,.cv_rect=f_rect,.cv_blit=f_blit,.size=offsetof(hb_host_t, bank_save_n) + sizeof(void *)};
    assert(!init(&host));
    smk = 1;
    blocks(4);
    assert(!strcmp(SCENES[9].name, "EMPTY"));
    ui(HB_EV_ENC | HB_ENC_ALGORITHM, -5);
    blocks(4);
    assert(scene == NIGHT_FALL && cs_state.sound == 69 && cs_state.level == 98);
    assert(!kept_rain && !slide_level && !boom_level && !kept.now.v[K_THUNDER]);
    /* Start from silence. No finger has established a left-hand root. */
    play_button();
    blocks(550);
    assert(nf_active && root < 0);
    assert(str_gain > 0 && bass_gain > 0);
    play_button();
    blocks(100);
    assert(!nf_active && !str_gain);
    midi(0x90, 40, 80);
    rec();
    assert(!falling && !ask_boom);
    midi(0x90, 76, 80);
    blocks(30);
    rec();
    blocks(172);
    assert(cs_state.ribbon256 < -740 && cs_state.ribbon256 > -760);
    midi(0x90, 47, 80);
    blocks(600);
    assert(cs_state.ribbon256 == -11*256 && !back_state.ribbon256 && !drone_state.ribbon256);
    assert(!ask_boom && !ask_slide);
    rec();
    blocks(40);
    assert(!cs_state.ribbon256);
    rec();
    blocks(10);
    midi(0x90, 72, 90);
    blocks(30);
    assert(!falling && !cs_state.ribbon256);
    rec();
    blocks(20);
    ui(HB_EV_BTN_DOWN | HB_BTN_KNOB_BANK, 0);
    ui(HB_EV_BTN_UP | HB_BTN_KNOB_BANK, 0);
    assert(!drum_bank);
    midi(0x99,36,100);
    blocks(20);
    assert(!falling && !scene && kept_rain == 35 && !cs_state.ribbon256);
    rec();
    assert(ask_boom == 1);
    all_off();
    blocks(4);
    scene_load(NIGHT_FALL);
    play_button();
    blocks(20);
    assert(nf_active && !latch && nf_tick == 0 && !strcmp(nf_hint(), "READY  4"));
    assert(hall_level == 78 && echo_level == 40 && hall_state.size == 98 && echo_state.feedback == 58);
    midi(0x90, 59, 90);
    assert(down[AT_MIDI+59] == 1 && !fingers);
    midi(0x80, 59, 0);
    for (unsigned i=1; i<=NF_LENGTH; ++i) {
        blocks(86);
        assert(nf_tick == i % NF_LENGTH);
        if (i == 92) assert(!strcmp(nf_hint(), "REC  FALL"));
        if (i == 16) assert(nf_index == 1);
    }
    assert(nf_index == 0 && nf_active && !lost);
    play_button();
    blocks(3);
    assert(!nf_active && !accompany && !nf_tick);
    for (int i=0; i<MD_CS80_VOICES; i++)
        assert(!drone_state.voice[i].gate && !back_state.voice[i].gate);
    play_button();
    blocks(2);
    scene_load(0);
    blocks(4);
    assert(!nf_active && !accompany && hall_state.size == 85 && echo_state.feedback == 45);
    scene_load(NIGHT_FALL);
    play_button();
    blocks(5);
    assert(drum_bank && nf_active);
    midi(0x90, 69, 92);
    midi(0x99, 50, 90);
    for (unsigned i=0; i<8; ++i) {
        uint32_t before = ring_w;
        midi(0x99, 36+i, 110);
        midi(0x89, 36+i, 0);
        midi(0x99, 36+i, 0);
        assert(ring_w == before + 1);
        blocks(1);
        assert(nf_active && scene == NIGHT_FALL && strip_target == 7*256);
        assert(down[AT_MIDI+69] == 1 && !fingers && !lost);
        if (i<3) assert(city.boom_end == (i==0 ? 21096u : i==1 ? 31608u : 42192u)*380u);
        if (i==3) assert(city.wires > 0);
        if (i==4) assert(city.wash > 0);
        if (i==5) assert(kit.roll_left == 5);
        if (i==6) assert(kit.pair_wait == 23373-256);
        if (i==7) assert(kit.swell_left == 88200-256);
    }
    blocks(360);
    assert(!kit.roll_left && !kit.pair_wait && !kit.swell_left);
    city_t soft = {0}, hard = {0};
    kit_hit(&kit, &soft, KIT_LOW, 35);
    kit_hit(&kit, &hard, KIT_LOW, 120);
    assert(soft.boom > 0 && hard.boom > soft.boom*3);
    midi(0x99, 41, 90);
    blocks(1);
    midi(0x99, 43, 90);
    ui(HB_EV_BTN_DOWN | HB_BTN_KNOB_BANK, 0);
    ui(HB_EV_BTN_UP | HB_BTN_KNOB_BANK, 0);
    blocks(1);
    assert(!drum_bank && !kit.roll_left && !kit.swell_left && nf_active);
    midi(0x89, 50, 0);
    assert(!strip_target);
    midi(0x99, 37, 100);
    blocks(5);
    assert(!nf_active && scene == 1 && !drum_bank);
    all_off(); blocks(4); smk = 0;
    f_rec_n = 0; restart(&host);
    memory_test(&host);
    bank_writes = f_bank_n = f_rec_n = 0; restart(&host);
    edit_test(&host);
    f_rec_n = 0; restart(&host);      /* (the random turns reached SETUP too) */
    channel_test(&host);
    feel_test();
    night_test();
    opening_test();
    vast_test();
    drive_test();
    pulse_test();
    bank_writes = f_bank_n = f_rec_n = 0; restart(&host);
    mix_test(&host);
    if (getenv("GLIMT_PIECE")) upload_test(&host, getenv("GLIMT_PIECE")); else assert(!"GLIMT_PIECE");
    upload_again(getenv("GLIMT_PIECE")); press_btn(HB_BTN_SAVE);
    song_test(&host, getenv("GLIMT_SONG"));
    song_odd_test(&host, getenv("GLIMT_ODD"), getenv("GLIMT_PIECE"));
    patch_test(&host);
    patch_song_test(&host, getenv("GLIMT_ODD"));
    patch_hand_test(&host);
    return 0;
}
