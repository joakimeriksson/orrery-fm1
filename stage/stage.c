/* SPDX-License-Identifier: GPL-3.0-only */
#include "argo/city.h"
#include "argo/smk_ribbon.h"
#include "effects/effects.h"
#include "hb_module.h"
#include "instruments/cs80.h"
#include "ranks.h"
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
typedef struct {
    uint16_t at;
    uint8_t keys[5];
} chord_t;
typedef struct {
    uint32_t at, inc;
    int16_t l, r;
    uint16_t dec, roll;
} hit_t;
typedef struct {
    uint16_t at, hz, amp;
} drum_t;
typedef struct {
    uint32_t at, inc, amp;
} sweep_t;
#if __has_include("track.h")
#include "track.h"
#else
#include "calibration.h"
#endif
enum {
    LEAD_VOL,
    STRINGS,
    BASS,
    DRONE,
    DRUM,
    SNARE,
    TICK,
    ROLL,
    BELL,
    SWEEP,
    AIR,
    REED,
    ECHO,
    HALL,
    SEND,
    BAND,
    N
};
static const char *const labels[N] = {"LEAD", "STR",  "BASS", "BED",  "DRUM", "SNR",  "TICK", "ROLL",
                                      "BELL", "FALL", "AIR",  "REED", "ECHO", "HALL", "SEND", "BAND"};
static const char *const banks[] = {"MAIN", "KIT", "SKY", "FX"};
static const hb_host_t *H;
static struct {
    uint8_t version;
    volatile uint8_t v[N];
} mix = {1, {80, 68, 80, 40, 82, 60, 55, 72, 76, 80, 20, 60, 34, 53, 8, 72}};
static volatile unsigned muted;
static unsigned bank, section, dirty = 1, oct = 2;
static volatile unsigned cmd, repeat, display, playing, panic;
static volatile int bend, pressure;
static md_event_t queue[64];
static volatile unsigned head, tail;
static md_instrument_t lead, pad;
static md_cs80_state_t ls, ps;
static md_fx_echo_t es;
static md_fx_reverb_t hs;
static md_effect_t echo, hall;
static city_t kit, air;
static int32_t live[512], bed[512], temp[512], strings[512], sendbuf[512], fx[512];
static void set(md_instrument_t *s, unsigned id, int value) {
    md_event_t e = {.kind = MD_EVENT_PARAM, .source = MD_SOURCE_PANEL};
    e.data.param.id = id;
    e.data.param.value = value;
    md_instrument_event(s, &e);
}
static md_event_t key(unsigned token, unsigned pitch, unsigned vel) {
    md_event_t e = {
        .kind = vel ? MD_EVENT_NOTE_ON : MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = token};
    e.data.note.key = pitch;
    e.data.note.velocity = vel;
    return e;
}
static void enqueue(md_event_t e) {
    if (head - tail >= 64) {
        panic++;
        return;
    }
    queue[head % 64] = e;
    head++;
}
static uint32_t inc(unsigned k) {
    static const uint16_t hz[] = {16744, 17740, 18795, 19912, 21096, 22350,
                                  23680, 25088, 26580, 28160, 29834, 31608};
    return k < 36 ? 0 : (hz[k % 12] * 380u) << (k / 12 - 3);
}
typedef struct {
    unsigned a, b, age, hz;
    int amp;
} pluck_t;
typedef struct {
    unsigned phase, index;
    int env;
} mode_t;
static pluck_t plucks[3];
static mode_t modes[16];
static unsigned nm, next_hit, fall, slide_phase, phase, reed_phase, drone_inc, reed_inc, click, met,
    noise = 39;
