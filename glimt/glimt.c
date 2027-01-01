/* SPDX-License-Identifier: GPL-3.0-only */
/* GLIMT: a CS-80 (instruments/cs80.c) to play by touch over a background it follows: strings that hold the chord of the
 * lower keys, a drone on its lowest note, and the weather (wind, rain, thunder) and the city (city.h: a rumble, falling slides, a kettledrum
 * on the drone's note); a tape echo and a hall. Its synth is
 * the CS-80, four of them: the lead, the bass, a scene's line and, if picked, the strings, which can be ENSEMBLE's string machines.
 *
 * The keyboard is split: under SPLIT a chord is taken and held until the next one starts (both OCT end it), from SPLIT
 * up it is the lead's. The strings and the bass render on the second core, the rest on the first.
 *
 * Touch: a key that senses force (twenty of the FM-1's twenty-seven) gives its own note its own pressure, and so does
 * polyphonic after-touch over MIDI; channel pressure and the mod wheel press every note. The other keys, the SMK-37's
 * and a keyboard that sends none can have CS-1's automatic after-touch (LFO twice; instruments/cs80.h says how the two
 * meet). It is off until the player asks for it: a note opens when a hand opens it.
 *
 * The main loop (ui, midi, draw) never touches an instrument: notes and controls go through a ring to render(), in
 * the audio interrupt. A note's pressure does not: only its latest value matters, so it is a byte a note and a bit
 * that says it moved, and a hard lean on eight keys cannot fill the ring. */
#include "hb_module.h"
#include "instruments/cs80.h"
#include "instruments/ensemble.h"
#include "instruments/electronic_fx.h"
#include "effects/effects.h"
#include "patch.h"
#include "ribbon.h"
#include "smk_ribbon.h"

static smk_ribbon_t strip;
static volatile int32_t strip_target;    /* latest value, independent of the note queue */
static volatile uint32_t accompany;
static volatile uint32_t falling;        /* UI requests, audio owns the ramp */
static volatile int32_t encoder_pitch;
static int32_t strip_pitch;              /* Q16, audio only */
#include "city.h"
#include "night.h"
#include "pad_kit.h"

static pad_kit_t kit;
static uint8_t drum_bank;                     /* UI only */
static volatile uint32_t kit_reset;           /* discard old fills on scene changes */

static const hb_host_t *H;
static md_cs80_state_t cs_state, back_state, drone_state, line_state;
static md_wave_bass_state_t wave_state;
static md_ensemble_state_t pad_state;
static md_electronic_fx_state_t sky_state;
static md_fx_reverb_t hall_state;
static md_fx_echo_t echo_state;
static city_t city;
static night_t night;
static night_breath_t breath;
static volatile uint32_t ask_boom, ask_build, ask_slide;    /* counted up by the main loop: one more of it */
static volatile int32_t kept_rain, kept_thunder, rumble, boom_level, snare_level, slide_level, fat, low_echo, tempo = 80;
static volatile uint32_t scene;
static volatile uint8_t tones[8], tone_n;        /* the chord's notes from the lowest up, for a scene's line */
static md_instrument_t cs, back, pad, drone, line, sky, wave;
static md_effect_t hall, echo;

enum { PG_PLAY, PG_TOUCH, PG_ROOM, PG_BACK, PG_SKY, PG_CITY, PG_BEAT, PG_STEPS, PG_CHORDS, PG_SETUP, PG_SONG, PG_MIX, PG_PATCH, PAGES };
#define EDITING (page == PG_STEPS || page == PG_CHORDS)
enum { K_BACK, K_SOUND, K_FAT, K_DRONE, K_ECHO, K_TIME, K_HALL, K_LOW_ECHO, K_WIND, K_RAIN, K_THUNDER, K_COLOUR, K_RUMBLE,
       K_SLIDES, K_MOVE, K_TEMPO, K_DRUM, K_SNARE, K_SPLIT, K_SCENE, K_LOW, K_KEPT, K_CS = K_KEPT,
       E_LINE, E_STEP, E_LEVEL, E_BEATS, E_COUNT, E_TOP, E_KEY, E_CH, E_NONE, S_PART, S_LOOP, P_FIELD,
       M_FIRST, M_LAST = M_FIRST + 5 };         /* M_: the mix's own levels (mixer.h) */   /* E_: the editing pages' (edit.h); P_: patch.h's */
#include "scenes.h"
static pat_t live;                               /* the scene's patterns and chords for the audio; each byte is good by itself */
static volatile uint8_t has[LINES], big_beat;    /* a line with anything in it; the drum's has the big beat */
static volatile uint32_t loop_ask, loop_at, step_now;   /* PLAY: counted up; for the screen: the chord + 1, the sixteenth */

/* ---- the notes there can be: a key's, a MIDI key's, PLAY's, one of LEAD CH's. A note's token is its place + 1 */
enum { AT_KEYS = 0, AT_MIDI = 27, AT_PLAY = AT_MIDI + 128, AT_LEAD = AT_PLAY + 128, PLACES = AT_LEAD + 128,
       DRONE_TOKEN = PLACES + 1, LINE_TOKEN = PLACES + 2, OCTAVE_TOKEN = PLACES + 3, SKY_TOKEN = PLACES + 4 };
enum { TO_CS = 1, TO_PAD = 2, TO_HALL = 4, TO_BACK = 8, TO_DRONE = 16, TO_SKY = 32, TO_ECHO = 64, TO_LINE = 128, TO_KIT = 256, TO_GLIDE = 512, TO_WAVE = 1024, TO_STRINGS = TO_PAD | TO_BACK };
typedef struct { md_event_t e; uint16_t to; } item_t;
#define RING 128u
static item_t ring[RING];
static volatile uint32_t ring_w, ring_r, lost;   /* lost: a note's end did not fit: everything off */
static volatile uint8_t pressure[PLACES];
static volatile uint32_t moved[(PLACES + 31) / 32];
static volatile int32_t shown[MD_CS80_RIBBON + 1];   /* the CS-80's controls as they are now (render()'s to write) */
static volatile uint8_t meter[MD_CS80_VOICES];       /* each voice's pressure in effect + 1, 0 silent */
static volatile int32_t hall_level, echo_level, machine;   /* machine: the strings are ENSEMBLE's */
#define FENCE() __asm__ volatile("" ::: "memory")
#include "mixer.h"

static int put(uint32_t to, const md_event_t *e, uint32_t room)
{
    uint32_t w = ring_w;
    if (w - ring_r >= RING - room) return 0;
    ring[w % RING].e = *e;
    ring[w % RING].to = (uint16_t)to;
    FENCE();
    ring_w = w + 1u;
    return 1;
}
static void param(uint32_t to, uint32_t id, int32_t v)
{
    md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
    e.data.param.id = (md_param_id_t)id;
    e.data.param.value = v;
    (void)put(to, &e, 48u);
}
static uint32_t by_hand;                         /* a level is on its way under a hand: it glides */
static void level_param(uint32_t to, uint32_t id, int32_t v) { param(by_hand ? to | TO_GLIDE : to, id, v); }

/* ---- notes, main loop */
static uint8_t down[PLACES], waiting[PLACES], sustain, pedal, latch, smk;   /* waiting: let go under the pedal */
static uint8_t chord[PLACES];                    /* a chord's note + 1, as long as the strings hold it */
static uint32_t fingers, t_chord, chord_new, split = 60;   /* fingers: how many are on the chord; split 0: no background */
enum { QUIET, BUILD, FULL };
static volatile uint32_t part_ask = FULL, part = FULL;   /* a scene's part: asked for; playing */
static volatile int32_t root = -1;                        /* the drone's note */
static void chord_end(uint32_t place)
{
    md_event_t e = {.kind = MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = place + 1u};
    if (!chord[place]) return;
    chord[place] = 0;
    if (!put(TO_STRINGS, &e, 0)) lost = 1;
}
static uint32_t droning;
static void drone_to(int32_t note)               /* -1: none. Under a scene with a line, only the line's root moves */
{
    md_event_t e = {.kind = MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = DRONE_TOKEN};
    uint32_t want = note >= 0 && (!has[LOW] || SCENES[scene].held);
    if (note == root && want == droning) return;
    if (droning && !put(TO_DRONE, &e, 0)) lost = 1;
    e.token = OCTAVE_TOKEN;
    if (droning == 2u && !put(TO_DRONE, &e, 0)) lost = 1;
    e.token = DRONE_TOKEN;
    droning = 0;
    root = note;
    if (!want) return;
    e.kind = MD_EVENT_NOTE_ON;
    e.data.note.key = (uint8_t)(note + (SCENES[scene].held ? 12 : 0));   /* (a held bass is a 16' sound) */
    e.data.note.velocity = 80;
    droning = (uint32_t)put(TO_DRONE, &e, 32u);
    if (!droning || !SCENES[scene].held) return;
    e.token = OCTAVE_TOKEN;
    e.data.note.key += 12u;
    droning += (uint32_t)put(TO_DRONE, &e, 32u);
}
static void chord_off(void)
{
    for (uint32_t i = 0; i < PLACES; i++) chord_end(i);
    drone_to(-1);
}
static void end(uint32_t place)
{
    md_event_t e = {.kind = MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = place + 1u};
    down[place] = waiting[place] = 0;
    if (!put(TO_CS, &e, 0)) lost = 1;
}
static void finish(uint32_t place);
static uint32_t chording;                         /* CHORDS, REC: every key is a chord's, and it goes into the scene */
static void chord_take(void);
static void begin(uint32_t place, uint32_t note, uint32_t velocity, uint32_t hand)
{
    md_event_t e = {.kind = MD_EVENT_NOTE_ON, .source = MD_SOURCE_PANEL, .token = place + 1u};
    if (note > 127u) return;
    if (down[place] == 2u) finish(place);
    else if (down[place] || waiting[place]) end(place);
    pressure[place] = 0;
    moved[place / 32u] &= ~(1u << place % 32u);
    e.data.note.key = (uint8_t)note;
    e.data.note.velocity = (uint8_t)(velocity < 1u ? 1u : velocity > 127u ? 127u : velocity);
    if (!accompany && scene != SONG && (chording || (note < split && place < AT_LEAD))) {                          /* the background's: the first finger after none starts a new chord */
        if (!fingers) for (uint32_t i = 0; i < PLACES; i++) chord_end(i);
        else chord_end(place);
        for (uint32_t i = 0; i < PLACES; i++) if (chord[i] == note + 1u) return;   /* (it sounds: another key's) */
        if (!put(TO_STRINGS, &e, 32u)) return;
        chord[place] = (uint8_t)(note + 1u);
        down[place] = 2;
        fingers++;
        chord_new = 1; t_chord = H->ms();
        return;
    }
    if (!put(TO_CS, &e, 32u)) return;
    falling = 0;                               /* a fresh lead starts in tune */
    down[place] = 1;
    if (hand) moved[place / 32u] |= 1u << place % 32u;   /* a key that senses: its pressure, 0 so far, is the hand's */
}
static void finish(uint32_t place)
{
    if (!down[place]) return;
    if (down[place] == 2u) { down[place] = 0; if (fingers) fingers--; if (!fingers && chording) chord_take(); return; }   /* the chord stays */
    if (sustain) { down[place] = 0; waiting[place] = 1; } else end(place);
}
static void press(uint32_t place, uint32_t v)
{
    if (down[place] != 1u || v > 127u) return;
    pressure[place] = (uint8_t)v;
    FENCE();
    moved[place / 32u] |= 1u << place % 32u;     /* (render() may clear bits meanwhile: at worst a value goes twice) */
}
static void press_all(uint32_t v)
{
    md_event_t e = {.kind = MD_EVENT_PRESSURE, .source = MD_SOURCE_PANEL};
    e.data.value = (int32_t)(v & 127u);
    (void)put(TO_CS, &e, 48u);
}
static void sustain_to(void)
{
    sustain = pedal | latch;
    if (!sustain) for (uint32_t i = 0; i < PLACES; i++) if (waiting[i]) end(i);
}
static void all_off(void)
{
    strip = (smk_ribbon_t){0};
    strip_target = 0;
    kit_reset++;
    accompany = 0;
    falling = 0;
    pedal = latch = 0;
    sustain_to();
    for (uint32_t i = 0; i < PLACES; i++) if (down[i] == 1u) end(i); else down[i] = 0;
    fingers = 0;
    chord_off();
    part_ask = SCENES[scene].start ? QUIET : FULL;
}

