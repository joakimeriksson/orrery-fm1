/* SPDX-License-Identifier: GPL-3.0-only */
// MD_TEST_SOURCES: core/record.c core/edit.c core/project_codec.c core/project.c core/session.c core/song.c core/commands.c core/mixer.c core/effect.c core/router.c core/instrument.c core/transport.c module/seq.c tests/native/fake_processors.c
#include "core/record.h"
#include "fake_processors.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

#define ID_LEAD 0x7fff0201u
#define ID_PAD 0x7fff0202u
#define ID_DRUM 0x7fff0203u
#define PANEL MD_SOURCE_PANEL
#define MIDI MD_SOURCE_MIDI_BASE
#define S16 2400u   /* a straight sixteenth, in units */

static int any_validate(const uint8_t *src, uint32_t bytes) { return !src && bytes ? MD_ERR_ARGUMENT : MD_OK; }
static md_instrument_desc_t LEAD, PAD, DRUM;
static const md_drum_voice_desc_t kit[4] = {{0, "KICK", 36}, {1, "SNARE", 38}, {2, "HAT", 42}, {3, "OPEN", 255}};
static const md_instrument_desc_t *items[3];
static md_instrument_registry_t reg = {items, 3};
static md_effect_registry_t fx_reg = {NULL, 0};
static md_project_env_t env = {&reg, &fx_reg};
static const uint32_t ids[MD_TRACKS] = {ID_LEAD, ID_PAD, ID_DRUM, ID_LEAD, ID_DRUM};

static md_seq_bank_t staged;
static md_seq_bank_t *r_bank(void *c) { (void)c; return &staged; }
static int r_publish(void *c, uint32_t at_bar) { (void)c; (void)at_bar; return MD_OK; }
static int r_submit(void *c, const md_command_t *m) { (void)c; (void)m; return MD_OK; }
static int r_param(void *c, uint8_t t, uint16_t target, int32_t v) { (void)c; (void)t; (void)target; (void)v; return MD_OK; }
static int r_sound(void *c, uint8_t t, uint16_t version, const uint8_t *src, uint32_t bytes)
{
    (void)c; (void)t; (void)version; (void)src; (void)bytes; return MD_OK;
}
static const md_edit_sink_t sink = {NULL, r_bank, r_publish, r_submit, r_param, r_sound, NULL, NULL, NULL, NULL, NULL};

static md_project_t P;
static md_editor_t E;
static md_record_t R;

static void descriptors(void)
{
    LEAD = FAKE_INSTRUMENT_MONO;
    LEAD.processor.id = ID_LEAD;
    LEAD.validate = any_validate;
    PAD = FAKE_INSTRUMENT;
    PAD.processor.id = ID_PAD;
    PAD.validate = any_validate;
    DRUM = FAKE_INSTRUMENT;
    DRUM.processor.id = ID_DRUM;
    DRUM.capabilities = MD_CAP_PERCUSSION | MD_CAP_VELOCITY;
    DRUM.drum_voice_count = 4;
    DRUM.drum_voices = kit;
    DRUM.validate = any_validate;
    items[0] = &LEAD; items[1] = &PAD; items[2] = &DRUM;
}
/* a fresh project: track 0 mono, track 1 chord, track 2 drums, patterns of sixteen sixteenths */
static int fresh(void)
{
    memset(&R, 0, sizeof R);
    if (md_project_init(&P, &env, ids, 0)) return 1;
    if (md_edit_init(&E, &P, &env, sink)) return 1;
    return md_edit_mode(&E, 1, 0, MD_PATTERN_CHORD) != MD_OK;
}
static md_position_t pos(uint32_t u) { return (md_position_t){.quarter = u / MD_UNITS_PER_QUARTER, .unit = (uint16_t)(u % MD_UNITS_PER_QUARTER)}; }
static const md_step_t *step(uint32_t t, uint32_t k) { return &md_edit_project(&E)->bank.pattern[t][0].step[k]; }
static int tap(uint8_t source, uint8_t key, uint32_t on, uint32_t off)
{
    if (md_record_note_on(&R, source, key, 100, pos(on))) return 1;
    return md_record_note_off(&R, source, key, pos(off)) != MD_OK;
}
/* arm a pass on track t's pattern 0 from position 0 with no count-in: the pass is visits 0..15 */
static int arm(uint32_t t, uint8_t mode) { return md_record_arm(&R, &E, (uint8_t)t, 0, mode, pos(0), pos(0), 0) != MD_OK; }

