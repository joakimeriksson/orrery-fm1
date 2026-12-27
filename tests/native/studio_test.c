/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: module/studio.c core/record.c core/edit.c core/project_codec.c core/project.c core/session.c core/song.c core/commands.c core/mixer.c core/effect.c core/router.c core/instrument.c core/transport.c module/seq.c instruments/arp.c instruments/electronic_fx.c instruments/eminent.c instruments/ensemble.c instruments/harmonic.c instruments/minipops.c instruments/synthex.c instruments/synthex_synth.c instruments/synthex_voice.c engines/arp_engine.c engines/em_engine.c engines/mp_engine.c engines/ens_engine.c effects/echo.c effects/filter.c effects/phaser.c effects/reverb.c effects/registry.c
/* STUDIO (module/studio.c) on the real instruments and effects as ORRERY binds them: the project built from what
 * the session plays, then the panel driven by its controls with the edits checked in the project and in audio. */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "module/studio.h"
#include "core/project_codec.h"
#include "instruments/arp.h"
#include "instruments/electronic_fx.h"
#include "instruments/eminent.h"
#include "instruments/ensemble.h"
#include "instruments/harmonic.h"
#include "instruments/minipops.h"
#include "instruments/synthex.h"
#include "effects/effects.h"
#include "tests/native/test.h"

/* ---- the band as ORRERY binds it ---- */
static _Alignas(64) uint8_t pool[3u << 20];
static uint32_t pool_used;
static void *take(uint32_t bytes)
{
    void *p = &pool[pool_used];
    pool_used += (bytes + 63u) & ~63u;
    return pool_used <= sizeof pool ? p : NULL;
}
static md_instrument_t inst[MD_TRACKS], sx, hm, ens;
static md_effect_t warm, lead_ph, box_ph, echo, reverb, master;
static const md_instrument_desc_t *const items[] = {&MD_ARP2600, &MD_SYNTHEX, &MD_HARMONIC, &MD_EMINENT, &MD_ENSEMBLE,
                                                    &MD_MINIPOPS, &MD_ELECTRONIC_FX};
static const md_instrument_registry_t reg = {items, 7};
static const md_project_env_t env = {&reg, &MD_FX_REGISTRY};
static md_session_t S;
static md_editor_t E;
static md_record_t R;
static st_t ST;
static md_project_t P;
static st_sounds_t sounds;
static st_budget_t budget;
static uint8_t payload[MD_TRACKS * 3 + MD_FX_SLOTS][MD_SETTINGS_EDIT_MAX];
static md_instrument_t *choices[MD_TRACKS][3];
static md_effect_t *slots[MD_FX_SLOTS];

static int new_inst(md_instrument_t *i, const md_instrument_desc_t *d)
{
    return md_instrument_init(i, d, take(d->processor.state_bytes), d->processor.state_bytes, MD_SAMPLE_RATE);
}
static int new_fx(md_effect_t *f, const md_effect_desc_t *d)
{
    return md_effect_init(f, d, take(d->processor.state_bytes), d->processor.state_bytes, MD_SAMPLE_RATE);
}
static int keep_sound(st_payload_t *p, uint8_t *buf, const md_instrument_t *i)
{
    int n = md_sound_encode(i, buf, MD_SETTINGS_EDIT_MAX);
    if (n < 0) return n;
    *p = (st_payload_t){buf, i->desc->processor.settings_version, (uint16_t)n};
    return MD_OK;
}
static int keep_fx(st_payload_t *p, uint8_t *buf, const md_effect_t *f)
{
    int n = md_effect_encode(f, buf, MD_SETTINGS_EDIT_MAX);
    if (n < 0) return n;
    *p = (st_payload_t){buf, f->desc->processor.settings_version, (uint16_t)n};
    return MD_OK;
}
static int band(void)
{
    pool_used = 0;
    if (new_inst(&inst[0], &MD_ARP2600) || new_inst(&inst[1], &MD_ARP2600) || new_inst(&inst[2], &MD_EMINENT) ||
        new_inst(&inst[3], &MD_MINIPOPS) || new_inst(&inst[4], &MD_ELECTRONIC_FX) || new_inst(&sx, &MD_SYNTHEX) ||
        new_inst(&hm, &MD_HARMONIC) || new_inst(&ens, &MD_ENSEMBLE)) return 1;
    if (new_fx(&warm, &MD_FX_FILTER) || new_fx(&lead_ph, &MD_FX_PHASER) || new_fx(&box_ph, &MD_FX_PHASER) ||
        new_fx(&echo, &MD_FX_ECHO) || new_fx(&reverb, &MD_FX_REVERB) || new_fx(&master, &MD_FX_FILTER)) return 1;
    md_session_config_t c = {.bpm_q8 = 120u * 256u};
    for (uint32_t t = 0; t < MD_TRACKS; t++) { c.instrument[t] = &inst[t]; choices[t][0] = &inst[t]; }
    c.alternate[1] = &sx; c.third[1] = &hm; c.alternate[2] = &ens;
    choices[1][1] = &sx; choices[1][2] = &hm; choices[2][1] = &ens;
    c.insert[2][0] = &warm; c.insert[1][0] = &lead_ph; c.insert[4][0] = &box_ph;
    c.bus[MD_MIX_BUS_ECHO] = &echo; c.bus[MD_MIX_BUS_REVERB] = &reverb; c.master = &master;
    memset(slots, 0, sizeof slots);
    slots[MD_FX_SLOT_INSERT(2, 0)] = &warm; slots[MD_FX_SLOT_INSERT(1, 0)] = &lead_ph; slots[MD_FX_SLOT_INSERT(4, 0)] = &box_ph;
    slots[MD_FX_SLOT_ECHO] = &echo; slots[MD_FX_SLOT_REVERB] = &reverb; slots[MD_FX_SLOT_MASTER] = &master;
    /* the sounds as they were before audio started (stopped: encode is allowed) */
    memset(&sounds, 0, sizeof sounds);
    for (uint32_t t = 0; t < MD_TRACKS; t++)
        for (uint32_t k = 0; k < 3u; k++)
            if (choices[t][k] && keep_sound(&sounds.choice[t][k], payload[t * 3 + k], choices[t][k])) return 1;
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++)
        if (slots[s] && keep_fx(&sounds.slot[s], payload[MD_TRACKS * 3 + s], slots[s])) return 1;
    uint32_t ids[MD_TRACKS];
    for (uint32_t t = 0; t < MD_TRACKS; t++) ids[t] = inst[t].desc->processor.id;
    static md_project_t blank;
    if (md_project_init(&blank, &env, ids, 1)) return 1;
    c.bank = &blank.bank;
    return md_session_init(&S, &c) != MD_OK;
}
static int32_t out[2 * MD_MAX_RENDER_FRAMES];
static uint32_t now_ms;
static int blocks(uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        memset(out, 0, sizeof out);
        if (md_session_render(&S, out, MD_MAX_RENDER_FRAMES)) return 1;
        now_ms += 6u;
    }
    return 0;
}
static int capture(const md_session_capture_t **cap)
{
    if (md_session_capture_request(&S)) return 1;
    if (blocks(1)) return 1;
    return md_session_capture(&S, cap) != MD_OK;
}

/* ---- the host: the screen's text by position, the lights ---- */
typedef struct { int16_t x, y; char s[40]; } shown_t;
static shown_t screen[256];
static uint32_t screen_n;
static uint8_t led[256], smk, lamps;
static uint32_t painted;
static uint32_t h_ms(void) { return now_ms; }
static void h_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    (void)c;
    for (uint32_t i = 0; i < screen_n; i++)   /* what a fill covers is gone */
        if (screen[i].x >= x && screen[i].x < x + w && screen[i].y >= y && screen[i].y < y + h) screen[i] = screen[--screen_n], i--;
}
static void h_text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t center)
{
    (void)w; (void)big; (void)fg; (void)center;
    painted++;
    for (uint32_t i = 0; i < screen_n; i++) if (screen[i].x == x && screen[i].y == y) { screen[i] = screen[--screen_n]; break; }
    if (screen_n < 256u) { screen[screen_n].x = (int16_t)x; screen[screen_n].y = (int16_t)y; snprintf(screen[screen_n].s, sizeof screen[0].s, "%s", s); screen_n++; }
}
static void h_led(uint32_t id, uint32_t on) { if (id < 256u) led[id] = (uint8_t)on; }
/* the module's primary bank, as the dock keeps it: a load gives exactly the length saved (the host's CRC is the
 * dock's; a byte changed here is one that CRC would have missed, for the project's own to find) */
static uint8_t bank[8176];
static uint32_t bank_n, bank_saves, bank_fail;
static int h_bank_load(void *p, uint32_t n)
{
    if (!bank_n || n != bank_n) return -1;
    memcpy(p, bank, n);
    return 0;
}
static int h_bank_save(const void *p, uint32_t n)
{
    if (bank_fail) return -1;
    if (n > sizeof bank) return -1;
    memcpy(bank, p, n);
    bank_n = n;
    bank_saves++;
    return 0;
}
/* the dock's numbered banks: nine for every module (the primary bank one of them, `others` another module's) */
static uint8_t nbank[ST_SLOTS + ST_SLOT_BANK + 1u][8176];
static uint32_t nlen[ST_SLOTS + ST_SLOT_BANK + 1u], others;
static uint32_t h_bank_free(void)
{
    uint32_t used = others + (bank_n != 0);
    for (uint32_t i = 1; i < ST_SLOTS + ST_SLOT_BANK + 1u; i++) used += nlen[i] != 0;
    return used < 9u ? 9u - used : 0u;
}
static int h_bank_load_n(uint32_t idx, void *p, uint32_t n)
{
    if (!idx || idx > ST_SLOTS + ST_SLOT_BANK || !nlen[idx]) return -1;
    if (!n) return (int)nlen[idx];
    if (n < nlen[idx]) return -1;
    memcpy(p, nbank[idx], nlen[idx]);
    return (int)nlen[idx];
}
static int h_bank_save_n(uint32_t idx, const void *p, uint32_t n)
{
    if (!idx || idx > ST_SLOTS + ST_SLOT_BANK || n > sizeof nbank[0] || bank_fail) return -1;
    if (n && !nlen[idx] && !h_bank_free()) return -1;
    if (n) memcpy(nbank[idx], p, n);
    nlen[idx] = n;
    return 0;
}
static st_host_t host = {h_ms, h_fill, h_text, h_led, h_bank_load, h_bank_save, h_bank_load_n, h_bank_save_n, h_bank_free};
static const char *at(int x, int y)
{
    for (uint32_t i = 0; i < screen_n; i++) if (screen[i].x == x && screen[i].y == y) return screen[i].s;
    return "";
}
static int has(const char *s)
{
    for (uint32_t i = 0; i < screen_n; i++) if (strstr(screen[i].s, s)) return 1;
    return 0;
}
static void dump(void)
{
    for (uint32_t i = 0; i < screen_n; i++) printf("    %3d,%3d %s\n", screen[i].x, screen[i].y, screen[i].s);
}
/* a frame of the main loop: the studio's turn and a block of audio */
static int frame(void) { st_draw(&ST, 0); return blocks(1); }
static int frames(uint32_t n) { for (uint32_t i = 0; i < n; i++) if (frame()) return 1; return 0; }
static void sel_save(void);
static void load_req(void);
static void load_yes(void);
static int press(uint32_t id) { int r = st_ui(&ST, ST_EV_BTN_DOWN, id, 0); r |= st_ui(&ST, ST_EV_BTN_UP, id, 0); (void)frame(); return r; }
static void turn(uint32_t id, int32_t clicks) { (void)st_ui(&ST, ST_EV_ENC, id, clicks); (void)frame(); }
static void key(uint32_t k) { (void)st_ui(&ST, ST_EV_KEY_DOWN, k, 100); (void)frame(); (void)st_ui(&ST, ST_EV_KEY_UP, k, 0); (void)frame(); }
static const md_project_t *proj(void) { return md_edit_project(&E); }
static uint32_t pop16(uint32_t m) { uint32_t n = 0; for (; m; m &= m - 1u) n++; return n; }
static uint32_t drum_mask(const md_seq_pattern_t *q, uint32_t *most)
{
    uint32_t all = 0;
    (void)most;
    for (uint32_t i = 0; i < q->meta.length; i++) if (q->step[i].gate) all |= q->step[i].payload;
    return all;
}