/* ---- the audio interrupt */
static uint32_t wave_now;                        /* the line's notes are the wave bass's, not its CS-80's */
static md_instrument_t *line_inst(void) { return wave_now ? &wave : &line; }
static void give(uint32_t to, const md_event_t *e)
{
    if (e->kind == MD_EVENT_PARAM) {
        uint32_t g = glide_of(to & ~(uint32_t)TO_GLIDE);
        if (g < GLIDES && e->data.param.id == (g == G_PAD ? MD_ENSEMBLE_LEVEL : MD_CS80_LEVEL)) {
            glide_to[g] = (int16_t)e->data.param.value;
            if (to & TO_GLIDE) return;
            glide_at[g] = glide_to[g];
        }
    }
    if (to == TO_KIT) {
        if (e->token == kit_reset) kit_hit(&kit, &city, e->data.note.key, e->data.note.velocity);
        return;
    }
    if (to & TO_CS) (void)md_instrument_event(&cs, e);
    if (to & TO_PAD) (void)md_instrument_event(&pad, e);
    if (to & TO_BACK) (void)md_instrument_event(&back, e);
    if (to & TO_DRONE) (void)md_instrument_event(&drone, e);
    if (to & TO_LINE) {
        if (e->kind != MD_EVENT_PARAM) (void)md_instrument_event(line_inst(), e);
        else { (void)md_instrument_event(&line, e); if (e->data.param.id == MD_CS80_LEVEL) (void)md_instrument_event(&wave, e); }
    }
    if (to & TO_WAVE) (void)md_instrument_event(&wave, e);
    if (to & TO_SKY) (void)md_instrument_event(&sky, e);
    if (to & TO_ECHO) (void)md_effect_param(&echo, e->data.param.id, e->data.param.value);
    if (to & TO_HALL) (void)md_effect_param(&hall, e->data.param.id, e->data.param.value);
}
#include "night_fall.h"
static uint32_t step, step_at, again;            /* play_scene()'s clock */
#include "loop.h"
static void stage_take(uint32_t *controls)       /* sounds the player has changed (patch_send.h), after everything else that came */
{
    static uint32_t took[PARTS];
    md_cs80_state_t *const at[PARTS] = {&cs_state, &line_state, &drone_state, &back_state};
    for (uint32_t p = 0; p < PARTS; p++) {
        if (took[p] == stage_n[p]) continue;
        took[p] = stage_n[p];
        if (!stage_on[p]) continue;
        md_cs80_sound_set(at[p], &staged[p]);
        if (p != PART_LEAD) continue;
        md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
        e.data.param.id = MD_CS80_TOUCH_BRILL;
        e.data.param.value = stage_open;
        (void)md_instrument_event(&cs, &e);
        *controls = 1;
    }
}
static void take_events(void)
{
    uint32_t i, controls = 0;
    static uint32_t reset_seen;
    if (wave_now != wave_want) {                 /* the other instrument has the line from here: what the first was playing ends */
        wave_now = wave_want;
        md_instrument_reset(&line); md_instrument_reset(&wave);
    }
    if (lost || reset_seen != kit_reset) {
        reset_seen = kit_reset;
        kit = (pad_kit_t){0};
    }
    if (lost) {
        lost = 0;
        nf_active = nf_phase = nf_index = nf_tick = 0;
        ring_r = ring_w;
        md_instrument_reset(&cs); md_instrument_reset(&pad); md_instrument_reset(&back); md_instrument_reset(&drone); md_instrument_reset(&line); md_instrument_reset(&wave);
        return;
    }
    while (ring_r != ring_w) {
        const item_t *q = &ring[ring_r % RING];
        FENCE();
        give(q->to, &q->e);
        controls |= q->e.kind == MD_EVENT_PARAM;
        FENCE();
        ring_r++;
    }
    stage_take(&controls);
    for (i = 0; i < sizeof moved / sizeof moved[0]; i++) {
        uint32_t m = moved[i];
        if (!m) continue;
        moved[i] = 0;
        for (uint32_t k = 0; k < 32u; k++) if (m >> k & 1u) {
            md_event_t e = {.kind = MD_EVENT_PRESSURE, .source = MD_SOURCE_PANEL, .token = 32u * i + k + 1u};
            e.data.value = pressure[32u * i + k];
            give(TO_CS, &e);
        }
    }
    if (controls && !cs_away) for (i = 1; i <= MD_CS80_RIBBON; i++) {
        int32_t v;
        if (md_instrument_param_get(&cs, (md_param_id_t)i, &v) == MD_OK) shown[i] = i == MD_CS80_LEVEL ? glide_to[G_CS] : v;
    }
}
#ifdef GLIMT_PROF
enum { P_CS, P_BACK, P_DRONE, P_SKY, P_ROOM, P_ALL, P_N };
static volatile uint32_t p_sum[P_N], p_max[P_N], p_blocks;   /* (a report may lose a block's time: it is a mean) */
static uint32_t p_t0[P_N];
#define START(p) (p_t0[p] = H->ticks())
#define STOP(p) do { uint32_t t_ = H->ticks() - p_t0[p]; p_sum[p] += t_; if (t_ > p_max[p]) p_max[p] = t_; } while (0)
#else
#define START(p) ((void)0)
#define STOP(p) ((void)0)
#endif
static uint32_t fall_dice = 77u;                 /* where the next falling tone begins */
static int32_t dry[512], under[512], dry_rest[512], bass[512], seq[512], low[512], wet[512], repeats[512], decked[512];
static int32_t deck_from[4], deck_step[4];       /* the bells, the rolls, the sweeps and the reed: the deck's faders */
/* what a scene plays by itself, a sixteenth at a time while a chord is held: before the parts render */
static int32_t line_root = -1;
static uint32_t line_on, holds, booms;
static uint32_t drum_hz(int32_t key)             /* a kettle's reach, C2 to B2; hertz in 1/256 */
{
    static const uint16_t HZ[12] = {16744, 17740, 18795, 19912, 21096, 22350, 23680, 25088, 26580, 28160, 29834, 31608};
    return HZ[(uint32_t)key % 12u];
}
/* the big hit's note: 87 to 127 Hz, the root or else its fifth. (Lower, only a large loudspeaker has its body.) */
static uint32_t hit_hz(int32_t key) { uint32_t hz = drum_hz(key); return hz < 22000u ? hz * 3u / 2u : hz; }
static uint32_t bell_inc(int32_t key) { return key < 36 ? 0 : (drum_hz(key) * 380u) << ((uint32_t)key / 12u - 3u); }
static void line_off(void)
{
    md_event_t e = {.kind = MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = LINE_TOKEN};
    if (line_on) (void)md_instrument_event(line_inst(), &e);
    line_on = 0;
}
/* the kettledrums' notes; over a driving bass they keep above it, so that both are heard */
static uint32_t kettle_hz(int32_t up) { return SCENES[scene].drive ? up ? hit_hz(root) * 3u / 4u : hit_hz(root) : drum_hz(root + up); }
static void drum_step(char d, char s)
{
    int32_t a = drums_at() * 200, b = snare_at() * (SCENES[scene].drive == 1u ? 200 : 380);
    if (d == 'X' || d == 'x' || d == 'r') city_drum(&city, kettle_hz(0), d == 'X' ? a : d == 'x' ? a / 2 : a / 3);
    if (d == 'K') { city_tom(&city, 210, 44, a); city_vast(&city, hit_hz(root), a * 2 / 3); }   /* the big beat, as large as the kettledrum */
    if (d == 'F' || d == 'f') city_drum(&city, kettle_hz(7), d == 'F' ? a : a / 2);
    if (s == 'S' || s == 's' || s == 'r') city_snare(&city, s == 'S' ? b : s == 's' ? b / 2 : b / 3);
    if (s == 'C' || s == 'c') city_cymbal(&city, s == 'C' ? a * 2 / 3 : a / 3);
}
static void line_note(const scene_t *q, char l, uint32_t at)
{
    int32_t key = -1;
    uint32_t m = tone_n;
    line_off();
    line_root = root;
    if (l == '0') key = root; else if (l == '5') key = root + 7; else if (l == '7') key = root + 10;
    else if (l == '8') key = root + 12; else if (l == '9') key = root + 14;
    else if (l >= 'a' && l <= 'h' && m) key = tones[(uint32_t)(l - 'a') % m] + 12 * (int32_t)((uint32_t)(l - 'a') / m);
    if (key >= 0 && l < 'a') key += q->up;
    holds = live.line[LOW][(at + 1u) % 32u] == '-';
    if (key >= 0 && key < 128) {
        md_event_t e = {.kind = MD_EVENT_NOTE_ON, .source = MD_SOURCE_PANEL, .token = LINE_TOKEN};
        e.data.note.key = (uint8_t)key;
        e.data.note.velocity = at % 4u ? 78 : 100;
        line_on = md_instrument_event(line_inst(), &e) == MD_OK;
    }
}
/* the parts, and how the strings and the line come and go: gains and filters in Q12, moved a little every block */
static uint32_t filling, part_age, turned;
static int32_t surge;                            /* the strings, up to the big hit: they open and swell, and fall back with it */
static int32_t bass_gain, str_gain, str_open = 4096, line_gain = 4096, line_open = 4096;
static int32_t toward(int32_t v, int32_t want, int32_t by) { return v < want - by ? v + by : v > want + by ? v - by : want; }
static void part_move(uint32_t n)
{
    int32_t by = (int32_t)n, held = SCENES[scene].held != 0, slow = part == BUILD ? (int32_t)(part_age >> 6) : 0;
    part_age += part_age < 0x100000u ? n : 0;
    if (slow > 3000) slow = 3000;                /* BUILD opens over four seconds */
    if (root < 0) { if (part_ask != part) part = part_ask; filling = 0; }
    /* NIGHT FALL supplies its own chord and drone with the whole keyboard
     * on lead. Keep root reserved for the player's lower keys. */
    int silent = root < 0 && !nf_active;
    /* the strings come in over three seconds; QUIET is 7 dB under FULL, and dark */
    if (silent && !str_gain) return;
    str_gain = toward(str_gain, silent ? 0 : part == QUIET ? 1700 : part == BUILD ? 1500 + slow / 2 : held ? 6400 : 4096, silent ? by / 4 + 1 : by / 32 + 1);
    bass_gain = !held ? 4096 : toward(bass_gain, silent ? 0 : part == QUIET ? 3300 : part == BUILD ? 3000 : SCENES[scene].drive == 1u ? 1400 : SCENES[scene].drive ? 4200 : 9000, by / 12 + 1);
    str_open = toward(str_open, part == QUIET ? 700 : part == BUILD ? 700 + slow / 2 : SCENES[scene].dark ? SCENES[scene].dark : 4096, by / 24 + 1);
    surge = toward(surge, city.build && city.build < 2000u ? 4096 : 0, city.build ? by / 28 + 1 : by / 5 + 1);
    if (SCENES[scene].drive == 3u) {             /* a figure: heard from the first bar, a third open, and all of it in FULL */
        int32_t loud = SCENES[scene].loud, bright = SCENES[scene].bright;
        line_gain = toward(line_gain, part == QUIET ? loud * 5 / 8 : part == BUILD ? loud * 5 / 8 + loud * slow / 12000 : loud, by / 8 + 1);
        line_open = toward(line_open, part == QUIET ? bright / 3 : part == BUILD ? bright / 3 + bright * slow / 9000 : bright, by / 16 + 1);
        return;
    }
    if (SCENES[scene].drive) {                   /* it never buzzes: 500 Hz in BUILD, opening to about 1.6 kHz in FULL */
        line_gain = part == QUIET ? 2600 : part == BUILD ? 2600 + slow : toward(line_gain, SCENES[scene].drive == 1u ? 10500 : 11000, by / 4 + 1);
        line_open = part == QUIET ? 280 : part == BUILD ? 280 + slow / 8 : toward(line_open, SCENES[scene].bright ? SCENES[scene].bright : SCENES[scene].drive == 1u ? 1300 : 860, by / 24 + 1);
        return;
    }
    line_gain = part == BUILD ? 3600 + slow * 2 : held ? toward(line_gain, 1300, by / 8 + 1) : 4096;
    line_open = part == BUILD ? 500 + slow * slow / 3000 : held ? toward(line_open, 1600, by / 8 + 1) : 4096;
}
MD_HOT static void shade(int32_t *b, int32_t *was, uint32_t n, int32_t open, int32_t from, int32_t to)
{
    int32_t l = was[0], r = was[1], l2 = was[2], r2 = was[3], g = from << 8, d = (to - from) * 256 / (int32_t)n;
    for (uint32_t i = 0; i < n; i++, b += 2, g += d) {   /* two poles, then the gain on its way from one to the other */
        l += ((b[0] - l) * open) >> 12; l2 += ((l - l2) * open) >> 12;
        r += ((b[1] - r) * open) >> 12; r2 += ((r - r2) * open) >> 12;
        b[0] = (l2 * (g >> 8)) >> 12;
        b[1] = (r2 * (g >> 8)) >> 12;
    }
    was[0] = l; was[1] = r; was[2] = l2; was[3] = r2;
}
static uint32_t beats(void)                      /* a scene with the big beat (K); the others have kettledrums */
{
    return big_beat;
}
static void fill_step(uint32_t at)               /* a bar of toms, falling; or a roll on the kettledrum that grows */
{
    if (!beats()) { city_drum(&city, kettle_hz(0), rolls_at() * (int32_t)(20u + at * at / 2u)); return; }
    static const uint16_t FROM[16] = {330, 0, 0, 330, 0, 0, 290, 0, 290, 0, 250, 250, 210, 210, 175, 145};
    int32_t a = drums_at() * 170;
    if (FROM[at]) { city_tom(&city, FROM[at], FROM[at] * 2u / 5u, at < 8u ? a * 3 / 4 : a); city_vast(&city, FROM[at] * 128u, a / 2); }
}
/* a driving scene's top and turns: a tick on every sixteenth, hardest on two and four; and each fourth bar a roll on the
 * kettledrum, full from its first stroke, that a long fall follows. (So the credits of the film go; the notes are ours.) */