static md_note_token_t next(void *c)
{
    uint32_t *t = c;
    if (!++*t) ++*t;
    return *t;
}
/* the recorder names every chord the sequencer plays, back to the same payload */
static int test_chords(void)
{
    static md_seq_bank_t b;
    static md_seq_t seq;
    static uint32_t token;
    uint32_t checked = 0;
    for (uint32_t q = 0; q < MD_CHORD_COUNT; q++)
        for (uint32_t raise = 0; raise < 8u; raise++) {
            memset(&b, 0, sizeof b);
            for (uint32_t i = 0; i < 3u; i++) b.global_owner[i] = MD_AUTOMATION_UNOWNED;
            for (uint32_t t = 0; t < MD_TRACKS; t++)
                for (uint32_t p = 0; p < MD_PATTERNS_PER_TRACK; p++)
                    b.pattern[t][p].meta = (md_pattern_meta_t){.length = 1, .division = MD_DIV_16TH, .swing = 50, .mode = MD_PATTERN_CHORD};
            uint16_t payload = (uint16_t)(48u | q << 8 | raise << 12);
            b.pattern[0][0].step[0] = (md_step_t){.payload = payload, .velocity = 100, .gate = 50, .probability = 100};
            md_seq_callbacks_t cb = {&token, next, NULL};
            CHECK(md_seq_init(&seq, &b, cb) == MD_OK && md_seq_start(&seq, (md_position_t){0}) == MD_OK);
            for (uint8_t t = 1; t < MD_TRACKS; t++) CHECK(md_seq_mute(&seq, t, 1) == MD_OK);
            md_transport_t clock;
            CHECK(md_transport_init(&clock, 120u * 256u) == MD_OK && md_transport_start(&clock, (md_position_t){0}) == MD_OK);
            CHECK(md_seq_begin(&seq, &clock, 16) == MD_OK);
            uint8_t keys[4];
            uint32_t n = 0;
            md_seq_event_t e;
            while (md_seq_next(&seq, &e) > 0)
                if (e.timed.event.kind == MD_EVENT_NOTE_ON && n < 4u) keys[n++] = e.timed.event.data.note.key;
            CHECK(n == 4u);
            uint16_t named = 0;
            int status = md_record_chord(keys, n, &named);
            CHECK(status == MD_OK);   /* every voicing the sequencer plays is named */
            uint32_t distinct = 0;
            for (uint32_t i = 0; i < n; i++) {
                int seen = 0;
                for (uint32_t j = 0; j < i; j++) seen |= keys[j] == keys[i];
                distinct += !seen;
            }
            /* the name sounds every key played; four different keys: exactly those (a raise onto another tone
             * played three: the name sounds those three and one more tone of the chord) */
            {
                static md_seq_bank_t b2;
                b2 = b;
                b2.pattern[0][0].step[0].payload = named;
                CHECK(md_seq_init(&seq, &b2, cb) == MD_OK && md_seq_start(&seq, (md_position_t){0}) == MD_OK);
                for (uint8_t t = 1; t < MD_TRACKS; t++) CHECK(md_seq_mute(&seq, t, 1) == MD_OK);
                CHECK(md_seq_begin(&seq, &clock, 16) == MD_OK);
                uint8_t sounded[4];
                uint32_t m = 0;
                while (md_seq_next(&seq, &e) > 0)
                    if (e.timed.event.kind == MD_EVENT_NOTE_ON && m < 4u) sounded[m++] = e.timed.event.data.note.key;
                CHECK(m == 4u);
                for (uint32_t i = 0; i < n; i++) {
                    int found = 0;
                    for (uint32_t j = 0; j < m; j++) found |= sounded[j] == keys[i];
                    CHECK(found);
                }
                if (distinct == 4u)
                    for (uint32_t j = 0; j < m; j++) {
                        int found = 0;
                        for (uint32_t i = 0; i < n; i++) found |= sounded[j] == keys[i];
                        CHECK(found);
                    }
            }
            checked++;
        }
    CHECK(checked == MD_CHORD_COUNT * 8u);
    /* what is not a chord */
    uint16_t p;
    const uint8_t two[] = {60, 64}, inversion[] = {64, 67, 72}, five[] = {60, 64, 67, 71, 74}, wide[] = {60, 64, 67, 91};
    const uint8_t triad[] = {67, 60, 64, 60}, open[] = {60, 67, 76};
    CHECK(md_record_chord(two, 2, &p) == MD_ERR_UNSUPPORTED);
    CHECK(md_record_chord(inversion, 3, &p) == MD_ERR_UNSUPPORTED);
    CHECK(md_record_chord(five, 5, &p) == MD_ERR_UNSUPPORTED);
    CHECK(md_record_chord(wide, 4, &p) == MD_ERR_UNSUPPORTED);
    CHECK(md_record_chord(triad, 4, &p) == MD_OK && p == (60u | MD_CHORD_MAJOR << 8));
    CHECK(md_record_chord(open, 3, &p) == MD_OK && p == (60u | MD_CHORD_MAJOR << 8 | MD_CHORD_RAISE(1)));
    return 0;
}
/* nearest step start as played: swung 60 % sixteenths start at 0, 2880, 4800, 7680 ... halfway goes later */
static int test_quantize_midpoint(void)
{
    CHECK(fresh() == 0 && md_edit_pattern(&E, 0, 0, MD_PAT_SWING, 60) == MD_OK && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(tap(PANEL, 60, 1439, 1500) == 0);          /* before half of 2880: step 0 */
    CHECK(tap(PANEL, 61, 1440 + 4800, 1440 + 4801) == 0);   /* 6240: halfway between 4800 and 7680: step 3 */
    CHECK(tap(PANEL, 62, 3839, 3840) == 0);          /* just short of halfway between 2880 and 4800: step 1 */
    CHECK(step(0, 0)->payload == 60 && step(0, 3)->payload == 61 && step(0, 1)->payload == 62 && !step(0, 2)->gate);
    /* the stored step is an index: playback swings it, the gate is in straight steps */
    CHECK(step(0, 0)->gate == (1500 - 1439) * 100 / S16);   /* 61 units: 2 % */
    return 0;
}

/* the pass's ends: an early note goes to step 0, one nearer the next first step wraps to step 0, unties */
static int test_wrap_and_window(void)
{
    CHECK(fresh() == 0);
    /* armed in bar 0: the count-in is bar 1 (from the next bar line), the pass bar 2 */
    CHECK(md_record_arm(&R, &E, 0, 0, MD_REC_OVERDUB, pos(0), pos(100), 1) == MD_OK);
    CHECK(R.state == MD_REC_COUNT_IN && R.first == 32u && R.start == 76800u && R.end == 115200u && R.window == 76800u - 1200u);
    CHECK(tap(PANEL, 50, 50000, 51000) == 0 && R.ignored == 1u);        /* the count-in */
    CHECK(tap(PANEL, 51, 76800u - 1200u, 76800u) == 0);                  /* halfway before the pass: step 0 */
    CHECK(step(0, 0)->payload == 51);
    CHECK(tap(PANEL, 52, 115200u - 1100u, 115200u + 30000u) == 0);       /* nearer the next step 0: wraps */
    CHECK(step(0, 0)->payload == 52 && step(0, 0)->gate == 100 && !(step(0, 1)->flags & MD_STEP_TIE));
    CHECK(R.truncated == 1u);                                            /* held past step 0: no ties when wrapped */
    CHECK(R.state == MD_REC_OFF);                                        /* the pass and its tail are over */
    CHECK(fresh() == 0 && md_record_arm(&R, &E, 0, 0, MD_REC_OVERDUB, pos(0), pos(100), 1) == MD_OK);
    CHECK(tap(PANEL, 53, 115200u - 1300u, 115200u - 1000u) == 0);        /* nearer the last step: step 15 */
    CHECK(step(0, 15)->payload == 53);
    return 0;
}

/* the gate from the hold, the steps it is held into tied, and a later note ending the ties */
static int test_gate_and_ties(void)
{
    CHECK(fresh() == 0 && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(tap(PANEL, 60, 0, S16) == 0 && step(0, 0)->gate == 100 && !step(0, 1)->gate);   /* to the next start */
    CHECK(tap(PANEL, 61, 2u * S16, 2u * S16 + S16 / 2u) == 0 && step(0, 2)->gate == 50);
    CHECK(tap(PANEL, 62, 4u * S16 + 10u, 4u * S16 + 10u + 7u * S16 / 2u) == 0);   /* 3.5 steps from step 4 */
    CHECK(step(0, 4)->gate == 100 && !(step(0, 4)->flags & MD_STEP_TIE));
    CHECK(step(0, 5)->gate == 100 && step(0, 5)->flags == MD_STEP_TIE && step(0, 5)->payload == 62);
    CHECK(step(0, 6)->gate == 100 && step(0, 6)->flags == MD_STEP_TIE);
    CHECK(step(0, 7)->gate == 50 && step(0, 7)->flags == MD_STEP_TIE && R.truncated == 0u);
    /* a note held six steps, another starting two steps in: mono, the first is tied up to the second's start */
    CHECK(md_record_note_on(&R, PANEL, 64, 90, pos(8u * S16)) == MD_OK);
    CHECK(tap(PANEL, 65, 10u * S16, 11u * S16) == 0);
    CHECK(md_record_note_off(&R, PANEL, 64, pos(14u * S16)) == MD_OK);
    CHECK(step(0, 8)->payload == 64 && step(0, 9)->flags == MD_STEP_TIE && step(0, 9)->gate == 100);
    CHECK(step(0, 10)->payload == 65 && !(step(0, 10)->flags & MD_STEP_TIE));
    CHECK(R.truncated == 0u);                                  /* cut where the next note starts: as played */
    return 0;
}

/* a note held over the pass's end is written as far as the end (counted); one held into step 0 when it wrapped is
 * written when let go; inputs then are ignored; with nothing held the recorder is off */
static int test_end_of_pass(void)
{
    CHECK(fresh() == 0 && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, PANEL, 70, 100, pos(15u * S16)) == MD_OK);        /* the last step */
    CHECK(md_record_tick(&R, pos(16u * S16)) == MD_OK && R.state == MD_REC_OFF);   /* the pass is over */
    CHECK(step(0, 15)->payload == 70 && step(0, 15)->gate == 100 && R.truncated == 1u);
    CHECK(md_record_note_off(&R, PANEL, 70, pos(17u * S16)) == MD_ERR_STATE);     /* off: nothing held */
    /* wrapped and held: the tail */
    CHECK(fresh() == 0 && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, PANEL, 72, 100, pos(16u * S16 - 1000u)) == MD_OK);   /* nearer step 0 again */
    CHECK(md_record_tick(&R, pos(16u * S16)) == MD_OK && R.state == MD_REC_TAIL);
    CHECK(md_record_note_on(&R, PANEL, 40, 100, pos(16u * S16 + 10u)) == MD_OK && R.ignored == 1u);
    CHECK(md_record_note_off(&R, PANEL, 72, pos(16u * S16 + 1200u)) == MD_OK);
    CHECK(step(0, 0)->payload == 72 && step(0, 0)->gate == (1000u + 1200u) * 100u / S16 && R.state == MD_REC_OFF);
    /* never let go */
    CHECK(fresh() == 0 && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, PANEL, 71, 100, pos(14u * S16)) == MD_OK);
    CHECK(md_record_tick(&R, pos(16u * S16 - 1u)) == MD_OK && R.state == MD_REC_PASS);
    CHECK(md_record_tick(&R, pos(16u * S16)) == MD_OK && R.state == MD_REC_OFF && R.truncated == 1u);
    CHECK(step(0, 14)->payload == 71 && step(0, 15)->flags == MD_STEP_TIE && step(0, 15)->gate == 100);
    return 0;
}