static int studio(void)
{
    const md_session_capture_t *cap;
    md_session_snapshot_t snap;
    if (capture(&cap) || md_session_snapshot(&S, &snap)) return 1;
    if (st_project_from(&P, &env, &S, cap, &sounds, &S.bank[0], &snap)) return 1;
    md_edit_sink_t sink = st_budget_sink(&budget, md_edit_session_sink(&S), &P);
    sink.shape = st_shape;                              /* (as module/orrery.c) */
    budget.live_cap[2] = 4u; budget.live_cap[3] = ST_DRUM_SOUNDS; budget.mono_only = 1u << 4;
    if (md_edit_init(&E, &P, &env, sink) || md_edit_adopt(&E)) return 1;
    memset(&R, 0, sizeof R);
    st_config_t c = {&host, &S, &E, &R, &env, choices, slots, smk, &budget, lamps};
    st_init(&ST, &c);
    st_enter(&ST);
    screen_n = 0;
    st_draw(&ST, 1);
    return 0;
}

/* What plays, changed through the session as the module changes it (parameters, a bind, the mixer, a bypass), is the
 * project: each sound applied to a fresh instance reads back every base the session holds */
static int test_capture(void)
{
    CHECK(band() == 0);
    CHECK(md_session_param(&S, 0, MD_TARGET_INSTRUMENT | MD_ARP2600.processor.params[3].id, MD_ARP2600.processor.params[3].min) == MD_OK);
    CHECK(md_session_param(&S, 2, MD_TARGET_INSTRUMENT | MD_EMINENT.processor.params[1].id, MD_EMINENT.processor.params[1].max) == MD_OK);
    CHECK(md_session_param(&S, 0, MD_TARGET_ECHO | MD_FX_ECHO.processor.params[1].id, MD_FX_ECHO.processor.params[1].max) == MD_OK);
    CHECK(md_session_param(&S, 3, MD_TARGET_MIXER | MD_MIX_LEVEL, 12000) == MD_OK);
    md_command_t bind = {.kind = MD_CMD_BIND, .track = 1, .value = 1};   /* the lead: the Synthex */
    CHECK(md_session_submit(&S, &bind) == MD_OK);
    md_command_t on = {.kind = MD_CMD_BYPASS, .track = 2, .arg = 0, .value = 1};
    CHECK(md_session_submit(&S, &on) == MD_OK);
    CHECK(blocks(4) == 0);
    CHECK(md_session_param(&S, 1, MD_TARGET_INSTRUMENT | MD_SYNTHEX.processor.params[MD_SYNTHEX.processor.param_count - 1u].id, MD_SYNTHEX.processor.params[MD_SYNTHEX.processor.param_count - 1u].max) == MD_OK);
    CHECK(blocks(2) == 0);
    const md_session_capture_t *cap;
    md_session_snapshot_t snap;
    CHECK(capture(&cap) == 0 && cap->choice[1] == 1 && cap->choice[2] == 0 && cap->bypass[2][0] == 1);
    CHECK(md_session_snapshot(&S, &snap) == MD_OK);
    CHECK(st_project_from(&P, &env, &S, cap, &sounds, &S.bank[0], &snap) == MD_OK);
    CHECK(P.track[1].instrument == MD_SYNTHEX.processor.id && P.track[3].level == 12000);
    CHECK(P.fx[MD_FX_SLOT_INSERT(2, 0)].flags & MD_FX_BYPASS);
    {   /* PR #22 review: PERFORM's lead ties to a new key as SLIDE; on the Synthex (no slide) STUDIO still opens, a note */
        static md_seq_bank_t slid;
        slid = S.bank[0];
        for (uint32_t t = 0; t < 2u; t++) {
            md_step_t *a = &slid.pattern[t][0].step[0], *b = &slid.pattern[t][0].step[1];
            *a = (md_step_t){.payload = 60, .velocity = 100, .gate = 100, .probability = 100};
            *b = (md_step_t){.payload = 62, .velocity = 100, .gate = 100, .probability = 100, .flags = MD_STEP_SLIDE};
        }
        static md_project_t Q;
        CHECK(st_project_from(&Q, &env, &S, cap, &sounds, &slid, &snap) == MD_OK);
        CHECK(!(Q.bank.pattern[1][0].step[1].flags & MD_STEP_SLIDE) && Q.bank.pattern[1][0].step[1].gate == 100);
        CHECK(Q.bank.pattern[0][0].step[1].flags & MD_STEP_SLIDE);   /* the 2600 bass slides */
    }
    uint32_t checked = 0;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_instrument_desc_t *d = md_instrument_find(&reg, P.track[t].instrument);
        md_instrument_t fresh;
        CHECK(d && new_inst(&fresh, d) == MD_OK);
        CHECK(md_sound_apply(&fresh, P.track[t].sound_version, &P.sound[md_project_sound_offset(&P, t)], P.track[t].sound_bytes) == MD_OK);
        for (uint32_t i = 0; i < d->processor.param_count; i++) {
            int32_t v, in_payload;
            if (md_sound_param_get(d, P.track[t].sound_version, &P.sound[md_project_sound_offset(&P, t)], P.track[t].sound_bytes,
                                   d->processor.params[i].id, &in_payload)) continue;   /* a live control */
            CHECK(md_instrument_param_get(&fresh, d->processor.params[i].id, &v) == MD_OK);
            if (v != cap->base[t][i]) {
                printf("track %u %s: %d, the session's %d\n", t, d->processor.params[i].name, v, cap->base[t][i]);
                return 1;
            }
            checked++;
        }
    }
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) {
        if (!P.fx[s].id) continue;
        const md_effect_desc_t *d = slots[s]->desc;
        md_effect_t fresh;
        CHECK(new_fx(&fresh, d) == MD_OK);
        CHECK(md_effect_apply(&fresh, P.fx[s].version, &P.fx_payload[md_project_fx_offset(&P, s)], P.fx[s].bytes) == MD_OK);
        for (uint32_t i = 0; i < d->processor.param_count; i++) {
            int32_t v;
            CHECK(md_effect_param_get(&fresh, d->processor.params[i].id, &v) == MD_OK);
            int32_t want = s == MD_FX_SLOT_ECHO && i == 1u ? MD_FX_ECHO.processor.params[1].max : v;
            CHECK(v == want);
            checked++;
        }
    }
    printf("    %u parameters of the project read back as the session plays them\n", checked);
    return 0;
}

/* the sound page's library, REC's comparison and SEL + REC's copy (M4-06) */
static uint8_t snd[2][MD_ARP_SETTINGS_BYTES];
static const uint8_t *sound_at(uint32_t t) { return &proj()->sound[md_project_sound_offset(proj(), t)]; }
static int test_sound_library(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_ENV) == 0);
    memcpy(snd[0], sound_at(0), sizeof snd[0]);
    /* all the way down, up through the twenty, each whole and named */
    turn(ST_ENC_PRESETS, -40);
    for (uint32_t k = 0; k < MD_ARP_SOUNDS; k++) {
        char name[32];
        if (k) turn(ST_ENC_PRESETS, 1);
        snprintf(name, sizeof name, "%u %s", (unsigned)k + 1u, MD_ARP2600.presets[k].name);
        CHECK(!memcmp(sound_at(0), MD_ARP2600.presets[k].settings, MD_ARP_SETTINGS_BYTES) && !strcmp(at(4, 150), name));
    }
    turn(ST_ENC_PRESETS, 1);                                 /* the last: stays */
    CHECK(!memcmp(sound_at(0), MD_ARP2600.presets[MD_ARP_SOUNDS - 1u].settings, MD_ARP_SETTINGS_BYTES));
    /* a knob: changed, still named; every parameter on its named row's knob */
    turn(ST_ENC_KNOB1, -4);
    CHECK(!strcmp(at(4, 150), "20 SOFT LEAD *"));
    turn(ST_ENC_KNOB1, 4);
    CHECK(!strcmp(at(4, 150), "20 SOFT LEAD"));
    turn(ST_ENC_SELECT, -20);
    for (uint32_t r = 0; r < MD_ARP2600.processor.row_count; r++) {
        const md_param_row_t *row = &MD_ARP2600.processor.rows[r];
        if (r) turn(ST_ENC_SELECT, 1);
        CHECK(has(row->name));
        for (uint32_t k = 0; k < 4u; k++) {
            int32_t was, now;
            if (!row->id[k]) { CHECK(!*at(4 + (int)k * 59, 56)); turn(ST_ENC_KNOB1 + k, 1); continue; }
            CHECK(md_edit_param_get(&E, 0, row->id[k], &was) == MD_OK);
            turn(ST_ENC_KNOB1 + k, 1);
            CHECK(md_edit_param_get(&E, 0, row->id[k], &now) == MD_OK);
            if (now == was) { turn(ST_ENC_KNOB1 + k, -1); CHECK(md_edit_param_get(&E, 0, row->id[k], &now) == MD_OK); }
            CHECK(now != was);
        }
    }
    /* REC: the sound as the page found it, exactly; again: the edited one; heard */
    memcpy(snd[1], sound_at(0), sizeof snd[1]);
    CHECK(press(ST_BTN_REC) == 0 && !memcmp(sound_at(0), snd[0], sizeof snd[0]) && has("AS IT WAS. REC: YOURS"));
    CHECK(press(ST_BTN_REC) == 0 && !memcmp(sound_at(0), snd[1], sizeof snd[1]) && has("YOURS AGAIN"));
    CHECK(md_edit_undo(&E) == MD_OK && !memcmp(sound_at(0), snd[0], sizeof snd[0]));
    CHECK(md_edit_undo(&E) == MD_OK && !memcmp(sound_at(0), snd[1], sizeof snd[1]));
    const md_session_capture_t *cap;
    int32_t v;
    CHECK(frames(4) == 0 && capture(&cap) == 0);
    for (uint32_t i = 0; i < MD_ARP2600.processor.param_count; i++)
        CHECK(md_edit_param_get(&E, 0, MD_ARP2600.processor.params[i].id, &v) == MD_OK && cap->base[0][i] == v);
    /* saved with the project and read back, byte for byte */
    CHECK(press(ST_BTN_SAVE) == 0 && frames(4) == 0 && has("SAVED"));
    turn(ST_ENC_PRESETS, -3);
    CHECK(memcmp(sound_at(0), snd[1], sizeof snd[1]));
    uint32_t page = ST.page;
    load_yes();                                              /* (asked twice: there are changes) */
    CHECK(frames(4) == 0 && !memcmp(sound_at(0), snd[1], sizeof snd[1]) && ST.page == page);
    /* SEL + REC: the bass's sound on the lead, one undo; not onto another instrument */
    uint8_t lead[MD_ARP_SETTINGS_BYTES];
    CHECK(proj()->track[1].instrument == MD_ARP2600.processor.id);
    memcpy(lead, sound_at(1), sizeof lead);
    st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0);
    st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(frames(1) == 0 && has("SOUND COPIED TO LEAD") && has("ROW 9/9"));   /* (SEL's release: not the next row) */
    CHECK(!memcmp(sound_at(1), snd[1], sizeof lead) && !memcmp(sound_at(0), snd[1], sizeof lead));
    CHECK(md_edit_undo(&E) == MD_OK && !memcmp(sound_at(1), lead, sizeof lead));
    CHECK(press(ST_BTN_GLO) == 0);
    turn(ST_ENC_ALGORITHM, 1);
    CHECK(press(ST_BTN_REC) == 0 && has("THE SOUND AS IT WAS FOUND"));   /* (another instrument: from its own sound) */
    CHECK(press(ST_BTN_ENV) == 0);
    st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("NO OTHER PART PLAYS THIS"));
    st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    return 0;
}
/* REC always comes back to the sound the page found (review of M4-06): after a comparison and another edit, after an
 * undo, after another track; and SEL + REC copies from a sound's page only */
