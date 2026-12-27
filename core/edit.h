/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MD_EDIT_H
#define MD_EDIT_H
#include "project.h"
#include "session.h"

/* Editing a project on the main loop, with one level of undo (PLAN.md "Songs, recording and performance").
 *
 * Atomic. Every edit is made on a scratch copy of the project, validated whole (md_project_validate: modes,
 * capabilities, pools, locks and their owners), and only then becomes the project; a refused edit returns its
 * status and changes nothing, the undo included. Nothing here writes to DSP: md_edit_pump() hands audio what
 * changed through the sink (for a session: its bank staging, sound staging, commands and parameter calls).
 * What the sink is busy for (MD_ERR_STATE, MD_ERR_CAPACITY) is kept for the next pump; any other refusal is
 * counted in `refused`, kept in `last_error`, and dropped (the sink's admit keeps it from happening).
 *
 * Undo. One level: md_edit_undo() goes back to the project before the last edit, and again forward (redo).
 * An edit that changes nothing is accepted and makes no undo point. Edits of the same thing in a row (one step's note turned click by click, one fader) are one gesture and one
 * undo point until md_edit_seal() (call it when a knob is let go, the cursor moves, the page changes).
 * Performance state (mute, solo, which pattern plays) is not undone: it is the same before and after an undo.
 *
 * Pattern boundaries. Edits that change a pattern's shape (length, division, half, double, paste, clear, mode)
 * reach a running sequencer at the next bar line (md_session_publish_bank_at_bar): the old pattern plays to the
 * end of its bar and the new one from the bar's first step. A note, a step or a lock is heard as soon as it is
 * published. Stopped, both are at once.
 *
 * Locks. At most MD_MAX_LOCKS a project, one a step. A lock's target is a stable ID (namespace | parameter):
 * it follows its effect when the two inserts of a track change places, and an edit that replaces an instrument
 * or an effect removes the locks that pointed at what went, in the same undoable edit. A shared destination
 * (echo, reverb, master filter) belongs to the track that locked it first, until that track's last lock on it
 * goes; another track's lock on it is refused with MD_ERR_STATE.
 *
 * Sounds and effects. md_edit_param turns one knob; md_edit_sound / md_edit_instrument / md_edit_effect replace
 * the whole. An edit or undo that only moved parameters is sent as those parameters (no reload, no restart).
 *
 * Contexts: MAIN only, like the session's producer side. RAM: three projects (about 10 KiB each) and a
 * clipboard of one pattern. */
typedef struct {
    void *context;
    md_seq_bank_t *(*edit_bank)(void *context);                    /* staging, NULL while a swap is pending */
    int (*publish_bank)(void *context, uint32_t at_bar);
    int (*submit)(void *context, const md_command_t *command);
    int (*param)(void *context, uint8_t track, uint16_t target, int32_t value);
    int (*stage_sound)(void *context, uint8_t track, uint16_t version, const uint8_t *src, uint32_t bytes);
    /* Optional (NULL: the integrator binds them itself and they count as published): a track's instrument by
     * its ID, before its sound is staged; an effect slot's processor (its parameters are sent after it). */
    int (*bind)(void *context, uint8_t track, uint32_t instrument);
    int (*effect)(void *context, uint32_t slot, const md_fx_slot_t *fx, const uint8_t *payload);
    /* Optional: can audio play this project (its instruments, its chain)? An edit it refuses is refused, with
     * this status, before it is made: nothing is accepted that cannot be heard. */
    int (*admit)(void *context, const md_project_t *project);
    /* Optional: the song's table, staged with the bank (after edit_bank, before publish_bank): a song change is a
     * bank change (sent at once, not at the bar line; a song playing takes it for the sections after the one
     * playing). NULL: the song is not sent. */
    int (*stage_song)(void *context, const md_section_t *sections, const uint8_t *tags, uint8_t count, uint8_t loop);
    /* Optional: the performance macros (md_project_t.macro). Asked of every mixer value (processor 0, d one of
     * md_mixer_track_params) and parameter the editor sends: 1 if the macros move this one, with *value the value
     * to send (the project's, moved by macro and clamped to d); 0 if they never do (and *value as it was). Its
     * answer must not depend on the macros' values, only on what is asked: the editor sends again what it said 1
     * to when a macro moves. NULL: sent as the project has them. */
    int (*shape)(void *context, const int8_t *macro, uint32_t track, uint16_t target, uint32_t processor,
                 const md_param_desc_t *d, int32_t *value);
} md_edit_sink_t;
/* The sink of a session. Its instruments and chain are fixed at its init: admit takes a track's instrument only
 * from the track's three choices (bound with MD_CMD_BIND) and an effect slot only as the session has it. */
md_edit_sink_t md_edit_session_sink(md_session_t *session);

/* Pattern fields md_edit_pattern sets */
enum { MD_PAT_LENGTH, MD_PAT_DIVISION, MD_PAT_SWING, MD_PAT_TRANSPOSE, MD_PAT_COMMON_TONES };
/* Section fields md_edit_section sets: a track's pattern (0..3, MD_PATTERN_HOLD, MD_PATTERN_REST), bars 1..64,
 * transpose -48..48, the mute mask 0..15 */