/* a chord held past the next chord's start: to 200 % of its step, or to chord_gate_max (kept across arming) */
static int chord_overlap(uint8_t max, uint8_t swing, uint32_t *gate)
{
    static const uint8_t A[3] = {57, 60, 64}, B[3] = {62, 65, 69};   /* A minor, then D minor */
    if (fresh()) return 1;
    if (swing != 50u && md_edit_pattern(&E, 1, 0, MD_PAT_SWING, swing) != MD_OK) return 1;
    R.chord_gate_max = max;
    if (arm(1, MD_REC_OVERDUB) || R.chord_gate_max != max) return 1;
    for (uint32_t i = 0; i < 3u; i++) if (md_record_note_on(&R, PANEL, A[i], 100, pos(0)) != MD_OK) return 1;
    for (uint32_t i = 0; i < 3u; i++) if (md_record_note_on(&R, PANEL, B[i], 100, pos(S16)) != MD_OK) return 1;
    for (uint32_t i = 0; i < 3u; i++) if (md_record_note_off(&R, PANEL, A[i], pos(S16 + S16 / 2u)) != MD_OK) return 1;
    for (uint32_t i = 0; i < 3u; i++) if (md_record_note_off(&R, PANEL, B[i], pos(2u * S16)) != MD_OK) return 1;
    *gate = step(1, 0)->gate;
    return !step(1, 1)->gate;
}
static int test_chord_gate_max(void)
{
    uint32_t free_gate, capped;
    CHECK(chord_overlap(0, 50, &free_gate) == 0 && free_gate == 150u);
    CHECK(chord_overlap(100, 50, &capped) == 0 && capped == 100u);
    /* swung 70: a step may last 60 % of a straight one, so the chord ends there */
    CHECK(chord_overlap(100, 70, &capped) == 0 && capped == 60u);
    /* step entry: the gate set (75) is cut to the shorter span too */
    CHECK(fresh() == 0 && md_edit_pattern(&E, 1, 0, MD_PAT_SWING, 70) == MD_OK);
    R.chord_gate_max = 100;
    CHECK(md_record_entry(&R, &E, 1, 0, 0) == MD_OK && R.chord_gate_max == 100u);
    static const uint8_t C[3] = {60, 64, 67};
    for (uint32_t i = 0; i < 3u; i++) CHECK(md_record_note_on(&R, PANEL, C[i], 100, pos(0)) == MD_OK);
    for (uint32_t i = 0; i < 3u; i++) CHECK(md_record_note_off(&R, PANEL, C[i], pos(10)) == MD_OK);
    CHECK(step(1, 0)->gate == 60u);
    return 0;
}

