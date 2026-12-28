/* SPDX-License-Identifier: GPL-3.0-only */
/* PATCH: the CS-80's whole panel for one of the scene's four parts, as STUDIO's sound pages have it: SELECT chooses the row,
 * the four knobs turn it, PRESETS the sound to start from, ALGORITHM the part. The keys play the part. REC: the sound as it was when the
 * page was opened, and back (to listen: whatever is done next but a turn of a knob is done to the player's own); SEL + REC undoes, SEL + ARP takes every edit away. The scene keeps it, as any value (memory.h). */
typedef struct { uint8_t part, pick, low; slot_t slot; uint16_t own; uint8_t cs[MD_CS80_SETTINGS_BYTES]; } mark_t;   /* one part, whole */
static mark_t found[PARTS], yours, undo_mark[8];   /* as the page found them; the player's own while REC plays that; the undo */
static uint32_t patch_part, patch_row, comparing, back_n, back_w, gesture;
static const char *const PART_NAME[PARTS] = {"LEAD", "SEQ", "HELD", "STR"};
PATCH_FN static const char *low_name(uint32_t n) { return n == WAVE_BASS ? "WAVE BASS" : md_cs80_name(n); }
PATCH_FN static int32_t low_turn(int32_t v, int32_t clicks)   /* K_LOW's sounds in a row: the CS-80's, then the wave bass */
{
    v = (v == (int32_t)WAVE_BASS ? (int32_t)MD_CS80_SOUNDS : v) + clicks;
    return v < 0 ? 0 : v >= (int32_t)MD_CS80_SOUNDS ? (int32_t)WAVE_BASS : v;
}
PATCH_FN static int32_t patch_get(uint32_t id) { return (int32_t)part_get(patch_part, id); }
PATCH_FN static uint32_t patch_wave(void) { return part_sound(patch_part) == WAVE_BASS; }
PATCH_FN static uint32_t patch_rows(void) { return patch_wave() ? 1u : CS_ROWS; }
PATCH_FN static const field_row_t *patch_row_at(uint32_t *layer)   /* the row in hand; layer: 0 or 26, what its fields' numbers have on top */
{
    *layer = 0;
    if (patch_wave()) return &FIELD_ROWS[FIELD_ROWS_N - 1u];
    if (patch_row < LAYER_ROWS) return &FIELD_ROWS[patch_row];
    if (patch_row < 2u * LAYER_ROWS) *layer = F_LAYER;
    return &FIELD_ROWS[patch_row - LAYER_ROWS];
}
PATCH_FN static const knob_t *patch_knob(uint32_t i)
{
    static knob_t k[4];
    uint32_t layer;
    const field_t *f = &patch_row_at(&layer)->f[i];
    k[i] = f->name ? (knob_t){f->name, P_FIELD, (uint8_t)(f->id + layer), 0, f->hi, f->hi < 25 || f->show == SH_MID ? 1 : 2} : (knob_t){"", E_NONE, 0, 0, 1, 1};
    return &k[i];
}
PATCH_FN static mark_t mark_take(uint32_t part)
{
    mark_t m = {.part = (uint8_t)part, .pick = now_p.pick[part], .low = kept.now.v[K_LOW], .slot = now_p.s[part], .own = kept.now.own};
    memcpy(m.cs, kept.now.cs, sizeof m.cs);
    return m;
}
PATCH_FN static void part_refresh(uint32_t part)          /* the sound as it is made, then the edits */
{
    if (part == PART_LEAD) lead_send(); else if (part == PART_STR) strings_send(); else kept_send(K_LOW);
    touch();
    drawn = ~0u;
}
PATCH_FN static void mark_put(const mark_t *m)
{
    now_p.pick[m->part] = m->pick;
    now_p.s[m->part] = m->slot;
    if (m->part == PART_SEQ) kept.now.v[K_LOW] = m->low;
    if (m->part == PART_LEAD) for (uint32_t id = 1, other = m->cs[MD_CS80_SOUND - 1] != kept.now.cs[MD_CS80_SOUND - 1]; id <= MD_CS80_SETTINGS_BYTES; id++) {
        if (id == MD_CS80_LEVEL || (id == MD_CS80_TOUCH_BRILL && !other)) continue;   /* (other pages': only a sound brings its OPEN) */
        kept.now.own = (uint16_t)((kept.now.own & ~CS_BIT(id)) | (m->own & CS_BIT(id)));
        kept.now.cs[id - 1u] = m->cs[id - 1u];
    }
    part_refresh(m->part);
}
PATCH_FN static void patch_push(uint32_t id)              /* before a change. The same knob turned on is one */
{
    if (id == gesture) return;
    gesture = id;
    if (comparing) { undo_mark[back_w++ % 8u] = yours; if (back_n < 8u) back_n++; }   /* (undo has the player's own too) */
    comparing = 0;
    undo_mark[back_w++ % 8u] = mark_take(patch_part);
    if (back_n < 8u) back_n++;
}
PATCH_FN static void patch_yours(void)                    /* REC's listening ends: the player's own again. Before anything else is done with the scene */
{
    if (!comparing) return;
    comparing = gesture = 0;
    mark_put(&yours);
}
PATCH_FN static void patch_found(void) { for (uint32_t p = 0; p < PARTS; p++) found[p] = mark_take(p); comparing = gesture = 0; }   /* the page or a scene comes up */
PATCH_FN static void patch_scene(void) { back_n = 0; patch_found(); if (patch_row >= patch_rows()) patch_row = 0; }
PATCH_FN static const char *patch_silent(void)            /* why the part is not to be heard in the band, or 0 */
{
    uint32_t held = SCENES[kept.now.v[K_SCENE]].held || kept.now.v[K_SCENE] == SONG;
    if (patch_part == PART_SEQ && !has[LOW] && kept.now.v[K_SCENE] != SONG) return "NO BASS LINE HERE";
    if (patch_part == PART_HELD && !held && has[LOW]) return "NO HELD BASS HERE";
    if (patch_part == PART_STR && kept.now.v[K_SOUND] < ENS_N_PRESETS && !kept.now.v[K_FAT]) return "ENV: RAISE FAT";
    return 0;
}
PATCH_FN static void patch_part_to(int32_t by)
{
    patch_yours();
    patch_part = (patch_part + (uint32_t)(by + 4 * 64)) % PARTS;
    if (patch_row >= patch_rows()) patch_row = 0;
    if (!by) patch_found();                      /* (the page opens) */
    gesture = 0;
    if (patch_silent()) say_it(patch_silent()); else say = 0;
    drawn = ~0u;
}
PATCH_FN static void patch_row_to(int32_t by)
{
    int32_t n = (int32_t)patch_rows();
    patch_row = (uint32_t)((((int32_t)patch_row + by) % n + n) % n);
    gesture = 0;
    drawn = ~0u;
}
PATCH_FN static void patch_layer(void)                    /* the same row of the other layer */
{
    if (patch_wave() || patch_row >= 2u * LAYER_ROWS) return;
    patch_row_to(patch_row < LAYER_ROWS ? (int32_t)LAYER_ROWS : -(int32_t)LAYER_ROWS);
}
PATCH_FN static void held_pin(void)                       /* an edited HELD has its sound for itself, whatever SEQ gets */
{
    if (!held_own() && !now_p.pick[PART_HELD] && part_slot(PART_HELD)) now_p.pick[PART_HELD] = (uint8_t)(now_p.s[PART_HELD].base + 1u);
}
PATCH_FN static void patch_pick(int32_t clicks)           /* PRESETS: another sound for the part */
{
    int32_t v = (int32_t)part_sound(patch_part), n = (int32_t)MD_CS80_SOUNDS;
    patch_push(1000u + patch_part);
    if (patch_part == PART_LEAD) cs_param(MD_CS80_SOUND, ((v + clicks) % n + n) % n);
    else if (patch_part == PART_SEQ) { kept.now.v[K_LOW] = (uint8_t)low_turn(v, clicks); part_refresh(PART_SEQ); }
    else {
        v = ((v + clicks) % n + n) % n;
        now_p.pick[patch_part] = 0;
        if (v != (int32_t)part_natural(patch_part)) now_p.pick[patch_part] = (uint8_t)(v + 1);
        held_pin();
        part_refresh(patch_part);
    }
    if (patch_row >= patch_rows()) patch_row = 0;
    drawn = ~0u;
}
PATCH_FN static void patch_let_go(void)                   /* nothing edited, and the scene's sound: no pick, so that it follows the scene again */
{
    if (!now_p.s[patch_part].on && now_p.pick[patch_part] == part_natural(patch_part) + 1u) now_p.pick[patch_part] = 0;
}
PATCH_FN static void patch_turn(const knob_t *k, int32_t clicks)
{
    slot_t *s = &now_p.s[patch_part];
    uint32_t base = part_sound(patch_part), own = patch_part == PART_LEAD ? lead_own(k->id) : 0;
    int32_t v = (int32_t)part_get(patch_part, k->id) + clicks * k->step;
    v = v < 0 ? 0 : v > k->hi ? k->hi : v;
    if (v == (int32_t)part_get(patch_part, k->id)) return;
    patch_push(1u + k->id + 256u * patch_part);
    drawn = ~0u;
    if (own) { cs_param(own, v); return; }
    if (!part_slot(patch_part)) { s->on = 1; s->base = (uint8_t)base; slot_base(base, s->v); }
    if (patch_part == PART_HELD) held_pin();
    s->v[k->id] = (uint8_t)v;
    slot_tidy(s);
    patch_let_go();
    if (patch_wave()) part_send(patch_part);
    else {                                       /* (also where it is the sound as made again: SOUND would jump there) */
        stage(patch_part, patch_part);
        if (audition) part_send(PART_LEAD);
    }
    touch();
}
PATCH_FN static void patch_undo(void)
{
    patch_yours();
    if (!back_n) { say_it("NOTHING TO UNDO"); return; }
    mark_t m = undo_mark[--back_w % 8u];
    back_n--;
    gesture = comparing = 0;
    patch_part = m.part;
    mark_put(&m);
    if (patch_row >= patch_rows()) patch_row = 0;
    say_it("UNDONE");
}
PATCH_FN static void patch_clear(void)
{
    patch_push(2000u);
    gesture = 0;
    memset(&now_p.s[patch_part], 0, sizeof(slot_t));
    patch_let_go();
    if (patch_part == PART_LEAD) for (uint32_t i = 0; i < FIELDS; i++) {
        uint32_t own = lead_own(i);
        if (own) { kept.now.own &= (uint16_t)~CS_BIT(own); kept.now.cs[own - 1u] = 0; }
    }
    part_refresh(patch_part);
    say_it("THE SOUND AS MADE");
}
PATCH_FN static void patch_compare(void)
{
    if (comparing) patch_yours();
    else { yours = mark_take(patch_part); mark_put(&found[patch_part]); comparing = 1; }
    gesture = 0;
    if (patch_row >= patch_rows()) patch_row = 0;
    say_it(comparing ? "AS YOU FOUND IT" : "YOURS");
}
PATCH_FN static void patch_watch(void)                    /* every draw: on the page the keys have the part's sound, off it the lead's */
{
    if (page != PG_PATCH) patch_yours();
    uint32_t want = page == PG_PATCH && patch_part != PART_LEAD && !patch_wave() ? patch_part + 1u : 0;
    if (want == audition) return;
    audition = want;
    if (want) part_send(PART_LEAD); else lead_send();
}
/* ---- its screen */
PATCH_FN static void patch_text(char *t, uint32_t id, int32_t v)
{
    static const char *const FEET[] = {"16'", "8'", "5 1/3'", "4'", "2 2/3'", "2'"}, *const WAVES[] = {"SAW", "PULSE", "BOTH"},
        *const LFOS[] = {"SINE", "TRI", "UP", "DOWN", "SQUARE", "RANDOM"}, *const CHORUSES[] = {"OFF", "CHORUS", "TREM", "FLANGE"};
    const field_t *f = field_find(id);
    switch (f->show) {
    case SH_FEET: (void)word(t, FEET[v]); break;
    case SH_WAVE: (void)word(t, WAVES[v]); break;
    case SH_LFO: (void)word(t, LFOS[v]); break;
    case SH_CHORUS: (void)word(t, CHORUSES[v]); break;
    case SH_SWITCH: (void)word(t, v ? "ON" : "OFF"); break;
    case SH_MID: (void)number(v > 64 ? word(t, "+") : t, v - 64); break;
    default: (void)number(t, v); break;
    }
}
PATCH_FN static const char *patch_title(void)             /* the part and its sound; * where it was changed */
{
    static char t[40];
    uint32_t own = 0;
    if (patch_part == PART_LEAD) for (uint32_t i = 0; i < FIELDS; i++) if (lead_own(i)) own |= kept.now.own & CS_BIT(lead_own(i));
    (void)word(word(word(word(t, PART_NAME[patch_part]), "  "), low_name(part_sound(patch_part))), part_slot(patch_part) || own ? " *" : "");
    return t;
}
PATCH_FN static const char *patch_hint(void)
{
    static char t[40];
    uint32_t layer;
    const field_row_t *r = patch_row_at(&layer);
    (void)word(word(t, patch_wave() || patch_row >= 2u * LAYER_ROWS ? "" : layer ? "II: " : "I: "), r->name);
    return t;
}
PATCH_FN static void patch_line(int32_t *x, int32_t *y, int32_t w, int32_t to, uint16_t colour)   /* from *x, *y to `to`, w on */
{
    for (int32_t i = 0; i < w; i += 2) H->cv_rect(*x + i, *y + (to - *y) * i / w, 2, 3, colour);
    *x += w; *y = to;
}
PATCH_FN static void patch_draw(int32_t high)             /* on the canvas, 240 by `high` */
{
    const uint16_t gold = HB_RGB(240, 176, 72), dim = HB_RGB(58, 56, 72), dark = HB_RGB(28, 27, 38);
    uint32_t layer, rows = patch_rows();
    const field_row_t *r = patch_row_at(&layer);
    int32_t top = 4, low = high - 16, x = 12, y = low, v[4];
    for (uint32_t i = 0; i < rows && rows > 1u; i++) H->cv_rect(6 + 10 * (int32_t)i, high - 6, 8, 4, i == patch_row ? gold : i / LAYER_ROWS % 2u ? dim : dark);
    H->cv_rect(6, low + 4, 228, 1, dark);
    for (uint32_t k = 0; k < 4u; k++) v[k] = r->f[k].name ? (int32_t)part_get(patch_part, r->f[k].id + layer) : 0;
    if (r == &FIELD_ROWS[0]) {                   /* two periods of the wave */
        int32_t wide = 54 + v[2] * 46 / 127;
        for (uint32_t k = 0; k < 2u; k++) {
            if (v[1] == 1) { H->cv_rect(x, top, 3, low - top, gold); y = top; patch_line(&x, &y, wide, top, gold); H->cv_rect(x, top, 3, low - top, gold); y = low; patch_line(&x, &y, 108 - wide, low, gold); }
            else { y = low; patch_line(&x, &y, v[1] ? wide : 108, top, gold); if (v[1]) { H->cv_rect(x, top + 12, 3, low - top - 12, gold); y = low; patch_line(&x, &y, 108 - wide, top + 12, gold); } H->cv_rect(x, top, 3, low - top, gold); }
        }
    } else if (r == &FIELD_ROWS[2]) {            /* what passes between the two filters */
        int32_t a = 12 + v[0] * 90 / 127, b = 110 + v[2] * 90 / 127, mid = (top + low) / 2 - 4;
        patch_line(&x, &y, a - 12, mid - v[1] / 6, gold); patch_line(&x, &y, 12, mid, gold); patch_line(&x, &y, b - x, mid, gold);
        patch_line(&x, &y, 8, mid - v[3] / 6, gold); patch_line(&x, &y, 26, low, gold);
    } else if (r == &FIELD_ROWS[3]) {            /* from its start to the peak and home */
        int32_t span = low - top, at0 = low - v[0] * span / 127, at1 = low - v[1] * span / 127, home = low - span / 2;
        H->cv_rect(12, home + 1, 216, 1, dim);
        y = at0; patch_line(&x, &y, 6 + v[2] * 80 / 127, at1, gold); patch_line(&x, &y, 6 + v[3] * 80 / 127, home, gold); patch_line(&x, &y, 226 - x, home, gold);
    } else if (r == &FIELD_ROWS[5]) {
        int32_t hold = low - v[2] * (low - top) / 127;
        patch_line(&x, &y, 4 + v[0] * 56 / 127, top, gold); patch_line(&x, &y, 4 + v[1] * 56 / 127, hold, gold); patch_line(&x, &y, 30, hold, gold);
        patch_line(&x, &y, 4 + v[3] * 56 / 127, low, gold);
    } else for (uint32_t k = 0; k < 4u; k++) {   /* the four values, as columns */
        if (!r->f[k].name) continue;
        int32_t cx = 14 + 59 * (int32_t)k, mid = r->f[k].show == SH_MID, h = v[k] * (low - top) / r->f[k].hi, half = (low - top) / 2;
        H->cv_rect(cx, top, 36, low - top, dark);
        if (mid) H->cv_rect(cx, h > half ? low - h : low - half, 36, h > half ? h - half : half - h, gold); else H->cv_rect(cx, low - h, 36, h, gold);
        if (mid) H->cv_rect(cx, low - half, 36, 1, dim);
    }
}