enum { MD_SEC_PATTERN = 0, MD_SEC_BARS = MD_PROJECT_TRACKS, MD_SEC_TRANSPOSE, MD_SEC_MUTE };
/* md_edit_paste / md_edit_instrument flags */
enum {
    MD_PASTE_DROP_LOCKS = 1u << 0,      /* a pasted lock the destination track cannot have is left out (else the
                                         * paste is refused) */
    MD_REPLACE_CLEAR_PATTERNS = 1u << 1 /* a pattern the new instrument cannot play is cleared (else refused); like
                                         * the instrument, at once, not at the bar line */
};
/* md_edit_pump's bits: what is still waiting to reach audio */
enum {
    MD_PENDING_BANK = 1u << 0, MD_PENDING_SOUND = 1u << 1, MD_PENDING_CONTROL = 1u << 2,
    MD_PENDING_MIX = 1u << 3, MD_PENDING_CHAIN = 1u << 4
};

typedef struct {
    md_project_t buf[3];
    md_project_env_t env;
    md_edit_sink_t sink;
    uint8_t cur, undo, scratch, has_undo;
    uint8_t undo_at_bar;                 /* the undone edit's publication: at the bar line or at once */
    uint32_t gesture;                    /* the last edit's coalescing key; 0 none */
    uint32_t group;                      /* while not 0, every edit coalesces under it (md_edit_group) */
    uint16_t group_count;
    /* the clipboard: a pattern, its locks (step = index in the pattern) and the track it came from */
    md_seq_pattern_t clip;
    md_lock_t clip_lock[MD_MAX_LOCKS];
    uint8_t clip_full, clip_track, clip_locks;
    uint8_t dropped;                     /* locks the last paste left out (MD_PASTE_DROP_LOCKS) */
    /* publication: generations of what changed, and what audio was last given */
    uint32_t bank_gen, bank_sent, bind_gen[MD_TRACKS], bind_sent[MD_TRACKS];
    uint32_t sound_gen[MD_TRACKS], sound_sent[MD_TRACKS], fx_gen[MD_FX_SLOTS], fx_sent[MD_FX_SLOTS];
    uint8_t bank_at_bar, undo_whole;     /* undo_whole: the undone edit replaced sounds whole */
    uint64_t inst_params[MD_TRACKS], fx_params[MD_FX_SLOTS];   /* parameters to send (bit: index in the descriptor) */
    struct {
        uint16_t bpm_q8;
        uint8_t mute[MD_TRACKS], solo[MD_TRACKS], pattern[MD_TRACKS], bypass[MD_FX_SLOTS];   /* 0xff unknown */
        int32_t mix[MD_TRACKS][4];
    } sent;
    uint8_t launch_immediate[MD_TRACKS];
    uint32_t refused;                    /* hand-overs the sink refused for a reason other than busy (retried) */
    int32_t last_error;
    uint32_t revision;                   /* counts changes (edits, undos, loads, performance state): SAVE's dirty */
} md_editor_t;

/* MAIN. Take a valid project to edit (a copy: not one inside this editor); the first pump hands all of it to audio. */
int md_edit_init(md_editor_t *e, const md_project_t *project, const md_project_env_t *env, md_edit_sink_t sink);
/* The project as it is now (read only: change it through the edits below). */
const md_project_t *md_edit_project(const md_editor_t *e);
/* MAIN, after init. Audio already plays this project (it was built from what plays: md_session_capture): nothing is
 * handed over until it is edited. */
int md_edit_adopt(md_editor_t *e);
/* MAIN. Audio played something else meanwhile: the next pumps hand all of the project over again, as after init. */
int md_edit_resync(md_editor_t *e);
/* Hand what changed to audio; returns the MD_PENDING_ bits still waiting (0: all of it is there). */
uint32_t md_edit_pump(md_editor_t *e);
int md_edit_undo(md_editor_t *e);        /* MD_ERR_STATE when there is nothing to undo */
int md_edit_can_undo(const md_editor_t *e);
/* Counts every change to the project (an edit, an undo, a load, mute / solo / launch): a project is unsaved while
 * this differs from the value it had when it was saved. */
uint32_t md_edit_revision(const md_editor_t *e);
/* Storage (M5-02, decision 013). MAIN, stopped. md_edit_image encodes the project (md_project_encode) into the
 * editor's scratch buffer and gives its MD_PROJECT_BYTES: valid until the next edit. To load, md_edit_load_buffer
 * gives a buffer of sizeof(md_project_t) bytes for the saved image (the undo buffer: the undo is gone from here
 * on, even if the load is refused), and md_edit_load decodes `length` of its bytes (md_project_decode) and has the
 * sink admit the result. Refused: the project is as it was, without an undo. Accepted: it is the project, handed to
 * audio whole at the next pump, and one undo goes back to the project before it. */