/* a chord the recorder cannot name is refused, shown, and not written; one it can is */
static int test_unsupported_chord(void)
{
    CHECK(fresh() == 0 && arm(1, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, PANEL, 60, 100, pos(0)) == MD_OK && md_record_note_on(&R, PANEL, 63, 90, pos(500)) == MD_OK);
    CHECK(md_record_note_off(&R, PANEL, 60, pos(2000)) == MD_OK && md_record_note_off(&R, PANEL, 63, pos(2100)) == MD_OK);
    CHECK(R.rejected == 1u && R.last_error == MD_ERR_UNSUPPORTED && R.rejected_count == 2u && !step(1, 0)->gate);
    CHECK(R.rejected_keys[0] == 60 && R.rejected_keys[1] == 63);
    /* C minor triad, the third pressed later than half a step: two chords; within it: one */
    CHECK(md_record_note_on(&R, PANEL, 48, 100, pos(4u * S16)) == MD_OK);
    CHECK(md_record_note_on(&R, MIDI, 51, 100, pos(4u * S16 + 600u)) == MD_OK);
    CHECK(md_record_note_on(&R, PANEL, 55, 110, pos(4u * S16 + 1100u)) == MD_OK);
    CHECK(md_record_note_off(&R, MIDI, 51, pos(5u * S16)) == MD_OK && md_record_note_off(&R, PANEL, 48, pos(5u * S16 + 10u)) == MD_OK);
    CHECK(!step(1, 4)->gate);                                          /* waits for its last key */
    CHECK(md_record_note_off(&R, PANEL, 55, pos(6u * S16)) == MD_OK);
    CHECK(step(1, 4)->payload == (48u | MD_CHORD_MINOR << 8) && step(1, 4)->velocity == 110 && step(1, 4)->gate == 100);
    CHECK(step(1, 5)->flags == MD_STEP_TIE && step(1, 5)->gate == 100);   /* held to step 6's start */
    CHECK(R.rejected == 1u && R.written == 1u);
    return 0;
}

