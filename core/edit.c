/* SPDX-License-Identifier: GPL-3.0-only */
#include "edit.h"
#include "project_codec.h"
#include <string.h>

/* gesture keys: what an edit changed; the same key twice in a row is one undo point */
enum { K_STEP = 1, K_PATTERN, K_LOCK, K_SOUND, K_MIX, K_TEMPO, K_NAME, K_PARAM, K_GROUP, K_SECTION, K_SONG };
#define KEY(kind, track, pattern, index) \
    ((uint32_t)(kind) << 24 | (uint32_t)(track) << 20 | (uint32_t)(pattern) << 16 | (uint32_t)(index))
#define GLOBAL_GROUP(target) ((uint32_t)(target) >> 12 >= 4u ? ((uint32_t)(target) >> 12) - 4u : 3u)   /* 0..2, 3 none */

static md_project_t *cur(md_editor_t *e) { return &e->buf[e->cur]; }
const md_project_t *md_edit_project(const md_editor_t *e) { return e ? &e->buf[e->cur] : NULL; }
int md_edit_can_undo(const md_editor_t *e) { return e && e->has_undo; }
void md_edit_seal(md_editor_t *e) { if (e && !e->group) e->gesture = 0; }   /* an open group stays one */

/* ---- locks ---- */
static int lock_at(const md_seq_bank_t *b, uint16_t step)
{
    for (uint32_t i = 0; i < b->lock_count; i++) if (b->locks[i].step == step) return (int)i;
    return -1;
}
static void lock_remove(md_seq_bank_t *b, uint32_t i)
{
    memmove(&b->locks[i], &b->locks[i + 1u], (b->lock_count - i - 1u) * sizeof b->locks[0]);
    b->lock_count--;
    b->locks[b->lock_count] = (md_lock_t){0};
}
static int lock_put(md_seq_bank_t *b, md_lock_t l)   /* sorted by step; one a step */
{
    uint32_t i = 0;
    while (i < b->lock_count && b->locks[i].step < l.step) i++;
    if (i < b->lock_count && b->locks[i].step == l.step) { b->locks[i] = l; return MD_OK; }
    if (b->lock_count >= MD_MAX_LOCKS) return MD_ERR_CAPACITY;
    memmove(&b->locks[i + 1u], &b->locks[i], (b->lock_count - i) * sizeof b->locks[0]);
    b->locks[i] = l;
    b->lock_count++;
    return MD_OK;
}
/* the locks of track t's pattern p whose index is lo .. hi - 1 */
static void locks_drop_steps(md_seq_bank_t *b, uint32_t t, uint32_t p, uint32_t lo, uint32_t hi)
{
    for (uint32_t i = b->lock_count; i-- > 0;) {
        uint16_t s = b->locks[i].step;
        if (MD_LOCK_TRACK(s) == t && MD_LOCK_PATTERN(s) == p && MD_LOCK_INDEX(s) >= lo && MD_LOCK_INDEX(s) < hi)
            lock_remove(b, i);
    }
}
/* the locks in namespace group (0..6), of track t or of every track (t = MD_TRACKS) */
static void locks_drop_group(md_seq_bank_t *b, uint32_t t, uint32_t group)
{
    for (uint32_t i = b->lock_count; i-- > 0;)
        if ((uint32_t)b->locks[i].target >> 12 == group && (t == MD_TRACKS || MD_LOCK_TRACK(b->locks[i].step) == t))
            lock_remove(b, i);
}
/* a shared destination nobody locks any more belongs to nobody */
static void owners_settle(md_seq_bank_t *b)
{
    for (uint32_t g = 0; g < 3u; g++) {
        uint32_t used = 0;
        for (uint32_t i = 0; i < b->lock_count; i++) used |= GLOBAL_GROUP(b->locks[i].target) == g;
        if (!used) b->global_owner[g] = MD_AUTOMATION_UNOWNED;
    }
}
/* may track t lock target to value in project s; claims a shared destination for it */
static int lock_admit(md_project_t *s, const md_project_env_t *env, uint32_t t, uint16_t target, int16_t value)
{
    const md_param_desc_t *d;
    int status = md_project_lock_param(s, env, t, target, &d);
    if (status) return status;
    if (value < d->min || value > d->max) return MD_ERR_RANGE;
    uint32_t g = GLOBAL_GROUP(target);
    if (g < 3u) {
        uint8_t *owner = &s->bank.global_owner[g];
        if (*owner != MD_AUTOMATION_UNOWNED && *owner != t) return MD_ERR_STATE;
        *owner = (uint8_t)t;
    }
    return MD_OK;
}

/* ---- pools ---- */
/* replace the payload of n_old bytes at `at` in a pool of `size` holding `used` bytes with n_new bytes of src */
static int pool_put(uint8_t *pool, uint32_t size, uint32_t used, uint32_t at, uint32_t n_old,
                    const uint8_t *src, uint32_t n_new)
{
    if (used - n_old + n_new > size) return MD_ERR_CAPACITY;
    memmove(pool + at + n_new, pool + at + n_old, used - at - n_old);
    if (n_new) memcpy(pool + at, src, n_new);
    uint32_t now = used - n_old + n_new;
    memset(pool + now, 0, size - now);
    return MD_OK;
}
static uint32_t sound_used(const md_project_t *p) { return md_project_sound_offset(p, MD_TRACKS); }
static uint32_t fx_used(const md_project_t *p) { return md_project_fx_offset(p, MD_FX_SLOTS); }
static int sound_set(md_project_t *s, uint32_t t, uint16_t version, const uint8_t *src, uint32_t bytes)
{
    if ((!src && bytes) || bytes > MD_PROJECT_SOUND_POOL) return MD_ERR_ARGUMENT;
    int status = pool_put(s->sound, MD_PROJECT_SOUND_POOL, sound_used(s), md_project_sound_offset(s, t),
                          s->track[t].sound_bytes, src, bytes);
    if (status) return status;
    s->track[t].sound_version = version;
    s->track[t].sound_bytes = (uint16_t)bytes;
    return MD_OK;
}

/* ---- commits ---- */
static md_project_t *begin(md_editor_t *e)
{
    md_project_t *s = &e->buf[e->scratch];
    *s = e->buf[e->cur];
    return s;
}
static int bank_equal(const md_seq_bank_t *a, const md_seq_bank_t *b)
{
    return !memcmp(a->pattern, b->pattern, sizeof a->pattern) && !memcmp(a->locks, b->locks, sizeof a->locks) &&
           a->seed == b->seed && a->lock_count == b->lock_count && !memcmp(a->global_owner, b->global_owner, 3);
}
/* Which parameters differ between two payloads of one processor (bit i: its parameter i), when those
 * parameters explain the whole difference: writing them into a gives b. 0: they do not (send it whole). */