static int test_sound_found(void)
{
    uint8_t a[MD_ARP_SETTINGS_BYTES], b[MD_ARP_SETTINGS_BYTES], c[MD_ARP_SETTINGS_BYTES];
#define IS(x) (!memcmp(sound_at(0), x, sizeof x))
    CHECK(band() == 0 && studio() == 0 && press(ST_BTN_ENV) == 0);
    memcpy(a, sound_at(0), sizeof a);
    turn(ST_ENC_KNOB1, 5);
    memcpy(b, sound_at(0), sizeof b);
    CHECK(press(ST_BTN_REC) == 0 && IS(a));
    turn(ST_ENC_KNOB2, 3);                                   /* an edit from the found one */
    memcpy(c, sound_at(0), sizeof c);
    CHECK(!IS(a) && !IS(b));
    CHECK(press(ST_BTN_REC) == 0 && IS(a) && press(ST_BTN_REC) == 0 && IS(c));
    turn(ST_ENC_PRESETS, 1);
    CHECK(press(ST_BTN_REC) == 0 && IS(a));
    CHECK(md_edit_undo(&E) == MD_OK && !IS(a));              /* the undo of REC */
    CHECK(press(ST_BTN_REC) == 0 && IS(a) && has("AS IT WAS. REC: YOURS"));
    CHECK(press(ST_BTN_REC) == 0 && !IS(a));
    smk = 1;                                                 /* another track and back, each with its own */
    st_pad(&ST, 14, 100);
    CHECK(frame() == 0 && ST.track == 1);
    turn(ST_ENC_KNOB1, 2);
    for (uint32_t i = 0; i < 5u && ST.track; i++) { st_pad(&ST, 14, 100); CHECK(frame() == 0); }
    CHECK(ST.track == 0 && ST.page == ST_SOUND && press(ST_BTN_REC) == 0 && IS(a));
    smk = 0;
    /* LIVE by its own way, then SEL + REC: no copy */
    uint8_t lead[MD_ARP_SETTINGS_BYTES];
    memcpy(lead, sound_at(1), sizeof lead);
    ST.back = ST_SOUND; ST.page = ST_LIVE;
    st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && !memcmp(lead, sound_at(1), sizeof lead));
    st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
#undef IS
    return 0;
}
/* the pages: each sound from its descriptor, a knob a parameter that reaches audio, an instrument choice */
static int test_sound_pages(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(!strcmp(at(4, 2), "STUDIO LIVE"));
    CHECK(press(ST_BTN_ENV) == 0 && !strcmp(at(4, 2), "STUDIO BASS SOUND"));
    char name[12];
    snprintf(name, sizeof name, "%.8s", MD_ARP2600.processor.params[0].name);
    for (char *q = name; *q; q++) if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32);
    CHECK(!strcmp(at(4, 56), name));
    const md_param_desc_t *pd = &MD_ARP2600.processor.params[1];
    CHECK(has("FILTER  ROW 1/9"));
    int32_t before, after;
    CHECK(md_edit_param_get(&E, 0, pd->id, &before) == MD_OK);
    int32_t clicks = before + 3 <= pd->max ? 3 : -3;
    turn(ST_ENC_KNOB2, clicks);
    CHECK(md_edit_param_get(&E, 0, pd->id, &after) == MD_OK && after != before && md_edit_can_undo(&E));
    CHECK(frames(3) == 0);
    const md_session_capture_t *cap;
    CHECK(capture(&cap) == 0 && cap->base[0][1] == after);   /* heard */
    CHECK(has("EDITED"));
    /* the rows: SELECT, then back */
    turn(ST_ENC_SELECT, 1);
    CHECK(has("ROW 2/"));
    /* the lead's instrument: its choices, ALGORITHM */
    CHECK(press(ST_BTN_GLO) == 0 && !strcmp(at(4, 2), "STUDIO LEAD SOUND"));
    turn(ST_ENC_ALGORITHM, 1);
    CHECK(proj()->track[1].instrument == MD_SYNTHEX.processor.id);
    CHECK(frames(4) == 0 && capture(&cap) == 0 && cap->choice[1] == 1);
    turn(ST_ENC_ALGORITHM, 1);
    CHECK(proj()->track[1].instrument == MD_HARMONIC.processor.id);
    CHECK(press(ST_BTN_ENV) == 0);
    turn(ST_ENC_ALGORITHM, 1);
    CHECK(has("ONE INSTRUMENT HERE"));
    /* LFO, LFO again: the drums, then the effects box */
    CHECK(press(ST_BTN_LFO) == 0 && !strcmp(at(4, 2), "STUDIO DRUMS SOUND"));
    CHECK(press(ST_BTN_LFO) == 0 && !strcmp(at(4, 2), "STUDIO BOX SOUND") && led[ST_BTN_LFO] == 1);
    return 0;
}

/* STEPS: a key a step, the rows, the edit operations and undo; the playhead on the lights */
static int test_steps(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_SEQ) == 0 && !strcmp(at(4, 2), "STUDIO BASS A") && led[ST_BTN_SEQ] == 1);
    key(0);
#define p (&proj()->bank.pattern[0][0]) /* (the editor's project moves between its buffers: fetched afresh) */
    CHECK(p->step[0].gate == 75 && p->step[0].payload == 60 && led[ST_LED_KEY(0)] == 1);
    key(3);
    CHECK(p->step[3].gate && ST.cursor == 3);
    turn(ST_ENC_KNOB1, 2);                                   /* the pitch of the step under the cursor */
    CHECK(p->step[3].payload == 62 && !strcmp(at(4, 78), "D4"));
    turn(ST_ENC_KNOB2, -3);                                  /* its gate */
    CHECK(p->step[3].gate == 60);
    key(0);                                                  /* a note again: a rest */
    CHECK(!p->step[0].gate && led[ST_LED_KEY(0)] == 0);
    turn(ST_ENC_SELECT, 3);                                  /* the cursor back to step 4 */
    CHECK(ST.cursor == 3);
    /* rows: SEL; the mono pattern has no CHORD row */
    CHECK(press(ST_BTN_SEL) == 0 && ST.step_row == ST_ROW_FLAGS && has("FLAGS  STEP 4/16"));
    turn(ST_ENC_KNOB1, 1);
    CHECK(p->step[3].flags == MD_STEP_TIE);
    (void)press(ST_BTN_SEL);                                 /* LOCK */
    turn(ST_ENC_KNOB2, 1);
    CHECK(proj()->bank.lock_count == 1 && proj()->bank.locks[0].step == MD_LOCK_STEP(0, 0, 3));
    (void)press(ST_BTN_SEL);                                 /* PATTERN */
    turn(ST_ENC_KNOB1, -8);
    CHECK(p->meta.length == 8);
    turn(ST_ENC_ALGORITHM, 1);                               /* the division */
    CHECK(p->meta.division == MD_DIV_8TH);
    (void)press(ST_BTN_SEL);                                 /* EDIT: COPY, then to B and PASTE */
    CHECK(ST.step_row == ST_ROW_EDIT);
    CHECK(press(ST_BTN_REC) == 0 && has("COPIED"));
    turn(ST_ENC_PRESETS, 1);
    CHECK(!strcmp(at(4, 2), "STUDIO BASS B"));
    turn(ST_ENC_KNOB1, 1);
    CHECK(press(ST_BTN_REC) == 0 && proj()->bank.pattern[0][1].step[3].payload == 62 && proj()->bank.pattern[0][1].meta.length == 8);
    turn(ST_ENC_KNOB1, 9);                                   /* UNDO: the paste goes */
    CHECK(press(ST_BTN_REC) == 0 && !proj()->bank.pattern[0][1].step[3].gate && has("UNDONE"));
    /* a mode the instrument cannot play is refused, saying so */
    CHECK(press(ST_BTN_SEL) == 0 && ST.step_row == ST_ROW_REC && has("RECORD  STEP"));
    (void)press(ST_BTN_SEL); (void)press(ST_BTN_SEL); (void)press(ST_BTN_SEL); (void)press(ST_BTN_SEL);   /* to PATTERN */
    CHECK(ST.step_row == ST_ROW_PATTERN);
    turn(ST_ENC_KNOB4, 1);
    CHECK(has("MODE: THE PATTERN CLEARED") || has("NOT ON THIS PART"));
    /* the playhead: running, one lit key goes dark or a dark one glows */
    turn(ST_ENC_PRESETS, -1);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(40) == 0 && ST.running && led[ST_BTN_PLAY] == 1);
    uint32_t glow = 0;
    for (uint32_t i = 0; i < 8u; i++) glow += led[ST_LED_KEY(i)] == 2u || (p->step[i].gate && !led[ST_LED_KEY(i)]);
    CHECK(glow == 1u);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(2) == 0 && !ST.running);
    return 0;
#undef p
}

/* a key's release goes to what its press did; SEL's map and hold; FX held; HOME */
static int test_modifiers(void)
{
    CHECK(band() == 0 && studio() == 0);
    md_session_snapshot_t snap;
    /* a live note on the lead, the page and octave changed under it: its release still ends it */
    CHECK(press(ST_BTN_GLO) == 0);
    (void)st_ui(&ST, ST_EV_KEY_DOWN, 5, 100);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 1u);
    CHECK(press(ST_BTN_SEQ) == 0 && press(ST_BTN_OCT_UP) == 0);
    (void)st_ui(&ST, ST_EV_KEY_UP, 5, 0);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 0u);
    /* SEL held: the map on screen; key 1 mutes the bass, key 12 launches the bass's B; the release changes no row */
    uint8_t row = ST.step_row;
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(frame() == 0);
    key(0);
    key(11);
    CHECK(proj()->track[0].flags & MD_TRACK_MUTE);
    CHECK(proj()->track[0].pattern == 1);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(frame() == 0 && ST.step_row == row && ST.page == ST_STEPS);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && (snap.mute_mask & 1u));
    /* held 0.6 s: LIVE, with the map; let go: LIVE stays; SEL short: back */
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(frames(110) == 0 && ST.page == ST_LIVE && has("KEYS 1-5 MUTE"));
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(frame() == 0 && ST.page == ST_LIVE && !has("KEYS 1-5 MUTE"));
    CHECK(press(ST_BTN_SEL) == 0 && ST.page == ST_STEPS);
    /* FX held + KNOB1: the master's cutoff, the master on; FX's release opens no page */
    int32_t cut;
    CHECK(proj()->fx[MD_FX_SLOT_MASTER].flags & MD_FX_BYPASS);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_FX, 0);
    turn(ST_ENC_KNOB1, -10);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_FX, 0);
    CHECK(frame() == 0 && ST.page == ST_STEPS && !(proj()->fx[MD_FX_SLOT_MASTER].flags & MD_FX_BYPASS));
    CHECK(md_edit_param_get(&E, 0, MD_TARGET_MASTER_FILTER | MD_FX_FILTER.processor.params[1].id, &cut) == MD_OK);
    CHECK(cut < MD_FX_FILTER.processor.params[1].initial || cut == MD_FX_FILTER.processor.params[1].min);
    /* FX short: MIX, INSERTS, RETURNS, MASTER, round */
    CHECK(press(ST_BTN_FX) == 0 && ST.page == ST_MIX && led[ST_BTN_FX] == 1);
    turn(ST_ENC_KNOB4, 10);
    CHECK(ST.track == 1 && proj()->track[1].send[MD_MIX_BUS_REVERB] == 3280u);   /* the track the pages had: the lead */
    CHECK(press(ST_BTN_FX) == 0 && ST.page == ST_INSERTS);
    turn(ST_ENC_SELECT, -1);
    turn(ST_ENC_PRESETS, 1);
    CHECK(ST.track == 0 && has("NONE: THE GRAPH IS FIXED"));   /* the bass has no insert: refused, and why */
    turn(ST_ENC_SELECT, 1);                            /* the lead's phaser */
    CHECK(has("PHASER"));
    turn(ST_ENC_KNOB1, 2);
    CHECK(md_edit_can_undo(&E));
    CHECK(press(ST_BTN_FX) == 0 && ST.page == ST_RETURNS && press(ST_BTN_FX) == 0 && ST.page == ST_MASTER);
    CHECK(press(ST_BTN_FX) == 0 && ST.page == ST_MIX);
    /* HOME + PLAY: everything silent, HOME's release stays; a short HOME: back to PERFORM */
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_HOME, 0);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_PLAY, 0);
    CHECK(st_ui(&ST, ST_EV_BTN_UP, ST_BTN_PLAY, 0) == 0 && st_ui(&ST, ST_EV_BTN_UP, ST_BTN_HOME, 0) == 0 && !ST.running);
    CHECK(frame() == 0 && has("ALL SILENT"));
    CHECK(press(ST_BTN_HOME) == 1);
    return 0;
}

