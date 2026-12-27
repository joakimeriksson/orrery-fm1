/* SPDX-License-Identifier: GPL-3.0-only */
#include "core/project_codec.h"
#include <stddef.h>
#include <string.h>

/* decision 003: the header's fields */
enum {
    H_MAGIC = 0, H_SCHEMA = 4, H_HEADER = 6, H_TOTAL = 8, H_CRC = 12, H_NAME = 16, H_BPM = 40, H_SONG = 42, H_LOOP = 43,
    H_SEED = 44, H_LOCKS = 48, H_OWNERS = 49, H_TRACKS = 52, H_MACROS = 53, H_RESERVED = 53 + MD_MACROS
};
enum { T_ID = 0, T_OFFSET = 4, T_BYTES = 6, T_VERSION = 8, T_PATTERN = 10, T_MIDI = 11, T_LEVEL = 12, T_PAN = 14,
       T_SEND = 16, T_FLAGS = 20, T_INPUT = 21, T_OCTAVE = 22, T_RECORD = 23, T_RESERVED = 24 };
static const uint8_t MAGIC[4] = {'M', 'D', 'P', '1'};
#define FX_PAYLOAD_AT (MD_PROJECT_EFFECT_OFFSET + MD_PROJECT_FX_SLOTS * MD_PROJECT_FX_RECORD_BYTES)
#define FX_RESERVED_AT (FX_PAYLOAD_AT + MD_PROJECT_FX_PAYLOAD_BYTES)
_Static_assert(H_RESERVED < MD_PROJECT_HEADER_BYTES && T_RESERVED < MD_PROJECT_TRACK_BYTES, "header fields");
_Static_assert(MD_PROJECT_NAME_BYTES == H_BPM - H_NAME, "the name's bytes");

static void put16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, uint32_t v) { put16(b, v); put16(b + 2, v >> 16); }
static uint32_t get16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static uint32_t get32(const uint8_t *b) { return get16(b) | get16(b + 2) << 16; }
static int zero(const uint8_t *b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) if (b[i]) return 0;
    return 1;
}

