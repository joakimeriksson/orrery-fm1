#include <assert.h>
#include <stdio.h>
#define HB_DESC const hb_module_t tested
#include "stage.c"
static int empty(void *p, unsigned n) { return 1; }
static void logger(const char *p) { puts(p); }
static int32_t out[512];
static void block(void) {
    md_clear32(out, 512);
    render(out, 256);
}
int main(void) {
    hb_host_t h = {.load = empty, .log = logger};
    assert(!init(&h));
    for (unsigned i = 0; i < N; i++) {
        unsigned old = mix.v[i];
        midi(153, 36 + i % 4, 100);
        assert(muted == (1u << i));
        midi(153, 36 + i % 4, 100);
        assert(!muted);
        cc(0, 70 + i % 4, 0);
        assert(!mix.v[i]);
        cc(0, 70 + i % 4, old);
        if (i % 4 == 3)
            ui(HB_EV_BTN_DOWN | HB_BTN_FADER_BANK, 1);
    }
    ui(HB_EV_BTN_DOWN | HB_BTN_PLAY, 1);
    unsigned strikes = 0;
    int prev = -999;
    FILE *f = fopen("check.raw", "wb");
    assert(f);
    for (int b = 0; b < 19000; b++) {
        block();
        if (tick != prev && tick >= 0 && tick < STEPS)
            strikes += !!bassline[tick];
        prev = tick;
        fwrite(out, sizeof out, 1, f);
    }
    fclose(f);
    unsigned expected = 0;
    for (unsigned i = 0; i < STEPS; i++)
        expected += !!bassline[i];
    assert(!playing && strikes == expected);
    printf("pulse steps %u\n", strikes);
    ui(HB_EV_BTN_DOWN | HB_BTN_LEFT, 1);
    ui(HB_EV_BTN_DOWN | HB_BTN_SEQ, 1);
    transport(1);
    block();
    assert(tick == LEAD - 16);
    for (int i = 0; i < 7200; i++)
        block();
    assert(playing && tick >= LEAD && tick < STEPS);
    transport(0);
    block();
    assert(!playing);
    note(0, 60, 90);
    block();
    int sound = 0;
    for (int j = 0; j < 8; j++)
        sound += ls.voice[j].active;
    assert(sound);
    note(0, 60, 0);
    block();
    puts("PASS");
}