/* step entry: the keys write the cursor's step and move it on; a rest, a tie, undo; a chord on the strings */
static int test_entry(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_SEQ) == 0 && press(ST_BTN_REC) == 0 && ST.entry && led[ST_BTN_REC] == 1);
    key(7);                                                  /* C4 */
#define p (&proj()->bank.pattern[0][0]) /* (the editor's project moves between its buffers: fetched afresh) */
    CHECK(p->step[0].payload == 60 && ST.cursor == 1);
    CHECK(press(ST_BTN_OCT_UP) == 0 && p->step[1].flags == MD_STEP_TIE && ST.cursor == 2);   /* a tie */
    CHECK(press(ST_BTN_ARP) == 0 && !p->step[2].gate && ST.cursor == 3);                       /* a rest */
    key(9);
    CHECK(p->step[3].payload == 62 && ST.cursor == 4);
    CHECK(press(ST_BTN_OCT_DOWN) == 0 && !p->step[3].gate);                                    /* undo: the last */
    CHECK(press(ST_BTN_REC) == 0 && !ST.entry);
    /* the strings' pattern made a chord pattern, a minor chord held and let go */
    CHECK(press(ST_BTN_SEQ) == 0 && press(ST_BTN_SEQ) == 0 && ST.track == 2);
    (void)press(ST_BTN_SEL); (void)press(ST_BTN_SEL); (void)press(ST_BTN_SEL);              /* PATTERN */
    turn(ST_ENC_KNOB4, 1);
    CHECK(proj()->bank.pattern[2][0].meta.mode == MD_PATTERN_CHORD);
    CHECK(press(ST_BTN_REC) == 0 && ST.entry);
    uint32_t c0 = ST.cursor;                                 /* (one cursor for every track) */
    const uint32_t chord[3] = {4, 7, 11};                   /* A3 C4 E4 */
    for (uint32_t i = 0; i < 3u; i++) (void)st_ui(&ST, ST_EV_KEY_DOWN, chord[i], 100);
    CHECK(frame() == 0);
    for (uint32_t i = 0; i < 3u; i++) (void)st_ui(&ST, ST_EV_KEY_UP, chord[i], 0);
    CHECK(frame() == 0);
    CHECK(proj()->bank.pattern[2][0].step[c0].payload == (57u | MD_CHORD_MINOR << 8) && ST.cursor == c0 + 1u);
    for (uint32_t i = 0; i < 2u; i++) (void)st_ui(&ST, ST_EV_KEY_DOWN, chord[i] + 1u, 100);
    for (uint32_t i = 0; i < 2u; i++) (void)st_ui(&ST, ST_EV_KEY_UP, chord[i] + 1u, 0);
    CHECK(frame() == 0 && has("NOT A CHORD IT KNOWS") && ST.cursor == c0 + 1u);
    md_session_snapshot_t snap;
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 0u);
    /* the tempo on LIVE */
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(frames(110) == 0 && ST.page == ST_LIVE && !ST.entry);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    turn(ST_ENC_ALGORITHM, 5);
    CHECK(proj()->bpm_q8 == 125u * 256u && frames(3) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.bpm_q8 == 125u * 256u);
    (void)dump;
    return 0;
#undef p
}

/* SONG (ARP): sections made, set and played from the one edited, a launch, mutes and loop, the edit row, ARP held
 * with PLAY from another page, and leaving switches the song off */
static md_session_snapshot_t snapnow(void) { md_session_snapshot_t n; (void)md_session_snapshot(&S, &n); return n; }
static int test_song(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_ARP) == 0 && ST.page == ST_SONG && has("NO SECTIONS: REC ADDS ONE") && led[ST_BTN_ARP] == 1);
    CHECK(press(ST_BTN_PLAY) == 0 && has("NO SECTIONS: REC ADDS ONE") && !ST.running);
    CHECK(press(ST_BTN_REC) == 0 && proj()->song_count == 1 && has("THE FIRST SECTION"));
    const md_section_t *x = &proj()->section[0];
    CHECK(x->bars == 4 && x->pattern[0] == 0 && x->pattern[3] == 0);
    turn(ST_ENC_KNOB1, 5);
    CHECK(proj()->section[0].pattern[0] == MD_PATTERN_REST && !strcmp(at(4, 78), "REST"));
    turn(ST_ENC_KNOB1, -1);
    CHECK(proj()->section[0].pattern[0] == MD_PATTERN_HOLD);
    turn(ST_ENC_KNOB1, -4);
    turn(ST_ENC_ALGORITHM, -3);
    turn(ST_ENC_PRESETS, 2);
    CHECK(proj()->section[0].pattern[0] == 0 && proj()->section[0].bars == 1 && proj()->section[0].transpose == 2);
    CHECK(has("SECTION 1/1  1 BARS +2"));
    CHECK(press(ST_BTN_REC) == 0 && proj()->song_count == 2 && ST.section == 1 && has("ADDED: A COPY AFTER IT"));
    turn(ST_ENC_KNOB1, 1);                                   /* the bass plays B in the second */
    turn(ST_ENC_PRESETS, -2);
    CHECK(proj()->section[1].pattern[0] == 1 && proj()->section[0].pattern[0] == 0 && has(">") == 0);
    /* played from the section edited (the second), looping */
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && ST.running);
    md_session_snapshot_t n = snapnow();
    CHECK(n.song_playing && n.song_current == 1 && n.song_next == 0 && n.pattern[0] == 1);
    CHECK(led[14 + 1] == 2 && led[14 + 0] == 1 && has("> 2  B A A A"));   /* playing: bright; the rest lit */
    CHECK(frames(400) == 0);                                 /* past a bar at 120 BPM (two seconds; the message gone) */
    n = snapnow();
    CHECK(n.song_playing && n.song_current == 0 && n.pattern[0] == 0 && has("SECTION 1 BAR 1/1  NEXT 2"));
    key(1);                                                  /* the second, from the next bar line */
    n = snapnow();
    CHECK(n.song_launched && n.song_next == 1 && has("NEXT, FROM THE NEXT BAR") && ST.section == 1);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(2) == 0 && !ST.running);
    /* mutes and the end */
    CHECK(press(ST_BTN_SEL) == 0 && ST.row == ST_SONG_MUTES && has("MUTES  ALGO: LOOPS"));
    turn(ST_ENC_KNOB2, 1);
    turn(ST_ENC_ALGORITHM, -1);
    CHECK(proj()->section[1].mute_mask == 2u && proj()->loop == 0 && has("MUTES  ALGO: ENDS") && !strcmp(at(63, 78), "MUTED"));
    /* the edit row: delete the second, undo it */
    CHECK(press(ST_BTN_SEL) == 0 && ST.row == ST_SONG_EDIT);
    turn(ST_ENC_KNOB1, 2);
    CHECK(press(ST_BTN_REC) == 0 && proj()->song_count == 1 && ST.section == 0 && has("SECTION DELETED"));
    turn(ST_ENC_KNOB1, 1);
    CHECK(press(ST_BTN_REC) == 0 && proj()->song_count == 2 && has("UNDONE"));
    /* ARP held with PLAY on another page: the song from the section edited; ARP's own page change is not made */
    CHECK(press(ST_BTN_SEQ) == 0 && ST.page == ST_STEPS);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_ARP, 0);
    CHECK(press(ST_BTN_PLAY) == 0);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_ARP, 0);
    CHECK(frames(3) == 0 && ST.page == ST_STEPS && ST.running && snapnow().song_playing && snapnow().song_current == ST.section);
    /* not looping: the song ends, the transport stops */
    CHECK(frames(800) == 0 && !snapnow().running && snapnow().song_ends == 1u);
    /* leaving switches it off */
    CHECK(press(ST_BTN_ARP) == 0 && press(ST_BTN_PLAY) == 0 && frames(3) == 0 && snapnow().song_playing);
    st_leave(&ST);
    CHECK(blocks(2) == 0 && !snapnow().song_playing);
    return 0;
}

/* REC while the band plays: the record row's settings, a count-in, one pass written where it was played (quantized),
 * the pass undone on the edit row */
static int test_pass(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_SEQ) == 0 && ST.track == 0);
    for (uint32_t i = 0; i < 5u; i++) (void)press(ST_BTN_SEL);
    CHECK(ST.step_row == ST_ROW_REC && has("RECORD  STEP"));
    turn(ST_ENC_KNOB2, 1);
    CHECK(ST.count_in == 1 && !strcmp(at(63, 78), "1"));
    CHECK(press(ST_BTN_PLAY) == 0 && frames(20) == 0 && ST.running);
    CHECK(press(ST_BTN_REC) == 0 && ST.rec && has("COUNT-IN: PLAY AFTER IT"));
    uint32_t i = 0;
    while (R.state != MD_REC_PASS && i++ < 2000u) CHECK(frame() == 0);
    CHECK(R.state == MD_REC_PASS && (has("REC") || has("COUNT")));
    CHECK(frames(40) == 0);
    md_position_t at_on = snapnow().position;
    (void)st_ui(&ST, ST_EV_KEY_DOWN, 7, 100);                /* C4, held a little */
    CHECK(frames(10) == 0);
    (void)st_ui(&ST, ST_EV_KEY_UP, 7, 0);
    i = 0;
    while (ST.rec && i++ < 2000u) CHECK(frame() == 0);
    CHECK(!ST.rec && R.state == MD_REC_OFF && has("PASS WRITTEN"));
    /* the step whose start is nearest (the pattern: sixteen sixteenths from the transport's start) */
    uint32_t u = (at_on.quarter % 4u) * MD_UNITS_PER_QUARTER + at_on.unit, six = MD_UNITS_PER_QUARTER / 4u;
    uint32_t want = (u + six / 2u) / six % 16u, found = 99, notes = 0;
    for (uint32_t k = 0; k < 16u; k++)
        if (proj()->bank.pattern[0][0].step[k].gate) { notes++; found = k; }
    CHECK(notes == 1u && found == want && proj()->bank.pattern[0][0].step[found].payload == 60);
    /* undone on the edit row */
    for (uint32_t k = 0; k < 5u; k++) (void)press(ST_BTN_SEL);
    CHECK(ST.step_row == ST_ROW_EDIT);
    turn(ST_ENC_KNOB1, 5);
    CHECK(press(ST_BTN_REC) == 0 && !proj()->bank.pattern[0][0].step[found].gate);
    return 0;
}

/* review: arming on the pattern a song plays does not relaunch it (B1); a pass armed when a song ends by itself
 * ends with it (B2); ARP held with a key: the key's, and no SONG (S2) */