/* sources told apart; a key pressed again; a source let go; offs that match nothing counted */
static int test_sources(void)
{
    CHECK(fresh() == 0 && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, PANEL, 60, 100, pos(0)) == MD_OK);
    CHECK(md_record_note_on(&R, MIDI, 60, 80, pos(2u * S16)) == MD_OK);   /* the same key from the other source */
    CHECK(md_record_note_off(&R, PANEL, 60, pos(3u * S16)) == MD_OK);      /* the panel's: its ties end at step 2 */
    CHECK(step(0, 0)->payload == 60 && step(0, 1)->flags == MD_STEP_TIE && !step(0, 2)->gate);
    CHECK(md_record_note_off(&R, MIDI, 60, pos(3u * S16)) == MD_OK);
    CHECK(step(0, 2)->payload == 60 && step(0, 2)->velocity == 80 && step(0, 2)->gate == 100);
    CHECK(md_record_note_off(&R, MIDI, 60, pos(3u * S16)) == MD_OK && R.unmatched == 1u);
    /* pressed again before it was let go: the first ends where the second starts */
    CHECK(md_record_note_on(&R, PANEL, 62, 100, pos(4u * S16)) == MD_OK);
    CHECK(md_record_note_on(&R, PANEL, 62, 101, pos(5u * S16)) == MD_OK);
    CHECK(step(0, 4)->payload == 62 && step(0, 4)->gate == 100);
    CHECK(md_record_note_on(&R, PANEL, 64, 100, pos(6u * S16)) == MD_OK && md_record_note_on(&R, MIDI, 67, 100, pos(6u * S16 + 50u)) == MD_OK);
    CHECK(md_record_release_source(&R, PANEL, pos(7u * S16)) == MD_OK);   /* the panel's 62 and 64 */
    CHECK(step(0, 5)->velocity == 101 && step(0, 5)->gate == 100 && step(0, 6)->payload == 64);   /* to 64's start */
    for (uint32_t k = 0; k < MD_REC_KEYS; k++) CHECK(!R.key[k].used || R.key[k].source == MIDI);
    /* too many keys at once: counted and refused, none lost silently */
    for (uint8_t k = 0; k < MD_REC_KEYS; k++) (void)md_record_note_on(&R, MIDI, (uint8_t)(80u + k), 100, pos(8u * S16));
    CHECK(R.overflow > 0u);
    CHECK(md_record_stop(&R, pos(9u * S16)) == MD_OK && R.state == MD_REC_OFF);
    return 0;
}

/* everything a pass wrote is one undo; a seal inside the pass does not split it; replace clears and comes back */
static int test_pass_undo(void)
{
    CHECK(fresh() == 0);
    md_step_t old = {.payload = 40, .velocity = 90, .gate = 50, .probability = 100};
    CHECK(md_edit_step(&E, 0, 0, 3, &old) == MD_OK);
    md_edit_seal(&E);
    static md_seq_pattern_t before;
    before = md_edit_project(&E)->bank.pattern[0][0];
    CHECK(arm(0, MD_REC_OVERDUB) == 0);
    CHECK(tap(PANEL, 60, 0, 100) == 0);
    md_edit_seal(&E);                                               /* a knob let go during the pass */
    CHECK(tap(PANEL, 61, 5u * S16, 5u * S16 + 100u) == 0 && tap(PANEL, 62, 9u * S16, 9u * S16 + 100u) == 0);
    CHECK(md_record_tick(&R, pos(16u * S16)) == MD_OK && R.state == MD_REC_OFF);
    CHECK(step(0, 0)->payload == 60 && step(0, 3)->payload == 40 && step(0, 9)->payload == 62);
    CHECK(md_edit_undo(&E) == MD_OK && !memcmp(&md_edit_project(&E)->bank.pattern[0][0], &before, sizeof before));
    CHECK(md_edit_undo(&E) == MD_OK && step(0, 5)->payload == 61);   /* redo */
    CHECK(md_edit_undo(&E) == MD_OK);
    /* replace: the pattern's steps go when the pass starts, all of it comes back with one undo */
    CHECK(arm(0, MD_REC_REPLACE) == 0 && !step(0, 3)->gate);
    CHECK(tap(PANEL, 63, 2u * S16, 2u * S16 + 100u) == 0);
    CHECK(md_record_stop(&R, pos(4u * S16)) == MD_OK && R.state == MD_REC_OFF && step(0, 2)->payload == 63);
    CHECK(md_edit_undo(&E) == MD_OK && !memcmp(&md_edit_project(&E)->bank.pattern[0][0], &before, sizeof before));
    return 0;
}

