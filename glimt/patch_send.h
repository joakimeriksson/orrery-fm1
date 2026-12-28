/* SPDX-License-Identifier: GPL-3.0-only */
/* The scene's sounds (patch.h) on their way to the instruments. Main loop. */
static panel_t now_p;                            /* the scene's in hand; kept.now's other half */
static uint32_t audition;                        /* the keys play this part's sound (+ 1), not the lead's: the PATCH page */
PATCH_FN static uint32_t held_own(void)                   /* the held bass's own sound in this scene; 0: it has SEQ's */
{
    return kept.now.v[K_SCENE] == SONG && songs[song_next].size ? songs[song_next].f[25] : SCENES[kept.now.v[K_SCENE]].held;
}
PATCH_FN static uint32_t part_natural(uint32_t part)      /* the sound the scene gives it */
{
    uint32_t held = held_own(), low = kept.now.v[K_LOW], n = kept.now.v[K_SOUND];
    if (part == PART_LEAD) return kept.now.cs[MD_CS80_SOUND - 1];
    if (part == PART_SEQ) return low;
    if (part == PART_HELD) return held ? held : low < MD_CS80_SOUNDS ? low : SCENES[kept.now.v[K_SCENE]].low_sound;
    /* the CS-80's strings: picked on the BACK page, or the layer FAT brings under a string machine */
    return cs_named(n >= ENS_N_PRESETS ? CS_BACK[n - ENS_N_PRESETS] : SCENES[kept.now.v[K_SCENE]].layer ? SCENES[kept.now.v[K_SCENE]].layer : CS_BACK[0]);
}
PATCH_FN static uint32_t part_sound(uint32_t part) { return now_p.pick[part] ? now_p.pick[part] - 1u : part_natural(part); }
PATCH_FN static const slot_t *part_slot(uint32_t part) { return now_p.s[part].on && now_p.s[part].base == part_sound(part) ? &now_p.s[part] : 0; }
/* the lead's values that its own pages turn too: they are kept.now's, on top of an edited sound's */
PATCH_FN static uint32_t lead_own(uint32_t id) { return id == F_BRILL ? MD_CS80_BRILLIANCE : id == F_RESO ? MD_CS80_RESONANCE : id == F_GLIDE ? MD_CS80_GLIDE : id == F_VIBRATO ? MD_CS80_VIBRATO : id == F_BODY ? MD_CS80_BODY : 0; }
PATCH_FN static uint32_t part_get(uint32_t part, uint32_t id)
{
    uint8_t v[FIELDS];
    uint32_t own = part == PART_LEAD ? lead_own(id) : 0;
    const slot_t *s = part_slot(part);
    if (own && kept.now.own & CS_BIT(own)) return kept.now.cs[own - 1u];
    if (s) return s->v[id];
    slot_base(part_sound(part), v);
    return v[id];
}
PATCH_FN static void lead_fold(void)                      /* before another sound: the values its own pages turn go with the edits, to be there when it is picked again */
{
    slot_t *s = &now_p.s[PART_LEAD];
    if (!part_slot(PART_LEAD) && (page != PG_PATCH || s->on)) return;   /* (a sound that only PLAY has turned is as made again, as ever; another's edits stay) */
    if (!s->on) { s->on = 1; s->base = (uint8_t)part_sound(PART_LEAD); slot_base(s->base, s->v); }
    for (uint32_t i = 0; i < FIELDS; i++) if (lead_own(i)) s->v[i] = (uint8_t)part_get(PART_LEAD, i);
    slot_tidy(s);
}
PATCH_FN static void stage(uint32_t to, uint32_t part)    /* a part's sound as it is now to an instrument */
{
    slot_t s = {.on = 1, .base = (uint8_t)part_sound(part)};
    if (part_slot(part)) s = *part_slot(part); else slot_base(s.base, s.v);
    if (part == PART_LEAD) for (uint32_t i = 0; i < FIELDS; i++) if (lead_own(i)) s.v[i] = (uint8_t)part_get(PART_LEAD, i);
    stage_on[to] = 0;
    FENCE();
    slot_sound(&s, &staged[to]);
    if (to == PART_LEAD) stage_open = part == PART_LEAD ? kept.now.cs[MD_CS80_TOUCH_BRILL - 1] : 0;
    FENCE();
    stage_on[to] = 1;
    FENCE();
    stage_n[to]++;
}
/* after the part's SOUND went out (or where only its edits moved): an edited one follows; one that is not is SOUND's */
PATCH_FN static void part_send(uint32_t part)
{
    if (part == PART_LEAD) {
        cs_away = audition != 0;
        if (audition) stage(PART_LEAD, audition - 1u);
        else if (part_slot(part)) stage(part, part);
        else stage_on[part] = 0;
        return;
    }
    if (part == PART_SEQ && part_sound(part) == WAVE_BASS) {
        stage_on[part] = 0;
        for (uint32_t i = 0; i < 4u; i++) param(TO_WAVE, WAVE_IDS[i], (int32_t)part_get(part, F_WAVE + i));
        return;
    }
    if (part_slot(part)) stage(part, part); else stage_on[part] = 0;
    if (audition == part + 1u) part_send(PART_LEAD);
}
PATCH_FN static void lead_send(void)                      /* its sound and every value that is its own */
{
    cs_away = audition != 0;                     /* (first: what the audio reads back after these is the lead's) */
    FENCE();
    for (uint32_t id = 1; id <= MD_CS80_SETTINGS_BYTES; id++) if (kept.now.own & CS_BIT(id)) {
        param(TO_CS, id, kept.now.cs[id - 1]);   /* (SOUND is the first: it sets the ones that are not its own) */
        shown[id] = kept.now.cs[id - 1];
    }
    part_send(PART_LEAD);
}