static int test_pass_review(void)
{
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_ARP) == 0 && press(ST_BTN_REC) == 0);       /* [bass A, 4 bars] */
    turn(ST_ENC_ALGORITHM, -2);                              /* 2 bars */
    turn(ST_ENC_KNOB1, 1);                                   /* the bass's B */
    CHECK(press(ST_BTN_REC) == 0);                           /* [B, 2 bars][B, 2 bars] */
    turn(ST_ENC_KNOB1, -1);                                  /* the second: A */
    CHECK(press(ST_BTN_SEL) == 0 && ST.row == ST_SONG_MUTES);
    turn(ST_ENC_ALGORITHM, -1);                              /* the song ends */
    CHECK(!proj()->loop);
    (void)press(ST_BTN_SEL); (void)press(ST_BTN_SEL);      /* back to SECTION (through EDIT) */
    turn(ST_ENC_SELECT, -1);
    CHECK(ST.row == ST_SONG_SECTION && proj()->section[0].pattern[0] == 1 && proj()->section[1].pattern[0] == 0 && ST.section == 0);
    turn(ST_ENC_PRESETS, 0);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && snapnow().song_playing && snapnow().pattern[0] == 1);
    CHECK(press(ST_BTN_SEQ) == 0 && ST.track == 0);
    turn(ST_ENC_PRESETS, 1);                                 /* the steps of B, which plays */
    for (uint32_t i = 0; i < 8u && ST.step_row != ST_ROW_REC; i++) (void)press(ST_BTN_SEL);
    CHECK(ST.step_row == ST_ROW_REC && ST.pattern[0] == 1);
    CHECK(press(ST_BTN_REC) == 0 && ST.rec);
    uint32_t i = 0;
    while (snapnow().song_current != 1 && i++ < 2000u) CHECK(frame() == 0);
    CHECK(frames(20) == 0 && snapnow().song_current == 1 && snapnow().pattern[0] == 0);   /* the song's A, not B again */
    /* the song ends (it does not loop): the pass ends with the band */
    i = 0;
    while (snapnow().running && i++ < 3000u) CHECK(frame() == 0);
    CHECK(frames(3) == 0 && !snapnow().running && !ST.rec && R.state == MD_REC_OFF);
    CHECK(!ST.entry);                                        /* stopped: the keys toggle steps, nothing recorded */
    /* a drum step written, then a step key on the bass: the bass's own last note, not the drum's mask as a pitch */
    CHECK(press(ST_BTN_SEQ) == 0 && press(ST_BTN_SEQ) == 0 && press(ST_BTN_SEQ) == 0 && ST.track == 3);
    for (uint32_t i = 0; i < 8u && ST.step_row != ST_ROW_NOTE; i++) (void)press(ST_BTN_SEL);
    if (proj()->bank.pattern[3][ST.pattern[3]].step[5].gate) key(5);     /* (a step of the scene's: off first) */
    key(5);
    CHECK(ST.page == ST_STEPS && proj()->bank.pattern[3][ST.pattern[3]].step[5].gate != 0);
    CHECK(press(ST_BTN_SEQ) == 0 && press(ST_BTN_SEQ) == 0 && ST.track == 0);
    turn(ST_ENC_PRESETS, 1);
    if (proj()->bank.pattern[0][ST.pattern[0]].step[12].gate) key(12);
    key(12);
    const md_step_t *bass = &proj()->bank.pattern[0][ST.pattern[0]].step[12];
    CHECK(bass->gate && bass->payload >= 24u);
    /* ARP held with a key on STEPS: the step toggled, the page stays */
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_ARP, 0);
    key(3);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_ARP, 0);
    CHECK(frame() == 0 && ST.page == ST_STEPS);
    return 0;
}

/* an SMK-37: nothing painted while the band plays, though the controls and lights work; all of it when it stops */
static int test_smk_lcd(void)
{
    smk = 1;
    CHECK(band() == 0 && studio() == 0);
    CHECK(press(ST_BTN_SEQ) == 0 && press(ST_BTN_PLAY) == 0 && frames(4) == 0 && ST.running);
    painted = 0;
    key(2);
    turn(ST_ENC_KNOB1, 1);
    CHECK(frames(20) == 0 && painted == 0);
    CHECK(proj()->bank.pattern[0][0].step[2].payload == 61 && led[ST_LED_KEY(2)] != 0);   /* edited and lit */
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && !ST.running);
    CHECK(painted > 20u && has("C#4"));
    smk = 0;
    return 0;
}

/* M4-07: an SMK-37's pads (steps on STEPS; mutes, everyone back, undo, PLAY, patterns, solo, tracks elsewhere), its
 * faders (the four levels, one move one undo), < > (SELECT), KNOB BANK (LIVE) and the top row's lights */
static void pad(uint32_t k) { st_pad(&ST, k, 100); (void)frame(); st_pad(&ST, k, 0); (void)frame(); }
static int test_smk_controls(void)
{
    smk = 1; lamps = 3;
    memset(led, 0, sizeof led);
    CHECK(band() == 0 && studio() == 0);
    CHECK(led[ST_LED_XBTN(ST_BTN_LEFT)] == 2 && led[ST_LED_XBTN(ST_BTN_KNOB_BANK)] == 1);   /* (it opens on LIVE) */
    CHECK(press(ST_BTN_SEQ) == 0 && !strcmp(at(4, 2), "STUDIO BASS A") && led[ST_LED_XBTN(ST_BTN_KNOB_BANK)] == 0);
#define q (&proj()->bank.pattern[0][0])
    CHECK(q->meta.length == 16);
    uint8_t had0 = q->step[0].gate != 0, had9 = q->step[9].gate != 0;
    pad(0); pad(9);                                               /* steps 1 and 10 */
    CHECK((q->step[0].gate != 0) != had0 && (q->step[9].gate != 0) != had9);
    CHECK(led[ST_LED_PAD(1)] == (q->step[9].gate ? 2u : 0u));    /* the top row: steps 9..16 */
    for (uint32_t i = 0; i < 8u; i++) CHECK(led[ST_LED_PAD(i)] == (q->step[8u + i].gate ? 2u : 0u));
#undef q
    /* elsewhere (MIX): mutes, everyone back, solo, patterns, tracks */
    CHECK(press(ST_BTN_FX) == 0 && ST.page == ST_MIX && ST.track == 0);
    for (uint32_t t = 0; t < MD_TRACKS; t++) pad(t);              /* all five muted */
    for (uint32_t t = 0; t < MD_TRACKS; t++) CHECK(proj()->track[t].flags & MD_TRACK_MUTE);
    pad(12);
    CHECK((proj()->track[0].flags & MD_TRACK_SOLO) && led[ST_LED_PAD(4)] == 1);
    pad(5);
    for (uint32_t t = 0; t < MD_TRACKS; t++) CHECK(!(proj()->track[t].flags & (MD_TRACK_MUTE | MD_TRACK_SOLO)));
    CHECK(led[ST_LED_PAD(4)] == 0);
    pad(9);                                                       /* the bass's B */
    CHECK(proj()->track[0].pattern == 1 && ST.pattern[0] == 1 && frames(2) == 0);
    CHECK(led[ST_LED_PAD(1)] == 2 && led[ST_LED_PAD(0)] == 0);   /* stopped: blue the one that will play */
    pad(14); CHECK(ST.track == 1);
    pad(13); pad(13); CHECK(ST.track == 4);                       /* round: the box */
    pad(14); CHECK(ST.track == 0);
    /* the faders: strings, bass, drums, box; a move is one undo; pad 7 undoes it */
    int32_t was = proj()->track[2].level;
    st_fader(&ST, 0, 64); st_fader(&ST, 0, 100); (void)frame();
    CHECK(proj()->track[2].level == 100 * 32767 / 127);
    int32_t box = proj()->track[4].level;
    st_fader(&ST, 3, 10); (void)frame();
    CHECK(proj()->track[4].level == 10 * 32767 / 127 && box != 10 * 32767 / 127);
    pad(6);                                                       /* undo: the box's move, the strings' kept */
    CHECK(proj()->track[4].level == box && proj()->track[2].level == 100 * 32767 / 127);
    st_fader(&ST, 1, 0); (void)frame(); pad(6);
    CHECK(proj()->track[0].level != 0);
    CHECK(was >= 0);
    /* a fader still for more than 0.6 s: the next touch is another move, its own undo */
    st_fader(&ST, 2, 20); now_ms += 1000; st_fader(&ST, 2, 40); (void)frame();
    CHECK(proj()->track[3].level == 40 * 32767 / 127);
    pad(6); CHECK(proj()->track[3].level == 20 * 32767 / 127);
    /* < > turn SELECT (on MIX, the track); KNOB BANK: LIVE and back */
    CHECK(press(ST_BTN_RIGHT) == 0 && ST.track == 1 && press(ST_BTN_LEFT) == 0 && ST.track == 0);
    CHECK(press(ST_BTN_KNOB_BANK) == 0 && ST.page == ST_LIVE && led[ST_LED_XBTN(ST_BTN_KNOB_BANK)] == 1);
    CHECK(press(ST_BTN_KNOB_BANK) == 0 && ST.page == ST_MIX);
    /* while it plays: the five mutes hold over bar lines, in the project and in audio; pad 6 lets them all go */
    pad(7); CHECK(frames(4) == 0 && ST.running);
    for (uint32_t t = 0; t < MD_TRACKS; t++) { pad(t); CHECK(frames(30) == 0); }
    for (uint32_t i = 0; i < 12u; i++) {
        CHECK(frames(40) == 0);
        md_session_snapshot_t n = snapnow();
        if (n.mute_mask != 0x1fu) printf("  mute mask %x after %u x 40 blocks\n", n.mute_mask, i);
        CHECK(n.mute_mask == 0x1fu);
        for (uint32_t t = 0; t < MD_TRACKS; t++) CHECK(proj()->track[t].flags & MD_TRACK_MUTE);
    }
    pad(5); CHECK(frames(4) == 0 && snapnow().mute_mask == 0u);
    pad(7); CHECK(frames(4) == 0 && !ST.running);
    /* pad 16: the edited track's steps, where the pads are its steps */
    pad(15); CHECK(ST.page == ST_STEPS && ST.track == 0);
    /* review B1, B2: in step entry and in a pass the pads and faders wait (no mute, launch, undo or level) */
    int32_t strings = proj()->track[2].level, bass = proj()->track[0].level;
    CHECK(press(ST_BTN_REC) == 0 && ST.entry);
    pad(0); pad(6); pad(10);
    CHECK(!strcmp(ST.msg, "PADS WAIT FOR THE PASS") && !(proj()->track[0].flags & MD_TRACK_MUTE));
    CHECK(proj()->track[0].pattern == 1 && ST.pattern[0] == 1 && ST.entry);
    st_fader(&ST, 0, 5); (void)frame();
    CHECK(proj()->track[2].level == strings && !strcmp(ST.msg, "FADERS WAIT FOR THE PASS"));
    CHECK(press(ST_BTN_REC) == 0 && !ST.entry);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(4) == 0 && ST.running);
    CHECK(press(ST_BTN_REC) == 0 && ST.rec);                   /* a pass armed */
    pad(6); pad(1); st_fader(&ST, 1, 5); (void)frame();
    CHECK(ST.rec && proj()->track[0].level == bass && !(proj()->track[1].flags & MD_TRACK_MUTE));
    CHECK(press(ST_BTN_REC) == 0 && !ST.rec);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && !ST.running);
    /* leaving: the pads idle for PERFORM's lights */
    led[ST_LED_PAD(1)] = 2; ST.pad_sent[1] = 2;
    st_leave(&ST);
    for (uint32_t i = 0; i < 8u; i++) CHECK(led[ST_LED_PAD(i)] == 0);
    /* an FM-1: no lamp of the SMK's is sent */
    smk = 0; lamps = 0;
    memset(led, 0, sizeof led);
    CHECK(band() == 0 && studio() == 0 && frames(2) == 0);
    for (uint32_t i = 0x80u; i < 256u; i++) CHECK(led[i] == 0);
    return 0;
}

/* the budget: a drum pattern no denser than the densest rhythm, from keys, the HIT knob and a paste; the strings'
 * live keys within four voices with the chord pattern playing; a MIDI note released where it sounded */