typedef struct { const md_processor_desc_t *pd; const md_instrument_desc_t *inst; const md_effect_desc_t *fx; uint16_t version; } proc_t;
static int pget(const proc_t *p, const uint8_t *src, uint32_t n, md_param_id_t id, int32_t *v)
{
    return p->inst ? md_sound_param_get(p->inst, p->version, src, n, id, v) : md_effect_settings_get(p->fx, p->version, src, n, id, v);
}
static int pset(const proc_t *p, uint8_t *buf, uint32_t n, md_param_id_t id, int32_t v)
{
    return p->inst ? md_sound_param_set(p->inst, p->version, buf, n, id, v) : md_effect_settings_set(p->fx, p->version, buf, n, id, v);
}
static int param_diff(const proc_t *p, const uint8_t *a, const uint8_t *b, uint32_t n, uint64_t *mask)
{
    uint8_t x[MD_SETTINGS_EDIT_MAX];
    if (!p->pd || n > sizeof x || p->pd->param_count > 64u) return 0;
    memcpy(x, a, n);
    uint64_t m = 0;
    for (uint32_t i = 0; i < p->pd->param_count; i++) {
        md_param_id_t id = p->pd->params[i].id;
        int32_t va, vb;
        int sa = pget(p, a, n, id, &va), sb = pget(p, b, n, id, &vb);
        if (sa == MD_ERR_NOT_FOUND && sb == MD_ERR_NOT_FOUND) continue;   /* a live control */
        if (sa || sb) return 0;
        if (va == vb) continue;
        if (pset(p, x, n, id, vb)) return 0;
        m |= (uint64_t)1 << i;
    }
    if (memcmp(x, b, n)) return 0;
    *mask = m;
    return 1;
}
static proc_t inst_proc(const md_editor_t *e, const md_track_settings_t *t)
{
    const md_instrument_desc_t *d = e->env.instruments ? md_instrument_find(e->env.instruments, t->instrument) : NULL;
    return (proc_t){d ? &d->processor : NULL, d, NULL, t->sound_version};
}
static proc_t fx_proc(const md_editor_t *e, const md_fx_slot_t *f)
{
    const md_effect_desc_t *d = e->env.effects && f->id ? md_effect_find(e->env.effects, f->id) : NULL;
    return (proc_t){d ? &d->processor : NULL, NULL, d, f->version};
}
static void reshape(md_editor_t *e, const md_project_t *p);
/* what audio must be given again, going from project a to b; whole: replaced sounds are sent whole */
static void changed(md_editor_t *e, const md_project_t *a, const md_project_t *b, uint32_t at_bar, uint32_t whole)
{
    if (!bank_equal(&a->bank, &b->bank)) { e->bank_gen++; e->bank_at_bar |= (uint8_t)at_bar; }
    else if (a->song_count != b->song_count || a->loop != b->loop || memcmp(a->section, b->section, sizeof a->section))
        e->bank_gen++;   /* the song goes with the bank, at once */
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_track_settings_t *x = &a->track[t], *y = &b->track[t];
        const uint8_t *px = a->sound + md_project_sound_offset(a, t), *py = b->sound + md_project_sound_offset(b, t);
        uint64_t mask;
        if (x->instrument != y->instrument) { e->bind_gen[t]++; e->sound_gen[t]++; e->inst_params[t] = 0; continue; }
        if (x->sound_version == y->sound_version && x->sound_bytes == y->sound_bytes && !memcmp(px, py, y->sound_bytes))
            continue;
        proc_t p = inst_proc(e, y);
        if (!whole && x->sound_version == y->sound_version && x->sound_bytes == y->sound_bytes &&
            param_diff(&p, px, py, y->sound_bytes, &mask))
            e->inst_params[t] |= mask;
        else e->sound_gen[t]++;
    }
    if (memcmp(a->macro, b->macro, sizeof a->macro)) reshape(e, b);
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) {
        const md_fx_slot_t *x = &a->fx[s], *y = &b->fx[s];
        const uint8_t *px = a->fx_payload + md_project_fx_offset(a, s), *py = b->fx_payload + md_project_fx_offset(b, s);
        uint64_t mask;
        if (x->id != y->id || x->version != y->version || x->bytes != y->bytes) { e->fx_gen[s]++; e->fx_params[s] = 0; continue; }
        if (!memcmp(px, py, y->bytes)) continue;
        proc_t p = fx_proc(e, y);
        if (param_diff(&p, px, py, y->bytes, &mask)) e->fx_params[s] |= mask;   /* the same effect, other values */
        else e->fx_gen[s]++;
    }
}
/* the scratch project, validated, becomes the project; the one before it the undo (unless the same gesture) */
static int commit_as(md_editor_t *e, uint32_t key, uint32_t at_bar, uint32_t whole)
{
    md_project_t *s = &e->buf[e->scratch];
    if (e->group) key = e->group;   /* everything while a group is open is one undo point */
    owners_settle(&s->bank);
    int status = md_project_validate(s, &e->env);
    if (!status && e->sink.admit) status = e->sink.admit(e->sink.context, s);
    if (status) return status;
    if (!memcmp(s, cur(e), sizeof *s)) return MD_OK;   /* nothing changed: the undo stays what it was */
    changed(e, cur(e), s, at_bar, whole);
    uint8_t old = e->cur;
    e->cur = e->scratch;
    if (key && key == e->gesture && e->has_undo) {
        e->scratch = old;                /* the undo stays the project before the gesture */
    } else {
        e->scratch = e->undo;
        e->undo = old;
        e->has_undo = 1;
        e->undo_at_bar = e->undo_whole = 0;
    }
    e->undo_at_bar |= (uint8_t)at_bar;
    e->undo_whole |= (uint8_t)whole;
    e->gesture = key;
    e->revision++;
    return MD_OK;
}
static int commit(md_editor_t *e, uint32_t key, uint32_t at_bar) { return commit_as(e, key, at_bar, 0); }
int md_edit_undo(md_editor_t *e)
{
    if (!e) return MD_ERR_ARGUMENT;
    if (!e->has_undo) return MD_ERR_STATE;
    uint8_t was = e->cur;
    e->cur = e->undo;
    e->undo = was;
    changed(e, &e->buf[was], cur(e), e->undo_at_bar, e->undo_whole);
    e->gesture = 0;
    e->revision++;
    return MD_OK;
}
uint32_t md_edit_revision(const md_editor_t *e) { return e ? e->revision : 0u; }

/* ---- storage (M5-02): the wire image in the buffers between edits, no RAM of its own ---- */
int md_edit_image(md_editor_t *e, const uint8_t **out)
{
    if (!e || !out) return MD_ERR_ARGUMENT;
    _Static_assert(sizeof(md_project_t) >= MD_PROJECT_BYTES, "the image goes in a project buffer");
    uint8_t *w = (uint8_t *)&e->buf[e->scratch];   /* (scratch: rewritten by the next edit's begin) */
    int status = md_project_encode(cur(e), &e->env, w);
    *out = status ? NULL : w;
    return status;
}
uint8_t *md_edit_spare(md_editor_t *e) { return e ? (uint8_t *)&e->buf[e->scratch] : NULL; }
uint8_t *md_edit_load_buffer(md_editor_t *e)
{
    if (!e || e->group) return NULL;
    e->has_undo = 0;                     /* the undo buffer takes the image: the undo is gone */
    e->gesture = 0;
    return (uint8_t *)&e->buf[e->undo];
}
int md_edit_load(md_editor_t *e, uint32_t length)
{
    if (!e || length > sizeof e->buf[0]) return MD_ERR_ARGUMENT;
    if (e->group || e->has_undo) return MD_ERR_STATE;   /* (md_edit_load_buffer first) */
    md_project_t *s = &e->buf[e->scratch];
    int status = md_project_decode((const uint8_t *)&e->buf[e->undo], length, &e->env, s);
    if (!status && e->sink.admit) status = e->sink.admit(e->sink.context, s);
    if (status) return status;           /* the project is as it was */
    changed(e, cur(e), s, 0, 1);         /* at once, sounds whole */
    e->buf[e->undo] = *cur(e);           /* the undo: the project before the load (its performance state too) */
    uint8_t old = e->cur;
    e->cur = e->scratch;
    e->scratch = old;
    e->has_undo = 1;
    e->undo_at_bar = 0;
    e->undo_whole = 1;
    e->gesture = 0;
    e->revision++;
    return MD_OK;
}

