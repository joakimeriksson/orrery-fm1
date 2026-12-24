/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define HB_DESC const hb_module_t hb_module
#include "argo/argo.c"
static uint32_t samples;
static uint32_t now_ms(void) { return samples * 10 / 441; }
/* a flash of one record and one bank, kept over a restart */
static uint8_t f_rec[240], f_bank[HB_BANK_MAX];
static uint32_t f_rec_n, f_bank_n, bank_writes, bank_broken;
static int f_load(void *p, uint32_t n) { if (n != f_rec_n) return 1; memcpy(p, f_rec, n); return 0; }
static void f_save(const void *p, uint32_t n) { assert(n <= 240); memcpy(f_rec, p, n); f_rec_n = n; }
static int f_bank_load(uint32_t i, void *p, uint32_t n) { assert(i == 1); if (!f_bank_n) return -1; memcpy(p, f_bank, n < f_bank_n ? n : f_bank_n); return (int)f_bank_n; }
static int f_bank_save(uint32_t i, const void *p, uint32_t n) { assert(i == 1); if (bank_broken) return -1; memcpy(f_bank, p, n); f_bank_n = n; bank_writes++; return 0; }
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
static void restart(hb_host_t *host)             /* the RAM of the scenes gone, the flash as it is */
{
    release();
    blocks(2);
    memset(&kept, 0x55, sizeof kept); memset(mine, 0x55, sizeof mine); memset(&store, 0x55, sizeof store);
    save_failed = 0; ring_w = ring_r = 0;
    assert(!init(host));
    blocks(2);
}
static void turn(uint32_t button, uint32_t knob, int32_t clicks) { press_btn(button); ui(HB_EV_ENC | (HB_ENC_KNOB1 + knob), clicks); blocks(2); }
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
        f_bank[0] ^= 1; f_rec_n = 0; restart(host); o = original(0); check_heard(0, &o); assert(!unsaved());
        f_bank_n = 0; restart(host); check_heard(0, &o);
    }
    printf("scene memory: a take %u bytes, the bank %u, the record %u\n", (unsigned)sizeof(take_t), (unsigned)f_bank_was, (unsigned)sizeof kept);
}
int main(void)
{
    hb_host_t host = {.ms=now_ms,.load=f_load,.save=f_save,.bank_load_n=f_bank_load,.bank_save_n=f_bank_save,.log=log_line,.size=offsetof(hb_host_t, bank_save_n) + sizeof(void *)};
    assert(!init(&host));
    smk = 1;
    blocks(4);
    assert(!strcmp(SCENES[9].name, "EMPTY"));
    ui(HB_EV_ENC | HB_ENC_ALGORITHM, -1);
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
    assert(!ask_boom && !ask_slide && !hit_n);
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
    return 0;
}