static uint32_t run;                             /* sixteenths since FULL */
static void tick_step(uint32_t at)
{
    static const uint8_t HARD[8] = {70, 28, 52, 44, 100, 40, 48, 58};
    int32_t open = part == FULL ? 4096 : part == BUILD ? (int32_t)(part_age >> 7) : 0;
    int32_t amp = ticks_at() * 8 * HARD[at % 8u];
    city_tic(&city, ((amp > 48000 ? 48000 : amp) * (open > 4096 ? 4096 : open)) >> 12);
}
static void roll_step(uint32_t at)
{
    city_drum(&city, kettle_hz(at / 8u % 2u ? 7 : 0), rolls_at() * (at ? at % 4u ? at % 2u ? 45 : 60 : 90 : 150));
    city_strike(&city.head, rolls_at() * 200);   /* its skin and sticks: many players, not one note */
    city_strike(&city.stick, rolls_at() * (at % 4u ? 200 : 320));
    city_strike(&city.roar, rolls_at() * (at % 4u ? 220 : 280));
}
#include "deck.h"
#include "song.h"
static void play_scene(uint32_t n)
{
    const scene_t *q = &SCENES[scene];
    const uint32_t LONG = MD_SAMPLE_RATE * 15u;  /* a sixteenth: 15 seconds over the tempo */
    if (booms != ask_boom) {
        booms = ask_boom;
        city_hit(&city, hit_hz(root < 0 ? 33 : root), drums_at() * 200, ask_build);
        ask_build = 0;
    }
    city_tick(&city, n);
    loop_move();
    if (song_move(n)) { line_off(); step = 0; step_at = LONG; again = 0; turned = run = 0; filling = 0; return; }
    part_move(n);
    if (root < 0 || !(has[LOW] || has[DRUM] || has[SNARE] || loop_on)) { line_off(); step = 0; step_at = LONG; again = 0; turned = run = 0; return; }
    step_at += n * (uint32_t)tempo;
    if (again && step_at >= LONG / 2u) {         /* the second of a double stroke */
        again = 0;
        if (filling) { if (q->start != 2u) fill_step((step + 31u) % 16u); }
        else if (turned) { if (q->drive == 2u) fill_step(15u - loop_left); }
        else if (part == FULL) drum_step(live.line[DRUM][(step + 31u) % 32u] == 'r' ? 'r' : '.', live.line[SNARE][(step + 31u) % 32u] == 'r' ? 'r' : '.');
    }
    /* a chord is heard some 40 ms after its first key: the note that just began on the old one begins again on the new */
    if (line_on && (part != QUIET || SCENES[scene].drive >= 2u) && root != line_root && has[LOW] && step_at < LONG * 3u / 4u) {
        uint32_t was = (step + 31u) % 32u;
        char l = live.line[LOW][was];
        if (l != '-' && l != '.') line_note(q, l, was);
    }
    if (line_on && !holds && step_at >= LONG * 5u / 8u) line_off();
    if (step_at < LONG) return;
    step_at -= LONG;
    if (step_at >= LONG) step_at = 0;
    if (loop_on) loop_step();
    step_now = step;
    char d = live.line[DRUM][step], s = live.line[SNARE][step], l = live.line[LOW][step];
    if (step % 16u == 0) {                       /* the parts change on the bar; into FULL there is a bar of toms first */
        if (filling) { filling = 0; part = FULL; part_age = 0; if (beats()) city_cymbal(&city, drums_at() * 130); else if (q->start != 2u) city_hit(&city, hit_hz(root), drums_at() * 200, 1u); }
        else if (part_ask != part) {
            if (part_ask == FULL && SCENES[scene].start == 2u) {   /* no drums: the strings and the bed surge for this bar, and the big hit is the next one's first */
                filling = 1;
                city_hit(&city, hit_hz(root), drums_at() * 200, 16u * LONG / (uint32_t)tempo / 64u);
            } else if (part_ask == FULL && has[DRUM]) filling = 1; else { part = part_ask; part_age = 0; }
        }
    }
    if (part != FULL) { d = '.'; if (part != BUILD || q->drive != 2u || !q->bright) s = '.'; else if (s == 'S') s = 's'; }   /* (a march's snare comes first, from afar) */
    if (part == QUIET && q->drive < 2u) l = '.';
    if (filling && q->start != 2u) fill_step(step % 16u);
    /* the last half bar of the round: a roll that grows, and a cymbal as the first chord comes back */
    uint32_t turn = q->drive == 2u && part == FULL && loop_on && !filling && (loop_i + 1u >= CHORDS || !live.ch[loop_i + 1u].beats) && loop_left < 8u;
    if (turn) { d = '.'; fill_step(15u - loop_left); }
    if (q->drive == 1u) {
        run = part == FULL && !filling ? run + 1u : 0;
        turn = run && (run - 1u) % 64u >= 48u;
        if (turn) { d = '.'; roll_step((run - 1u) % 16u); }
        else if (turned && part == FULL && slide_level) city_slide(&city, 9000u, 165u, 3u, slide_level * 220, 16384);
        tick_step(step);
    }
    if (turned && !turn && part == FULL) city_cymbal(&city, drums_at() * 90);
    turned = turn;
    drum_step(d, s);
    again = d == 'r' || s == 'r' || ((filling || (turn && q->drive == 2u)) && !beats());
    if (l != '-') line_note(q, l, step);
    step = (step + 1u) % 32u;
}
static int32_t yield = 4096;
static int32_t str_full(void) { return ((str_gain + ((str_gain * surge) >> 12) * 3 / 2) * yield) >> 12; }
static int32_t str_was[4], bass_was[4], line_was[4], str_from, line_from, duck_from, duck;
/* a scene keeps its CS-80 bass dark by line_open; the wave bass has its own darkness, and is whole in FULL. A song says itself */
static int32_t wave_open = 4096;
static void under_draw(uint32_t n)               /* the strings, both kinds, and the bass: the second core's part */
{
    md_clear32(under, 2u * n);
    START(P_BACK);
    if (machine || fat) md_instrument_render_add(&pad, under, n);
    if (!machine || fat) md_instrument_render_add(&back, under, n);
    MD_FAR(shade)(under, str_was, n, str_open + ((((4096 - str_open) * surge) >> 12) * 3 >> 2), str_from, str_full());
    MD_FAR(fade_bus)(under, n, &f_str);
    STOP(P_BACK);
    md_clear32(bass, 2u * n);
    START(P_DRONE);
    if (glide_to[G_DRONE] || glide_at[G_DRONE]) {
        md_instrument_render_add(&drone, bass, n);
        MD_FAR(shade)(bass, bass_was, n, 4096, duck_from, duck);
    }
    if (SCENES[scene].breath) {
        int32_t low_key = nf_active ? 28 : root < 34 ? root : root - 12;   /* 29 to 58 Hz */
        MD_FAR(night_breath_add)(&breath, bass, n, low_key < 0 ? 0 : low_key < 24 ? bell_inc(low_key + 24) >> 2 : bell_inc(low_key + 12) >> 1, SCENES[scene].breath * glide_at[G_DRONE] / 2);
    } else MD_FAR(night_breath_add)(&breath, bass, n, 0, 0);
    MD_FAR(fade_bus)(bass, n, &f_bed);
    md_clear32(seq, 2u * n);
    if ((glide_to[G_LINE] || glide_at[G_LINE]) && (has[LOW] || scene == SONG)) {
        md_instrument_render_add(line_inst(), seq, n);
        MD_FAR(shade)(seq, line_was, n, wave_now ? wave_open : line_open, line_from, line_gain);
        MD_FAR(fade_bus)(seq, n, &f_seq);
    }
    STOP(P_DRONE);
}
static void rest_draw(uint32_t n)                /* the weather and the drums: the first core's, with the lead */
{
    md_clear32(low, 2u * n);
    START(P_SKY);
    md_clear32(dry_rest, 2u * n);
    md_instrument_render_add(&sky, dry_rest, n);
    MD_FAR(fade_bus)(dry_rest, n, &f_wind);
    {
        static uint32_t slides;
        int early = SCENES[scene].start == 2u && part != FULL && !filling, first = early && part == QUIET;   /* an opening begins with little */
        city.rumble = early ? rumble / 3 : rumble;
        if (slides != ask_slide) {               /* two at once, one a good way under the other */
            uint32_t a, b;
            slides = ask_slide;
            a = city_noise(&fall_dice) % 2600u; b = city_noise(&fall_dice);
            city_slide(&city, 1800u + 2u * a, 2u + b % 6u, 9u + b / 64u % 4u, slide_level * 22, (int32_t)(b >> 17));
            city_slide(&city, 950u + a, 2u + b / 8u % 5u, 9u, slide_level * 26, 32768 - (int32_t)(b >> 17));
        }
        MD_FAR(city_snare_add)(&city, low, n);
        MD_FAR(fade_bus)(low, n, &f_snr);
        city.hush = MUTED(C_SWEEP); night.bell_hush = MUTED(C_BELL); night.move_hush = MUTED(C_SWEEP);
        MD_FAR(city_tic_add)(&city, dry_rest, n);
        MD_FAR(city_render_add)(&city, dry_rest, n);
        night.rain = first ? kept_rain / 3 : kept_rain; night.thunder = first ? 0 : kept_thunder; night.glass = first ? 0 : level[MIX_BELL]; night.moves = first ? 0 : slide_level;
        uint8_t now[8];
        for (uint32_t i = 0; i < 8u; i++) now[i] = tones[i];
        night_tick(&night, n, now, root >= 0 ? tone_n : 0, bell_inc);
        MD_FAR(night_render_add)(&night, dry_rest, n);
    }
    STOP(P_SKY);
}
static void render(int32_t *out, uint32_t n)
{
    uint32_t i, away;
    int32_t held = SCENES[scene].held;
    if (n > 256u) return;
    START(P_ALL);
    take_events();
    fades_move();
    glides_move();
    if (smk) {
        int32_t target = strip_target;
        if (strip_pitch || target) {
            md_event_t bend = {.kind = MD_EVENT_BEND, .source = MD_SOURCE_PANEL};
            strip_pitch = smk_slide(strip_pitch, target, n);
            bend.data.value = strip_pitch;
            give(TO_CS, &bend);
        }
    }
    /* About 2.94 semitones/s at 44.1 kHz. Stop at eleven semitones
     * and let the release ring there. The encoder still adds to the fall. */
    static int32_t descent, last_ribbon;
    descent = falling ? descent + (int32_t)n * 35 : 0;   /* Q19 */
    if (descent > (11 << 19)) descent = 11 << 19;
    int32_t pitch = encoder_pitch - (descent >> 11);
    if (pitch < -RIBBON_MAX) pitch = -RIBBON_MAX;
    if (pitch != last_ribbon) {
        md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
        e.data.param.id = MD_CS80_RIBBON;
        e.data.param.value = pitch;
        give(TO_CS, &e);
        last_ribbon = pitch;
    }
    nf_render(n);
    str_from = str_full(); line_from = line_gain; duck_from = duck;
    play_scene(n);
    wave_open = scene == SONG ? line_open : toward(wave_open, part == FULL ? 4096 : line_open, (int32_t)n / 16 + 1);
    {   /* the bass gives way under the big beat, up to 5 dB; all of it under a big stroke on the kettledrum, up to 6 */
        int32_t skin = city.vast.skin >> 9;
        yield = 4096 - (skin > 16384 ? 2048 : skin >> 3);
        duck = (((bass_gain * (4096 - (city.tom >> 9) / 7)) >> 12) * yield) >> 12;
    }
    kit_tick(&kit, &city, n);
    {
        const fade_t *const f[4] = {&f_bell, &f_roll, &f_sweep, &f_reed};
        for (i = 0; i < 4u; i++) { deck_from[i] = f[i]->was << 8; deck_step[i] = FADE_STEP(*f[i], n); }
    }
    away = HB_HOST_HAS(H, c1_wait) && H->c1_run(under_draw, n);
    md_clear32(dry, 2u * n);
    START(P_CS);
    md_instrument_render_add(&cs, dry, n);
    MD_FAR(fade_bus)(dry, n, &f_lead);
    STOP(P_CS);
    rest_draw(n);
    md_clear32(decked, 2u * n);
    MD_FAR(deck_add)(&deck, decked, n, deck_from, deck_step);
    if (!away || H->c1_wait()) under_draw(n);
    START(P_ROOM);
    /* the tape takes the lead, and of the bass and snare what LOW ECHO lets in; the hall takes all but the bass */
    for (i = 0; i < 2u * n; i++) { low[i] += seq[i]; under[i] += low[i] + dry_rest[i] + decked[i]; if (!held) low[i] += bass[i]; }
    /* the backing's master, before either effect: the lead goes round it */
    MD_FAR(fade_bus)(under, n, &f_band); MD_FAR(fade_bus)(low, n, &f_band); MD_FAR(fade_bus)(bass, n, &f_band);
    {
        int32_t r = f_echo.was << 8, s = f_send.was << 8, dr = FADE_STEP(f_echo, n), ds = FADE_STEP(f_send, n);
        for (i = 0; i < 2u * n; i += 2u, r += dr, s += ds) for (uint32_t k = i; k < i + 2u; k++) {
            under[k] += dry[k];
            dry[k] = ((dry[k] * (r >> 8)) >> 12) + ((low[k] * (s >> 8)) >> 12);
        }
    }
    md_effect_process_wet(&echo, dry, repeats, n);
    for (i = 0; i < 2u * n; i++) dry[i] = under[i] + repeats[i];
    md_effect_process_wet(&hall, dry, wet, n);
    {
        int32_t g = f_hall.was << 8, dg = FADE_STEP(f_hall, n);
        for (i = 0; i < 2u * n; i += 2u, g += dg) for (uint32_t k = i; k < i + 2u; k++) out[k] += ((dry[k] + bass[k]) * 3 + ((wet[k] * (g >> 8)) >> 11)) >> 2;
    }
    song_count_add(out, n);
    STOP(P_ROOM);
    for (i = 0; i < MD_CS80_VOICES; i++)
        meter[i] = cs_state.voice[i].active ? (uint8_t)(1 + (cs_state.voice[i].at_eff >> 8)) : 0u;
    STOP(P_ALL);
#ifdef GLIMT_PROF
    p_blocks++;
#endif
}

