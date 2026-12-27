/* SPDX-License-Identifier: GPL-3.0-only */
#include "project.h"
#include <string.h>

static const md_instrument_desc_t *instrument_of(const md_project_env_t *env, uint32_t id)
{
    return env && env->instruments ? md_instrument_find(env->instruments, id) : NULL;
}
static const md_effect_desc_t *effect_of(const md_project_env_t *env, uint32_t id)
{
    return env && env->effects && id ? md_effect_find(env->effects, id) : NULL;
}
uint32_t md_project_sound_offset(const md_project_t *p, uint32_t track)
{
    uint32_t at = 0;
    for (uint32_t t = 0; t < track && t < MD_TRACKS; t++) at += p->track[t].sound_bytes;
    return at;
}
uint32_t md_project_fx_offset(const md_project_t *p, uint32_t slot)
{
    uint32_t at = 0;
    for (uint32_t s = 0; s < slot && s < MD_FX_SLOTS; s++) at += p->fx[s].bytes;
    return at;
}
static int zero(const void *v, uint32_t n)
{
    const uint8_t *b = v;
    for (uint32_t i = 0; i < n; i++) if (b[i]) return 0;
    return 1;
}
/* UTF-8 without overlong forms, surrogates or code points past U+10FFFF */
static int utf8_valid(const uint8_t *s, uint32_t n)
{
    for (uint32_t i = 0; i < n;) {
        uint32_t c = s[i], more, min, cp;
        if (c < 0x80u) { i++; continue; }
        if (c >= 0xc2u && c <= 0xdfu) more = 1, min = 0x80u, cp = c & 0x1fu;
        else if (c >= 0xe0u && c <= 0xefu) more = 2, min = 0x800u, cp = c & 0x0fu;
        else if (c >= 0xf0u && c <= 0xf4u) more = 3, min = 0x10000u, cp = c & 0x07u;
        else return 0;
        if (n - i <= more) return 0;
        for (uint32_t k = 1; k <= more; k++) {
            if ((s[i + k] & 0xc0u) != 0x80u) return 0;
            cp = cp << 6 | (s[i + k] & 0x3fu);
        }
        if (cp < min || cp > 0x10ffffu || (cp >= 0xd800u && cp <= 0xdfffu)) return 0;
        i += more + 1u;
    }
    return 1;
}
static int name_valid(const char *name)
{
    const uint8_t *b = (const uint8_t *)name;
    uint32_t n = 0;
    while (n < MD_PROJECT_NAME_BYTES && b[n]) n++;
    if (n == MD_PROJECT_NAME_BYTES) return 0;   /* no NUL: more than 23 bytes */
    return utf8_valid(b, n) && zero(b + n, MD_PROJECT_NAME_BYTES - n);
}
static const md_param_desc_t *param_in(const md_param_desc_t *params, uint32_t count, md_param_id_t id)
{
    for (uint32_t i = 0; i < count; i++) if (params[i].id == id) return &params[i];
    return NULL;
}
int md_project_lock_param(const md_project_t *p, const md_project_env_t *env, uint32_t track, uint16_t target,
                          const md_param_desc_t **out)
{
    if (!p || !out || track >= MD_TRACKS) return MD_ERR_ARGUMENT;
    md_param_id_t id = (md_param_id_t)(target & MD_TARGET_LOCAL_MASK);
    uint32_t group = (uint32_t)target >> 12;
    const md_param_desc_t *d = NULL;
    const md_processor_desc_t *proc = NULL;
    if (!id) return MD_ERR_NOT_FOUND;
    switch (group) {
    case 0: {
        const md_instrument_desc_t *i = instrument_of(env, p->track[track].instrument);
        if (i) proc = &i->processor;
        break;
    }
    case 1: case 2: {
        const md_effect_desc_t *e = effect_of(env, p->fx[MD_FX_SLOT_INSERT(track, group - 1u)].id);
        if (e) proc = &e->processor;
        break;
    }
    case 3: d = param_in(md_mixer_track_params, 4u, id); break;
    case 4: case 5: case 6: {
        const md_effect_desc_t *e = effect_of(env, p->fx[MD_FX_SLOT_ECHO + group - 4u].id);
        if (e) proc = &e->processor;
        break;
    }
    default: return MD_ERR_NOT_FOUND;
    }
    if (proc) d = param_in(proc->params, proc->param_count, id);
    if (!d) return MD_ERR_NOT_FOUND;
    if (!(d->flags & MD_PARAM_AUTOMATABLE) || (d->flags & MD_PARAM_READ_ONLY) || d->min < -32768 || d->max > 32767)
        return MD_ERR_UNSUPPORTED;
    *out = d;
    return MD_OK;
}
/* a pattern the instrument can play: its mode, slides only with SLIDE, drum hits it has */
int md_project_pattern_playable(const md_seq_pattern_t *pat, const md_instrument_desc_t *i)
{
    uint32_t caps = i->capabilities;
    switch (pat->meta.mode) {
    case MD_PATTERN_MONO: if (!(caps & (MD_CAP_MONO | MD_CAP_POLY))) return MD_ERR_UNSUPPORTED; break;
    case MD_PATTERN_CHORD: if (!(caps & MD_CAP_POLY)) return MD_ERR_UNSUPPORTED; break;
    default: if (!(caps & MD_CAP_PERCUSSION)) return MD_ERR_UNSUPPORTED; break;
    }
    uint32_t hits = i->drum_voice_count >= 14u ? 0x3fffu : (1u << i->drum_voice_count) - 1u;
    for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++) {
        const md_step_t *s = &pat->step[k];
        if ((s->flags & MD_STEP_SLIDE) && !(caps & MD_CAP_SLIDE)) return MD_ERR_UNSUPPORTED;
        if (pat->meta.mode == MD_PATTERN_DRUM && (s->payload & ~hits)) return MD_ERR_UNSUPPORTED;
    }
    return MD_OK;
}
static int tracks_valid(const md_project_t *p, const md_project_env_t *env)
{
    uint32_t used = 0, panel = 0;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_track_settings_t *s = &p->track[t];
        const md_instrument_desc_t *i = instrument_of(env, s->instrument);
        if (!s->instrument || !i) return MD_ERR_NOT_FOUND;
        if (s->pattern >= MD_PATTERNS_PER_TRACK || (s->midi_channel > 15u && s->midi_channel != MD_MIDI_CHANNEL_OFF) ||
            s->level > 32767u || s->pan < -32767 || s->send[0] > 32767u || s->send[1] > 32767u ||
            (s->flags & ~(MD_TRACK_MUTE | MD_TRACK_SOLO)) || (s->input & ~(MD_INPUT_PANEL | MD_INPUT_MIDI)) ||
            s->octave < -4 || s->octave > 4 || s->record_mode > MD_RECORD_REPLACE)
            return MD_ERR_RANGE;
        panel += s->input & MD_INPUT_PANEL;
        if (used + s->sound_bytes > MD_PROJECT_SOUND_POOL) return MD_ERR_CAPACITY;
        int status = md_sound_validate(i, s->sound_version, p->sound + used, s->sound_bytes);
        if (status) return status;
        used += s->sound_bytes;
        for (uint32_t k = 0; k < MD_PATTERNS_PER_TRACK; k++)
            if ((status = md_project_pattern_playable(&p->bank.pattern[t][k], i))) return status;
    }
    if (panel > 1u) return MD_ERR_RANGE;
    return zero(p->sound + used, MD_PROJECT_SOUND_POOL - used) ? MD_OK : MD_ERR_FORMAT;
}
static int effects_valid(const md_project_t *p, const md_project_env_t *env)
{
    uint32_t used = 0;
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) {
        const md_fx_slot_t *f = &p->fx[s];
        if (!f->id) {
            if (f->version || f->flags || f->bytes) return MD_ERR_FORMAT;
            continue;
        }
        const md_effect_desc_t *e = effect_of(env, f->id);
        if (!e) return MD_ERR_NOT_FOUND;
        uint32_t need = s == MD_FX_SLOT_ECHO || s == MD_FX_SLOT_REVERB ? MD_EFFECT_BUS : MD_EFFECT_INSERT;
        if (!(e->capabilities & need)) return MD_ERR_UNSUPPORTED;
        if (f->flags & ~MD_FX_BYPASS) return MD_ERR_RANGE;
        if (used + f->bytes > MD_PROJECT_FX_POOL) return MD_ERR_CAPACITY;
        int status = md_effect_validate(e, f->version, p->fx_payload + used, f->bytes);
        if (status) return status;
        used += f->bytes;
    }
    return zero(p->fx_payload + used, MD_PROJECT_FX_POOL - used) ? MD_OK : MD_ERR_FORMAT;
}
static int sections_valid(const md_project_t *p)
{
    if (p->song_count > MD_MAX_SECTIONS) return MD_ERR_RANGE;
    for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) {
        const md_section_t *s = &p->section[i];
        if (i >= p->song_count) {
            if (!zero(s, sizeof *s)) return MD_ERR_FORMAT;
            continue;
        }
        for (uint32_t t = 0; t < MD_PROJECT_TRACKS; t++)
            if (s->pattern[t] >= MD_PATTERNS_PER_TRACK && s->pattern[t] != MD_PATTERN_HOLD &&
                s->pattern[t] != MD_PATTERN_REST) return MD_ERR_RANGE;
        if (!s->bars || s->bars > 64u || s->transpose < -48 || s->transpose > 48 || s->mute_mask > 15u || s->flags ||
            !zero(s->reserved, sizeof s->reserved)) return MD_ERR_RANGE;
    }
    return MD_OK;
}
static int locks_valid(const md_project_t *p, const md_project_env_t *env)
{
    const md_seq_bank_t *b = &p->bank;
    for (uint32_t i = 0; i < b->lock_count; i++) {
        const md_lock_t *l = &b->locks[i];
        const md_param_desc_t *d;
        int status = md_project_lock_param(p, env, MD_LOCK_TRACK(l->step), l->target, &d);
        if (status) return status;
        if (l->value < d->min || l->value > d->max) return MD_ERR_RANGE;
    }
    for (uint32_t g = 0; g < 3u; g++) {   /* an owner holds its destination by a lock on it (decision 007) */
        uint32_t held = 0;
        for (uint32_t i = 0; i < b->lock_count; i++) held |= (uint32_t)b->locks[i].target >> 12 == 4u + g;
        if (b->global_owner[g] != MD_AUTOMATION_UNOWNED && !held) return MD_ERR_FORMAT;
    }
    return zero(b->locks + b->lock_count, (uint32_t)((MD_MAX_LOCKS - b->lock_count) * sizeof b->locks[0]))
        ? MD_OK : MD_ERR_FORMAT;
}
int md_project_validate(const md_project_t *p, const md_project_env_t *env)
{
    if (!p || !env) return MD_ERR_ARGUMENT;
    if (!name_valid(p->name)) return MD_ERR_FORMAT;
    if (p->bpm_q8 < MD_PROJECT_BPM_MIN || p->bpm_q8 > MD_PROJECT_BPM_MAX || p->loop > 1u) return MD_ERR_RANGE;
    for (uint32_t k = 0; k < MD_MACROS; k++)
        if (p->macro[k] < -MD_MACRO_MAX || p->macro[k] > MD_MACRO_MAX) return MD_ERR_RANGE;
    int status = md_seq_bank_validate(&p->bank);
    if (!status) status = tracks_valid(p, env);
    if (!status) status = effects_valid(p, env);
    if (!status) status = sections_valid(p);
    if (!status) status = locks_valid(p, env);
    return status;
}
int md_project_init(md_project_t *p, const md_project_env_t *env, const uint32_t instrument[MD_TRACKS],
                    uint8_t panel_track)
{
    if (!p || !env || !instrument || (panel_track >= MD_TRACKS && panel_track != 0xffu)) return MD_ERR_ARGUMENT;
    uint32_t used = 0;   /* everything that can refuse is checked before *p is written */
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_instrument_desc_t *d = instrument_of(env, instrument[t]);
        if (!d) return MD_ERR_NOT_FOUND;
        used += d->preset_count ? d->presets[0].settings_bytes : 0u;
    }
    if (used > MD_PROJECT_SOUND_POOL) return MD_ERR_CAPACITY;
    memset(p, 0, sizeof *p);
    p->bpm_q8 = 120u * 256u;
    p->loop = 1;
    p->bank.seed = 0x6f727279u;
    for (uint32_t i = 0; i < 3u; i++) p->bank.global_owner[i] = MD_AUTOMATION_UNOWNED;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_instrument_desc_t *d = instrument_of(env, instrument[t]);
        int drums = (d->capabilities & MD_CAP_PERCUSSION) && !(d->capabilities & (MD_CAP_MONO | MD_CAP_POLY));
        const md_preset_t *first = d->preset_count ? &d->presets[0] : NULL;
        uint32_t bytes = first ? first->settings_bytes : 0u, at = md_project_sound_offset(p, t);
        if (bytes) memcpy(p->sound + at, first->settings, bytes);
        p->track[t] = (md_track_settings_t){
            .instrument = instrument[t], .sound_version = d->processor.settings_version, .level = 32767u,
            .sound_bytes = (uint16_t)bytes, .midi_channel = MD_MIDI_CHANNEL_OFF,
            .input = t == panel_track ? MD_INPUT_PANEL : 0u};
        for (uint32_t k = 0; k < MD_PATTERNS_PER_TRACK; k++) {
            md_seq_pattern_t *pat = &p->bank.pattern[t][k];
            pat->meta = (md_pattern_meta_t){.length = 16, .division = MD_DIV_16TH, .swing = 50,
                                            .mode = drums ? MD_PATTERN_DRUM : MD_PATTERN_MONO};
            for (uint32_t s = 0; s < MD_STEPS_PER_PATTERN; s++) pat->step[s] = (md_step_t){.probability = 100};
        }
    }
    return md_project_validate(p, env);   /* a preset its own descriptor refuses */
}