/* drums: kit voices by MIDI note, merged into the step, the loudest velocity; step entry of hits held together */
static int test_drums(void)
{
    CHECK(fresh() == 0);
    md_step_t hat = {.payload = 1u << 2, .velocity = 70, .gate = 100, .probability = 100};
    CHECK(md_edit_step(&E, 2, 0, 4, &hat) == MD_OK);
    CHECK(arm(2, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, MIDI, 36, 110, pos(4u * S16 + 300u)) == MD_OK);   /* kick onto the hat */
    CHECK(md_record_note_on(&R, MIDI, 38, 60, pos(4u * S16 - 300u)) == MD_OK);    /* snare, early */
    CHECK(md_record_note_on(&R, MIDI, 99, 60, pos(6u * S16)) == MD_OK && R.unmapped == 1u);
    CHECK(md_record_note_off(&R, MIDI, 36, pos(5u * S16)) == MD_OK && R.unmatched == 0u);
    CHECK(step(2, 4)->payload == (1u << 0 | 1u << 1 | 1u << 2) && step(2, 4)->velocity == 110);
    CHECK(md_record_stop(&R, pos(7u * S16)) == MD_OK);
    CHECK(md_record_entry(&R, &E, 2, 0, 0) == MD_OK);
    CHECK(md_record_note_on(&R, PANEL, 36, 90, pos(0)) == MD_OK && md_record_note_on(&R, PANEL, 42, 100, pos(0)) == MD_OK);
    CHECK(md_record_note_off(&R, PANEL, 36, pos(0)) == MD_OK && !step(2, 0)->gate);
    CHECK(md_record_note_off(&R, PANEL, 42, pos(0)) == MD_OK);
    CHECK(step(2, 0)->payload == (1u << 0 | 1u << 2) && step(2, 0)->velocity == 100 && R.cursor == 1);
    CHECK(md_record_tie(&R) == MD_ERR_UNSUPPORTED);
    return 0;
}

/* step entry: a note at the cursor on release, a chord on its last release, rests, ties, one undo each, wrap */
static int test_step_entry(void)
{
    CHECK(fresh() == 0 && md_edit_pattern(&E, 0, 0, MD_PAT_LENGTH, 3) == MD_OK);
    CHECK(md_record_entry(&R, &E, 0, 0, 0) == MD_OK && R.state == MD_REC_ENTRY);
    CHECK(md_record_note_on(&R, PANEL, 60, 100, pos(0)) == MD_OK && !step(0, 0)->gate);
    CHECK(md_record_note_off(&R, PANEL, 60, pos(0)) == MD_OK);
    CHECK(step(0, 0)->payload == 60 && step(0, 0)->gate == 75 && R.cursor == 1);
    CHECK(md_record_tie(&R) == MD_OK && step(0, 1)->flags == MD_STEP_TIE && step(0, 1)->payload == 60 && R.cursor == 2);
    CHECK(md_record_rest(&R) == MD_OK && !step(0, 2)->gate && R.cursor == 0);   /* wrapped at the length */
    CHECK(md_edit_undo(&E) == MD_OK && step(0, 1)->flags == MD_STEP_TIE);      /* only the rest went */
    /* two keys on a mono pattern: refused, the cursor stays */
    CHECK(md_record_note_on(&R, PANEL, 62, 100, pos(0)) == MD_OK && md_record_note_on(&R, MIDI, 64, 100, pos(0)) == MD_OK);
    CHECK(md_record_note_off(&R, MIDI, 64, pos(0)) == MD_OK && md_record_note_off(&R, PANEL, 62, pos(0)) == MD_OK);
    CHECK(R.rejected == 1u && R.cursor == 0 && step(0, 0)->payload == 60);
    /* a chord on the chord pattern */
    CHECK(md_record_entry(&R, &E, 1, 0, 5) == MD_OK);
    const uint8_t keys[] = {57, 60, 64};
    for (uint32_t i = 0; i < 3u; i++) CHECK(md_record_note_on(&R, PANEL, keys[i], 100, pos(0)) == MD_OK);
    for (uint32_t i = 0; i < 3u; i++) CHECK(md_record_note_off(&R, PANEL, keys[i], pos(0)) == MD_OK);
    CHECK(step(1, 5)->payload == (57u | MD_CHORD_MINOR << 8) && R.cursor == 6);
    CHECK(md_record_entry(&R, &E, 1, 0, 64) == MD_ERR_RANGE);
    return 0;
}

/* the count-in from the next bar line, a polymetric pattern's pass from its next first step */
static int test_count_in(void)
{
    CHECK(fresh() == 0 && md_edit_pattern(&E, 0, 0, MD_PAT_LENGTH, 3) == MD_OK);
    CHECK(md_record_arm(&R, &E, 0, 0, MD_REC_OVERDUB, pos(0), pos(38400u + 9000u), 1) == MD_OK);   /* in bar 1 */
    /* the count-in: bar 2; the pass: the first visit of step 0 from bar 3 (115200 / 2400 = 48 = 16 * 3) */
    CHECK(R.first == 48u && R.start == 48u * S16 && R.end == 51u * S16);
    CHECK(md_record_tick(&R, pos(76800u)) == MD_OK && R.state == MD_REC_COUNT_IN);
    CHECK(md_record_tick(&R, pos(R.window)) == MD_OK && R.state == MD_REC_PASS);
    CHECK(md_record_arm(&R, &E, 0, 0, MD_REC_OVERDUB, pos(0), pos(0), 0) == MD_ERR_STATE);   /* one pass at a time */
    CHECK(md_record_arm(&R, &E, 0, 0, 7, pos(0), pos(0), 0) == MD_ERR_RANGE || R.state == MD_REC_PASS);
    CHECK(md_record_stop(&R, pos(R.start)) == MD_OK && R.state == MD_REC_OFF);
    CHECK(md_record_arm(&R, &E, 0, 0, MD_REC_OVERDUB, pos(0), pos(0), 9) == MD_ERR_RANGE);
    /* no count-in: from the next bar line, bar 2 at visit 32, the 3-step pattern's next step 0 is visit 33 */
    CHECK(md_record_arm(&R, &E, 0, 0, MD_REC_OVERDUB, pos(0), pos(38400u + 9000u), 0) == MD_OK);
    CHECK(R.first == 33u && R.start == 33u * S16 && R.end == 36u * S16 && R.window == 32u * S16 + S16 / 2u);
    CHECK(md_record_stop(&R, pos(0)) == MD_OK);
    return 0;
}