/* ---- init and publication ---- */
int md_edit_init(md_editor_t *e, const md_project_t *project, const md_project_env_t *env, md_edit_sink_t sink)
{
    if (!e || !project || !env || !sink.edit_bank || !sink.publish_bank || !sink.submit || !sink.param ||
        !sink.stage_sound) return MD_ERR_ARGUMENT;
    if ((const uint8_t *)project < (const uint8_t *)(e + 1) && (const uint8_t *)(project + 1) > (const uint8_t *)e)
        return MD_ERR_ARGUMENT;          /* a project inside the editor would be cleared before it is copied */
    int status = md_project_validate(project, env);
    if (!status && sink.admit) status = sink.admit(sink.context, project);
    if (status) return status;
    memset(e, 0, sizeof *e);
    e->buf[0] = *project;
    {   /* the sections' tags (decision 012): a project whose tags are not distinct (one not from the editor) gets 0.. */
        md_project_t *p = &e->buf[0];
        uint32_t clash = 0;
        for (uint32_t i = 0; i < p->song_count; i++)
            for (uint32_t j = 0; j < i; j++) clash |= p->section_tag[i] == p->section_tag[j];
        if (clash) for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) p->section_tag[i] = (uint8_t)(i < p->song_count ? i : 0u);
    }
    e->buf[1] = e->buf[0];           /* the undo buffer carries the performance state too */
    e->cur = 0; e->undo = 1; e->scratch = 2;
    e->env = *env;
    e->sink = sink;
    e->bank_gen = 1;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        e->bind_gen[t] = e->sound_gen[t] = 1;
        e->sent.mute[t] = e->sent.solo[t] = e->sent.pattern[t] = 0xffu;
        for (uint32_t k = 0; k < 4u; k++) e->sent.mix[t][k] = INT32_MIN;
    }
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) { e->fx_gen[s] = 1; e->sent.bypass[s] = 0xffu; }
    return MD_OK;
}
int md_edit_adopt(md_editor_t *e)
{
    if (!e) return MD_ERR_ARGUMENT;
    const md_project_t *p = &e->buf[e->cur];
    e->bank_sent = e->bank_gen;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_track_settings_t *s = &p->track[t];
        e->bind_sent[t] = e->bind_gen[t];
        e->sound_sent[t] = e->sound_gen[t];
        e->inst_params[t] = 0;
        e->sent.mute[t] = (uint8_t)!!(s->flags & MD_TRACK_MUTE);
        e->sent.solo[t] = (uint8_t)!!(s->flags & MD_TRACK_SOLO);
        e->sent.pattern[t] = s->pattern;
        e->sent.mix[t][MD_MIX_LEVEL - 1u] = s->level;
        e->sent.mix[t][MD_MIX_PAN - 1u] = s->pan;
        e->sent.mix[t][MD_MIX_ECHO_SEND - 1u] = s->send[MD_MIX_BUS_ECHO];
        e->sent.mix[t][MD_MIX_REVERB_SEND - 1u] = s->send[MD_MIX_BUS_REVERB];
    }
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) {
        e->fx_sent[s] = e->fx_gen[s];
        e->fx_params[s] = 0;
        e->sent.bypass[s] = (uint8_t)!!(p->fx[s].flags & MD_FX_BYPASS);
    }
    e->sent.bpm_q8 = p->bpm_q8;
    uint32_t moved = 0;
    for (uint32_t k = 0; k < MD_MACROS; k++) moved |= (uint32_t)(p->macro[k] != 0);
    if (!moved || !e->sink.shape) return MD_OK;
    reshape(e, p);                       /* audio has the project's own values: what the macros move goes moved */
    for (uint32_t t = 0; t < MD_TRACKS; t++)
        for (uint32_t k = 0; k < 4u; k++) {
            int32_t v = e->sent.mix[t][k];
            if (e->sink.shape(e->sink.context, p->macro, t, (uint16_t)(MD_TARGET_MIXER | (k + 1u)), 0, &md_mixer_track_params[k], &v))
                e->sent.mix[t][k] = INT32_MIN;   /* (sent again, moved, by the pump) */
        }
    return MD_OK;
}
int md_edit_resync(md_editor_t *e)
{
    if (!e) return MD_ERR_ARGUMENT;
    e->bank_gen++;
    e->bank_at_bar = 0;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        e->bind_gen[t]++;
        e->sound_gen[t]++;
        e->inst_params[t] = 0;
        e->sent.mute[t] = e->sent.solo[t] = e->sent.pattern[t] = 0xffu;
        for (uint32_t k = 0; k < 4u; k++) e->sent.mix[t][k] = INT32_MIN;
    }
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) { e->fx_gen[s]++; e->fx_params[s] = 0; e->sent.bypass[s] = 0xffu; }
    e->sent.bpm_q8 = 0;
    return MD_OK;
}
/* 1: done with it (audio took it, or refused it for good: counted and dropped); 0: busy, try again */
static int handed(md_editor_t *e, int status)
{
    if (status == MD_ERR_STATE || status == MD_ERR_CAPACITY) return 0;
    if (status) { e->refused++; e->last_error = status; }
    return 1;
}
static int command(md_editor_t *e, uint8_t kind, uint8_t track, uint8_t arg, uint32_t value)
{
    md_command_t c = {.kind = kind, .track = track, .arg = arg, .value = value};
    return handed(e, e->sink.submit(e->sink.context, &c));
}
static int32_t mix_value(const md_track_settings_t *t, uint32_t param)
{
    switch (param) {
    case MD_MIX_LEVEL: return t->level;
    case MD_MIX_PAN: return t->pan;
    case MD_MIX_ECHO_SEND: return t->send[MD_MIX_BUS_ECHO];
    default: return t->send[MD_MIX_BUS_REVERB];
    }
}
/* the parameters in *mask, from the payload, as parameter changes; 1 while some wait (busy) */
static int send_params(md_editor_t *e, const proc_t *p, uint8_t track, uint16_t ns, const uint8_t *src, uint32_t n,
                       uint64_t *mask)
{
    for (uint32_t i = 0; i < 64u && *mask; i++) {
        if (!(*mask >> i & 1u)) continue;
        int32_t v;
        md_param_id_t id = p->pd && i < p->pd->param_count ? p->pd->params[i].id : 0;
        int status = id ? pget(p, src, n, id, &v) : MD_ERR_STATE;
        if (!status && e->sink.shape)
            (void)e->sink.shape(e->sink.context, cur(e)->macro, track, (uint16_t)(ns | id), p->pd->id, &p->pd->params[i], &v);
        if (!status) status = e->sink.param(e->sink.context, track, (uint16_t)(ns | id), v);
        if (id && !handed(e, status)) return 1;
        if (!id) { e->refused++; e->last_error = MD_ERR_STATE; }
        *mask &= ~((uint64_t)1 << i);
    }
    return 0;
}
/* the parameters of a processor the macros move (bit: index in its descriptor) */
static uint64_t shaped(md_editor_t *e, const proc_t *p, uint32_t track, uint16_t ns)
{
    uint64_t m = 0;
    if (!e->sink.shape || !p->pd) return 0;
    for (uint32_t i = 0; i < p->pd->param_count && i < 64u; i++) {
        int32_t v = p->pd->params[i].initial;
        if (e->sink.shape(e->sink.context, cur(e)->macro, track, (uint16_t)(ns | p->pd->params[i].id), p->pd->id,
                          &p->pd->params[i], &v)) m |= (uint64_t)1 << i;
    }
    return m;
}
/* an effect slot's track and namespace, as its parameters are sent */
static uint16_t fx_ns(uint32_t s, uint32_t *track)
{
    *track = s < MD_FX_SLOT_ECHO ? s / MD_MIX_INSERTS : 0u;
    return (uint16_t)(s < MD_FX_SLOT_ECHO ? MD_TARGET_INSERT_1 + 0x1000u * (s % MD_MIX_INSERTS)
                                          : MD_TARGET_ECHO + 0x1000u * (s - MD_FX_SLOT_ECHO));
}
/* everything the macros move, sent again (mixer values go by what was sent: they need nothing) */
static void reshape(md_editor_t *e, const md_project_t *p)
{
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        proc_t pr = inst_proc(e, &p->track[t]);
        e->inst_params[t] |= shaped(e, &pr, t, MD_TARGET_INSTRUMENT);
    }
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) {
        uint32_t track;
        uint16_t ns = fx_ns(s, &track);
        proc_t pr = fx_proc(e, &p->fx[s]);
        e->fx_params[s] |= shaped(e, &pr, track, ns);
    }
}
uint32_t md_edit_pump(md_editor_t *e)
{
    if (!e) return 0;
    const md_project_t *p = cur(e);
    void *ctx = e->sink.context;
    uint32_t pending = 0;
    /* A new instrument, its sound and the bank that locks it go in one pump, in that order (audio takes them at
     * one block start): an instrument waits while the bank cannot follow it. */
    int bank_due = e->bank_sent != e->bank_gen, bound = 0;
    md_seq_bank_t *staging = bank_due ? e->sink.edit_bank(ctx) : NULL;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_track_settings_t *s = &p->track[t];
        if (e->bind_sent[t] != e->bind_gen[t]) {
            if (bank_due && !staging) { pending |= MD_PENDING_SOUND; continue; }
            uint32_t refused = e->refused;
            if (e->sink.bind && !handed(e, e->sink.bind(ctx, (uint8_t)t, s->instrument))) {
                pending |= MD_PENDING_SOUND;
                continue;                         /* its sound waits for its instrument */
            }
            e->bind_sent[t] = e->bind_gen[t];
            if (e->refused != refused) {          /* refused for good: its sound has nothing to go to */
                e->sound_sent[t] = e->sound_gen[t];
                e->inst_params[t] = 0;
                continue;
            }
            bound = 1;
        }
        if (e->sound_sent[t] != e->sound_gen[t]) {
            if (!handed(e, e->sink.stage_sound(ctx, (uint8_t)t, s->sound_version, p->sound + md_project_sound_offset(p, t),
                                               s->sound_bytes))) { pending |= MD_PENDING_SOUND; continue; }
            e->sound_sent[t] = e->sound_gen[t];
            proc_t pr = inst_proc(e, s);          /* the sound has them, as the project has them: */
            e->inst_params[t] = shaped(e, &pr, t, MD_TARGET_INSTRUMENT);   /* what the macros move goes again */
        }
        if (e->inst_params[t]) {
            proc_t pr = inst_proc(e, s);
            if (send_params(e, &pr, (uint8_t)t, MD_TARGET_INSTRUMENT, p->sound + md_project_sound_offset(p, t),
                            s->sound_bytes, &e->inst_params[t])) pending |= MD_PENDING_SOUND;
        }
    }
    if (bank_due) {
        if (staging) {
            *staging = p->bank;
            if (e->sink.stage_song) {
                int sung = e->sink.stage_song(ctx, p->section, p->section_tag, p->song_count, p->loop);
                if (sung) { e->refused++; e->last_error = sung; }   /* (the bank goes on: the song stays the last) */
            }
            /* with an instrument bound in this pump, its locks go with it, not at the bar line (if the ring is full
             * for it, it follows in the next pump, before any later sound) */
            if (handed(e, e->sink.publish_bank(ctx, bound ? 0u : e->bank_at_bar))) { e->bank_sent = e->bank_gen; e->bank_at_bar = 0; }
        }
        if (e->bank_sent != e->bank_gen) pending |= MD_PENDING_BANK;
    }
    for (uint32_t s = 0; s < MD_FX_SLOTS; s++) {
        if (e->fx_sent[s] != e->fx_gen[s]) {
            if (!e->sink.effect || handed(e, e->sink.effect(ctx, s, &p->fx[s], p->fx_payload + md_project_fx_offset(p, s)))) {
                e->fx_sent[s] = e->fx_gen[s];
                proc_t pr = fx_proc(e, &p->fx[s]);   /* the instance playing it takes the stored values */
                uint32_t n = pr.pd ? pr.pd->param_count : 0u;
                e->fx_params[s] = !n ? 0u : n >= 64u ? ~(uint64_t)0 : ~(uint64_t)0 >> (64u - n);   /* the first 64 */
            } else pending |= MD_PENDING_CHAIN;
        }
        if (e->fx_params[s]) {
            proc_t pr = fx_proc(e, &p->fx[s]);
            uint32_t track;
            uint16_t ns = fx_ns(s, &track);
            if (send_params(e, &pr, (uint8_t)track, ns, p->fx_payload + md_project_fx_offset(p, s), p->fx[s].bytes,
                            &e->fx_params[s])) pending |= MD_PENDING_CHAIN;
        }
        uint8_t on = p->fx[s].flags & MD_FX_BYPASS;
        if (e->sent.bypass[s] == on) continue;
        if (!p->fx[s].id || s == MD_FX_SLOT_ECHO || s == MD_FX_SLOT_REVERB) { e->sent.bypass[s] = on; continue; }
        uint8_t track = s == MD_FX_SLOT_MASTER ? MD_BYPASS_MASTER : (uint8_t)(s / MD_MIX_INSERTS);
        if (command(e, MD_CMD_BYPASS, track, (uint8_t)(s == MD_FX_SLOT_MASTER ? 0u : s % MD_MIX_INSERTS), on))
            e->sent.bypass[s] = on;
        else pending |= MD_PENDING_CHAIN;
    }
    if (e->sent.bpm_q8 != p->bpm_q8) {
        if (command(e, MD_CMD_TEMPO, 0, 0, p->bpm_q8)) e->sent.bpm_q8 = p->bpm_q8;
        else pending |= MD_PENDING_CONTROL;
    }
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_track_settings_t *s = &p->track[t];
        uint8_t mute = s->flags & MD_TRACK_MUTE ? 1u : 0u, solo = s->flags & MD_TRACK_SOLO ? 1u : 0u;
        if (e->sent.mute[t] != mute) {
            if (command(e, MD_CMD_MUTE, (uint8_t)t, 0, mute)) e->sent.mute[t] = mute;
            else pending |= MD_PENDING_CONTROL;
        }
        if (e->sent.solo[t] != solo) {
            if (command(e, MD_CMD_SOLO, (uint8_t)t, 0, solo)) e->sent.solo[t] = solo;
            else pending |= MD_PENDING_CONTROL;
        }
        if (e->sent.pattern[t] != s->pattern) {
            if (command(e, MD_CMD_LAUNCH, (uint8_t)t, s->pattern, e->launch_immediate[t])) e->sent.pattern[t] = s->pattern;
            else pending |= MD_PENDING_CONTROL;
        }
        for (uint32_t k = 0; k < 4u; k++) {
            int32_t v = mix_value(s, k + 1u);
            if (e->sink.shape)
                (void)e->sink.shape(ctx, p->macro, t, (uint16_t)(MD_TARGET_MIXER | (k + 1u)), 0, &md_mixer_track_params[k], &v);
            if (e->sent.mix[t][k] == v) continue;
            if (handed(e, e->sink.param(ctx, (uint8_t)t, (uint16_t)(MD_TARGET_MIXER | (k + 1u)), v))) e->sent.mix[t][k] = v;
            else pending |= MD_PENDING_MIX;
        }
    }
    return pending;
}