uint32_t md_project_crc(const uint8_t *data, uint32_t n)
{
    uint32_t c = 0xffffffffu;
    for (uint32_t i = 0; i < n; i++) {
        c ^= data[i];
        for (uint32_t k = 0; k < 8u; k++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return c ^ 0xffffffffu;
}
/* the CRC with its own field taken as zero */
static uint32_t crc_of(const uint8_t *b)
{
    static const uint8_t none[4];
    uint32_t c = 0xffffffffu;
    for (uint32_t i = 0; i < MD_PROJECT_BYTES; i++) {
        c ^= i >= H_CRC && i < H_CRC + 4u ? none[i - H_CRC] : b[i];
        for (uint32_t k = 0; k < 8u; k++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return c ^ 0xffffffffu;
}

/* a step in 40 bits: payload 0..14, velocity 15..21, gate 22..29, flags 30..32, probability 33..39 */
static int put_step(uint8_t *b, const md_step_t *s)
{
    if (s->payload > 0x7fffu || s->velocity > 127u || s->flags > 7u || s->probability > 127u) return MD_ERR_RANGE;
    uint64_t v = (uint64_t)s->payload | (uint64_t)s->velocity << 15 | (uint64_t)s->gate << 22 |
                 (uint64_t)s->flags << 30 | (uint64_t)s->probability << 33;
    for (uint32_t i = 0; i < MD_PROJECT_STEP_BYTES; i++) b[i] = (uint8_t)(v >> 8u * i);
    return MD_OK;
}
static void get_step(const uint8_t *b, md_step_t *s)
{
    uint64_t v = 0;
    for (uint32_t i = 0; i < MD_PROJECT_STEP_BYTES; i++) v |= (uint64_t)b[i] << 8u * i;
    s->payload = (uint16_t)(v & 0x7fffu);
    s->velocity = (uint8_t)(v >> 15 & 127u);
    s->gate = (uint8_t)(v >> 22 & 255u);
    s->flags = (uint8_t)(v >> 30 & 7u);
    s->probability = (uint8_t)(v >> 33 & 127u);
}

int md_project_encode(const md_project_t *p, const md_project_env_t *env, uint8_t out[MD_PROJECT_BYTES])
{
    if (!p || !env || !out) return MD_ERR_ARGUMENT;
    int status = md_project_validate(p, env);
    if (status) return status;
    memset(out, 0, MD_PROJECT_BYTES);
    memcpy(out + H_MAGIC, MAGIC, sizeof MAGIC);
    put16(out + H_SCHEMA, MD_PROJECT_VERSION);
    put16(out + H_HEADER, MD_PROJECT_HEADER_BYTES);
    put32(out + H_TOTAL, MD_PROJECT_BYTES);
    memcpy(out + H_NAME, p->name, MD_PROJECT_NAME_BYTES);
    put16(out + H_BPM, p->bpm_q8);
    out[H_SONG] = p->song_count;
    out[H_LOOP] = p->loop;
    put32(out + H_SEED, p->bank.seed);
    out[H_LOCKS] = p->bank.lock_count;
    for (uint32_t g = 0; g < 3u; g++) out[H_OWNERS + g] = p->bank.global_owner[g];
    out[H_TRACKS] = MD_PROJECT_WIRE_TRACKS;
    for (uint32_t k = 0; k < MD_MACROS; k++) out[H_MACROS + k] = (uint8_t)p->macro[k];
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        const md_track_settings_t *s = &p->track[t];
        uint8_t *b = out + MD_PROJECT_TRACK_OFFSET + t * MD_PROJECT_TRACK_BYTES;
        put32(b + T_ID, s->instrument);
        put16(b + T_OFFSET, md_project_sound_offset(p, t));
        put16(b + T_BYTES, s->sound_bytes);
        put16(b + T_VERSION, s->sound_version);
        b[T_PATTERN] = s->pattern;
        b[T_MIDI] = s->midi_channel;
        put16(b + T_LEVEL, s->level);
        put16(b + T_PAN, (uint16_t)s->pan);
        for (uint32_t k = 0; k < MD_MIX_BUSES; k++) put16(b + T_SEND + 2u * k, s->send[k]);
        b[T_FLAGS] = s->flags;
        b[T_INPUT] = s->input;
        b[T_OCTAVE] = (uint8_t)s->octave;
        b[T_RECORD] = s->record_mode;
        for (uint32_t n = 0; n < MD_PATTERNS_PER_TRACK; n++) {
            const md_seq_pattern_t *q = &p->bank.pattern[t][n];
            uint32_t i = t * MD_PATTERNS_PER_TRACK + n;
            uint8_t *m = out + MD_PROJECT_PATTERN_OFFSET + i * MD_PROJECT_PATTERN_BYTES;
            m[0] = q->meta.length; m[1] = q->meta.division; m[2] = q->meta.swing; m[3] = (uint8_t)q->meta.transpose;
            m[4] = q->meta.mode; m[5] = q->meta.flags; put16(m + 6, q->meta.reserved);
            for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++) {
                status = put_step(out + MD_PROJECT_STEP_OFFSET + (i * MD_STEPS_PER_PATTERN + k) * MD_PROJECT_STEP_BYTES,
                                  &q->step[k]);
                if (status) return status;
            }
        }
    }
    for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) {
        const md_section_t *s = &p->section[i];
        uint8_t *b = out + MD_PROJECT_SECTION_OFFSET + i * MD_PROJECT_SECTION_BYTES;
        for (uint32_t t = 0; t < MD_PROJECT_TRACKS; t++) b[t] = s->pattern[t];
        b[4] = s->bars; b[5] = (uint8_t)s->transpose; b[6] = s->mute_mask; b[7] = s->flags;
    }
    for (uint32_t i = 0; i < MD_MAX_LOCKS; i++) {
        const md_lock_t *l = &p->bank.locks[i];
        uint8_t *b = out + MD_PROJECT_LOCK_OFFSET + i * MD_PROJECT_LOCK_BYTES;
        put16(b, l->step); put16(b + 2, l->target); put16(b + 4, (uint16_t)l->value);
    }
    memcpy(out + MD_PROJECT_SOUND_OFFSET, p->sound, MD_PROJECT_SOUND_BYTES);
    for (uint32_t i = 0; i < MD_FX_SLOTS; i++) {
        const md_fx_slot_t *f = &p->fx[i];
        uint8_t *b = out + MD_PROJECT_EFFECT_OFFSET + i * MD_PROJECT_FX_RECORD_BYTES;
        put32(b, f->id); put16(b + 4, f->version); put16(b + 6, f->flags); put16(b + 8, f->bytes);
    }
    memcpy(out + FX_PAYLOAD_AT, p->fx_payload, MD_PROJECT_FX_PAYLOAD_BYTES);
    put32(out + H_CRC, crc_of(out));
    return MD_OK;
}

int md_project_peek(const uint8_t *in, uint32_t length, char name[MD_PROJECT_NAME_BYTES])
{
    if (!in || !name) return MD_ERR_ARGUMENT;
    name[0] = 0;
    if (length < MD_PROJECT_BYTES || memcmp(in + H_MAGIC, MAGIC, sizeof MAGIC)) return MD_ERR_FORMAT;
    if (get16(in + H_SCHEMA) != MD_PROJECT_VERSION) return MD_ERR_VERSION;
    if (get32(in + H_TOTAL) != MD_PROJECT_BYTES || get32(in + H_CRC) != crc_of(in)) return MD_ERR_FORMAT;
    memcpy(name, in + H_NAME, MD_PROJECT_NAME_BYTES - 1u);
    name[MD_PROJECT_NAME_BYTES - 1u] = 0;
    return MD_OK;
}
int md_project_decode(const uint8_t *in, uint32_t length, const md_project_env_t *env, md_project_t *p)
{
    if (!in || !env || !p) return MD_ERR_ARGUMENT;
    if (length < MD_PROJECT_HEADER_BYTES || memcmp(in + H_MAGIC, MAGIC, sizeof MAGIC)) return MD_ERR_FORMAT;
    if (get16(in + H_SCHEMA) != MD_PROJECT_VERSION) return MD_ERR_VERSION;
    if (get16(in + H_HEADER) != MD_PROJECT_HEADER_BYTES || get32(in + H_TOTAL) != MD_PROJECT_BYTES ||
        length < MD_PROJECT_BYTES || in[H_TRACKS] != MD_PROJECT_WIRE_TRACKS) return MD_ERR_FORMAT;
    if (get32(in + H_CRC) != crc_of(in)) return MD_ERR_FORMAT;
    if (!zero(in + H_RESERVED, MD_PROJECT_HEADER_BYTES - H_RESERVED) ||
        !zero(in + FX_RESERVED_AT, MD_PROJECT_BYTES - FX_RESERVED_AT)) return MD_ERR_FORMAT;
    memset(p, 0, sizeof *p);
    memcpy(p->name, in + H_NAME, MD_PROJECT_NAME_BYTES);
    p->bpm_q8 = (uint16_t)get16(in + H_BPM);
    p->song_count = in[H_SONG];
    p->loop = in[H_LOOP];
    p->bank.seed = get32(in + H_SEED);
    p->bank.lock_count = in[H_LOCKS];
    for (uint32_t g = 0; g < 3u; g++) p->bank.global_owner[g] = in[H_OWNERS + g];
    for (uint32_t k = 0; k < MD_MACROS; k++) p->macro[k] = (int8_t)in[H_MACROS + k];   /* (validated with the rest) */
    if (p->bank.lock_count > MD_MAX_LOCKS || p->song_count > MD_MAX_SECTIONS) return MD_ERR_RANGE;
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        md_track_settings_t *s = &p->track[t];
        const uint8_t *b = in + MD_PROJECT_TRACK_OFFSET + t * MD_PROJECT_TRACK_BYTES;
        if (!zero(b + T_RESERVED, MD_PROJECT_TRACK_BYTES - T_RESERVED)) return MD_ERR_FORMAT;
        s->instrument = get32(b + T_ID);
        s->sound_bytes = (uint16_t)get16(b + T_BYTES);
        s->sound_version = (uint16_t)get16(b + T_VERSION);
        /* the offset is stored and must be where the pool packs it (the tracks' sounds in order, disjoint) */
        if (get16(b + T_OFFSET) != md_project_sound_offset(p, t)) return MD_ERR_FORMAT;
        s->pattern = b[T_PATTERN];
        s->midi_channel = b[T_MIDI];
        s->level = (uint16_t)get16(b + T_LEVEL);
        s->pan = (int16_t)get16(b + T_PAN);
        for (uint32_t k = 0; k < MD_MIX_BUSES; k++) s->send[k] = (uint16_t)get16(b + T_SEND + 2u * k);
        s->flags = b[T_FLAGS];
        s->input = b[T_INPUT];
        s->octave = (int8_t)b[T_OCTAVE];
        s->record_mode = b[T_RECORD];
        for (uint32_t n = 0; n < MD_PATTERNS_PER_TRACK; n++) {
            md_seq_pattern_t *q = &p->bank.pattern[t][n];
            uint32_t i = t * MD_PATTERNS_PER_TRACK + n;
            const uint8_t *m = in + MD_PROJECT_PATTERN_OFFSET + i * MD_PROJECT_PATTERN_BYTES;
            q->meta.length = m[0]; q->meta.division = m[1]; q->meta.swing = m[2]; q->meta.transpose = (int8_t)m[3];
            q->meta.mode = m[4]; q->meta.flags = m[5]; q->meta.reserved = (uint16_t)get16(m + 6);
            for (uint32_t k = 0; k < MD_STEPS_PER_PATTERN; k++)
                get_step(in + MD_PROJECT_STEP_OFFSET + (i * MD_STEPS_PER_PATTERN + k) * MD_PROJECT_STEP_BYTES, &q->step[k]);
        }
    }
    for (uint32_t i = 0; i < MD_MAX_SECTIONS; i++) {
        md_section_t *s = &p->section[i];
        const uint8_t *b = in + MD_PROJECT_SECTION_OFFSET + i * MD_PROJECT_SECTION_BYTES;
        for (uint32_t t = 0; t < MD_PROJECT_TRACKS; t++) s->pattern[t] = b[t];
        s->bars = b[4]; s->transpose = (int8_t)b[5]; s->mute_mask = b[6]; s->flags = b[7];
        /* sections past the song's count are all zero (the model's rule; the validator checks the ones in use) */
        if (i >= p->song_count && !zero(b, MD_PROJECT_SECTION_BYTES)) return MD_ERR_FORMAT;
        p->section_tag[i] = (uint8_t)(i < p->song_count ? i : 0u);
    }
    for (uint32_t i = 0; i < MD_MAX_LOCKS; i++) {
        md_lock_t *l = &p->bank.locks[i];
        const uint8_t *b = in + MD_PROJECT_LOCK_OFFSET + i * MD_PROJECT_LOCK_BYTES;
        l->step = (uint16_t)get16(b); l->target = (uint16_t)get16(b + 2); l->value = (int16_t)get16(b + 4);
    }
    memcpy(p->sound, in + MD_PROJECT_SOUND_OFFSET, MD_PROJECT_SOUND_BYTES);
    for (uint32_t i = 0; i < MD_FX_SLOTS; i++) {
        md_fx_slot_t *f = &p->fx[i];
        const uint8_t *b = in + MD_PROJECT_EFFECT_OFFSET + i * MD_PROJECT_FX_RECORD_BYTES;
        f->id = get32(b); f->version = (uint16_t)get16(b + 4); f->flags = (uint16_t)get16(b + 6);
        f->bytes = (uint16_t)get16(b + 8);
    }
    memcpy(p->fx_payload, in + FX_PAYLOAD_AT, MD_PROJECT_FX_PAYLOAD_BYTES);
    return md_project_validate(p, env);
}
