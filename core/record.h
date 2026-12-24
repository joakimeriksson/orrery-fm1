/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MD_RECORD_H
#define MD_RECORD_H
/* Step entry and quantized recording into one armed track's pattern, through the editor (PLAN.md, recording;
 * decision 010).
 *
 * MAIN context, like the editor: the caller gives every input with its source and the transport position it
 * happened at, and calls md_record_tick from its loop. Nothing here sounds a note: live input is routed as ever.
 *
 * Step entry (stopped): a note, chord or set of hits is written at the cursor when its last key is let go, with
 * the entry gate, and the cursor moves on (wrapping at the pattern's length). md_record_rest and md_record_tie
 * write a rest or a tie. Every step entered is its own undo point.
 *
 * A pass (running): armed at a position, a count-in of whole bars from the next bar line, then one pass of the
 * pattern from its next first step. OVERDUB writes over the steps played into; REPLACE clears the pattern's
 * steps when the pass starts (its locks stay). Everything the pass writes, and anything else edited while it
 * runs, is one undo point.
 * - Quantize: a note goes to the step whose start, as playback plays it (swung), is nearest; exactly halfway goes
 *   to the later. Only the step index is stored, so playback applies the swing once. A note nearer the next first
 *   step than the pass's last step wraps to the pass's step 0 (it is written there, without ties).
 * - Gate: from how long the note is held, kept from the quantized start, in percent of a straight step (1..200);
 *   held longer, the following steps are tied, up to the pass's last step or the start of the track's next note.
 *   A note held when the pass ends is written when it is let go, or when it reaches the longest gate it could
 *   have (then counted in `truncated`).
 * - Chords (a chord pattern): keys pressed within half a straight step of the first make one chord, quantized
 *   from the first, written when the last is let go. md_record_chord names it (root: the lowest key; quality: the
 *   played pitch classes exactly; each tone at its place or an octave up); anything else is refused, counted in
 *   `rejected` and kept in `rejected_keys` for the screen, and nothing is written.
 * - Drums: a key is the kit voice with that MIDI note (counted in `unmapped` if none); hits are merged into the
 *   step's (overdub) and share the step's velocity (the loudest).
 * - Mono: one note a step; a note starting ends the ties of the one held before it.
 * Inputs are told apart by source and key: a key pressed again before it is let go ends the first press there; a
 * note-off nothing matches is counted in `unmatched`; md_record_release_source lets go of a source's keys.
 * Nothing is lost without a count: inputs outside a pass are `ignored`, past the fixed tables `overflow`.
 * An md_record_t starts zeroed (static or = {0}); arming or entry while a pass runs is MD_ERR_STATE. */
#include "core/edit.h"

#define MD_REC_KEYS 16u    /* keys held at once */
#define MD_REC_GROUPS 8u   /* notes or chords waiting for their release */
#define MD_REC_CHORD 4u

enum { MD_REC_STEP_ENTRY, MD_REC_OVERDUB, MD_REC_REPLACE };
enum { MD_REC_OFF, MD_REC_ENTRY, MD_REC_COUNT_IN, MD_REC_PASS, MD_REC_TAIL };

typedef struct { uint8_t used, source, key, group; } md_rec_key_t;
typedef struct {
    uint8_t used, held, count, velocity, wrapped;
    uint8_t keys[MD_REC_CHORD];
    uint16_t hits;             /* step entry on drums: the kit voices held together */
    uint32_t on, off;          /* units from the grid's origin: the first key's press, the last key's release */
    uint32_t visit, limit;     /* its quantized visit; the visit its ties stop before */
} md_rec_group_t;
typedef struct {
    md_editor_t *editor;
    uint8_t track, pattern, mode, state, cursor, gate; /* gate: step entry's, percent */
    md_pattern_meta_t meta;                         /* the pattern's grid when armed */
    md_position_t origin;                           /* where the pattern's visit 0 started (the sequencer's) */
    uint32_t first, window, start, end;             /* the pass: its first visit; units: early window, start, end */
    md_rec_key_t key[MD_REC_KEYS];
    md_rec_group_t group[MD_REC_GROUPS];
    uint32_t written, ignored, rejected, unmapped, unmatched, overflow, truncated;
    int last_error;
    uint8_t rejected_keys[MD_REC_CHORD], rejected_count;
    uint8_t chord_gate_max;                         /* a recorded or entered chord's gate at most this percent of
                                                     * the step's shorter swung span (0: 200); kept across
                                                     * md_record_arm / md_record_entry */
} md_record_t;

/* Name a chord: keys (any order, a repeat ignored) to a chord payload, or MD_ERR_UNSUPPORTED. */
int md_record_chord(const uint8_t *keys, uint32_t count, uint16_t *payload);

/* Step entry at `cursor` of a pattern (the transport stopped). */
int md_record_entry(md_record_t *, md_editor_t *, uint8_t track, uint8_t pattern, uint8_t cursor);
int md_record_rest(md_record_t *);   /* a rest at the cursor, which moves on */
int md_record_tie(md_record_t *);    /* the step before the cursor's note or chord, tied on (not on drums) */
/* Arm a pass (OVERDUB or REPLACE): `origin` is the transport position of the pattern's visit 0 (where it was
 * launched, a section started, or the transport started), `now` the transport's position. */
int md_record_arm(md_record_t *, md_editor_t *, uint8_t track, uint8_t pattern, uint8_t mode, md_position_t origin,
                  md_position_t now, uint32_t count_in_bars);
int md_record_note_on(md_record_t *, uint8_t source, uint8_t key, uint8_t velocity, md_position_t at);
int md_record_note_off(md_record_t *, uint8_t source, uint8_t key, md_position_t at);
int md_record_release_source(md_record_t *, uint8_t source, md_position_t at);
/* Call from the main loop: starts and ends the pass, closes notes at their longest gate. */
int md_record_tick(md_record_t *, md_position_t now);
/* Finish now: held notes end at `now`, everything waiting is written, the undo point closes, and it is off. */
int md_record_stop(md_record_t *, md_position_t now);
#endif