/* ---- the panel */
/* the background's sounds: ENSEMBLE's string machines, then the CS-80's own strings and choirs by name */
static const char *const CS_BACK[] = {"CS STRING 1", "STRINGS 81", "STRING MACHINE", "SHIMMER CHOIR", "WARM SKY", "SOFT BRASS"};
#define CS_BACKS (sizeof CS_BACK / sizeof CS_BACK[0])
#define BACKS (ENS_N_PRESETS + CS_BACKS)
#define MAGIC 0xA606u
/* One scene as the player has it: the pages' values and the lead's. `own`: the lead's values that are the scene's own
 * (a bit a parameter); the others are as its sound sets them, and 0 here. New values go at the end (memory.h). */
typedef struct { uint16_t own; uint8_t cs[MD_CS80_SETTINGS_BYTES], v[K_KEPT]; pat_t p; uint8_t mix[MIXES]; } take_t;
#define CS_BIT(id) (1u << ((id) - 1u))
#define CS_ALL ((1u << MD_CS80_SETTINGS_BYTES) - 1u)
#define CS_ALWAYS (CS_BIT(MD_CS80_SOUND) | CS_BIT(MD_CS80_LEVEL) | CS_BIT(MD_CS80_TOUCH_BRILL))   /* no sound sets LEVEL; OPEN is lead_open()'s */
#define CS_PLAYER (CS_BIT(MD_CS80_AUTO) | CS_BIT(MD_CS80_VOICE_COUNT) | CS_BIT(MD_CS80_TOUCH))    /* the same in every scene */
/* chosen: automatic is what the player set. A record from when it was on from the start has a 0 here, and is turned off once.
 * lead_ch: the MIDI channel whose every note is the lead's, 1 to 16; 0 none, SPLIT parts them all */
static struct { uint16_t magic; uint8_t octave, automatic : 1, lead_ch : 5, chosen : 1, voices, touch; take_t now; uint16_t song; } kept;   /* song: whose levels SONG's are (memory.h) */
typedef struct { const char *name; uint8_t kind, id; int16_t lo, hi, step; } knob_t;
static const char *const PAGE_NAME[PAGES] = {"PLAY", "TOUCH", "ROOM", "BACK", "SKY", "CITY", "BEAT", "STEPS", "CHORDS", "SETUP", "SONG", "MIX", "PATCH"};
static const knob_t KNOB[PAGES][4] = {
    {{"BRILL", K_CS, MD_CS80_BRILLIANCE, 0, 127, 2}, {"RESO", K_CS, MD_CS80_RESONANCE, 0, 127, 2},
     {"GLIDE", K_CS, MD_CS80_GLIDE, 0, 127, 2}, {"LEVEL", K_CS, MD_CS80_LEVEL, 0, 200, 4}},
    {{"TOUCH", K_CS, MD_CS80_TOUCH, 0, 200, 5}, {"VIBR", K_CS, MD_CS80_VIBRATO, 0, 127, 2},
     {"OPEN", K_CS, MD_CS80_TOUCH_BRILL, 0, 127, 2}, {"BODY", K_CS, MD_CS80_BODY, 0, 127, 2}},
    {{"ECHO", K_ECHO, 0, 0, 100, 3}, {"TIME", K_TIME, 0, 5, 100, 1},
     {"HALL", K_HALL, 0, 0, 100, 2}, {"VOICES", K_CS, MD_CS80_VOICE_COUNT, 1, MD_CS80_VOICES, 1}},
    {{"STRINGS", K_BACK, 0, 0, 200, 5}, {"SOUND", K_SOUND, 0, 0, BACKS - 1, 1},
     {"FAT", K_FAT, 0, 0, 100, 5}, {"BASS", K_DRONE, 0, 0, 200, 5}},
    {{"WIND", K_WIND, 0, 0, 100, 3}, {"RAIN", K_RAIN, 0, 0, 100, 3},
     {"THUNDER", K_THUNDER, 0, 0, 100, 3}, {"COLOUR", K_COLOUR, 0, 0, 100, 3}},
    {{"RUMBLE", K_RUMBLE, 0, 0, 100, 3}, {"SLIDES", K_SLIDES, 0, 0, 100, 3},
     {"SWELL", K_MOVE, 0, 0, 100, 3}, {"LOW ECHO", K_LOW_ECHO, 0, 0, 100, 5}},
    {{"TEMPO", K_TEMPO, 0, 40, 180, 1}, {"DRUM", K_DRUM, 0, 0, 100, 5},
     {"SNARE", K_SNARE, 0, 0, 100, 5}, {"SPLIT", K_SPLIT, 0, 0, 96, 1}},
    {{"LINE", E_LINE, 0, 0, LINES - 1, 1}, {"STEP", E_STEP, 0, 0, 14, 1},
     {"SOUND", K_LOW, 0, 0, MD_CS80_SOUNDS - 1, 1}, {"LEVEL", E_LEVEL, 0, 0, 200, 5}},
    {{"BEATS", E_BEATS, 0, 1, 16, 1}, {"CHORDS", E_COUNT, 0, 0, CHORDS, 1},
     {"TOP", E_TOP, 0, 0, 127, 1}, {"KEY", E_KEY, 0, 0, 127, 1}},
    {{"LEAD CH", E_CH, 0, 0, 16, 1}, {"", E_NONE, 0, 0, 1, 1}, {"", E_NONE, 0, 0, 1, 1}, {"", E_NONE, 0, 0, 1, 1}},
    {{"PART", S_PART, 0, 0, 60, 1}, {"REPEAT", S_LOOP, 0, 0, 1, 1}, {"TEMPO", K_TEMPO, 0, 40, 180, 1}, {"BACKING", M_FIRST + MIX_BAND, 0, 0, 150, 5}},
    {{0}}, {{0}}};                               /* MIX: FADER's row; PATCH: patch_knob() */