/* ---- the session's sink ---- */
static md_seq_bank_t *s_edit_bank(void *c) { return md_session_edit_bank(c); }
static int s_publish(void *c, uint32_t at_bar)
{
    return at_bar ? md_session_publish_bank_at_bar(c) : md_session_publish_bank(c);
}
static int s_submit(void *c, const md_command_t *m) { return md_session_submit(c, m); }
static int s_song(void *c, const md_section_t *sections, const uint8_t *tags, uint8_t count, uint8_t loop)
{
    return md_session_stage_song(c, sections, tags, count, loop);
}
static int s_param(void *c, uint8_t t, uint16_t target, int32_t v) { return md_session_param(c, t, target, v); }
static int s_sound(void *c, uint8_t t, uint16_t version, const uint8_t *src, uint32_t bytes)
{
    md_session_t *s = c;
    if (md_session_pending(s) & 2u) return MD_ERR_STATE;   /* one sound in flight */
    return md_session_stage_sound(s, t, version, src, bytes);
}
/* The session's instruments and chain are fixed at its init (choice, insert, bus, master are written there only,
 * so the main loop may read them): a project is admitted when every track's instrument is one of its track's
 * choices and every effect slot holds what the session plays there (or both are empty). */
static md_effect_t *s_slot(md_session_t *s, uint32_t slot)
{
    if (slot < MD_FX_SLOT_ECHO) return s->insert[slot / MD_MIX_INSERTS][slot % MD_MIX_INSERTS];
    if (slot == MD_FX_SLOT_ECHO) return s->bus[MD_MIX_BUS_ECHO];
    if (slot == MD_FX_SLOT_REVERB) return s->bus[MD_MIX_BUS_REVERB];
    return s->master;
}
static int s_choice(md_session_t *s, uint32_t t, uint32_t id)
{
    for (uint32_t k = 0; k < 3u; k++)
        if (s->choice[t][k] && s->choice[t][k]->desc->processor.id == id) return (int)k;
    return -1;
}
static int s_admit(void *c, const md_project_t *p)
{
    md_session_t *s = c;
    for (uint32_t t = 0; t < MD_TRACKS; t++) if (s_choice(s, t, p->track[t].instrument) < 0) return MD_ERR_UNSUPPORTED;
    for (uint32_t slot = 0; slot < MD_FX_SLOTS; slot++) {
        const md_effect_t *fx = s_slot(s, slot);
        if (p->fx[slot].id ? !fx || fx->desc->processor.id != p->fx[slot].id : fx != NULL) return MD_ERR_UNSUPPORTED;
    }
    return MD_OK;
}
static int s_bind(void *c, uint8_t t, uint32_t id)
{
    int k = s_choice(c, t, id);
    if (k < 0) return MD_ERR_UNSUPPORTED;
    md_command_t m = {.kind = MD_CMD_BIND, .track = t, .value = (uint32_t)k};
    return md_session_submit(c, &m);
}
static int s_effect(void *c, uint32_t slot, const md_fx_slot_t *f, const uint8_t *payload)
{
    (void)payload;   /* the editor sends its parameters next */
    const md_effect_t *fx = s_slot(c, slot);
    return f->id ? (fx && fx->desc->processor.id == f->id ? MD_OK : MD_ERR_UNSUPPORTED) : (fx ? MD_ERR_UNSUPPORTED : MD_OK);
}
md_edit_sink_t md_edit_session_sink(md_session_t *session)
{
    return (md_edit_sink_t){session, s_edit_bank, s_publish, s_submit, s_param, s_sound, s_bind, s_effect, s_admit, s_song, 0};
}