int md_edit_image(md_editor_t *e, const uint8_t **out);
/* the scratch buffer (sizeof(md_project_t) bytes, at least MD_PROJECT_BYTES) to read into: valid until the next edit,
 * md_edit_image or load; nothing of the project is in it */
uint8_t *md_edit_spare(md_editor_t *e);
uint8_t *md_edit_load_buffer(md_editor_t *e);
int md_edit_load(md_editor_t *e, uint32_t length);
void md_edit_seal(md_editor_t *e);       /* the next edit starts a new undo point (not inside an open group) */
/* MAIN. Open (1) a group: every edit until it is closed (0) is one gesture, one undo point (a recording pass and
 * whatever else was changed during it). Opening or closing seals. */
int md_edit_group(md_editor_t *e, uint32_t open);

/* Steps and patterns */
/* MAIN. Steps first..first+count-1 of a pattern written at once: one edit. */
int md_edit_steps(md_editor_t *e, uint32_t t, uint32_t p, uint32_t first, uint32_t count, const md_step_t *steps);
int md_edit_step(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t index, const md_step_t *step);
int md_edit_pattern(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t field, int32_t value);
int md_edit_mode(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t mode);   /* clears the pattern */
int md_edit_clear(md_editor_t *e, uint32_t track, uint32_t pattern);   /* rests, no locks; shape kept */
int md_edit_half(md_editor_t *e, uint32_t track, uint32_t pattern);    /* the first half; steps past it kept */
int md_edit_double(md_editor_t *e, uint32_t track, uint32_t pattern);  /* played twice, locks too */
int md_edit_copy(md_editor_t *e, uint32_t track, uint32_t pattern);    /* no undo point */
int md_edit_paste(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t flags);
/* Locks: a step's parameter value (replaces that step's lock); clearing one that is not there: NOT_FOUND */
int md_edit_lock(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t index, uint16_t target, int16_t value);
int md_edit_unlock(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t index);
/* Tracks, sounds, effects */
int md_edit_sound(md_editor_t *e, uint32_t track, uint16_t version, const uint8_t *src, uint32_t bytes);
int md_edit_instrument(md_editor_t *e, uint32_t track, uint32_t instrument, uint16_t version,
                       const uint8_t *src, uint32_t bytes, uint32_t flags);
int md_edit_mix(md_editor_t *e, uint32_t track, uint32_t param, int32_t value);   /* MD_MIX_LEVEL .. REVERB_SEND */
/* One parameter of what a track plays through, by its target (decision 002's namespaces): 0x0 the track's
 * instrument, 0x1/0x2 its inserts, 0x3 its mixer (md_edit_mix), 0x4/0x5/0x6 echo, reverb, master filter (any
 * track). It changes the stored sound or effect settings (the descriptor's settings access, decision 008), is one
 * gesture per parameter (a shared destination's whichever track turns it), and reaches audio as that parameter,
 * not as a reloaded sound. ARGUMENT for a track past MD_TRACKS, RANGE for a reserved namespace (0x7 up) or a
 * value out of range, NOT_FOUND for no such processor or parameter (or a live control the sound does not hold),
 * UNSUPPORTED for read-only or a processor without settings access. */
int md_edit_param(md_editor_t *e, uint32_t track, uint16_t target, int32_t value);
int md_edit_param_get(const md_editor_t *e, uint32_t track, uint16_t target, int32_t *value);
int md_edit_effect(md_editor_t *e, uint32_t slot, uint32_t id, uint16_t version, const uint8_t *src, uint32_t bytes);
int md_edit_bypass(md_editor_t *e, uint32_t slot, uint32_t on);       /* inserts and the master filter */
int md_edit_swap_inserts(md_editor_t *e, uint32_t track);
int md_edit_tempo(md_editor_t *e, uint16_t bpm_q8);
int md_edit_name(md_editor_t *e, const char *name);
/* The song: a section's field (MD_SEC_PATTERN + track ..); a section put in at index (0..count: a copy of the one
 * before it, or the first with every track's pattern 0 and 4 bars when there is none); one taken out; loop 0/1 */
int md_edit_section(md_editor_t *e, uint32_t index, uint32_t field, int32_t value);
int md_edit_section_insert(md_editor_t *e, uint32_t index);
int md_edit_section_delete(md_editor_t *e, uint32_t index);
int md_edit_song_loop(md_editor_t *e, uint32_t loop);
/* Performance: not undone, sent at once (a refused command is retried by the pump) */
/* a macro (MD_MACRO_*) to -MD_MACRO_MAX..MD_MACRO_MAX: what the sink's shape says it moves is sent again; the
 * project's own values are not changed (a SAVE keeps the macros as they are then) */
int md_edit_macro(md_editor_t *e, uint32_t macro, int32_t value);
int md_edit_mute(md_editor_t *e, uint32_t track, uint32_t on);
int md_edit_solo(md_editor_t *e, uint32_t track, uint32_t on);
int md_edit_launch(md_editor_t *e, uint32_t track, uint32_t pattern, uint32_t immediate);
#endif
