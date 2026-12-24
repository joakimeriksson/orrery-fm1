/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <string.h>
#define HB_DESC const hb_module_t hb_module
#include "argo/argo.c"
static uint32_t samples;
static uint32_t now_ms(void) { return samples * 10 / 441; }
static int empty(void *p, uint32_t n) { (void)p; (void)n; return 1; }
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
int main(void)
{
    hb_host_t host = {.ms=now_ms,.load=empty,.log=log_line};
    assert(!init(&host));
    smk = 1;
    blocks(4);
    assert(!strcmp(SCENES[9].name, "EMPTY"));
    ui(HB_EV_ENC | HB_ENC_ALGORITHM, -1);
    blocks(4);
    assert(scene == NIGHT_FALL && cs_state.sound == 69 && cs_state.level == 98);
    assert(!kept_rain && !slide_level && !boom_level && !kept.v[K_THUNDER]);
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
    return 0;
}