/* ---- what the recorded pattern plays: track 0 through module/seq.c ---- */
typedef struct { uint8_t key; uint32_t on, off; } heard_t;
static heard_t heard[64];
static uint32_t heard_n;
static void play(uint32_t track, uint32_t until)
{
    static md_seq_t seq;
    static md_seq_bank_t b;
    static uint32_t token;
    md_note_token_t tokens[64] = {0};
    b = md_edit_project(&E)->bank;
    md_transport_t clock;
    (void)md_seq_init(&seq, &b, (md_seq_callbacks_t){&token, next, NULL});
    (void)md_transport_init(&clock, 120u * 256u);
    (void)md_transport_start(&clock, (md_position_t){0});
    (void)md_seq_start(&seq, (md_position_t){0});
    for (uint8_t t = 0; t < MD_TRACKS; t++) if (t != track) (void)md_seq_mute(&seq, t, 1);
    heard_n = 0;
    for (;;) {
        uint64_t at0 = (uint64_t)clock.position.quarter * MD_UNITS_PER_QUARTER + clock.position.unit;
        if (at0 >= until) break;
        (void)md_seq_begin(&seq, &clock, 64);
        md_seq_event_t e;
        while (md_seq_next(&seq, &e) > 0) {
            /* 120 BPM: 19200 units a second, 44100 samples: the unit of a sample offset */
            uint32_t at = (uint32_t)(at0 + (uint64_t)e.timed.offset * 19200u / MD_SAMPLE_RATE);
            const md_event_t *v = &e.timed.event;
            if (v->kind == MD_EVENT_NOTE_ON && heard_n < 64u) {
                tokens[heard_n] = v->token;
                heard[heard_n++] = (heard_t){v->data.note.key, at, ~0u};
            }
            for (uint32_t i = 0; i < heard_n; i++)
                if (heard[i].off == ~0u && (v->kind == MD_EVENT_SOURCE_RELEASE || (v->kind == MD_EVENT_NOTE_OFF && v->token == tokens[i])))
                    heard[i].off = at;
        }
        (void)md_transport_advance(&clock, 64);
    }
}
static uint32_t rnd_state = 12345u;
static uint32_t rnd(uint32_t n) { rnd_state = rnd_state * 1103515245u + 12345u; return (rnd_state >> 8) % n; }

/* random holds on every division, swing and length: the note sounds where it was quantized to, for as long as it was
 * held (to the gate's percent), or to the pass's end (counted); one wrapped to step 0 for at most step 0 */