static int test_budget(void)
{
    CHECK(band() == 0 && studio() == 0);
    for (uint32_t i = 0; i < 4u; i++) CHECK(press(ST_BTN_SEQ) == 0);
    CHECK(ST.page == ST_STEPS && ST.track == 3);
    CHECK(proj()->bank.pattern[3][0].meta.mode == MD_PATTERN_DRUM);
    /* pattern D (empty in the band's bank): sounds 0..5 on steps 0..5, a key each */
    turn(ST_ENC_PRESETS, 3);
    CHECK(!strcmp(at(4, 2), "STUDIO DRUMS D"));
    const md_seq_pattern_t *d = &proj()->bank.pattern[3][3];
    CHECK(pop16(drum_mask(d, 0)) == 0u);
    for (uint32_t v = 0; v < 6u; v++) {
        turn(ST_ENC_KNOB1, v ? 1 : 0);                       /* the sound (KNOB1 on a drum pattern) */
        CHECK(ST.drum_voice == v);
        key(v);
        d = &proj()->bank.pattern[3][3];
        CHECK(d->step[v].gate && (d->step[v].payload >> v & 1u));
    }
    turn(ST_ENC_KNOB1, 1);                                   /* a seventh sound: refused, and why */
    key(6);
    d = &proj()->bank.pattern[3][3];
    CHECK(!d->step[6].gate && has("DRUMS: 6 SOUNDS MAX (CPU)"));
    /* five hits on step 0 with the HIT knob (sounds 0..4), a sixth refused */
    turn(ST_ENC_SELECT, -6);
    CHECK(ST.cursor == 0);
    for (uint32_t v = 1; v < 5u; v++) { ST.drum_voice = (uint8_t)v; turn(ST_ENC_KNOB2, 1); }
    d = &proj()->bank.pattern[3][3];
    CHECK(pop16(d->step[0].payload) == 5u);
    ST.drum_voice = 5; turn(ST_ENC_KNOB2, 1);
    d = &proj()->bank.pattern[3][3];
    CHECK(pop16(d->step[0].payload) == 5u && has("DRUMS: 5 HITS A STEP (CPU)"));
    /* the box: its patterns stay one sound a step */
    CHECK(md_edit_mode(&E, 4, 1, MD_PATTERN_DRUM) == ST_ERR_BUDGET && !strcmp(budget.why, "BOX: ONE SOUND A STEP (CPU)"));
    CHECK(md_edit_mode(&E, 4, 1, MD_PATTERN_CHORD) == ST_ERR_BUDGET && proj()->bank.pattern[4][1].meta.mode == MD_PATTERN_MONO);
    /* the band's own A, as dense as it was, may be pasted onto itself and edited lighter */
    CHECK(budget.sounds[3][0] == pop16(drum_mask(&proj()->bank.pattern[3][0], 0)));
    /* the strings: the chord pattern playing, a live key refused; stopped, four keys and no fifth */
    CHECK(press(ST_BTN_EDIT) == 0 && ST.track == 2);
    md_step_t ch = {.payload = 57u | MD_CHORD_MINOR7 << 8, .velocity = 100, .gate = 100, .probability = 100};
    CHECK(md_edit_mode(&E, 2, 0, MD_PATTERN_CHORD) == MD_OK && md_edit_step(&E, 2, 0, 0, &ch) == MD_OK);
    CHECK(proj()->bank.pattern[2][0].meta.mode == MD_PATTERN_CHORD);
    /* a chord held into the next chord's attack (gate over 100 %): refused; into a tied step it may */
    md_step_t ch2 = ch; ch2.payload = 60u | MD_CHORD_MAJOR << 8;
    CHECK(md_edit_step(&E, 2, 0, 1, &ch2) == MD_OK);
    ch.gate = 150;
    CHECK(md_edit_step(&E, 2, 0, 0, &ch) == ST_ERR_BUDGET && !strcmp(budget.why, "CHORDS: NO OVERLAP (CPU)"));
    ch2.flags = MD_STEP_TIE;
    CHECK(md_edit_step(&E, 2, 0, 1, &ch2) == MD_OK && md_edit_step(&E, 2, 0, 0, &ch) == MD_OK);
    ch.gate = 100; ch2.flags = 0;
    CHECK(md_edit_step(&E, 2, 0, 0, &ch) == MD_OK && md_edit_step(&E, 2, 0, 1, &ch2) == MD_OK);
    /* swung: a step may be 2 x (100 - swing) % long, so a gate of 75 overlaps at swing 70 (60 %) */
    ch.gate = 60;
    CHECK(md_edit_step(&E, 2, 0, 0, &ch) == MD_OK);
    CHECK(md_edit_pattern(&E, 2, 0, MD_PAT_SWING, 70) == MD_OK);
    ch.gate = 75;
    CHECK(md_edit_step(&E, 2, 0, 0, &ch) == ST_ERR_BUDGET && !strcmp(budget.why, "CHORDS: NO OVERLAP (CPU)"));
    ch.gate = 60;
    CHECK(md_edit_step(&E, 2, 0, 0, &ch) == MD_OK);
    CHECK(md_edit_pattern(&E, 2, 0, MD_PAT_SWING, 50) == MD_OK);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(4) == 0 && ST.running);
    md_session_snapshot_t snap;
    (void)st_ui(&ST, ST_EV_KEY_DOWN, 20, 100);
    CHECK(frame() == 0 && has("STRINGS: 4 VOICES (CPU)") && ST.key[20].token == 0);
    (void)st_ui(&ST, ST_EV_KEY_UP, 20, 0);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(40) == 0 && !ST.running);
    for (uint32_t k = 0; k < 5u; k++) (void)st_ui(&ST, ST_EV_KEY_DOWN, 12u + k, 100);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 4u);
    for (uint32_t k = 0; k < 5u; k++) (void)st_ui(&ST, ST_EV_KEY_UP, 12u + k, 0);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 0u);
    /* a MIDI note on the strings, the live track changed, its release: no note left */
    st_midi_note(&ST, 60, 100);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 1u);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(frames(110) == 0 && ST.page == ST_LIVE);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    turn(ST_ENC_SELECT, -2);
    CHECK(ST.live_track == 0);
    st_midi_note(&ST, 60, 0);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 0u);
    /* and one held when STUDIO is left */
    st_midi_note(&ST, 62, 100);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 1u);
    st_leave(&ST);
    CHECK(frames(2) == 0 && md_session_snapshot(&S, &snap) == MD_OK && snap.owned_notes == 0u);
    return 0;
}

/* decision 017: the four macros on LIVE's knobs move what is sent from the project's own values (the project is not
 * changed), PERFORM's way; REC on LIVE puts them back as saved; SAVE keeps them */
static int32_t lim(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t raw(uint32_t t, uint16_t target) { int32_t v = 0; (void)md_edit_param_get(&E, t, target, &v); return v; }
static int32_t inst_now(uint32_t t, md_param_id_t id) { int32_t v = -1; (void)md_instrument_param_get(&inst[t], id, &v); return v; }
static int32_t fx_now(md_effect_t *f, md_param_id_t id) { int32_t v = -1; (void)md_effect_param_get(f, id, &v); return v; }
static const md_param_desc_t *pdesc(const md_processor_desc_t *d, md_param_id_t id)
{
    for (uint32_t i = 0; i < d->param_count; i++) if (d->params[i].id == id) return &d->params[i];
    return NULL;
}
static int test_macros(void)
{
    bank_n = bank_saves = bank_fail = 0;
    CHECK(band() == 0 && studio() == 0 && ST.page == ST_LIVE);
    const md_project_t *p = proj();
    int32_t drums = p->track[3].level, strings = p->track[2].level, bass = p->track[0].level, lead = p->track[1].level;
    int32_t verb = p->track[2].send[MD_MIX_BUS_REVERB], echo_send = p->track[1].send[MD_MIX_BUS_ECHO];
    int32_t cut = raw(0, MD_TARGET_INSTRUMENT | MD_ARP_CUTOFF), warm_cut = raw(2, MD_TARGET_INSERT_1 | MD_FILTER_CUTOFF);
    int32_t depth = raw(4, MD_TARGET_INSERT_1 | MD_PHASER_DEPTH), rate = raw(4, MD_TARGET_INSERT_1 | MD_PHASER_RATE);
    int32_t lead_depth = raw(1, MD_TARGET_INSERT_1 | MD_PHASER_DEPTH), lead_cut = raw(1, MD_TARGET_INSTRUMENT | MD_ARP_CUTOFF);
    int32_t ens = raw(2, MD_TARGET_INSTRUMENT | MD_EMINENT_ENSEMBLE), lfo = raw(0, MD_TARGET_INSTRUMENT | MD_ARP_LFO_FILTER);
    int32_t fb = raw(0, MD_TARGET_ECHO | MD_ECHO_FEEDBACK), master_cut = raw(0, MD_TARGET_MASTER_FILTER | MD_FILTER_CUTOFF);
    const md_param_desc_t *cd = pdesc(&MD_ARP2600.processor, MD_ARP_CUTOFF);
    CHECK(cd && E.sent.mix[3][0] == drums && has("INTENS") && has("SPACE"));
    /* INTENSITY +50 (ten clicks of five): the drums half again, the bass and box a quarter, the strings an eighth down */
    turn(ST_ENC_KNOB1, 12);
    CHECK(p->macro[MD_MACRO_INTENSITY] == 50 && has("+50"));
    CHECK(E.sent.mix[3][0] == lim(drums * 150 / 100, 0, 32767) && E.sent.mix[0][0] == lim(bass * 250 / 200, 0, 32767));
    CHECK(E.sent.mix[2][0] == strings * 350 / 400 && E.sent.mix[1][0] == lead);
    CHECK(proj()->track[3].level == drums && proj()->track[2].level == strings);   /* the project's own: kept */
    /* MOVEMENT +40: the box's phaser's depth (a quarter of the range at 50) and rate (half as far), the strings'
     * ensemble, the bass's LFO to its filter; not the lead's phaser (review B1, B2) */
    turn(ST_ENC_KNOB2, 8);
    CHECK(blocks(4) == 0 && fx_now(&box_ph, MD_PHASER_DEPTH) == lim(depth + 40 * 100 / 200, 0, 100));
    CHECK(fx_now(&box_ph, MD_PHASER_RATE) == lim(rate + 40 * 499 / 400, 1, 500));
    CHECK(inst_now(2, MD_EMINENT_ENSEMBLE) == lim(ens + 40 * 100 / 200, 0, 100) && inst_now(0, MD_ARP_LFO_FILTER) == lim(lfo + 40 * 100 / 400, 0, 100));
    CHECK(fx_now(&lead_ph, MD_PHASER_DEPTH) == lead_depth);
    /* BRIGHTNESS -30: the bass's cutoff, the strings' filter; not the master's */
    turn(ST_ENC_KNOB3, -6);
    CHECK(blocks(4) == 0 && inst_now(0, MD_ARP_CUTOFF) == lim(cut - 30 * (cd->max - cd->min) * 3 / 1000, cd->min, cd->max));
    CHECK(fx_now(&warm, MD_FILTER_CUTOFF) == lim(warm_cut - 30 * 990 / 250, 0, 990) && fx_now(&master, MD_FILTER_CUTOFF) == master_cut);
    CHECK(inst_now(1, MD_ARP_CUTOFF) == lead_cut);           /* the lead's sound: never (review B2) */
    /* SPACE +20: the strings' reverb send, the lead's echo send half as far, the echo's feedback a quarter */
    turn(ST_ENC_KNOB4, 4);
    CHECK(E.sent.mix[2][3] == lim(verb + 20 * 32767 / 100, 0, 32767) && E.sent.mix[1][2] == lim(echo_send + 20 * 32767 / 200, 0, 32767));
    CHECK(blocks(4) == 0 && fx_now(&echo, MD_ECHO_FEEDBACK) == (fb > 75 ? fb : lim(fb + 20 * 100 / 400, 0, 75)));
    CHECK(raw(0, MD_TARGET_INSTRUMENT | MD_ARP_CUTOFF) == cut && raw(4, MD_TARGET_INSERT_1 | MD_PHASER_DEPTH) == depth);
    /* a sound edited while a macro moves it: what is sent is the new value, moved */
    CHECK(md_edit_param(&E, 0, MD_TARGET_INSTRUMENT | MD_ARP_CUTOFF, 60) == MD_OK && md_edit_pump(&E) == 0 && blocks(4) == 0);
    CHECK(inst_now(0, MD_ARP_CUTOFF) == lim(60 - 30 * (cd->max - cd->min) * 3 / 1000, cd->min, cd->max));
    CHECK(md_edit_undo(&E) == MD_OK && md_edit_pump(&E) == 0 && blocks(4) == 0);
    /* PRESETS: the level of the track SELECT picks */
    turn(ST_ENC_SELECT, -9);
    turn(ST_ENC_PRESETS, -3);
    CHECK(ST.live_track == 0 && proj()->track[0].level == lim(bass - 3 * 328, 0, 32767) && has("BASS"));
    turn(ST_ENC_PRESETS, 3);
    /* REC: back as made (all 0): what is sent is the project's own again, exactly */
    CHECK(press(ST_BTN_REC) == 0 && !strcmp(ST.msg, "MACROS AS SAVED"));
    for (uint32_t k = 0; k < MD_MACROS; k++) CHECK(proj()->macro[k] == 0);
    CHECK(blocks(4) == 0 && E.sent.mix[3][0] == drums && E.sent.mix[2][0] == strings && E.sent.mix[2][3] == verb);
    CHECK(inst_now(0, MD_ARP_CUTOFF) == cut && fx_now(&warm, MD_FILTER_CUTOFF) == warm_cut);
    CHECK(fx_now(&box_ph, MD_PHASER_DEPTH) == depth && fx_now(&echo, MD_ECHO_FEEDBACK) == fb && inst_now(2, MD_EMINENT_ENSEMBLE) == ens);
    /* all four at both ends together (plan 8.1): every value clamped to its range, and back exactly */
    for (int32_t end = -1; end <= 1; end += 2) {
        for (uint32_t k = 0; k < MD_MACROS; k++) turn(ST_ENC_KNOB1 + k, 24 * end);
        CHECK(blocks(8) == 0);
        for (uint32_t k = 0; k < MD_MACROS; k++) CHECK(proj()->macro[k] == 50 * end);
        for (uint32_t t = 0; t < MD_TRACKS; t++)
            for (uint32_t k = 0; k < 4u; k++) {
                const md_param_desc_t *d = &md_mixer_track_params[k];
                CHECK(E.sent.mix[t][k] >= d->min && E.sent.mix[t][k] <= d->max);
            }
        int32_t c = inst_now(0, MD_ARP_CUTOFF), f = fx_now(&echo, MD_ECHO_FEEDBACK), w = fx_now(&warm, MD_FILTER_CUTOFF);
        CHECK(c >= cd->min && c <= cd->max && f >= 0 && f <= (fb > 75 ? fb : 75) && w >= 0 && w <= 990);
    }
    CHECK(press(ST_BTN_REC) == 0 && blocks(8) == 0 && inst_now(0, MD_ARP_CUTOFF) == cut && E.sent.mix[3][0] == drums);
    /* a macro turned while a pass records (the pass's undo group is open): undoing the pass leaves it (plan 8.1) */
    CHECK(press(ST_BTN_PLAY) == 0 && frames(4) == 0 && press(ST_BTN_SEQ) == 0 && ST.page == ST_STEPS);
    CHECK(press(ST_BTN_REC) == 0 && ST.rec);
    CHECK(md_edit_macro(&E, MD_MACRO_INTENSITY, -20) == MD_OK && frames(30) == 0);
    CHECK(press(ST_BTN_REC) == 0 && !ST.rec && press(ST_BTN_PLAY) == 0 && frames(4) == 0);
    if (md_edit_can_undo(&E)) CHECK(md_edit_undo(&E) == MD_OK);
    CHECK(proj()->macro[MD_MACRO_INTENSITY] == -20 && frames(2) == 0 && E.sent.mix[3][0] == lim(drums * 80 / 100, 0, 32767));
    CHECK(md_edit_macro(&E, MD_MACRO_INTENSITY, 0) == MD_OK);
    ST.page = ST_LIVE;
    /* saved with the project: REC then comes back to what was saved; a load brings them back */
    turn(ST_ENC_KNOB4, 6);
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && bank_saves == 1);
    turn(ST_ENC_KNOB4, -10);
    CHECK(proj()->macro[MD_MACRO_SPACE] == -20 && press(ST_BTN_REC) == 0 && proj()->macro[MD_MACRO_SPACE] == 30);
    turn(ST_ENC_KNOB4, -6);
    load_yes();
    CHECK(frames(2) == 0 && proj()->macro[MD_MACRO_SPACE] == 30 && E.sent.mix[2][3] == lim(verb + 30 * 32767 / 100, 0, 32767));
    return 0;
}
/* M5-02: SAVE and SEL + SAVE (decision 013): stopped only, a pending save while the band plays, the unsaved mark,
 * a refused load keeps the project */