/* the rows, in mixer.h's order. A fader reaches from nothing to `hi` */
static const char *const ROW_NAME[4] = {"MAIN", "KIT", "SKY", "FX"};
static const knob_t FADER[CHANNELS] = {
    {"LEAD", K_CS, MD_CS80_LEVEL, 0, 200, 4}, {"STRINGS", K_BACK, 0, 0, 200, 5}, {"SEQ", M_FIRST + MIX_SEQ, 0, 0, 200, 5}, {"HELD", K_DRONE, 0, 0, 200, 5},
    {"DRUMS", K_DRUM, 0, 0, 100, 5}, {"SNARE", K_SNARE, 0, 0, 100, 5}, {"TICK", M_FIRST + MIX_TICK, 0, 0, 100, 5}, {"ROLLS", M_FIRST + MIX_ROLL, 0, 0, 100, 5},
    {"BELLS", M_FIRST + MIX_BELL, 0, 0, 100, 3}, {"SWEEPS", K_SLIDES, 0, 0, 100, 3}, {"WIND", K_WIND, 0, 0, 100, 3}, {"REEDS", M_FIRST + MIX_REED, 0, 0, 100, 3},
    {"ECHO", K_ECHO, 0, 0, 100, 3}, {"HALL", K_HALL, 0, 0, 100, 2}, {"BK ECHO", K_LOW_ECHO, 0, 0, 100, 5}, {"BACKING", M_FIRST + MIX_BAND, 0, 0, 150, 5}};
static ribbon_t ribbon;
static uint32_t page, page_before, drawn = ~0u, t_meter, t_save, dirty, buttons;
static int32_t seen[MD_CS80_RIBBON + 1];
static uint8_t meter_seen[MD_CS80_VOICES];

static int32_t edit_get(uint32_t kind);
static int32_t patch_get(uint32_t id);
static int32_t knob_get(const knob_t *k) { return k->kind == P_FIELD ? patch_get(k->id) : k->kind == S_PART ? (int32_t)song_part : k->kind == S_LOOP ? (int32_t)song_loop : k->kind >= M_FIRST ? kept.now.mix[k->kind - M_FIRST] : k->kind > K_CS ? edit_get(k->kind) : k->kind == K_CS ? shown[k->id] : kept.now.v[k->kind]; }
static void touch(void) { dirty = 1; t_save = H->ms(); }
static panel_t now_p;
static const char *back_name(void)
{
    uint32_t n = kept.now.v[K_SOUND];
    return n < ENS_N_PRESETS ? ENS_PRESETS[n].name : now_p.pick[PART_STR] ? md_cs80_name(now_p.pick[PART_STR] - 1u) : CS_BACK[n - ENS_N_PRESETS];
}
static uint32_t cs_named(const char *name)
{
    for (uint32_t i = 0; i < MD_CS80_SOUNDS; i++) {
        const char *a = md_cs80_name(i), *b = name;
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b) return i;
    }
    return 0;
}
#include "patch_send.h"
/* the picked sound at its level; FAT brings the other kind under it: the CS-80's strings, or the string machine */
static void strings_send(void)                   /* (under a hand: only the levels) */
{
    uint32_t n = kept.now.v[K_SOUND], mine = n < ENS_N_PRESETS;
    int32_t v = kept.now.v[K_BACK], other = v * kept.now.v[K_FAT] / 100, m = mine ? v : other;
    if (mine && n == 6u) m *= 2;                 /* (its breathy choir is a good deal quieter than its strings) */
    if (!by_hand) param(TO_PAD, MD_ENSEMBLE_PRESET, mine ? (int32_t)n : 0);
    level_param(TO_PAD, MD_ENSEMBLE_LEVEL, m > 200 ? 200 : m);
    if (!by_hand) { param(TO_BACK, MD_CS80_SOUND, (int32_t)part_sound(PART_STR)); part_send(PART_STR); }
    level_param(TO_BACK, MD_CS80_LEVEL, mine ? other : v);
    machine = (int32_t)mine;
    fat = kept.now.v[K_FAT];
}
static uint32_t t_say;
static const char *say;                          /* the bottom line says it for two seconds */
static void say_it(const char *s) { say = s; t_say = H->ms(); drawn = ~0u; }
static void part_first(void) { part_hand = 0; part_ask = SCENES[kept.now.v[K_SCENE]].start ? QUIET : FULL; }
static uint8_t mix_was(const take_t *t, uint32_t i, uint32_t held)   /* mix[i] as it was before it was its own: another value moved it */
{
    switch (i) {
    case MIX_SEQ: return held ? t->v[K_DRONE] ? 130 : 0 : t->v[K_DRONE];
    case MIX_TICK: return t->v[K_SNARE];
    case MIX_ROLL: return t->v[K_DRUM];
    case MIX_BELL: return t->v[K_SLIDES];
    case MIX_BAND: return 100;
    default: return 0;
    }
}
static void mix_send(uint32_t i)
{
    level[i] = kept.now.mix[i];
    if (i == MIX_SEQ) level_param(TO_LINE, MD_CS80_LEVEL, level[i]);
}
static void kept_send(uint32_t k)                /* one of the kept values to what it moves */
{
    int32_t v = kept.now.v[k];
    switch (k) {
    case K_BACK: case K_FAT: case K_SOUND: strings_send(); break;
    case K_DRONE: level_param(TO_DRONE, MD_CS80_LEVEL, v); break;
    case K_SPLIT: split = (uint32_t)v; if (!v) chord_off(); break;
    case K_ECHO: echo_level = v; break;
    case K_TIME: param(TO_ECHO, MD_ECHO_TIME, v * 10); break;
    case K_HALL: hall_level = v; break;
    case K_WIND: param(TO_SKY, MD_FX_WIND, v); break;
    case K_RAIN: kept_rain = v; break;
    case K_THUNDER: kept_thunder = v; break;
    case K_RUMBLE: rumble = v; break;
    case K_SLIDES: slide_level = v; break;
    case K_DRUM: boom_level = v; break;
    case K_SNARE: snare_level = v; break;
    case K_TEMPO: tempo = v; break;
    case K_LOW_ECHO: low_echo = v; break;
    case K_LOW: {
        param(TO_DRONE, MD_CS80_SOUND, (int32_t)part_sound(PART_HELD));
        part_send(PART_HELD);
        wave_want = v == (int32_t)WAVE_BASS;
        if (!wave_want) param(TO_LINE, MD_CS80_SOUND, v);
        part_send(PART_SEQ);
        kept_send(K_DRONE);
        mix_send(MIX_SEQ);
        break;
    }
    case K_SCENE:
        kit_reset++;
        drum_bank = smk && v == NIGHT_FALL;
        scene = (uint32_t)v;
        chord_new = root >= 0;
        param(TO_BACK, MD_CS80_VOICE_COUNT, v == SONG ? 5 : 4);
        param(TO_HALL, MD_REVERB_SIZE, v == NIGHT_FALL ? 98 : 85);
        param(TO_ECHO, MD_ECHO_FEEDBACK, v == NIGHT_FALL ? 58 : 45);
        break;
    case K_COLOUR: param(TO_SKY, MD_FX_WIND_COLOUR, v); break;
    default: break;
    }
}
/* slides and booms far apart, the drone's swell; and the drone itself, once a chord is in. (night.h has the weather.) */
static uint32_t dice = 0x1D872B41u, t_slide, t_boom, t_swell, swell;
static uint32_t roll(uint32_t n) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return dice % n; }
static void weather(uint32_t now)
{
    if (kept.now.v[K_SCENE] == SONG) t_slide = t_boom = now + 5000u;   /* a song has its own */
    if (chord_new && now - t_chord >= 40u) {
        uint32_t low = 128u;
        uint32_t m = 0;
        chord_new = 0;
        for (uint32_t k = 1; k < 128u && m < 8u; k++) for (uint32_t i = 0; i < PLACES; i++) if (chord[i] == k + 1u) { tones[m++] = (uint8_t)k; break; }
        tone_n = (uint8_t)m;
        for (uint32_t i = 0; i < PLACES; i++) if (chord[i] && chord[i] - 1u < low) low = chord[i] - 1u;
        if (low < 128u) { while (low >= 40u) low -= 12u; while (low < 28u) low += 12u; drone_to((int32_t)low); }
    }
    if (!kept.now.v[K_SLIDES]) t_slide = now + 3000u;
    else if ((int32_t)(now - t_slide) >= 0) { ask_slide++; t_slide = now + 16000u + roll(20000u); }
    if (!kept.now.v[K_DRUM] || has[DRUM]) t_boom = now + 5000u;
    else if (SCENES[scene].start && part != FULL) t_boom = now + 30000u;
    else if (root >= 0 && (int32_t)(now - t_boom) >= 0) { ask_build = 1800u; ask_boom++; t_boom = now + 24000u + roll(30000u); }
    if (now - t_swell >= 50u) {                  /* the drone opens and closes, seven to ten seconds a swell */
        md_event_t e = {.kind = MD_EVENT_PRESSURE, .source = MD_SOURCE_PANEL};
        t_swell = now;
        swell += 25000000u + (city_sine(swell / 5u) >> 2) * 600u;
        e.data.value = ((city_sine(swell) + 32768) >> 9) * kept.now.v[K_MOVE] / 100;
        if (droning || loop_at) (void)put(TO_DRONE, &e, 64u);
    }
}
/* OPEN a lead starts with: CS-1's brasses and flute, and the voice, hardly change under a lean without it */
static uint32_t lead_open(uint32_t sound) { return sound == 0u || sound == 5u || sound == 38u ? 127u : sound == 60u ? 90u : sound == 73u ? 50u : 0u; }
static void cs_param(uint32_t id, int32_t v)
{
    if (id == MD_CS80_LEVEL) level_param(TO_CS, id, v); else param(TO_CS, id, v);
    shown[id] = v;                               /* (render() writes them all again once it has it) */
    if (id == MD_CS80_AUTO) kept.automatic = v != 0;
    else if (id == MD_CS80_VOICE_COUNT) kept.voices = (uint8_t)v;
    else if (id == MD_CS80_TOUCH) kept.touch = (uint8_t)v;
    else {
        if (id == MD_CS80_SOUND) lead_fold();
        if (id == MD_CS80_SOUND) for (uint32_t i = 1; i <= MD_CS80_SETTINGS_BYTES; i++)
            if (!(CS_ALWAYS & CS_BIT(i))) { kept.now.own &= (uint16_t)~CS_BIT(i); kept.now.cs[i - 1] = 0; }
        kept.now.own |= (uint16_t)CS_BIT(id);
        kept.now.cs[id - 1] = (uint8_t)v;
        if (id == MD_CS80_SOUND) cs_param(MD_CS80_TOUCH_BRILL, (int32_t)lead_open((uint32_t)v));
        if (id == MD_CS80_SOUND || audition) part_send(PART_LEAD);
        else if (stage_on[PART_LEAD] && id != MD_CS80_LEVEL) stage(PART_LEAD, PART_LEAD);   /* (one that waits there would come after this value, with the one before) */
    }
    touch();
}
static uint16_t song_id(void) { return songs[song_next].size ? (uint16_t)songs[song_next].sum : 0; }
static void save(void)
{
    kept.magic = MAGIC;
    kept.song = song_id();
    H->save(&kept, sizeof kept);
    dirty = 0;
}
/* ---- the faders of the row in hand. One that is not where the level is does nothing until it comes to it: no jumps */
static uint32_t row;
static int8_t fader_at[4] = {-1, -1, -1, -1};    /* where each stands, 0 to 127; -1: not moved yet */
static uint32_t fader_caught;                    /* a bit a fader */
#include "edit.h"
#include "song_ui.h"
#include "memory.h"
#include "patch_ui.h"
static void scene_load(uint32_t n)
{
    patch_yours();
    mine[kept.now.v[K_SCENE]] = kept.now; mine_p[kept.now.v[K_SCENE]] = now_p;
    kept.now = mine[n]; now_p = mine_p[n];
    falling = 0;
    accompany = 0;
    if (n == NIGHT_FALL) { latch = 0; sustain_to(); }
    if (n == SONG) { edit_end(); chord_off(); chord_new = fingers = 0; for (uint32_t i = 0; i < PLACES; i++) if (down[i] == 2u) down[i] = 0; if (EDITING) page = PG_BEAT; }
    else if (page == PG_SONG) page = PG_BEAT;
    part_first();
    say = 0;
    edit_start();
    muted = 0;
    fader_caught = 0;
    take_send();
    patch_scene();
}
#include "upload.h"
static uint8_t note_ch[128];                     /* the channel each MIDI note last came on */
static uint32_t heard;                           /* the channel the last MIDI note came on, 1 to 16; 0 none yet */
/* The channels a pressure has come on: that keyboard senses, so its notes open by the hand alone. The automatic after-touch
 * opened them nearly as far by itself, and a lean was not to be heard (channel pressure and MPE never stopped it). */