static int test_playback(void)
{
    uint32_t runs = 0, counted = 0;
    for (uint32_t it = 0; it < 1500u; it++) {
        CHECK(fresh() == 0);
        uint32_t div = rnd(7u), swing = 50u + rnd(26u), len = 1u + rnd(16u);
        if (div == MD_DIV_HALF || div == MD_DIV_BAR) div = rnd(4u);   /* keeps two loops short */
        CHECK(md_edit_pattern(&E, 0, 0, MD_PAT_LENGTH, (int32_t)len) == MD_OK);
        CHECK(md_edit_pattern(&E, 0, 0, MD_PAT_DIVISION, (int32_t)div) == MD_OK);
        CHECK(md_edit_pattern(&E, 0, 0, MD_PAT_SWING, (int32_t)swing) == MD_OK);
        CHECK(arm(0, MD_REC_OVERDUB) == 0);
        const md_pattern_meta_t *m = &md_edit_project(&E)->bank.pattern[0][0].meta;
        uint32_t s = md_step_straight_units(m->division), loop = R.end;
        uint32_t on = rnd(loop), hold = 1u + rnd(5u * s);
        uint32_t best = 0, bestd = ~0u, t = 0;             /* the nearest step start by stepping as playback does */
        for (uint32_t n = 0; n <= len; n++) {
            uint32_t d = on > t ? on - t : t - on;
            if (d <= bestd) { bestd = d; best = n; }
            t += md_step_span_units(m->division, m->swing, (uint8_t)(n & 1u));
        }
        uint32_t q = 0;
        for (uint32_t n = 0; n < best; n++) q += md_step_span_units(m->division, m->swing, (uint8_t)(n & 1u));
        int wrapped = best == len;
        uint32_t start = wrapped ? 0u : q, cap = wrapped ? md_step_span_units(m->division, m->swing, 0) : loop;
        uint32_t want = start + hold > cap ? cap : start + hold;
        uint32_t before = R.truncated;
        if (it & 1u) {                                      /* as in use: ticks every block (64 samples: 27 units) */
            CHECK(md_record_note_on(&R, PANEL, 60, 100, pos(on)) == MD_OK);
            for (uint32_t at = on + 27u; at < on + hold && R.state != MD_REC_OFF; at += 27u) CHECK(md_record_tick(&R, pos(at)) == MD_OK);
            int st = md_record_note_off(&R, PANEL, 60, pos(on + hold));
            CHECK(st == MD_OK || (st == MD_ERR_STATE && R.state == MD_REC_OFF));
        } else CHECK(tap(PANEL, 60, on, on + hold) == 0);
        CHECK(md_record_tick(&R, pos(loop + 4u * s)) == MD_OK && R.state == MD_REC_OFF);
        if ((R.truncated - before == 1u) != (start + hold > cap)) {
            printf("div %u swing %u len %u on %u hold %u: step %u%s, truncated %u, cap %u\n", div, swing, len, on, hold, best,
                   wrapped ? " (wrapped)" : "", R.truncated - before, cap);
            return 1;
        }
        counted += R.truncated - before;
        play(0, loop);
        int found = 0;
        for (uint32_t i = 0; i < heard_n; i++) {
            if (heard[i].on + 1u < start || heard[i].on > start + 1u) continue;
            found = 1;
            uint32_t off = heard[i].off == ~0u ? loop : heard[i].off;
            uint32_t shortest = start + (s + 99u) / 100u;        /* a gate of 1 %: the shortest a step holds */
            if (off + s / 100u + 2u < want || off > (want > shortest ? want : shortest) + 2u) {
                printf("div %u swing %u len %u on %u hold %u: step %u%s, heard %u..%u, want ..%u\n", div, swing, len, on, hold,
                       best, wrapped ? " (wrapped)" : "", heard[i].on, off, want);
                return 1;
            }
            break;
        }
        CHECK(found);
        runs++;
    }
    printf("    %u random holds play back as held (%u to the pass's end or step 0's, counted)\n", runs, counted);
    /* an old tie after a new note: it starts afresh, the new note is not carried on */
    CHECK(fresh() == 0 && arm(0, MD_REC_REPLACE) == 0);
    CHECK(tap(PANEL, 60, 0, 3u * S16) == 0 && step(0, 1)->flags == MD_STEP_TIE && step(0, 2)->flags == MD_STEP_TIE);
    CHECK(tap(PANEL, 64, 16u * S16 - 600u, 16u * S16 + 600u) == 0);      /* wraps onto step 0 */
    CHECK(step(0, 0)->payload == 64 && step(0, 0)->gate == 50 && step(0, 1)->payload == 60 && !(step(0, 1)->flags & MD_STEP_TIE));
    CHECK(md_record_tick(&R, pos(17u * S16)) == MD_OK && R.state == MD_REC_OFF);
    play(0, 15u * S16);                                                   /* one loop, not the next one's step 0 */
    CHECK(heard_n == 2u && heard[0].key == 64 && heard[0].off <= S16 / 2u + 2u && heard[1].key == 60 && heard[1].on + 1u >= S16);
    CHECK(heard[1].off + 2u >= 3u * S16 && heard[1].off <= 3u * S16 + 2u);
    return 0;
}

/* a swung tie chain whose continuation a later note takes: the head still sounds to the next step's start */
static int test_swung_chain(void)
{
    CHECK(fresh() == 0 && md_edit_pattern(&E, 0, 0, MD_PAT_DIVISION, MD_DIV_32ND) == MD_OK);
    CHECK(md_edit_pattern(&E, 0, 0, MD_PAT_SWING, 72) == MD_OK && arm(0, MD_REC_OVERDUB) == 0);
    /* 32nds at 72 %: steps 4, 5, 6 at 4800, 6528, 7200 */
    CHECK(tap(PANEL, 61, 4800u, 6560u) == 0 && step(0, 5)->flags == MD_STEP_TIE && step(0, 4)->gate == 144);
    CHECK(tap(PANEL, 62, 6600u, 6700u) == 0 && step(0, 5)->payload == 62 && !(step(0, 5)->flags & MD_STEP_TIE));
    CHECK(md_record_stop(&R, pos(8000u)) == MD_OK);
    play(0, 7000u);
    CHECK(heard_n >= 2u && heard[0].key == 61 && heard[0].off + 2u >= 6528u && heard[0].off <= 6530u);
    return 0;
}

/* stop always ends the pass and closes its undo point, even for a position it cannot use */
static int test_stop_closes(void)
{
    CHECK(fresh() == 0 && arm(0, MD_REC_OVERDUB) == 0);
    CHECK(md_record_note_on(&R, PANEL, 60, 100, pos(0)) == MD_OK);
    md_position_t bad = {.quarter = 1, .unit = MD_UNITS_PER_QUARTER};
    CHECK(md_record_stop(&R, bad) == MD_ERR_RANGE && R.state == MD_REC_OFF && step(0, 0)->payload == 60);
    md_step_t later = {.payload = 70, .velocity = 90, .gate = 50, .probability = 100};
    CHECK(md_edit_step(&E, 0, 0, 8, &later) == MD_OK);
    CHECK(md_edit_undo(&E) == MD_OK && !step(0, 8)->gate && step(0, 0)->payload == 60);   /* its own undo point */
    return 0;
}

int main(void)
{
    descriptors();
    RUN(test_chords);
    RUN(test_quantize_midpoint);
    RUN(test_wrap_and_window);
    RUN(test_gate_and_ties);
    RUN(test_end_of_pass);
    RUN(test_unsupported_chord);
    RUN(test_sources);
    RUN(test_pass_undo);
    RUN(test_drums);
    RUN(test_step_entry);
    RUN(test_count_in);
    RUN(test_playback);
    RUN(test_swung_chain);
    RUN(test_stop_closes);
    RUN(test_chord_gate_max);
    return 0;
}