static void sel_save(void)
{
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SAVE, 0);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SAVE, 0);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    (void)frame();
}
/* a load of the slot the project is from: SEL + SAVE opens PROJECTS (on it), REC, SEL + SAVE back */
static void load_req(void)
{
    sel_save();
    if (ST.page == ST_PROJECTS) { (void)press(ST_BTN_REC); sel_save(); }
}
/* the same, answering the unsaved question on PROJECTS (closing it drops a question: review B1) */
static void load_yes(void)
{
    sel_save();
    if (ST.page == ST_PROJECTS) { (void)press(ST_BTN_REC); (void)press(ST_BTN_REC); sel_save(); }
}
static int unsaved_mark(void) { return at(150, 2)[0] == '*'; }
static md_project_t before;
static int test_storage(void)
{
    bank_n = bank_saves = bank_fail = 0;
    CHECK(band() == 0 && studio() == 0);
    CHECK(frame() == 0 && !unsaved_mark());
    /* nothing saved yet: the project stays */
    before = *proj();
    load_req();
    CHECK(frames(2) == 0 && has("NOTHING SAVED THERE") && !memcmp(&before, proj(), sizeof before));
    CHECK(ST.page == ST_LIVE);                               /* (SEL's release was the chord's: no next row) */
    /* an edit: marked; SAVE while the band plays waits for the stop and never stops it */
    uint16_t bpm = proj()->bpm_q8;
    turn(ST_ENC_ALGORITHM, 3);                               /* LIVE: the tempo */
    CHECK(proj()->bpm_q8 != bpm && frame() == 0 && unsaved_mark());
    uint16_t saved_bpm = proj()->bpm_q8;
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && snapnow().running);
    CHECK(press(ST_BTN_SAVE) == 0 && has("STOP TO SAVE"));
    CHECK(frames(20) == 0 && snapnow().running && bank_saves == 0);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(4) == 0 && !snapnow().running);
    CHECK(bank_saves == 1 && bank_n == MD_PROJECT_BYTES && has("SAVED") && !unsaved_mark());
    {   /* what the bank holds is the project */
        md_project_t *back = &P;
        CHECK(md_project_decode(bank, bank_n, &env, back) == MD_OK);
        for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) back->section_tag[i] = proj()->section_tag[i];
        CHECK(!memcmp(back, proj(), sizeof *back));
    }
    /* changed again: SEL + SAVE asks first, then loads the saved one; undo goes back to the change */
    turn(ST_ENC_ALGORITHM, 2);
    uint16_t changed_bpm = proj()->bpm_q8;
    CHECK(changed_bpm != saved_bpm && frame() == 0 && unsaved_mark());
    load_req();
    CHECK(has("UNSAVED: REC AGAIN") && proj()->bpm_q8 == changed_bpm);
    load_req();                                              /* (closed between: asked again, review B1) */
    CHECK(has("UNSAVED: REC AGAIN") && proj()->bpm_q8 == changed_bpm);
    load_yes();
    CHECK(frames(2) == 0 && proj()->bpm_q8 == saved_bpm && has("LOADED") && !unsaved_mark());
    CHECK(md_edit_can_undo(&E) && md_edit_undo(&E) == MD_OK && proj()->bpm_q8 == changed_bpm);
    CHECK(frame() == 0 && unsaved_mark());
    /* the question lapses: after four seconds it is asked again */
    sel_save();
    CHECK(press(ST_BTN_REC) == 0 && has("UNSAVED: REC AGAIN"));
    now_ms += 5000u;
    CHECK(press(ST_BTN_REC) == 0);
    sel_save();
    CHECK(has("UNSAVED: REC AGAIN") && proj()->bpm_q8 == changed_bpm);
    /* running: no load */
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && snapnow().running);
    load_req();
    CHECK(has("STOP TO LOAD") && snapnow().running && !ST.load_ask);   /* (PLAY dropped the question) */
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && !snapnow().running);
    /* a damaged save (a byte the host's CRC did not catch): refused, the project kept */
    bank[1234] ^= 0x01u;
    before = *proj();
    load_yes();
    CHECK(frames(2) == 0 && has("DAMAGED: KEPT") && !memcmp(&before, proj(), sizeof before));
    bank[1234] ^= 0x01u;
    /* the flash refuses: said, and still unsaved */
    bank_fail = 1;
    uint32_t saves = bank_saves;
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && has("NOT SAVED") && unsaved_mark() && bank_saves == saves);
    bank_fail = 0;
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && has("SAVED") && !unsaved_mark() && bank_saves == saves + 1u);
    /* the review's B1: asked stopped and started before the next frame; asked running, stopped and started again at
     * once: never written while the band plays, saved at the next stop */
    turn(ST_ENC_ALGORITHM, 1);
    saves = bank_saves;
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SAVE, 0); (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SAVE, 0);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(10) == 0 && snapnow().running && bank_saves == saves && has("STOP TO SAVE"));
    CHECK(press(ST_BTN_PLAY) == 0);                          /* stop ... */
    for (uint32_t i = 0; i < 6u && !ST.save_now; i++) CHECK(frame() == 0);
    CHECK(ST.save_now && bank_saves == saves);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(10) == 0 && snapnow().running && bank_saves == saves);   /* ... and again */
    CHECK(press(ST_BTN_PLAY) == 0 && frames(6) == 0 && !snapnow().running && bank_saves == saves + 1u && !unsaved_mark());
    /* a load asked stopped, then PLAY: not loaded */
    turn(ST_ENC_ALGORITHM, 1);
    uint16_t kept = proj()->bpm_q8;
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0); (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SAVE, 0);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SAVE, 0); (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(ST.page == ST_PROJECTS);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_REC, 0); (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_REC, 0);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_REC, 0); (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_REC, 0);
    CHECK(ST.load_now);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(6) == 0 && snapnow().running && proj()->bpm_q8 == kept && !ST.load_now);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(4) == 0 && !snapnow().running);
    sel_save();                                              /* (back from PROJECTS) */
    CHECK(ST.page == ST_LIVE);
    /* a host without a bank */
    host.bank_load = 0; host.bank_save = 0;
    CHECK(press(ST_BTN_SAVE) == 0 && has("NO PROJECT STORAGE"));
    load_req();
    CHECK(has("NO PROJECT STORAGE"));
    host.bank_load = h_bank_load; host.bank_save = h_bank_save;
    return 0;
}

/* M4-09 (decision 018): PROJECTS. SEL + SAVE opens it; SELECT picks one of six slots (1 the primary bank, 2..6 the
 * dock's numbered banks 3..7); SAVE saves there (asked over another project), REC loads, SEL + REC erases;
 * KNOB1 / KNOB2 name the project; SAVE elsewhere saves to the slot it is from; a full dock is said */
