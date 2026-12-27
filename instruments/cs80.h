/* SPDX-License-Identifier: GPL-3.0-only */
/* CS-80: the voice of CS-1 (twochannels, GPL-3.0-only; fm1-dock's modules/cs1) as an instrument: up to eight voices of
 * two channels, each an oscillator, a high-pass and a low-pass in series and two envelopes; then the tone roll-off,
 * the ring modulator and the chorus. Its delay, phaser and reverb are not here (a band has its own), nor its unison,
 * drive and shelves, which none of its sounds use. With every control where one of CS-1's sounds puts it, it plays what CS-1
 * plays, sample for sample (tests/native/cs80_test.c).
 *
 * Touch. A key's pressure is its own voice's: MD_EVENT_PRESSURE with the note's token opens that note alone (its
 * level, brilliance and vibrato); without a token it is every note's (channel pressure). The first pressure a note
 * gets of its own, zero too, says a hand is on it: from there CS-1's automatic after-touch, the curve a note plays by
 * itself, leaves it alone. A key that cannot sense never sends one, and keeps the curve. */
#ifndef MD_CS80_H
#define MD_CS80_H
#include "core/instrument.h"
#include "adapter_common.h"
#include "builtin_ids.h"
#define MD_CS80_SETTINGS_VERSION 1u
#define MD_CS80_SETTINGS_BYTES 11u      /* the parameters 1..11 in order, a byte each */
#define MD_CS80_CS1_SOUNDS 69u          /* CS-1's (cs80_sounds.h), then ours (cs80_own.h) */
#define MD_CS80_OWN_SOUNDS 6u
#define MD_CS80_SOUNDS (MD_CS80_CS1_SOUNDS + MD_CS80_OWN_SOUNDS)
#define MD_CS80_BLADE_LEAD 69u
#define MD_CS80_VOICES 8u
#define MD_CS80_BLOCK 256u              /* what CS-1 steps once a block: glide, drift, pressure, the automatic curve */
#define MD_CS80_TICK 32u                /* envelopes, filters, LFOs */
#define MD_CS80_TICKS (MD_CS80_BLOCK / MD_CS80_TICK)
#define MD_CS80_CHORUS 2048u
enum { MD_CS80_SOUND = 1, MD_CS80_LEVEL, MD_CS80_BRILLIANCE, MD_CS80_RESONANCE, MD_CS80_GLIDE, MD_CS80_AUTO,
       MD_CS80_VOICE_COUNT, MD_CS80_TOUCH, MD_CS80_VIBRATO, MD_CS80_TOUCH_BRILL, MD_CS80_BODY,
       MD_CS80_RIBBON,                  /* the ribbon, 1/256 semitone: played, not saved */
       MD_CS80_SMOOTH };                /* 1: the hands' pressure, BRILLIANCE and RESONANCE glide from value to value; 0: steps, as CS-1's. Not saved */
/* A sound sets BRILLIANCE, RESONANCE, GLIDE and VIBRATO (the vibrato pressure brings); they then move from it. TOUCH
 * scales the hands' pressure, TOUCH_BRILL makes pressure move the low-pass further: a resting finger closes it, a lean opens it. BODY
 * keeps the high-pass from following the pressure (0 follows, as on CS-1; 127 stays): the note opens and keeps its low
 * end. A sound sets it, and CS-1's set 0. */
#define MD_CS80_RIBBON_MAX (24 * 256)