static uint32_t feels;
static void felt(uint32_t st)
{
    uint32_t bit = 1u << (st & 15u);
    if (feels & bit) return;
    feels |= bit;
    for (uint32_t i = AT_MIDI; i < PLACES; i++)  /* what is held already: the hand's from now */
        if ((i < AT_PLAY || i >= AT_LEAD) && down[i] == 1u && note_ch[(i - AT_MIDI) % 128u] == (st & 15u)) moved[i / 32u] |= 1u << i % 32u;
}
static uint32_t is_lead(uint32_t st) { return kept.lead_ch && (st & 15u) + 1u == kept.lead_ch; }
static uint32_t midi_place(uint32_t st, uint32_t d1) { return (is_lead(st) ? AT_LEAD : AT_MIDI) + d1; }
static void lead_ch_to(int32_t v, int32_t way)
{
    v = v < 0 ? 0 : v > 16 ? 16 : v;
    if (smk && v == 1) v = way > 0 ? 2 : 0;      /* (an SMK-37's outer keys come as channel 1) */
    if ((uint32_t)v == kept.lead_ch) return;
    for (uint32_t i = AT_MIDI; i < PLACES; i++) {   /* a held key's end would look for it at another place */
        if (i >= AT_PLAY && i < AT_LEAD) continue;
        if (down[i] == 2u) finish(i); else if (down[i] || waiting[i]) end(i);
    }
    kept.lead_ch = (uint8_t)v & 31u;
    touch();
    drawn = ~0u;
}
static const knob_t *knob(uint32_t i)            /* the page's knob i */
{
    if (page == PG_MIX) return &FADER[4u * row + i];
    if (page == PG_PATCH) return patch_knob(i);
    /* one bass in the scene, and it is the line: BASS is its level, as it always was */
    if (page == PG_BACK && KNOB[page][i].kind == K_DRONE && !SCENES[kept.now.v[K_SCENE]].held && has[LOW]) return &FADER[C_SEQ];
    return &KNOB[page][i];
}
static void level_to(const knob_t *k, int32_t v) /* a level under a hand */
{
    by_hand = 1;
    if (k->kind == K_CS) cs_param(k->id, v);
    else if (k->kind >= M_FIRST) { kept.now.mix[k->kind - M_FIRST] = (uint8_t)v; mix_send(k->kind - M_FIRST); }
    else { kept.now.v[k->kind] = (uint8_t)v; kept_send(k->kind); }
    by_hand = 0;
    touch();
    drawn = ~0u;
}
static void row_to(uint32_t r) { row = r & 3u; fader_caught = 0; drawn = ~0u; }
static void fader_move(uint32_t i, int32_t at)
{
    const knob_t *k = &FADER[4u * row + i];
    int32_t was = fader_at[i], now = (knob_get(k) * 127 + k->hi / 2) / k->hi;
    fader_at[i] = (int8_t)at;
    drawn = ~0u;
    if (now > 127) now = 127;
    if (!(fader_caught >> i & 1u) && !(at >= now - 2 && at <= now + 2) && !(was >= 0 && (was - now) * (at - now) <= 0)) return;
    fader_caught |= 1u << i;
    level_to(k, (at * k->hi + 63) / 127);
}
static void mute(uint32_t i) { muted ^= 1u << (4u * row + i); drawn = ~0u; }
static void knob_turn(uint32_t i, int32_t clicks)
{
    const knob_t *k = knob(i);
    if (k->kind == E_NONE) return;
    if (k->kind == S_PART) { song_part_to(clicks); return; }
    if (k->kind == S_LOOP) { song_loop = clicks > 0; drawn = ~0u; return; }
    if (k->kind == E_CH) { lead_ch_to((int32_t)kept.lead_ch + clicks, clicks); return; }
    if (k->kind == P_FIELD) { patch_turn(k, clicks); return; }
    if (k->kind > K_CS && k->kind < M_FIRST) { edit_turn(k, clicks); return; }
    int32_t v = knob_get(k) + clicks * k->step;
    v = k->kind == K_LOW ? low_turn(knob_get(k), clicks) : v < k->lo ? k->lo : v > k->hi ? k->hi : v;
    if (k->kind == K_SOUND && (v >= (int32_t)ENS_N_PRESETS || knob_get(k) >= (int32_t)ENS_N_PRESETS)) now_p.pick[PART_STR] = 0;   /* (a pick of PATCH's goes: this is a new one. Under another string machine it stays) */
    fader_caught = 0;                            /* (what it moved may be a fader's) */
    if (k >= FADER && k < FADER + CHANNELS) { level_to(k, v); return; }
    if (k->kind == K_BACK || k->kind == K_FAT || k->kind == K_DRONE || k->kind >= M_FIRST || (k->kind == K_CS && k->id == MD_CS80_LEVEL)) { level_to(k, v); return; }
    switch (k->kind) {
    case K_CS: cs_param(k->id, v); break;
    default: kept.now.v[k->kind] = (uint8_t)v; kept_send(k->kind); break;
    }
    touch();
    drawn = ~0u;
}
static int32_t key0(void) { return 53 + 12 * ((int32_t)kept.octave - 2); }
static uint8_t key_note[27];                     /* what each key plays: its end and its pressure go out on that */
static void key(uint32_t k, uint32_t velocity)
{
    uint32_t senses = velocity && !smk && HB_HOST_HAS(H, sense_keys) && (H->sense_keys() >> k & 1u);
    uint32_t v = velocity ? velocity : 100u, note = hb_key_note(H, (uint32_t)(key0() + (int32_t)k), k, v);
    if (note > 127u) return;                     /* (PLAY's arpeggio has the key) */
    begin(AT_KEYS + k, note, v, senses);
    key_note[k] = (uint8_t)note;
    H->midi_send(0x90u, note, v);
    H->led(HB_LED_KEY(k), 1);
}
PATCH_FN static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    (void)song_running();
    if (page != PG_PATCH) patch_yours();         /* (before another page's knob turns what it would put back) */
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN:
        if (id >= 27u) return;
        if (edit_key(id)) return;
        key(id, arg > 0 ? (uint32_t)arg : 0u);
        return;
    case HB_EV_KEY_UP:
        if (id >= 27u) return;
        if (down[AT_KEYS + id]) H->midi_send(0x80u, key_note[id], 0);
        finish(AT_KEYS + id);
        if (!by_key) H->led(HB_LED_KEY(id), 0);
        return;
    case HB_EV_KEY_PRESSURE:                     /* this key's, on this key's note */
        if (id >= 27u || !down[AT_KEYS + id]) return;
        press(AT_KEYS + id, (uint32_t)arg);
        H->midi_send(0xA0u, key_note[id], (uint32_t)arg);
        return;
    case HB_EV_BTN_UP:
        buttons &= ~(1u << id % 32u);
        if (id == HB_BTN_SEL && page == PG_CITY) edit_end();
        return;
    case HB_EV_BTN_DOWN:
        buttons |= 1u << id % 32u;
        if ((id == HB_BTN_OCT_DOWN && buttons >> HB_BTN_OCT_UP & 1u) || (id == HB_BTN_OCT_UP && buttons >> HB_BTN_OCT_DOWN & 1u)) all_off();
        else if (by_key && (id == HB_BTN_OCT_DOWN || id == HB_BTN_OCT_UP)) { cursor = cursor % 16u + (id == HB_BTN_OCT_UP ? 16u : 0u); key_lamps(); }
        else if (id == HB_BTN_OCT_DOWN && kept.octave) { kept.octave--; touch(); }
        else if (id == HB_BTN_OCT_UP && kept.octave < 4u) { kept.octave++; touch(); }
        else if (smk && id == HB_BTN_KNOB_BANK) {
            drum_bank ^= 1u;
            kit_reset++;
        }
        else if (id == HB_BTN_PLAY && buttons >> HB_BTN_SEL & 1u) { page = page_before; latch ^= 1u; sustain_to(); }   /* HOLD, as on CS-1 */
        else if (id == HB_BTN_PLAY && kept.now.v[K_SCENE] == SONG && !song_ui()) say_it("NO SONG YET");
        else if (id == HB_BTN_PLAY && kept.now.v[K_SCENE] != NIGHT_FALL && kept.now.v[K_SCENE] != SONG && !accompany && !kept.now.p.ch[0].beats) say_it("NO CHORDS YET");
        else if (id == HB_BTN_PLAY) {            /* the scene plays its own chords; the whole keyboard is the lead's */
            if (chording) edit_end();
            chord_off();
            chord_new = fingers = 0;
            for (uint32_t i = 0; i < PLACES; i++) if (down[i] == 2u) down[i] = 0;
            if (!accompany) { part_first(); loop_ask++; }
            accompany ^= 1u;
        }
        else if (id == HB_BTN_SEQ && kept.now.v[K_SCENE] == SONG) song_loop ^= 1u;
        else if (smk && (id == HB_BTN_LEFT || id == HB_BTN_RIGHT) && page == PG_PATCH) patch_layer();
        else if (smk && (id == HB_BTN_LEFT || id == HB_BTN_RIGHT)) { if (kept.now.v[K_SCENE] == SONG) song_part_to(id == HB_BTN_RIGHT ? 1 : -1); }
        else if (id == HB_BTN_SEQ) { part_ask = (part_ask + 1u) % 3u; part_hand = 1; }   /* the next part, on the bar */
        else if (buttons >> HB_BTN_SEL & 1u && id == HB_BTN_ARP) { page = page_before; if (page == PG_PATCH) patch_clear(); else edit_clear(); }
        else if (buttons >> HB_BTN_SEL & 1u && id == HB_BTN_REC) { page = page_before; if (page == PG_PATCH) patch_undo(); else edit_undo(); }
        else if (id == HB_BTN_REC && EDITING) edit_rec();
        else if (id == HB_BTN_REC && page == PG_PATCH) patch_compare();
        else if (id == HB_BTN_ARP && kept.now.v[K_SCENE] == SONG) page = page == PG_BEAT ? PG_SONG : PG_BEAT;
        else if (id == HB_BTN_ARP) { edit_end(); edit_page(); }
        else if (id == HB_BTN_EDIT) { page = page == PG_PLAY ? PG_PATCH : page == PG_PATCH ? PG_SETUP : PG_PLAY; if (page == PG_PATCH) patch_part_to(0); }
        else if (id == HB_BTN_LFO) { if (page == PG_TOUCH) cs_param(MD_CS80_AUTO, !shown[MD_CS80_AUTO]); page = PG_TOUCH; }   /* again: the automatic after-touch */
        else if (id == HB_BTN_FX) page = PG_ROOM;
        else if (id == HB_BTN_ENV) page = PG_BACK;
        else if (id == HB_BTN_GLO) {             /* SKY, then the mix, a row a press, and round */
            if (page == PG_SKY) { page = PG_MIX; row_to(0); }
            else if (page == PG_MIX && row < 3u) row_to(row + 1u);
            else page = PG_SKY;
        }
        else if (smk && id == HB_BTN_FADER_BANK) { if (page == PG_MIX) row_to(row + 1u); page = PG_MIX; }   /* shows the row, then goes on */
        else if (id == HB_BTN_SEL) { page_before = page; page = PG_CITY; }
        else if (id == HB_BTN_SAVE && buttons >> HB_BTN_SEL & 1u) { page = page_before; scene_back(); }
        else if (id == HB_BTN_SAVE) save_all();
        else if (id == HB_BTN_REC) {
            if (kept.now.v[K_SCENE] != NIGHT_FALL) ask_boom++;
            else if (falling) falling = 0;
            else for (uint32_t i = 0; i < PLACES; i++)
                if (down[i] == 1u || waiting[i]) { falling = 1; break; }
        }
        if (!EDITING && id != HB_BTN_SEL) edit_end();
        drawn = ~0u;
        return;
    case HB_EV_ENC:
        if (id == HB_ENC_SELECT && EDITING) edit_cursor(arg);
        else if (id == HB_ENC_SELECT && page == PG_PATCH) patch_row_to(arg);
        else if (id == HB_ENC_ALGORITHM && page == PG_PATCH) patch_part_to(arg);
        else if (id == HB_ENC_PRESETS && page == PG_PATCH) patch_pick(arg);
        else if (id == HB_ENC_SELECT) ribbon_turn(&ribbon, arg, H->ms());
        else if (id == HB_ENC_ALGORITHM) scene_load((uint32_t)((int32_t)(kept.now.v[K_SCENE] + SCENE_N * 64u) + arg) % SCENE_N);
        else if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) knob_turn(id - HB_ENC_KNOB1, arg);
        else if (id == HB_ENC_PRESETS)
            cs_param(MD_CS80_SOUND, (shown[MD_CS80_SOUND] + arg % (int32_t)MD_CS80_SOUNDS + (int32_t)MD_CS80_SOUNDS) % (int32_t)MD_CS80_SOUNDS);
        return;
    default: return;
    }
}
static void midi_now(uint32_t st, uint32_t d1, uint32_t d2)
{
    d1 &= 127u; d2 &= 127u;
    /* Dock PADS = NOTES. Consume both edges before the keyboard split. */
    if (smk && (st == 0x99u || st == 0x89u) && d1 >= 36 && d1 <= 51) {
        int hit_pad = st == 0x99u && d2;
        if (d1 < 40 && page == PG_MIX) { if (hit_pad) mute(d1 - 36); }
        else if (d1 < 44) {
            if (hit_pad && drum_bank) {
                md_event_t e = {.kind = MD_EVENT_NOTE_ON, .source = MD_SOURCE_PANEL, .token = kit_reset};
                e.data.note.key = (uint8_t)(d1 - 36);
                e.data.note.velocity = (uint8_t)d2;
                (void)put(TO_KIT, &e, 48u);    /* one-shots, keep space for key releases */
            } else if (hit_pad && d1 - 36 < SCENE_N) scene_load(d1 - 36);
        } else {
            smk_finger(&strip, (uint8_t)(d1 - 44), hit_pad);
            strip_target = smk_target(&strip);
        }
        return;
    }
    switch (st & 0xF0u) {
    case 0x90u:
        if (d2) {
            if (heard != (st & 15u) + 1u) { heard = (st & 15u) + 1u; if (page == PG_SETUP) drawn = ~0u; }
            note_ch[d1] = (uint8_t)(st & 15u);
            begin(midi_place(st, d1), d1, d2, feels >> (st & 15u) & 1u);
            return;
        }   /* (its first pressure says a hand is there) */
        finish(midi_place(st, d1)); return;
    case 0x80u: finish(midi_place(st, d1)); return;
    case 0xA0u: felt(st); press(midi_place(st, d1), d2); return;
    case 0xD0u: felt(st); if (!kept.lead_ch || is_lead(st)) press_all(d1); return;   /* (not from the keyboard that plays the chords) */
    case 0xE0u: {
        if (smk) {
            strip.wheel = smk_wheel((int32_t)(d2 << 7 | d1) - 8192);
            strip_target = smk_target(&strip);
            return;
        }
        md_event_t e = {.kind = MD_EVENT_BEND, .source = MD_SOURCE_PANEL};
        e.data.value = ((int32_t)(d2 << 7 | d1) - 8192) * 16;         /* two semitones either way, Q16 */
        (void)put(TO_CS, &e, 48u);
        return;
    }
    case 0xC0u: if (d1 < MD_CS80_SOUNDS) { patch_yours(); cs_param(MD_CS80_SOUND, (int32_t)d1); } return;
    case 0xB0u:
        if (d1 == 1u || (smk && d1 == 11u)) press_all(d2);
        else if (smk && d1 >= 70 && d1 <= 73) fader_move(d1 - 70, (int32_t)d2);
        else if (d1 == 64u) { pedal = d2 >= 64u; sustain_to(); }
        else if (d1 == 120u || d1 == 123u) all_off();
        return;
    default: return;
    }
}