static int test_projects(void)
{
    bank_n = bank_saves = bank_fail = others = 0;
    memset(nlen, 0, sizeof nlen);
    CHECK(band() == 0 && studio() == 0);
    CHECK(md_edit_name(&E, "") == MD_OK && frame() == 0);
    /* opened from LIVE: every slot empty, slot 1 chosen and the project's */
    sel_save();
    CHECK(ST.page == ST_PROJECTS && ST.pick == 0 && ST.slot == 0 && has("STUDIO PROJECTS") && has(">*1 (EMPTY)") && has("2 (EMPTY)"));
    CHECK(has("SAVE  REC LOAD  SEL+REC ERASE") && ST.banks_free == 9u);
    /* named: KNOB2 the letter, KNOB1 the next; shown with the letter in brackets */
    turn(ST_ENC_KNOB2, 15);                                  /* " ABC..." : O */
    turn(ST_ENC_KNOB1, 1);
    turn(ST_ENC_KNOB2, 24);                                  /* X */
    turn(ST_ENC_KNOB1, 1);
    turn(ST_ENC_KNOB2, -1);                                  /* (back past the space: the last, '.') */
    turn(ST_ENC_KNOB2, 26);                                  /* Y */
    CHECK(!strcmp(proj()->name, "OXY") && has("OX[Y]") && unsaved_mark());
    turn(ST_ENC_KNOB1, 2);                                   /* past the end: spaces, not kept at the end */
    CHECK(has("OXY [ ]") && !strcmp(proj()->name, "OXY"));
    turn(ST_ENC_KNOB2, 1);
    CHECK(!strcmp(proj()->name, "OXY A"));
    turn(ST_ENC_KNOB2, -1);
    CHECK(!strcmp(proj()->name, "OXY"));
    CHECK(md_edit_can_undo(&E));                             /* (a name is an edit) */
    /* SAVE on slot 1: saved there, shown */
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && has("SAVED") && bank_n == MD_PROJECT_BYTES && !unsaved_mark());
    CHECK(has(">*1 OXY") && ST.banks_free == 8u);
    /* SAVE AS: slot 3 (bank 5), empty: no question; the project is now slot 3's */
    turn(ST_ENC_SELECT, 2);
    CHECK(ST.pick == 2 && has("> 3 (EMPTY)"));
    turn(ST_ENC_ALGORITHM, 1);                               /* (nothing on this page) */
    uint16_t bpm1 = proj()->bpm_q8;
    CHECK(md_edit_tempo(&E, (uint16_t)(bpm1 + 256u)) == MD_OK && frame() == 0);
    uint16_t bpm3 = proj()->bpm_q8;
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && has("SAVED") && nlen[2u + ST_SLOT_BANK] == MD_PROJECT_BYTES);
    CHECK(ST.slot == 2 && has(">*3 OXY") && has("  2 (EMPTY)") && ST.slot_state[0] == ST_SLOT_OK && bank_saves == 1);
    /* SAVE elsewhere: to slot 3, the project's */
    sel_save();
    CHECK(ST.page == ST_LIVE);
    CHECK(md_edit_tempo(&E, (uint16_t)(bpm3 + 256u)) == MD_OK && frame() == 0);
    uint16_t bpm3b = proj()->bpm_q8;
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && bank_saves == 1 && has("SAVED"));
    /* back to slot 1, over another project: asked first */
    sel_save();
    CHECK(ST.pick == 2);
    turn(ST_ENC_SELECT, -2);
    CHECK(press(ST_BTN_SAVE) == 0 && has("SAVE OVER IT? SAVE AGAIN") && bank_saves == 1);
    turn(ST_ENC_SELECT, 1); turn(ST_ENC_SELECT, -1);         /* (moving drops the question) */
    CHECK(press(ST_BTN_SAVE) == 0 && has("SAVE OVER IT?") && bank_saves == 1);
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && bank_saves == 2 && ST.slot == 0 && has(">*1 OXY"));
    /* load slot 3: its tempo; the project is slot 3's */
    turn(ST_ENC_SELECT, 2);
    CHECK(press(ST_BTN_REC) == 0 && frames(3) == 0 && has("LOADED") && proj()->bpm_q8 == bpm3b && ST.slot == 2);
    /* changed, then load slot 1: asked first (REC again) */
    CHECK(md_edit_tempo(&E, (uint16_t)(bpm1 + 1024u)) == MD_OK && frame() == 0 && unsaved_mark());
    turn(ST_ENC_SELECT, -2);
    CHECK(press(ST_BTN_REC) == 0 && has("UNSAVED: REC AGAIN") && proj()->bpm_q8 == bpm1 + 1024u);
    CHECK(press(ST_BTN_REC) == 0 && frames(3) == 0 && proj()->bpm_q8 == bpm3b && ST.slot == 0);   /* (slot 1 was saved at 3b) */
    /* an empty slot: nothing to load */
    turn(ST_ENC_SELECT, 3);
    CHECK(ST.pick == 3 && press(ST_BTN_REC) == 0 && has("NOTHING SAVED THERE"));
    /* the dock full: a save to an empty slot is refused, said; the project stays unsaved */
    others = 9u - 2u;                                        /* (slot 1's bank and slot 3's: all nine taken) */
    sel_save(); sel_save();                                  /* (read again) */
    CHECK(ST.page == ST_PROJECTS && ST.banks_free == 0u && !strcmp(at(181, 56), "FREE") && !strcmp(at(181, 78), "0"));
    turn(ST_ENC_SELECT, 10);
    CHECK(ST.pick == ST_SLOTS - 1u);
    CHECK(md_edit_tempo(&E, (uint16_t)(bpm1 + 768u)) == MD_OK && frame() == 0);
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && has("THE DOCK IS FULL") && unsaved_mark() && !nlen[ST_SLOTS - 1u + ST_SLOT_BANK]);
    others = 0;
    /* erase: asked (SEL + REC again); slot 1 is never erased; the bank given back */
    turn(ST_ENC_SELECT, -3);
    CHECK(ST.pick == 2);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("ERASE IT? SEL+REC AGAIN") && nlen[2u + ST_SLOT_BANK]);
    CHECK(press(ST_BTN_REC) == 0 && has("ERASED") && !nlen[2u + ST_SLOT_BANK]);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(frame() == 0 && ST.page == ST_PROJECTS && has("> 3 (EMPTY)"));   /* (SEL's release: no page change) */
    turn(ST_ENC_SELECT, -2);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("SLOT 1 STAYS"));
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    /* erasing while the band plays: refused */
    turn(ST_ENC_SELECT, 1);
    CHECK(press(ST_BTN_SAVE) == 0 && frames(2) == 0 && nlen[1u + ST_SLOT_BANK]);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && snapnow().running);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    (void)press(ST_BTN_REC); (void)press(ST_BTN_REC);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(has("STOP TO ERASE") && nlen[1u + ST_SLOT_BANK]);
    CHECK(press(ST_BTN_PLAY) == 0 && frames(3) == 0 && !snapnow().running);
    /* a damaged one and one by a newer ORRERY: listed as such, not loaded */
    nbank[1u + ST_SLOT_BANK][3000] ^= 1u;
    memcpy(nbank[3u + ST_SLOT_BANK], nbank[1u + ST_SLOT_BANK], MD_PROJECT_BYTES);
    nbank[3u + ST_SLOT_BANK][3000] ^= 1u;
    nbank[3u + ST_SLOT_BANK][4] = 2;
    memset(nbank[3u + ST_SLOT_BANK] + 12, 0, 4);
    {
        uint32_t c = md_project_crc(nbank[3u + ST_SLOT_BANK], MD_PROJECT_BYTES);
        for (uint32_t i = 0; i < 4u; i++) nbank[3u + ST_SLOT_BANK][12 + i] = (uint8_t)(c >> (8u * i));
    }
    nlen[3u + ST_SLOT_BANK] = MD_PROJECT_BYTES;
    sel_save(); sel_save();
    CHECK(has("2 (DAMAGED)") && has("4 (NEWER ORRERY)"));
    CHECK(press(ST_BTN_REC) == 0 && frames(3) == 0 && has("DAMAGED: KEPT"));
    turn(ST_ENC_SELECT, 2);
    CHECK(press(ST_BTN_REC) == 0 && frames(3) == 0 && has("SAVED BY A NEWER ORRERY") && ST.slot == 1);
    /* review B1: a question is the slot's it was asked about; closing PROJECTS drops it */
    turn(ST_ENC_SELECT, -10); turn(ST_ENC_SELECT, 1);        /* slot 2 (damaged, kept): saved over, the project's */
    CHECK(ST.pick == 1 && press(ST_BTN_SAVE) == 0 && press(ST_BTN_SAVE) == 0 && frames(2) == 0 && ST.slot == 1);
    turn(ST_ENC_SELECT, 2);                                  /* slot 4 */
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("ERASE IT?"));
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    sel_save(); sel_save();                                  /* closed and opened: on slot 2, the project's */
    CHECK(ST.page == ST_PROJECTS && ST.pick == 1 && !ST.load_ask);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("ERASE IT?") && nlen[1u + ST_SLOT_BANK] && nlen[3u + ST_SLOT_BANK]);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    /* the same question, a slot moved and back: asked again (SELECT drops it) */
    turn(ST_ENC_SELECT, 1); turn(ST_ENC_SELECT, -1);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("ERASE IT?") && nlen[1u + ST_SLOT_BANK]);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    /* a pad between the question and its answer (here the SMK-37's track before, and back) drops it, as a button does */
    pad(13); pad(14);
    CHECK(ST.page == ST_PROJECTS && !ST.load_ask);
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    CHECK(press(ST_BTN_REC) == 0 && has("ERASE IT?") && nlen[1u + ST_SLOT_BANK]);
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    /* review B2: SEL held long on PROJECTS (pressed again, nothing else yet) is not LIVE: the chord then still erases
     * (slot 2: the project's: unsaved now) */
    (void)st_ui(&ST, ST_EV_BTN_DOWN, ST_BTN_SEL, 0);
    now_ms += 1500u;
    CHECK(frames(3) == 0 && ST.page == ST_PROJECTS && !unsaved_mark());
    CHECK(press(ST_BTN_REC) == 0 && has("ERASED") && !nlen[1u + ST_SLOT_BANK] && !has("MACROS AS SAVED"));
    (void)st_ui(&ST, ST_EV_BTN_UP, ST_BTN_SEL, 0);
    CHECK(frame() == 0 && ST.page == ST_PROJECTS && unsaved_mark());   /* (the chord's release: still here) */
    /* review B3: a name in another alphabet: its letter a space where it is edited, the rest kept */
    CHECK(md_edit_name(&E, "OXYG\xc3\x88NE") == MD_OK);
    turn(ST_ENC_KNOB1, -30); turn(ST_ENC_KNOB1, 4);
    turn(ST_ENC_KNOB2, 1);
    CHECK(!strcmp(proj()->name, "OXYGANE") && !has("NOT IN THIS ALPHABET"));
    /* SEL + SAVE back to where it was opened from */
    sel_save();
    CHECK(ST.page == ST_LIVE);
    /* a host with only the primary bank: one slot */
    host.bank_load_n = 0; host.bank_save_n = 0; host.bank_free = 0;
    sel_save();
    turn(ST_ENC_SELECT, 3);
    CHECK(ST.page == ST_PROJECTS && ST.pick == 0 && !has("2 (EMPTY)") && strcmp(at(181, 56), "FREE"));
    sel_save();
    host.bank_load_n = h_bank_load_n; host.bank_save_n = h_bank_save_n; host.bank_free = h_bank_free;
    return 0;
}

int main(void)
{
    RUN(test_capture);
    RUN(test_sound_pages);
    RUN(test_sound_library);
    RUN(test_sound_found);
    RUN(test_steps);
    RUN(test_modifiers);
    RUN(test_entry);
    RUN(test_song);
    RUN(test_pass);
    RUN(test_pass_review);
    RUN(test_smk_lcd);
    RUN(test_smk_controls);
    RUN(test_budget);
    RUN(test_storage);
    RUN(test_projects);
    RUN(test_macros);
    return 0;
}