static unsigned seen, first, last, pos, elapsed, running;
static int tick, lp, velocity[N], tone;
static uint8_t held[5];
static void chord(const chord_t *c) {
    for (unsigned k = 0; k < 5; k++) {
        unsigned p = c ? c->keys[k] : 0;
        if (p == held[k])
            continue;
        if (held[k]) {
            md_event_t e = key(k + 1, held[k], 0);
            md_instrument_event(&pad, &e);
        }
        held[k] = p;
        if (p) {
            md_event_t e = key(k + 1, p, k == 4 || k == 3 || (!c->keys[3] && k == 2) ? 108 : 38);
            md_instrument_event(&pad, &e);
        }
    }
}
/* Positions in sixteenths. Preserve fractional time when wrapping a section. */
static void seek(unsigned s, int count) {
    first = sections[s];
    last = s && s + 1 < COUNT(sections) ? sections[s + 1] : STEPS;
    tick = (int)first - (count ? 16 : 0) - 1;
    if (count)
        elapsed = 661500;
    pos = first * 661500u / TEMPO;
    nm = fall = next_hit = 0;
    click = met = reed_inc = drone_inc = 0;
    while (next_hit < COUNT(hits) && hits[next_hit].at < pos)
        next_hit++;
    while (fall + 1 < COUNT(falls) && falls[fall + 1].at <= pos)
        fall++;
    for (unsigned i = 0; i < 3; i++)
        plucks[i].hz = 0;
    city_init(&kit);
    city_init(&air);
    chord(0);
    running = playing = 1;
}
static void stop(void) {
    met = 0;
    running = playing = display = 0;
    chord(0);
}
static void step(void) {
    ++tick;
    if (tick >= (int)last) {
        if (!repeat) {
            stop();
            return;
        }
        seek((seen >> 1) & 255, 0);
        ++tick;
    }
    int rel = tick - (int)first;
    if (rel < 0) {
        if (!(rel % 4)) {
            met = 3000;
            display = 5 + rel / 4;
        }
        return;
    }
    unsigned t = tick;
    display = t + 16;
    if (!rel) {
        const chord_t *c = 0;
        for (unsigned i = 0; i < COUNT(chords); i++)
            if (chords[i].at <= t)
                c = &chords[i];
        chord(c);
    } else
        for (unsigned i = 0; i < COUNT(chords); i++)
            if (chords[i].at == t)
                chord(&chords[i]);
    for (unsigned i = 0; i < COUNT(drums); i++)
        if (drums[i].at == t) {
            int a = drums[i].amp;
            city_drum(&kit, drums[i].hz * 256, a);
            city_tom(&kit, drums[i].hz * 2, drums[i].hz, a / 2);
        }
    if (t == 0 || t == 9)
        city_slide(&air, t ? 1800 : 326, t ? 14 : 9, t ? 7 : 9, t ? 2100 : 3500, t ? 21000 : 10000);
    if (bassline[t]) {
        unsigned n = t - sections[1], v = n % 3;
        static const int acc[] = {109, 100, 104, 97};
        plucks[v] =
            (pluck_t){v * 109296201u, v * 109296201u + 46000000u, 0, inc(bassline[t]) / 2, acc[n % 4]};
        if (n % 4 == 0 || !rel)
            drone_inc = plucks[v].hz;
        if (n % 8 == 4)
            city_snare(&kit, 6000);
        if (n % 32 == 0)
            city_drum(&kit, hit_base, 2600);
        click = n % 4 ? 520 : 950;
    }
    reed_inc = (t >= reed_start && t < reed_end) ? inc(t >= reed_up && t < reed_down ? 63 : 60) : 0;
}
static void add(int32_t *dst, const int32_t *src, unsigned n, int gain) {
    for (unsigned i = 0; i < n * 2; i++)
        dst[i] += (src[i] * gain) >> 6;
}
/* Core 1 owns backing synthesis until the join in render. */
static void backing(unsigned n) {
    md_clear32(bed, 2 * n);
    md_clear32(strings, 2 * n);
    md_instrument_render_add(&pad, strings, n);
    add(bed, strings, n, velocity[STRINGS]);
    md_clear32(temp, 2 * n);
    MD_FAR(city_render_add)(&kit, temp, n);
    for (unsigned i = 0; i < 2 * n; i += 2) {
        lp += (temp[i] - lp) / 2;
        bed[i] += lp * velocity[DRUM] >> 6;
        bed[i + 1] += lp * velocity[DRUM] >> 6;
    }
    md_clear32(temp, 2 * n);
    MD_FAR(city_snare_add)(&kit, temp, n);
    add(bed, temp, n, velocity[SNARE]);
    md_clear32(temp, 2 * n);
    MD_FAR(city_render_add)(&air, temp, n);
    add(bed, temp, n, velocity[SWEEP]);
    for (unsigned j = 0; j < n; j++, pos++) {
        int bass = 0;
        for (unsigned v = 0; v < 3; v++) {
            pluck_t *p = &plucks[v];
            unsigned i = p->age >> 6;
            if (!p->hz || i >= 199)
                continue;
            int o = envOpen[i], d = envSoft[i];
            p->age++;
            int x = (openShape[p->a >> 23] * o + softShape[p->a >> 23] * d) >> 12;
            int y = (openShape[p->b >> 23] * o + softShape[p->b >> 23] * d) >> 12;
            unsigned h = p->hz + (i < 24 ? (p->hz >> 11) * (24 - i) : 0);
            p->a += h - (h >> 8);
            p->b += h + (h >> 9);
            bass += ((x + y) * p->amp) >> 7;
        }
        phase += drone_inc;
        reed_phase += reed_inc;
        int drone = drone_inc ? city_sine(phase) / 14 : 0;
        int reed = reed_inc ? (city_sine(reed_phase) + city_sine(reed_phase * 2)) / 18 : 0;
        int rnd = (int)(city_noise(&noise) >> 16) - 32768;
        tone += (rnd - tone) >> 4;
        int hat = click ? rnd * (int)click / 15000 : 0;
        if (click)
            click--;
        int sweep = 0;
        if (fall + 1 < COUNT(falls) && pos >= falls[fall].at) {
            if (pos >= falls[fall + 1].at)
                fall++;
            if (fall + 1 < COUNT(falls)) {
                const sweep_t *a = falls + fall;
                unsigned f = (pos - a->at);
                if (f < 2048 && a->amp) {
                    slide_phase += a->inc + ((int32_t)(a[1].inc - a->inc) >> 11) * (int)f;
                    int amp = a->amp + (((int)(a[1].amp - a->amp) * (int)f) >> 11);
                    sweep = city_sine(slide_phase) * amp >> 15;
                }
            }
        }
        int common = (bass * velocity[BASS] + drone * velocity[DRONE] + reed * velocity[REED] +
                      hat * velocity[TICK] + tone * velocity[AIR] / 24 + sweep * velocity[SWEEP]) >>
                     6;
        int l = 0, r = 0;
        while (next_hit < COUNT(hits) && hits[next_hit].at <= pos) {
            unsigned k = nm;
            if (nm == COUNT(modes)) {
                k = 0;
                for (unsigned u = 1; u < nm; u++)
                    if (modes[u].env < modes[k].env)
                        k = u;
            } else
                nm++;
            modes[k] = (mode_t){0, next_hit++, 32767};
        }
        for (unsigned i = 0; i < nm;) {
            mode_t *m = modes + i;
            const hit_t *h = hits + m->index;
            int x = (city_sine(m->phase) * m->env) >> 15;
            m->phase += h->inc;
            x = (x * velocity[h->roll ? ROLL : BELL]) >> 7;
            l += (x * h->l) >> 15;
            r += (x * h->r) >> 15;
            if (!(pos & 31))
                m->env -= (m->env * h->dec + 65535) >> 16;
            if (m->env < 32)
                *m = modes[--nm];
            else
                i++;
        }
        bed[j * 2] += common + l;
        bed[j * 2 + 1] += common + r;
    }
}
static void render(int32_t *out, unsigned n) {
    static unsigned lost;
    if (lost != panic) {
        lost = panic;
        tail = head;
        md_instrument_reset(&lead);
    }
    while (tail != head) {
        md_instrument_event(&lead, &queue[tail % 64]);
        tail++;
    }
    set(&lead, MD_CS80_RIBBON, bend);
    md_event_t e = {.kind = MD_EVENT_PRESSURE, .source = MD_SOURCE_PANEL};
    e.data.value = pressure;
    md_instrument_event(&lead, &e);
    for (int i = 0; i < N; i++) {
        int v = (muted >> i) & 1 ? 0 : mix.v[i];
        velocity[i] += velocity[i] < v ? 1 : velocity[i] > v ? -1 : 0;
    }
    unsigned c = cmd;
    if (c != seen) {
        seen = c;
        if (c & 1)
            seek((c >> 1) & 255, 1);
        else
            stop();
    }
    if (running && elapsed >= 661500) {
        elapsed -= 661500;
        step();
    }
    if (running)
        elapsed += n * TEMPO;
    int active = running && tick >= (int)first;
    int away = active && HB_HOST_HAS(H, c1_wait) && H->c1_run(backing, n);
    md_clear32(live, 2 * n);
    md_instrument_render_add(&lead, live, n);
    if (active) {
        if (!away || H->c1_wait())
            backing(n);
    } else
        md_clear32(bed, 2 * n);
    for (unsigned i = 0; i < 2 * n; i++) {
        int a = live[i] * velocity[LEAD_VOL] >> 6, b = bed[i] * velocity[BAND] >> 6;
        live[i] = a + b;
        sendbuf[i] = (a * velocity[ECHO] + b * velocity[SEND]) >> 7;
    }
    md_effect_process_wet(&echo, sendbuf, fx, n);
    add(live, fx, n, 64);
    md_effect_process_wet(&hall, live, fx, n);
    add(live, fx, n, velocity[HALL]);
    for (unsigned i = 0; i < 2 * n; i += 2) {
        int clickval = met ? (met % 50 < 25 ? 1 : -1) * (int)met : 0;
        if (met)
            met--;
        out[i] += live[i] * 3 / 8 + clickval;
        out[i + 1] += live[i + 1] * 3 / 8 + clickval;
    }
}
static smk_ribbon_t strip;
static void midi(unsigned st, unsigned a, unsigned b) {
    a &= 127;
    b &= 127;
    unsigned kind = st & 240;
    if ((st == 153 || st == 137) && a >= 36 && a <= 51) {
        if (a < 40 && st == 153 && b) {
            muted ^= 1u << (bank * 4 + a - 36);
            dirty = 1;
        }
        if (a >= 44) {
            smk_finger(&strip, a - 44, st == 153 && b);
            bend = smk_target(&strip);
        }
        return;
    }
    if (kind == 144 || kind == 128)
        enqueue(key(128 + (st & 15) * 128 + a, a, kind == 144 ? b : 0));
    if (kind == 224) {
        strip.wheel = smk_wheel((int)(a + b * 128) - 8192);
        bend = smk_target(&strip);
    }
    if (kind == 208)
        pressure = a;
    if (kind == 176) {
        if (a == 1 || a == 11)
            pressure = b;
        if (a == 120 || a == 123)
            panic++;
        if (a >= 70 && a <= 73) {
            mix.v[bank * 4 + a - 70] = b;
            dirty = 1;
        }
    }
}
static void note(unsigned ch, unsigned k, unsigned v) { midi(144 | (ch & 15), k, v); }
static void cc(unsigned ch, unsigned k, unsigned v) { midi(176 | (ch & 15), k, v); }
/* Publish one command word, including generation, section and requested state. */
static void transport(unsigned on) { cmd = ((cmd + 512) & ~511u) | (section << 1) | on; }
static void ui(unsigned ev, int32_t arg) {
    unsigned id = HB_EV_ID(ev), type = HB_EV_KIND(ev);
    if ((type == HB_EV_KEY_DOWN || type == HB_EV_KEY_UP) && id < 27) {
        enqueue(key(id + 1, 29 + oct * 12 + id,
                    type == HB_EV_KEY_UP    ? 0
                    : arg > 0 && arg <= 127 ? arg
                                            : 100));
        return;
    }
    if (type == HB_EV_ENC && id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) {
        unsigned i = bank * 4 + id - HB_ENC_KNOB1;
        int v = mix.v[i] + arg * 2;
        mix.v[i] = v < 0 ? 0 : v > 127 ? 127 : v;
        dirty = 1;
    }
    if (type != HB_EV_BTN_DOWN)
        return;
    if (id == HB_BTN_FADER_BANK)
        bank = (bank + 1) % 4;
    if (id == HB_BTN_PLAY)
        transport(!playing);
    if (id == HB_BTN_SEQ)
        repeat ^= 1;
    if (id == HB_BTN_LEFT || id == HB_BTN_RIGHT) {
        section = (section + (id == HB_BTN_LEFT ? COUNT(sections) - 1 : 1)) % COUNT(sections);
        if (playing)
            transport(1);
    }
    if (id == HB_BTN_SAVE)
        H->save(&mix, sizeof mix);
    if (id == HB_BTN_OCT_DOWN && oct)
        oct--;
    if (id == HB_BTN_OCT_UP && oct < 4)
        oct++;
    dirty = 1;
}
static void number(unsigned x, unsigned y, unsigned w, unsigned v) {
    char b[4] = {'0' + v / 100 % 10, '0' + v / 10 % 10, '0' + v % 10, 0};
    H->text(x, y, w, 0, b + (v < 100) + (v < 10), 65535, 1);
}
static void draw(unsigned full) {
    static unsigned was;
    unsigned d = display;
    if (!full && !dirty && was == d)
        return;
    if (full || dirty) {
        dirty = 0;
        H->fill(0, 0, 240, 240, 0);
        H->text(0, 6, 130, 0, "ARGO STAGE", 65535, 1);
        H->text(130, 6, 110, 0, repeat ? "REPEAT" : "ONCE", 65504, 1);
        H->text(0, 36, 240, 0, titles[section], 2047, 1);
        H->text(0, 117, 240, 0, banks[bank], 65504, 1);
        for (unsigned k = 0; k < 4; k++) {
            unsigned i = bank * 4 + k;
            H->text(60 * k, 147, 60, 0, labels[i], 2047, 1);
            if (muted >> i & 1)
                H->text(60 * k, 171, 60, 0, "MUTE", 65504, 1);
            else
                number(60 * k, 171, 60, mix.v[i]);
        }
        H->text(0, 207, 240, 0, "< > PART   SEQ LOOP", 65535, 1);
    }
    was = d;
    H->fill(0, 67, 240, 40, 0);
    if (!d)
        H->text(0, 74, 240, 0, "PLAY TO START", 65535, 1);
    else if (d < 16) {
        H->text(0, 74, 150, 0, "COUNT", 65535, 1);
        number(150, 74, 60, d);
    } else {
        int rel = (int)d - 16 - LEAD;
        const char *cue = rel < 0 ? "LEAD IN" : "LEAD BAR";
#ifdef GUIDE
        if (rel >= 0 && rel < (int)COUNT(guide))
            cue = guide[rel];
#endif
        H->text(0, 74, 150, 0, cue, 65535, 1);
        number(150, 74, 50, rel < 0 ? (-rel + 3) / 4 : rel / 16 + 1);
        number(200, 74, 40, 1 + ((rel + 4096) % 16) / 4);
    }
}
static int init(const hb_host_t *h) {
    H = h;
    if (md_instrument_init(&lead, &MD_CS80, &ls, sizeof ls, 44100) ||
        md_instrument_init(&pad, &MD_CS80, &ps, sizeof ps, 44100) ||
        md_effect_init(&echo, &MD_FX_ECHO, &es, sizeof es, 44100) ||
        md_effect_init(&hall, &MD_FX_REVERB, &hs, sizeof hs, 44100))
        return 1;
    set(&lead, MD_CS80_SOUND, MD_CS80_BLADE_LEAD);
    set(&lead, MD_CS80_AUTO, 0);
    set(&lead, MD_CS80_VOICE_COUNT, 4);
    set(&lead, MD_CS80_TOUCH_BRILL, 0);
    set(&pad, MD_CS80_SOUND, 72);
    ps.patch = direct_strings;
    set(&pad, MD_CS80_VOICE_COUNT, 5);
    md_effect_param(&echo, MD_ECHO_SYNC, 0);
    md_effect_param(&echo, MD_ECHO_TIME, 380);
    md_effect_param(&echo, MD_ECHO_FEEDBACK, 45);
    md_effect_param(&hall, MD_REVERB_ALGORITHM, MD_REVERB_CATHEDRAL);
    md_effect_param(&hall, MD_REVERB_SIZE, 85);
    __typeof__(mix) saved;
    if (!h->load(&saved, sizeof saved) && saved.version == 1) {
        for (unsigned i = 0; i < N; i++)
            if (saved.v[i] <= 127)
                mix.v[i] = saved.v[i];
    }
    for (int i = 0; i < N; i++)
        velocity[i] = mix.v[i];
    h->log("stage ready");
    return 0;
}
static void release(void) { panic++; }
HB_DESC = {HB_ABI, "ARGO STAGE", init, release, note, cc,
           render, ui,           draw, 0,       0,    HB_F_SCREEN | HB_F_PANEL | HB_F_EXPR | HB_F_XBTN,
           midi};