/* ---- edits ---- */
static int where(uint32_t t, uint32_t p) { return t < MD_TRACKS && p < MD_PATTERNS_PER_TRACK; }
int md_edit_step(md_editor_t *e, uint32_t t, uint32_t p, uint32_t k, const md_step_t *step)
{
    if (!e || !step || !where(t, p) || k >= MD_STEPS_PER_PATTERN) return MD_ERR_ARGUMENT;
    begin(e)->bank.pattern[t][p].step[k] = *step;
    return commit(e, KEY(K_STEP, t, p, k), 0);
}
int md_edit_steps(md_editor_t *e, uint32_t t, uint32_t p, uint32_t first, uint32_t count, const md_step_t *steps)
{
    if (!e || !steps || !where(t, p) || !count || first >= MD_STEPS_PER_PATTERN || count > MD_STEPS_PER_PATTERN - first)
        return MD_ERR_ARGUMENT;
    memcpy(&begin(e)->bank.pattern[t][p].step[first], steps, count * sizeof *steps);
    return commit(e, KEY(K_STEP, t, p, 64u + first), 0);
}
int md_edit_group(md_editor_t *e, uint32_t open)
{
    if (!e || open > 1u) return MD_ERR_ARGUMENT;
    e->gesture = 0;                      /* the group, or what follows it, starts its own undo point */
    if (!open) { e->group = 0; return MD_OK; }
    e->group_count = (uint16_t)(e->group_count + 1u ? e->group_count + 1u : 1u);
    e->group = (uint32_t)K_GROUP << 24 | e->group_count;
    return MD_OK;
}
int md_edit_pattern(md_editor_t *e, uint32_t t, uint32_t p, uint32_t field, int32_t value)
{
    if (!e || !where(t, p)) return MD_ERR_ARGUMENT;
    md_pattern_meta_t *m = &begin(e)->bank.pattern[t][p].meta;
    uint32_t at_bar = 0;
    switch (field) {
    case MD_PAT_LENGTH:
        if (value < 1 || value > (int32_t)MD_STEPS_PER_PATTERN) return MD_ERR_RANGE;
        m->length = (uint8_t)value; at_bar = 1; break;
    case MD_PAT_DIVISION:
        if (value < 0 || value > MD_DIV_8TH_T) return MD_ERR_RANGE;
        m->division = (uint8_t)value; at_bar = 1; break;
    case MD_PAT_SWING:
        if (value < 50 || value > 75) return MD_ERR_RANGE;
        m->swing = (uint8_t)value; break;
    case MD_PAT_TRANSPOSE:
        if (value < -48 || value > 48) return MD_ERR_RANGE;
        m->transpose = (int8_t)value; break;
    case MD_PAT_COMMON_TONES:
        if (value < 0 || value > 1) return MD_ERR_RANGE;
        m->flags = (uint8_t)(value ? MD_PATTERN_COMMON_TONES : 0u); break;
    default: return MD_ERR_ARGUMENT;
    }
    return commit(e, KEY(K_PATTERN, t, p, field), at_bar);
}
static void pattern_empty(md_seq_pattern_t *pat)
{
    for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++) pat->step[k] = (md_step_t){.probability = 100};
}
int md_edit_mode(md_editor_t *e, uint32_t t, uint32_t p, uint32_t mode)
{
    if (!e || !where(t, p)) return MD_ERR_ARGUMENT;
    if (mode > MD_PATTERN_DRUM) return MD_ERR_RANGE;
    md_project_t *s = begin(e);
    md_seq_pattern_t *pat = &s->bank.pattern[t][p];
    pattern_empty(pat);
    locks_drop_steps(&s->bank, t, p, 0, MD_STEPS_PER_PATTERN);
    pat->meta.mode = (uint8_t)mode;
    pat->meta.flags = 0;
    if (mode == MD_PATTERN_DRUM) pat->meta.transpose = 0;
    return commit(e, 0, 1);
}
int md_edit_clear(md_editor_t *e, uint32_t t, uint32_t p)
{
    if (!e || !where(t, p)) return MD_ERR_ARGUMENT;
    md_project_t *s = begin(e);
    pattern_empty(&s->bank.pattern[t][p]);
    locks_drop_steps(&s->bank, t, p, 0, MD_STEPS_PER_PATTERN);
    return commit(e, 0, 1);
}
int md_edit_half(md_editor_t *e, uint32_t t, uint32_t p)
{
    if (!e || !where(t, p)) return MD_ERR_ARGUMENT;
    md_pattern_meta_t *m = &begin(e)->bank.pattern[t][p].meta;
    if (m->length < 2u) return MD_ERR_RANGE;
    m->length = (uint8_t)(m->length / 2u);
    return commit(e, 0, 1);
}
int md_edit_double(md_editor_t *e, uint32_t t, uint32_t p)
{
    if (!e || !where(t, p)) return MD_ERR_ARGUMENT;
    md_project_t *s = begin(e);
    md_seq_pattern_t *pat = &s->bank.pattern[t][p];
    uint32_t n = pat->meta.length;
    if (2u * n > MD_STEPS_PER_PATTERN) return MD_ERR_CAPACITY;
    for (uint32_t k = 0; k < n; k++) pat->step[n + k] = pat->step[k];
    locks_drop_steps(&s->bank, t, p, n, 2u * n);
    md_lock_t copy[MD_MAX_LOCKS];
    uint32_t count = 0;
    for (uint32_t i = 0; i < s->bank.lock_count; i++) {
        md_lock_t l = s->bank.locks[i];
        if (MD_LOCK_TRACK(l.step) == t && MD_LOCK_PATTERN(l.step) == p && MD_LOCK_INDEX(l.step) < n) {
            l.step = (uint16_t)(l.step + n);
            copy[count++] = l;
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        int status = lock_put(&s->bank, copy[i]);
        if (status) return status;
    }
    pat->meta.length = (uint8_t)(2u * n);
    return commit(e, 0, 1);
}
int md_edit_copy(md_editor_t *e, uint32_t t, uint32_t p)
{
    if (!e || !where(t, p)) return MD_ERR_ARGUMENT;
    const md_seq_bank_t *b = &cur(e)->bank;
    e->clip = b->pattern[t][p];
    e->clip_locks = 0;
    for (uint32_t i = 0; i < b->lock_count; i++) {
        md_lock_t l = b->locks[i];
        if (MD_LOCK_TRACK(l.step) != t || MD_LOCK_PATTERN(l.step) != p) continue;
        l.step = (uint16_t)MD_LOCK_INDEX(l.step);
        e->clip_lock[e->clip_locks++] = l;
    }
    e->clip_track = (uint8_t)t;
    e->clip_full = 1;
    return MD_OK;
}
int md_edit_paste(md_editor_t *e, uint32_t t, uint32_t p, uint32_t flags)
{
    if (!e || !where(t, p) || (flags & ~MD_PASTE_DROP_LOCKS)) return MD_ERR_ARGUMENT;
    if (!e->clip_full) return MD_ERR_STATE;
    md_project_t *s = begin(e);
    s->bank.pattern[t][p] = e->clip;
    locks_drop_steps(&s->bank, t, p, 0, MD_STEPS_PER_PATTERN);
    owners_settle(&s->bank);    /* a destination only this pattern locked is free for the pasted locks */
    uint32_t dropped = 0;
    for (uint32_t i = 0; i < e->clip_locks; i++) {
        md_lock_t l = e->clip_lock[i];
        l.step = MD_LOCK_STEP(t, p, l.step);
        int status = lock_admit(s, &e->env, t, l.target, l.value);
        if (status) {
            if (!(flags & MD_PASTE_DROP_LOCKS)) return status;
            dropped++;
            continue;
        }
        if ((status = lock_put(&s->bank, l))) return status;
    }
    int status = commit(e, 0, 1);
    if (!status) e->dropped = (uint8_t)dropped;
    return status;
}
int md_edit_lock(md_editor_t *e, uint32_t t, uint32_t p, uint32_t k, uint16_t target, int16_t value)
{
    if (!e || !where(t, p) || k >= MD_STEPS_PER_PATTERN) return MD_ERR_ARGUMENT;
    md_project_t *s = begin(e);
    int at = lock_at(&s->bank, MD_LOCK_STEP(t, p, k));
    if (at >= 0) {     /* the step's lock is replaced: its destination is not held by it any more */
        lock_remove(&s->bank, (uint32_t)at);
        owners_settle(&s->bank);
    }
    int status = lock_admit(s, &e->env, t, target, value);
    if (!status) status = lock_put(&s->bank, (md_lock_t){MD_LOCK_STEP(t, p, k), target, value});
    return status ? status : commit(e, KEY(K_LOCK, t, p, k), 0);
}
int md_edit_unlock(md_editor_t *e, uint32_t t, uint32_t p, uint32_t k)
{
    if (!e || !where(t, p) || k >= MD_STEPS_PER_PATTERN) return MD_ERR_ARGUMENT;
    md_project_t *s = begin(e);
    int at = lock_at(&s->bank, MD_LOCK_STEP(t, p, k));
    if (at < 0) return MD_ERR_NOT_FOUND;
    lock_remove(&s->bank, (uint32_t)at);
    return commit(e, 0, 0);
}
int md_edit_sound(md_editor_t *e, uint32_t t, uint16_t version, const uint8_t *src, uint32_t bytes)
{
    if (!e || t >= MD_TRACKS) return MD_ERR_ARGUMENT;
    int status = sound_set(begin(e), t, version, src, bytes);
    return status ? status : commit_as(e, KEY(K_SOUND, t, 0, 0), 0, 1);
}
int md_edit_instrument(md_editor_t *e, uint32_t t, uint32_t id, uint16_t version, const uint8_t *src,
                       uint32_t bytes, uint32_t flags)
{
    if (!e || t >= MD_TRACKS || (flags & ~MD_REPLACE_CLEAR_PATTERNS)) return MD_ERR_ARGUMENT;
    const md_instrument_desc_t *d = e->env.instruments ? md_instrument_find(e->env.instruments, id) : NULL;
    if (!d) return MD_ERR_NOT_FOUND;
    md_project_t *s = begin(e);
    if (s->track[t].instrument != id) locks_drop_group(&s->bank, t, 0);   /* its parameters went with it */
    s->track[t].instrument = id;
    int status = sound_set(s, t, version, src, bytes);
    if (status) return status;
    if (flags & MD_REPLACE_CLEAR_PATTERNS) {
        int drums = (d->capabilities & MD_CAP_PERCUSSION) && !(d->capabilities & (MD_CAP_MONO | MD_CAP_POLY));
        for (uint32_t p = 0; p < MD_PATTERNS_PER_TRACK; p++) {
            md_seq_pattern_t *pat = &s->bank.pattern[t][p];
            if (md_project_pattern_playable(pat, d) == MD_OK) continue;
            pattern_empty(pat);
            locks_drop_steps(&s->bank, t, p, 0, MD_STEPS_PER_PATTERN);
            pat->meta.mode = (uint8_t)(drums ? MD_PATTERN_DRUM : MD_PATTERN_MONO);
            pat->meta.transpose = 0;
            pat->meta.flags = 0;
        }
    }
    return commit_as(e, 0, 0, 1);
}
int md_edit_mix(md_editor_t *e, uint32_t t, uint32_t param, int32_t value)
{
    if (!e || t >= MD_TRACKS || param < MD_MIX_LEVEL || param > MD_MIX_REVERB_SEND) return MD_ERR_ARGUMENT;
    const md_param_desc_t *d = &md_mixer_track_params[param - 1u];
    if (value < d->min || value > d->max) return MD_ERR_RANGE;
    md_track_settings_t *s = &begin(e)->track[t];
    switch (param) {
    case MD_MIX_LEVEL: s->level = (uint16_t)value; break;
    case MD_MIX_PAN: s->pan = (int16_t)value; break;
    case MD_MIX_ECHO_SEND: s->send[MD_MIX_BUS_ECHO] = (uint16_t)value; break;
    default: s->send[MD_MIX_BUS_REVERB] = (uint16_t)value; break;
    }
    return commit(e, KEY(K_MIX, t, 0, param), 0);
}
int md_edit_effect(md_editor_t *e, uint32_t slot, uint32_t id, uint16_t version, const uint8_t *src, uint32_t bytes)
{
    if (!e || slot >= MD_FX_SLOTS || (!src && bytes) || (!id && (version || bytes))) return MD_ERR_ARGUMENT;
    md_project_t *s = begin(e);
    md_fx_slot_t *f = &s->fx[slot];
    if (f->id != id) {     /* the locks on what was there go with it */
        if (slot < MD_FX_SLOT_ECHO) locks_drop_group(&s->bank, slot / MD_MIX_INSERTS, 1u + slot % MD_MIX_INSERTS);
        else locks_drop_group(&s->bank, MD_TRACKS, 4u + (slot - MD_FX_SLOT_ECHO));
        f->flags = 0;
    }
    if (bytes > MD_PROJECT_FX_POOL) return MD_ERR_CAPACITY;
    int status = pool_put(s->fx_payload, MD_PROJECT_FX_POOL, fx_used(s), md_project_fx_offset(s, slot), f->bytes, src, bytes);
    if (status) return status;
    f->id = id;
    f->version = version;
    f->bytes = (uint16_t)bytes;
    return commit_as(e, 0, 0, 1);
}
int md_edit_bypass(md_editor_t *e, uint32_t slot, uint32_t on)
{
    if (!e || slot >= MD_FX_SLOTS) return MD_ERR_ARGUMENT;
    if (on > 1u) return MD_ERR_RANGE;
    if (slot == MD_FX_SLOT_ECHO || slot == MD_FX_SLOT_REVERB) return MD_ERR_UNSUPPORTED;   /* their return level */
    md_project_t *s = begin(e);
    if (!s->fx[slot].id) return MD_ERR_STATE;
    s->fx[slot].flags = (uint16_t)(on ? s->fx[slot].flags | MD_FX_BYPASS : s->fx[slot].flags & ~MD_FX_BYPASS);
    return commit(e, 0, 0);
}
int md_edit_swap_inserts(md_editor_t *e, uint32_t t)
{
    if (!e || t >= MD_TRACKS) return MD_ERR_ARGUMENT;
    md_project_t *s = begin(e);
    uint32_t a = MD_FX_SLOT_INSERT(t, 0u), at = md_project_fx_offset(s, a);
    uint32_t na = s->fx[a].bytes, nb = s->fx[a + 1u].bytes;
    uint8_t tmp[MD_PROJECT_FX_POOL];
    memcpy(tmp, s->fx_payload + at + na, nb);            /* b's payload, then a's */
    memcpy(tmp + nb, s->fx_payload + at, na);
    memcpy(s->fx_payload + at, tmp, na + nb);
    md_fx_slot_t f = s->fx[a];
    s->fx[a] = s->fx[a + 1u];
    s->fx[a + 1u] = f;
    for (uint32_t i = 0; i < s->bank.lock_count; i++) {   /* each lock follows its effect */
        md_lock_t *l = &s->bank.locks[i];
        uint32_t g = (uint32_t)l->target >> 12;
        if (MD_LOCK_TRACK(l->step) == t && (g == 1u || g == 2u)) l->target ^= MD_TARGET_INSERT_1 | MD_TARGET_INSERT_2;
    }
    return commit(e, 0, 0);
}
int md_edit_tempo(md_editor_t *e, uint16_t bpm_q8)
{
    if (!e) return MD_ERR_ARGUMENT;
    if (bpm_q8 < MD_PROJECT_BPM_MIN || bpm_q8 > MD_PROJECT_BPM_MAX) return MD_ERR_RANGE;
    begin(e)->bpm_q8 = bpm_q8;
    return commit(e, KEY(K_TEMPO, 0, 0, 0), 0);
}
int md_edit_name(md_editor_t *e, const char *name)
{
    if (!e || !name) return MD_ERR_ARGUMENT;
    uint32_t n = 0;
    while (n < MD_PROJECT_NAME_BYTES && name[n]) n++;
    if (n >= MD_PROJECT_NAME_BYTES) return MD_ERR_RANGE;
    md_project_t *s = begin(e);
    memset(s->name, 0, sizeof s->name);
    memcpy(s->name, name, n);
    return commit(e, KEY(K_NAME, 0, 0, 0), 0);
}
/* performance state is the same in the project and its undo */
static void both(md_editor_t *e, uint32_t t, uint8_t flags_clear, uint8_t flags_set, int pattern)
{
    md_project_t *v[2] = {&e->buf[e->cur], &e->buf[e->undo]};
    for (uint32_t i = 0; i < 2u; i++) {
        md_track_settings_t *s = &v[i]->track[t];
        s->flags = (uint8_t)((s->flags & ~flags_clear) | flags_set);
        if (pattern >= 0) s->pattern = (uint8_t)pattern;
    }
    e->revision++;
}
int md_edit_mute(md_editor_t *e, uint32_t t, uint32_t on)
{
    if (!e || t >= MD_TRACKS || on > 1u) return MD_ERR_ARGUMENT;
    both(e, t, MD_TRACK_MUTE, (uint8_t)(on ? MD_TRACK_MUTE : 0u), -1);
    md_edit_pump(e);
    return MD_OK;
}
int md_edit_macro(md_editor_t *e, uint32_t k, int32_t v)
{
    if (!e || k >= MD_MACROS || v < -MD_MACRO_MAX || v > MD_MACRO_MAX) return MD_ERR_ARGUMENT;
    if (cur(e)->macro[k] == v) return MD_OK;
    e->buf[e->cur].macro[k] = e->buf[e->undo].macro[k] = (int8_t)v;   /* (not undone, as a mute) */
    e->revision++;
    reshape(e, cur(e));
    md_edit_pump(e);
    return MD_OK;
}
int md_edit_solo(md_editor_t *e, uint32_t t, uint32_t on)
{
    if (!e || t >= MD_TRACKS || on > 1u) return MD_ERR_ARGUMENT;
    both(e, t, MD_TRACK_SOLO, (uint8_t)(on ? MD_TRACK_SOLO : 0u), -1);
    md_edit_pump(e);
    return MD_OK;
}
/* ---- the song ---- */
int md_edit_section(md_editor_t *e, uint32_t index, uint32_t field, int32_t value)
{
    if (!e) return MD_ERR_ARGUMENT;
    if (index >= cur(e)->song_count) return MD_ERR_RANGE;
    md_section_t *s = &begin(e)->section[index];
    if (field < MD_SEC_BARS) {
        if (!((value >= 0 && value < (int32_t)MD_PATTERNS_PER_TRACK) || value == MD_PATTERN_HOLD || value == MD_PATTERN_REST))
            return MD_ERR_RANGE;
        s->pattern[field] = (uint8_t)value;
    } else if (field == MD_SEC_BARS) {
        if (value < 1 || value > 64) return MD_ERR_RANGE;
        s->bars = (uint8_t)value;
    } else if (field == MD_SEC_TRANSPOSE) {
        if (value < -48 || value > 48) return MD_ERR_RANGE;
        s->transpose = (int8_t)value;
    } else if (field == MD_SEC_MUTE) {
        if (value < 0 || value > 15) return MD_ERR_RANGE;
        s->mute_mask = (uint8_t)value;
    } else return MD_ERR_ARGUMENT;
    return commit(e, KEY(K_SECTION, 0, field, index), 0);
}
int md_edit_section_insert(md_editor_t *e, uint32_t index)
{
    if (!e) return MD_ERR_ARGUMENT;
    uint32_t n = cur(e)->song_count;
    if (index > n) return MD_ERR_RANGE;
    if (n >= MD_MAX_SECTIONS) return MD_ERR_CAPACITY;
    md_project_t *p = begin(e);
    md_section_t made = index ? p->section[index - 1u] : (md_section_t){.bars = 4};
    uint8_t tag = 0;   /* the smallest tag no section has */
    for (uint32_t used = 1; used; ) {
        used = 0;
        for (uint32_t i = 0; i < n; i++) used |= p->section_tag[i] == tag;
        tag = (uint8_t)(tag + used);
    }
    memmove(&p->section[index + 1u], &p->section[index], (n - index) * sizeof made);
    memmove(&p->section_tag[index + 1u], &p->section_tag[index], n - index);
    p->section[index] = made;
    p->section_tag[index] = tag;
    p->song_count = (uint8_t)(n + 1u);
    return commit(e, KEY(K_SONG, 0, 0, 0), 0);
}
int md_edit_section_delete(md_editor_t *e, uint32_t index)
{
    if (!e) return MD_ERR_ARGUMENT;
    uint32_t n = cur(e)->song_count;
    if (index >= n) return MD_ERR_RANGE;
    md_project_t *p = begin(e);
    memmove(&p->section[index], &p->section[index + 1u], (n - index - 1u) * sizeof p->section[0]);
    memmove(&p->section_tag[index], &p->section_tag[index + 1u], n - index - 1u);
    memset(&p->section[n - 1u], 0, sizeof p->section[0]);
    p->section_tag[n - 1u] = 0;
    p->song_count = (uint8_t)(n - 1u);
    return commit(e, KEY(K_SONG, 0, 0, 1), 0);
}
int md_edit_song_loop(md_editor_t *e, uint32_t loop)
{
    if (!e) return MD_ERR_ARGUMENT;
    if (loop > 1u) return MD_ERR_RANGE;
    begin(e)->loop = (uint8_t)loop;
    return commit(e, KEY(K_SONG, 0, 0, 2), 0);
}

int md_edit_launch(md_editor_t *e, uint32_t t, uint32_t p, uint32_t immediate)
{
    if (!e || !where(t, p) || immediate > 1u) return MD_ERR_ARGUMENT;
    both(e, t, 0, 0, (int)p);
    e->launch_immediate[t] = (uint8_t)immediate;
    if (e->sent.pattern[t] == p) e->sent.pattern[t] = 0xffu;   /* asked again: launched again */
    md_edit_pump(e);
    return MD_OK;
}

/* where a target's processor and payload are in project s */
static int param_where(const md_editor_t *e, const md_project_t *s, uint32_t t, uint16_t target, proc_t *p,
                       uint32_t *at, uint32_t *n)
{
    uint32_t group = (uint32_t)target >> 12, slot;
    switch (group) {
    case 0:
        *p = inst_proc(e, &s->track[t]);
        if (!p->pd) return MD_ERR_NOT_FOUND;
        *at = md_project_sound_offset(s, t);
        *n = s->track[t].sound_bytes;
        return MD_OK;
    case 1: case 2: slot = MD_FX_SLOT_INSERT(t, group - 1u); break;
    case 4: case 5: case 6: slot = MD_FX_SLOT_ECHO + group - 4u; break;
    default: return MD_ERR_RANGE;
    }
    *p = fx_proc(e, &s->fx[slot]);
    if (!p->pd) return MD_ERR_NOT_FOUND;
    *at = MD_PROJECT_SOUND_POOL + md_project_fx_offset(s, slot);   /* past the sound pool: the effect pool */
    *n = s->fx[slot].bytes;
    return MD_OK;
}
static uint8_t *payload(md_project_t *s, uint32_t at) { return at >= MD_PROJECT_SOUND_POOL ? s->fx_payload + (at - MD_PROJECT_SOUND_POOL) : s->sound + at; }
int md_edit_param(md_editor_t *e, uint32_t t, uint16_t target, int32_t value)
{
    if (!e || t >= MD_TRACKS) return MD_ERR_ARGUMENT;
    uint32_t group = (uint32_t)target >> 12, at, n;
    md_param_id_t id = (md_param_id_t)(target & MD_TARGET_LOCAL_MASK);
    if (group == 3u) return md_edit_mix(e, t, id, value);
    md_project_t *s = begin(e);
    proc_t p;
    int status = param_where(e, s, t, target, &p, &at, &n);
    if (!status) status = pset(&p, payload(s, at), n, id, value);
    return status ? status : commit(e, KEY(K_PARAM, group >= 4u ? 0u : t, group, id), 0);
}
int md_edit_param_get(const md_editor_t *e, uint32_t t, uint16_t target, int32_t *value)
{
    if (!e || !value || t >= MD_TRACKS) return MD_ERR_ARGUMENT;
    const md_project_t *s = &e->buf[e->cur];
    uint32_t group = (uint32_t)target >> 12, at, n;
    md_param_id_t id = (md_param_id_t)(target & MD_TARGET_LOCAL_MASK);
    if (group == 3u) {
        if (id < MD_MIX_LEVEL || id > MD_MIX_REVERB_SEND) return MD_ERR_NOT_FOUND;
        *value = mix_value(&s->track[t], id);
        return MD_OK;
    }
    proc_t p;
    int status = param_where(e, s, t, target, &p, &at, &n);
    return status ? status : pget(&p, payload((md_project_t *)s, at), n, id, value);
}
