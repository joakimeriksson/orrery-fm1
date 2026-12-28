/* SPDX-License-Identifier: GPL-3.0-only */
/* The mix: sixteen parts in four rows (MAIN, KIT, SKY, FX), each with a level of its own and a mute.
 *
 * A level is the scene's: ten of them are values the pages always had, six are take_t's mix[] (mix_was gives a scene from
 * before them the balance it had). A mute is the moment's: nothing keeps it, another scene clears it.
 *
 * Where a part has a bus of its own (the lead, the strings, both basses, the snare, the wind) its mute is a fade there,
 * before the echo and the hall, so their tails ring on. The drums, ticks and rolls share city.h's sounds: a stroke is
 * struck at its part's level, and one that rings already rings out. Everything here but the fades is the main loop's. */
enum { MIX_SEQ, MIX_TICK, MIX_ROLL, MIX_BELL, MIX_REED, MIX_BAND, MIXES };
enum { C_LEAD, C_STR, C_SEQ, C_BED, C_DRUM, C_SNR, C_TIC, C_ROLL, C_BELL, C_SWEEP, C_WIND, C_REED, C_ECHO, C_HALL, C_SEND, C_BAND, CHANNELS };
static volatile uint32_t muted;                  /* a bit a channel */
static volatile int32_t level[MIXES];            /* mix[] for the audio */
static volatile uint32_t fade_snap;              /* counted up: a scene's values are there at once, no glide */
#define MUTED(c) (muted >> (c) & 1u)
static int32_t drums_at(void) { return MUTED(C_DRUM) ? 0 : boom_level; }
static int32_t snare_at(void) { return MUTED(C_SNR) ? 0 : snare_level; }
static int32_t ticks_at(void) { return MUTED(C_TIC) ? 0 : level[MIX_TICK]; }
static int32_t rolls_at(void) { return MUTED(C_ROLL) ? 0 : level[MIX_ROLL]; }

/* ---- the fades, audio only: a gain in Q12, from what it was to what it is over the block. Whole, it is not touched */
typedef struct { int32_t was, now; } fade_t;
static fade_t f_lead, f_str, f_seq, f_bed, f_snr, f_wind, f_band, f_echo, f_hall, f_send, f_bell, f_roll, f_sweep, f_reed;
static void fade_to(fade_t *f, int32_t want, int snap)
{
    int32_t by = 200;                            /* whole to nothing in 0.12 s */
    f->was = snap ? want : f->now;
    f->now = snap ? want : f->now < want - by ? f->now + by : f->now > want + by ? f->now - by : want;
}
static void fades_move(void)                     /* once a block, before anything renders */
{
    static uint32_t seen;
    int snap = seen != fade_snap;
    seen = fade_snap;
#define OPEN(c) (MUTED(c) ? 0 : 4096)
    fade_to(&f_lead, OPEN(C_LEAD), snap); fade_to(&f_str, OPEN(C_STR), snap); fade_to(&f_seq, OPEN(C_SEQ), snap); fade_to(&f_bed, OPEN(C_BED), snap);
    fade_to(&f_snr, OPEN(C_SNR), snap); fade_to(&f_wind, OPEN(C_WIND), snap);
    fade_to(&f_bell, MUTED(C_BELL) ? 0 : level[MIX_BELL] * 41, snap); fade_to(&f_roll, rolls_at() * 41, snap);
    fade_to(&f_sweep, MUTED(C_SWEEP) ? 0 : slide_level * 41, snap); fade_to(&f_reed, MUTED(C_REED) ? 0 : level[MIX_REED] * 41, snap);
    fade_to(&f_echo, MUTED(C_ECHO) ? 0 : echo_level * 41, snap); fade_to(&f_hall, MUTED(C_HALL) ? 0 : hall_level * 41, snap);
    fade_to(&f_send, MUTED(C_SEND) ? 0 : low_echo * 41, snap); fade_to(&f_band, MUTED(C_BAND) ? 0 : level[MIX_BAND] * 4096 / 100, snap);
#undef OPEN
}
#define FADE_STEP(f, n) (((f).now - (f).was) * 256 / (int32_t)(n))
MD_HOT static void fade_bus(int32_t *b, uint32_t n, const fade_t *f)
{
    if (f->was == 4096 && f->now == 4096) return;
    int32_t g = f->was << 8, d = FADE_STEP(*f, n);
    for (uint32_t i = 0; i < n; i++, b += 2, g += d) { b[0] = ((b[0] >> 3) * (g >> 8)) >> 9; b[1] = ((b[1] >> 3) * (g >> 8)) >> 9; }
}
/* an instrument's own LEVEL when a hand moves it: two hundredths a block, all of its way in 0.6 s */
enum { G_CS, G_PAD, G_BACK, G_DRONE, G_LINE, GLIDES };
static int16_t glide_to[GLIDES], glide_at[GLIDES];
static uint32_t glide_of(uint32_t to) { return to == TO_CS ? G_CS : to == TO_PAD ? G_PAD : to == TO_BACK ? G_BACK : to == TO_DRONE ? G_DRONE : to == TO_LINE ? G_LINE : GLIDES; }
static void glides_move(void)
{
    md_instrument_t *const at[GLIDES] = {&cs, &pad, &back, &drone, &line};
    for (uint32_t i = 0; i < GLIDES; i++) {
        int32_t v = glide_at[i], to = glide_to[i];
        if (v == to) continue;
        md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
        e.data.param.id = i == G_PAD ? MD_ENSEMBLE_LEVEL : MD_CS80_LEVEL;
        glide_at[i] = (int16_t)(e.data.param.value = v < to - 2 ? v + 2 : v > to + 2 ? v - 2 : to);
        (void)md_instrument_event(at[i], &e);
        if (i == G_LINE) (void)md_instrument_event(&wave, &e);   /* (one fader has both, as in give()) */
    }
}