typedef struct {                        /* CS-1's chan_patch_t, byte for byte */
    uint8_t feet, wave, pw, pwm, pwm_spd, noise, sine, vcf_lv, level;
    uint8_t hp_cut, hp_res, lp_cut, lp_res, f_il, f_al, f_a, f_d, f_r, v_a, v_d, v_s, v_r;
    uint8_t it_brill, it_level, at_brill, at_level;
} md_cs80_chan_patch_t;
typedef struct {                        /* CS-1's patch_t, byte for byte */
    md_cs80_chan_patch_t ch[2];
    uint8_t lfo_spd, lfo_wave, lfo_vco, lfo_vcf, lfo_vca, brill, reso, volume, detune, porta, gliss, pbend;
    uint8_t at_spd, at_vco, at_vcf, rm_mod, rm_spd, rm_depth, rm_a, rm_d, cho_mode, cho_spd, cho_depth;
    uint8_t aat_delay, aat_rise, aat_level, aat_fall, dly_time, dly_fb, dly_mix, dly_ping, dly_damp;
    uint8_t rv_mix, rv_size, rv_damp, rv_shim, rv_shift, mix, vintage, dly_sync, lfo_sync, kb_bl, kb_bh, kb_ll, kb_lh;
    uint8_t dly_tape, ph_rate, ph_depth, ph_fb, ph_mix, unison, drive, eq_lo, eq_hi, drive_lv;
} md_cs80_patch_t;
typedef struct { md_cs80_patch_t patch; uint8_t body, reach; int16_t air; } md_cs80_sound_t;   /* a whole sound: the panel, BODY, and two that cs80_own.h explains */
typedef struct { int32_t a1, a2, a3, k, key, s1, s2; } md_cs80_filter_t;   /* key: what the coefficients were made for */
typedef struct {
    uint32_t phase, inc, width;
    md_cs80_filter_t hp, lp;
    int32_t fenv, fenv_inc, venv;       /* semitones in 1/4096; Q24 */
    int32_t amp, amp_from;              /* the level at this tick's end and at its start, Q15 */
    int32_t level, velocity, cut16, pitch256;   /* a block's: the channel's level, INITIAL TOUCH, cutoff, pitch */
    uint8_t fstage, vstage, mute, on;   /* mute: at no level this block; on: draws this tick */
} md_cs80_chan_t;
typedef struct {
    md_note_token_t token;              /* the note that holds it; 0 once released */
    uint8_t note, velocity, gate, start, seen, active, hand, pressure;   /* start: a note waits for its tick */
    int32_t at_eff, at_from, at_to;     /* the pressure in effect (Q15), and this block's ramp */
    uint32_t aat_t, age, rng;
    int32_t aat, ease[2];               /* the automatic curve, Q24; the hands' pressure on its way (SMOOTH), Q23 */
    int32_t pitch256, pb256, from256, drift, drift_to;
    md_cs80_chan_t c[2];
} md_cs80_voice_t;
typedef struct {
    md_cs80_patch_t patch;
    uint8_t sound, level, automatic, voices, touch, touch_brill, body, reach, smooth, channel_pressure, ring_start, ring_stage;
    int16_t air;
    uint32_t at, ages, noise, lfo_phase, pwm_phase[2], ring_phase, chorus_phase, chorus_w;
    int32_t brill_now, reso_now;        /* those two as they sound, 1/256 */
    int32_t panel_now[8], panel_was[10];        /* the layers' HP, its resonance, LP and its, the same; what they (and the two above) were before SOUND */
    int32_t swing_now;                  /* how far the chorus' delay moves, 1/256 frame */
    uint8_t heard, swing_mode;          /* a voice sounds; the chorus swing_now is of */
    uint8_t own, jumped;                /* the sound is a player's (md_cs80_sound_set): its filters glide. SOUND came in this block */
    int32_t bend256, ribbon256, ribbon_now, last256, lfo_random, ring_env, ring_inc, chorus_fb;
    int32_t lfo[MD_CS80_TICKS], pwm[2][MD_CS80_TICKS];
    md_cs80_filter_t tone;
    int32_t dc_x, dc_y;
    int16_t hiss[MD_CS80_BLOCK], line[MD_CS80_CHORUS];
    md_cs80_voice_t voice[MD_CS80_VOICES];
} md_cs80_state_t;
extern const md_instrument_desc_t MD_CS80;
const char *md_cs80_name(uint32_t sound);
void md_cs80_sound(uint32_t sound, md_cs80_sound_t *to);        /* one of its sounds, to start from */
/* A sound of the player's, in place of the picked one's panel until SOUND is set again: what sounds goes on in it. Its filters
 * glide there from where they are, so that a knob's click is no step. Audio context, between two renders. Every value is one CS-1's panel can have (feet 0..5, wave 0..2, LFO 0..5, chorus 0..3, reach 0..24, the rest 0..127). */
void md_cs80_sound_set(md_cs80_state_t *s, const md_cs80_sound_t *from);
#endif