/* HB_F_DRAW_MIDI: MIDI comes within draw() too, while the host waits for the screen, so a redraw holds no note up.
 * What changes more than the sound waits here for the draw's end, in order (midi_waits). */
static uint8_t drawing, held_midi[32][3];
static uint32_t n_held_midi, held_midi_lost;
/* the pads (scenes, mutes, the ribbon), and everything while the keys write a chord into the pattern */
static int midi_waits(uint32_t st, uint32_t d1, uint32_t d2)
{
    (void)d2;
    return chording || (smk && (st == 0x99u || st == 0x89u) && d1 >= 36 && d1 <= 51);
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (drawing && midi_waits(st, d1 & 127u, d2 & 127u)) {
        if (n_held_midi < sizeof held_midi / sizeof held_midi[0]) {
            uint8_t *h = held_midi[n_held_midi++];
            h[0] = (uint8_t)st; h[1] = (uint8_t)d1; h[2] = (uint8_t)d2;
        } else held_midi_lost = 1;
        return;
    }
    midi_now(st, d1, d2);
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { midi((vel ? 0x90u : 0x80u) | (ch & 15u), key, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | (ch & 15u), num, val); }
static void play_key(uint32_t n, uint32_t vel)   /* the dock's PLAY: a note as a key plays one */
{
    n &= 127u;
    if (vel) begin(AT_PLAY + n, n, vel, 0); else finish(AT_PLAY + n);
    H->midi_send(vel ? 0x90u : 0x80u, n, vel);
}

/* ---- the screen */
#define C_BLACK HB_RGB(8, 8, 14)
#define C_TEXT HB_RGB(236, 226, 204)
#define C_DIM HB_RGB(58, 56, 72)
#define C_GREY HB_RGB(140, 136, 150)
#define C_GOLD HB_RGB(240, 176, 72)
static char *number(char *p, int32_t v)
{
    char t[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *p++ = '-';
    do { t[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static const char *setup_hint(void)              /* which channel a keyboard is on: play it and see */
{
    static char t[32];
    if (!heard) return "PLAY A MIDI KEY";
    (void)number(word(t, "LAST KEY: CH "), (int32_t)heard);
    return t;
}
static const char *hint_text(void)
{
    return say ? say : page == PG_SETUP ? setup_hint() : page == PG_PATCH ? patch_hint() : EDITING ? edit_hint() : kept.now.v[K_SCENE] == SONG && page != PG_TOUCH && (song_show || page != PG_BACK) ? song_hint() : kept.now.v[K_SCENE] == NIGHT_FALL && page != PG_TOUCH ? nf_hint() :
        page == PG_BACK ? back_name() : page == PG_TOUCH ? (shown[MD_CS80_AUTO] ? "LFO: AUTO ON" : "LFO: AUTO OFF") :
        latch ? "HOLD ON" : scene_name(kept.now.v[K_SCENE]);
}
static void hint_draw(void)                      /* the bottom line */
{
    H->fill(0, 212, 240, 28, C_BLACK);
    H->text(4, 216, 232, 0, hint_text(), say || latch || accompany ? C_GOLD : C_GREY, 1);
}
static void draw_page(void)
{
    char t[16];
    H->fill(0, 0, 240, 28, C_BLACK);
    H->text(6, 6, 60, 0, unsaved() ? "GLIMT *" : "GLIMT", C_GOLD, 0);
    if (smk) {
        H->text(106, 6, 42, 0, drum_bank ? "DRUM" : "SCN", drum_bank ? C_GOLD : C_GREY, 1);
        H->led(HB_LED_XBTN(HB_BTN_KNOB_BANK), drum_bank);
        for (uint32_t i = 0; i < 8; i++) {
            uint32_t light = drum_bank ? (i < 3 || i == KIT_DOUBLE ? 1u : 2u) :
                (i == kept.now.v[K_SCENE] ? 1u : 0u);
            H->led(HB_LED_PAD(8 + i), light);
        }
    }
    H->text(150, 6, 84, 0, page == PG_MIX ? ROW_NAME[row] : PAGE_NAME[page], page == PG_MIX ? C_GOLD : C_GREY, 2);
    H->fill(0, 28, 240, 34, C_BLACK);
    H->text(4, 34, 232, 0, page == PG_PATCH ? patch_title() : md_cs80_name((uint32_t)shown[MD_CS80_SOUND]), C_TEXT, 1);
    for (uint32_t k = 0; k < 4u; k++) {
        const knob_t *q = knob(k);
        int32_t x = 4 + 59 * (int32_t)k, v = knob_get(q), w = edit_bar(q, v);
        H->fill(x, 156, 56, 52, C_BLACK);
        if (q->kind == E_NONE) continue;
        H->text(x, 156, 56, 0, q->name, C_GREY, 1);
        if (page == PG_MIX && muted >> (4u * row + k) & 1u) (void)word(t, "MUTE");
        else if (q->kind == P_FIELD) patch_text(t, q->id, v);
        else if (q->kind == K_LOW) (void)word(t, v == (int32_t)WAVE_BASS ? "WAVE" : (number(t, v), t));
        else if ((q->kind > K_CS && q->kind < M_FIRST) || (page == PG_STEPS && k == 2u)) edit_text(t, q->kind, v); else (void)number(t, v);
        H->text(x, 178, 56, 0, t, C_TEXT, 1);
        H->fill(x + 2, 202, 52, 4, C_DIM);
        H->fill(x + 2, 202, w, 4, C_GOLD);
    }
    hint_draw();
    H->text(smk ? 56 : 100, 6, smk ? 48 : 56, 0, kept.now.v[K_SCENE] == SONG ? (song_loop ? "LOOP" : "ONCE") : part_ask == QUIET ? "QUIET" : part_ask == BUILD ? "BUILD" : "FULL", C_GREY, 1);
    if (drum_bank) {
        for (uint32_t i = 0; i < 8; i++)
            H->text(4 + 29 * (int32_t)i, 132, 28, 0, kit_labels[i], C_GOLD, 1);
    }
    H->led(HB_BTN_REC, by_key || chording);
    H->led(HB_BTN_SEQ, kept.now.v[K_SCENE] == SONG ? song_loop : part_ask == FULL);
    H->led(HB_BTN_PLAY, latch || accompany);
}
/* the row's levels, and where a fader stands that has not come to its level yet */
static void mix_draw(int32_t span)
{
    for (uint32_t k = 0; k < 4u; k++) {
        const knob_t *q = &FADER[4u * row + k];
        int32_t x = 8 + 59 * (int32_t)k, h = knob_get(q) * span / q->hi;
        if (h > span) h = span;
        H->cv_rect(x, 4, 48, span + 2, C_DIM);
        H->cv_rect(x + 1, 5, 46, span, C_BLACK);
        H->cv_rect(x + 1, 5 + span - h, 46, h, muted >> (4u * row + k) & 1u ? C_DIM : C_GOLD);
        if (smk && fader_at[k] >= 0 && !(fader_caught >> k & 1u)) H->cv_rect(x + 1, 3 + span - fader_at[k] * (span - 2) / 127, 46, 2, C_TEXT);
    }
}
/* a column a voice: how hard its key is leaned on (or how far the curve has taken it) */
static void draw_meter(void)
{
    int32_t span = drum_bank ? 56 : 74;
    H->cv_begin(240, span + 10, C_BLACK);
    if (page == PG_MIX) { mix_draw(span); H->cv_blit(0, 66); return; }
    if (EDITING) { edit_draw(span + 10); H->cv_blit(0, 66); return; }
    if (page == PG_PATCH) { patch_draw(span + 10); H->cv_blit(0, 66); return; }
    for (uint32_t i = 0; i < MD_CS80_VOICES; i++) {
        int32_t x = 6 + 29 * (int32_t)i, h = meter_seen[i] ? (meter_seen[i] - 1) * span / 127 : 0;
        H->cv_rect(x, 4, 24, span + 2, C_DIM);
        H->cv_rect(x + 1, 5, 22, span, C_BLACK);
        if (meter_seen[i]) { H->cv_rect(x + 1, span + 5 - h, 22, h, C_GOLD); H->cv_rect(x + 1, span + 3, 22, 2, C_TEXT); }
    }
    H->cv_blit(0, 66);
}
static void draw_all(uint32_t full)
{
    uint32_t i, now = H->ms(), change = 0;
    ribbon_spring(&ribbon, now);
    patch_watch();
    weather(now);
    encoder_pitch = ribbon.pos;
    hb_key0(H, key0());
    if (full) { H->fill(0, 0, 240, 240, C_BLACK); drawn = ~0u; change = 1; }
    for (i = 1; i < MD_CS80_RIBBON; i++) if (seen[i] != shown[i]) { seen[i] = shown[i]; drawn = ~0u; }
    static uint32_t shown_tick;
    (void)song_running();
    if (kept.now.v[K_SCENE] == SONG && drawn == page && !say) {   /* the count, the beats and the cues: only their line */
        static char was[48];
        const char *h = hint_text();
        uint32_t k = 0;
        while (h[k] && h[k] == was[k]) k++;
        if (h[k] != was[k]) { for (k = 0; k < 47u && h[k]; k++) was[k] = h[k]; was[k] = 0; hint_draw(); }
    }
    if (nf_tick != shown_tick) { shown_tick = nf_tick; drawn = ~0u; }
    if (say && now - t_say >= 2000u) { say = 0; drawn = ~0u; }
    static uint32_t step_seen;
    if (EDITING && step_seen != (step_now | loop_at << 8)) { step_seen = step_now | loop_at << 8; change = 1; }
    if (drawn != page) { drawn = page; draw_page(); change = 1; }   /* (before: MIDI meanwhile may ask for another) */
    if (now - t_meter >= 40u) {
        t_meter = now;
        for (i = 0; i < MD_CS80_VOICES; i++) if (meter_seen[i] != meter[i]) { meter_seen[i] = meter[i]; change = 1; }
    }
    if (change) draw_meter();
    if (dirty && !comparing && now - t_save > 2000u) { save(); drawn = ~0u; }
#ifdef GLIMT_PROF
    {
        static uint32_t next;
        if (now - next >= 1000u && p_blocks) {
            static const char *const NAME[P_N] = {" cs ", " back ", " drone ", " sky ", " room ", " all "};
            uint32_t s[P_N], m[P_N], b = p_blocks, voices_on = 0;
            char line[128], *p = line;
            for (i = 0; i < P_N; i++) { s[i] = p_sum[i]; m[i] = p_max[i]; p_sum[i] = p_max[i] = 0; }
            p_blocks = 0;
            next = now;
            for (i = 0; i < MD_CS80_VOICES; i++) voices_on += meter[i] != 0;
            *p++ = 'P'; *p++ = ' '; p = number(p, (int32_t)voices_on);
            for (i = 0; i < P_N; i++) {          /* (24 MHz ticks: a block is 139320) */
                const char *q = NAME[i];
                while (*q) *p++ = *q++;
                p = number(p, (int32_t)(s[i] / b * 100u / 13932u)); *p++ = '/';
                p = number(p, (int32_t)(m[i] * 100u / 13932u));
            }
            H->log(line);
        }
    }
#endif
}

static void set(md_instrument_t *x, uint32_t id, int32_t v)   /* before the audio runs */
{
    md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
    e.data.param.id = (md_param_id_t)id;
    e.data.param.value = v;
    (void)md_instrument_event(x, &e);
}
PATCH_FN static int init(const hb_host_t *h)
{
    H = h;
    smk = HB_HOST_HAS(H, board) && H->board == HB_BOARD_SMK37;
    if (md_instrument_init(&cs, &MD_CS80, &cs_state, sizeof cs_state, MD_SAMPLE_RATE) ||
        md_instrument_init(&back, &MD_CS80, &back_state, sizeof back_state, MD_SAMPLE_RATE) ||
        md_instrument_init(&line, &MD_CS80, &line_state, sizeof line_state, MD_SAMPLE_RATE) ||
        md_instrument_init(&wave, &MD_WAVE_BASS, &wave_state, sizeof wave_state, MD_SAMPLE_RATE) ||
        md_instrument_init(&drone, &MD_CS80, &drone_state, sizeof drone_state, MD_SAMPLE_RATE) ||
        md_instrument_init(&sky, &MD_ELECTRONIC_FX, &sky_state, sizeof sky_state, MD_SAMPLE_RATE) ||
        md_effect_init(&echo, &MD_FX_ECHO, &echo_state, sizeof echo_state, MD_SAMPLE_RATE) ||
        md_instrument_init(&pad, &MD_ENSEMBLE, &pad_state, sizeof pad_state, MD_SAMPLE_RATE) ||
        md_effect_init(&hall, &MD_FX_REVERB, &hall_state, sizeof hall_state, MD_SAMPLE_RATE)) {
        H->log("glimt: a part failed to start");
        return 1;
    }
    songs[0].size = songs[1].size = 0;           /* (only what the flash has) */
    song_next = song_now = song_part = song_loop = song_on = song_show = 0;
    song = &songs[0];
    accompany = 0;
    deck = (deck_t){0};
    audition = cs_away = wave_want = wave_now = 0;
    for (uint32_t p = 0; p < PARTS; p++) stage_on[p] = 0;
    patch_part = patch_row = 0;
    store_load();
    if (record_load() || kept.magic != MAGIC || kept.octave > 4u || kept.lead_ch > 16u || !kept.voices ||
        kept.voices > MD_CS80_VOICES || kept.touch > 200u || kept.now.v[K_SCENE] >= SCENE_N || !take_ok(&kept.now, kept.now.v[K_SCENE])) {
        kept.octave = 2; kept.automatic = 0; kept.lead_ch = 0; kept.voices = 6; kept.touch = 100;
        kept.now = store.s[0];
    }
    if (kept.now.v[K_SCENE] == SONG && kept.song != song_id()) kept.now = store.s[SONG];   /* (another song's levels) */
    now_p = store_p[kept.now.v[K_SCENE]];
    if (!kept.chosen) { kept.automatic = 0; kept.chosen = 1; }
    set(&cs, MD_CS80_AUTO, kept.automatic);
    set(&cs, MD_CS80_VOICE_COUNT, kept.voices);
    set(&cs, MD_CS80_TOUCH, kept.touch);
    set(&cs, MD_CS80_SMOOTH, 1);
    for (uint32_t id = 1; id <= MD_CS80_SETTINGS_BYTES; id++) if (kept.now.own & CS_BIT(id)) set(&cs, id, kept.now.cs[id - 1]);
    /* the background does not play itself louder; the drone and a scene's line have two voices */
    set(&back, MD_CS80_AUTO, 0);
    set(&back, MD_CS80_VOICE_COUNT, 4);
    set(&drone, MD_CS80_AUTO, 0);
    set(&drone, MD_CS80_SMOOTH, 1);              /* (its swell comes every 50 ms) */
    set(&drone, MD_CS80_VOICE_COUNT, 2);
    set(&line, MD_CS80_AUTO, 0);
    set(&line, MD_CS80_VOICE_COUNT, 2);
    (void)md_effect_param(&echo, MD_ECHO_SYNC, 0);
    (void)md_effect_param(&echo, MD_ECHO_FEEDBACK, 45);
    (void)md_effect_param(&echo, MD_ECHO_TONE, 35);
    (void)md_effect_param(&hall, MD_REVERB_ALGORITHM, MD_REVERB_CATHEDRAL);
    (void)md_effect_param(&hall, MD_REVERB_SIZE, 85);
    set(&sky, MD_FX_SPREAD, 80);
    for (uint32_t i = 1; i <= MD_CS80_RIBBON; i++) {
        int32_t v = 0;
        (void)md_instrument_param_get(&cs, (md_param_id_t)i, &v);
        shown[i] = v;
    }
    muted = 0; row = 0; fader_caught = 0;
    patch_scene();
    for (uint32_t i = 0; i < 4u; i++) fader_at[i] = -1;
    take_send();
    dirty = 0;
    t_slide = t_boom = H->ms() + 6000u;
    t_slide += 5000u;
    city_init(&city);
    night_init(&night);
    night_breath_init(&breath);
    hb_play_entry(H, play_key);
    H->log("glimt: CS-80, strings, drone, weather, city, echo and hall");
    return 0;
}
static void release(void) { all_off(); lost = 1; }

static void draw(uint32_t full)
{
    uint32_t i;
    drawing = 1;
    draw_all(full);
    drawing = 0;
    for (i = 0; i < n_held_midi; i++) midi_now(held_midi[i][0], held_midi[i][1], held_midi[i][2]);
    n_held_midi = 0;
    if (held_midi_lost) { held_midi_lost = 0; all_off(); }   /* (an off may be among them) */
}
#ifndef HB_F_DRAW_MIDI
#define HB_F_DRAW_MIDI 128u                      /* (a fm1-dock before 1.2.1: it does nothing there) */
#endif
HB_DESC = {HB_ABI, "GLIMT", init, release, note, cc, render, ui, draw, 0, 0, HB_F_SCREEN | HB_F_PANEL | HB_F_ASK | HB_F_EXPR | HB_F_XBTN | HB_F_DATA | HB_F_DRAW_MIDI, midi, data};
