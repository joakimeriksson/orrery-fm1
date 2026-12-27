/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ORRERY_STUDIO_H
#define ORRERY_STUDIO_H
#include "core/record.h"

/* STUDIO: ORRERY's workstation panel (M4-02; PLAN.md "Panel workflow", decision 011). A project edited through
 * md_editor_t: every page is the project's, every change an editor edit (validated, undoable, handed to audio by
 * the pump), every sound page drawn from its instrument's descriptor. The module switches between it and its
 * own panel (PERFORM) with a short HOME; this unit never touches the module's setups.
 *
 * Pages and controls (MANUAL.md, STUDIO):
 *   EDIT GLO ENV LFO   the strings', lead's, bass's, drums' sound (LFO again: the effects box's). SELECT the row of
 *                      four parameters (named by the instrument where it names them), KNOB1..4 those, ALGORITHM the
 *                      track's instrument (its choices), PRESETS a preset, REC the sound as the page found it and
 *                      back, SEL + REC a copy of it to another part that plays the same instrument
 *   SEQ                STEPS of the track (SEQ again: the next track). SELECT the step, OCT- / OCT+ the sixteen shown,
 *                      keys 1..16 a step each (a rest: a note; a note: a rest), SEL the row: NOTE (pitch, gate,
 *                      velocity, chance), CHORD or HITS, FLAGS (tie, slide, accent), LOCK (parameter, value, clear),
 *                      PATTERN (length, swing, transpose, mode), EDIT (copy, paste, clear, half, double, undo: REC
 *                      does it). ALGORITHM the division, PRESETS the pattern edited. REC elsewhere: step entry (the
 *                      keys play the notes into the step under the cursor, which moves on)
 *   FX                 round: MIX (SELECT track; level, pan, echo send, reverb send), INSERTS (SELECT track,
 *                      ALGORITHM slot, PRESETS bypass, KNOB1..4 a row, SEL the next), RETURNS (SELECT echo / reverb,
 *                      rows of its parameters, then the four tracks' sends to it), MASTER (cutoff, resonance, type,
 *                      PRESETS bypass). FX held + KNOB1 / KNOB2: the master's cutoff / resonance from any page
 *   SEL                short: the next row (from LIVE: back); held 0.6 s: LIVE (KNOB1..4 the four parts' levels, PRESETS
 *                      the effects box's, SELECT the track the keys play, ALGORITHM the tempo). While SEL is held the
 *                      keys are the modifier map on screen: 1..5 mute, 6..10 solo, 11..26 the four patterns of the
 *                      first four tracks at the next bar line
 *   PLAY               start / stop; HOME held + PLAY: everything silent (panic)
 *   ARP                the live notes off (step entry: a rest; OCT+ a tie, OCT- undo)
 *   HOME               short: back to PERFORM (held 1.5 s alone the host opens its list)
 *   SAVE               the project into ORRERY's bank (stopped; running: STOP TO SAVE, saved once it stops); SEL held +
 *                      SAVE: the saved project back (stopped; unsaved changes: SEL + SAVE again). A * by the tempo:
 *                      changed since it was made, saved or loaded
 * An SMK-37 (M4-07; MANUAL.md, STUDIO on an SMK-37): its sixteen pads (st_pad) are the steps on STEPS (bottom row 1..8,
 * top row 9..16 of the sixteen shown) and the sections on SONG; elsewhere pads 1..5 mute the five tracks, 6 everyone
 * back, 7 undo, 8 PLAY, 9..12 the edited track's patterns A..D from the next bar line, 13 its solo, 14 / 15 the track
 * before / after, 16 its steps. In step entry or a pass the pads and faders wait (the keys are its notes, and an edit
 * would join its undo). The Dock lights the top row only: the steps, sections or patterns there. Its four faders
 * (st_fader) are the levels of the strings, the bass, the drums and the effects box, as in PERFORM, a move one undo
 * (a fader still for 0.6 s, or another fader: a new move); < and > turn SELECT a step; KNOB BANK opens LIVE and back.
 * A key's release goes to what its press did (a note, a step, a modifier), whatever changed in between. */

/* The host as the studio uses it (the module passes the dock's functions), and the panel's controls, numbered as
 * the dock numbers them (module/orrery.c checks that they are the same). */
typedef struct {
    uint32_t (*ms)(void);
    void (*fill)(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c);
    void (*text)(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t center);
    void (*led)(uint32_t id, uint32_t on);
    int (*bank_load)(void *p, uint32_t n);          /* the module's primary bank (NULL: a host without one) */
    int (*bank_save)(const void *p, uint32_t n);
    int (*bank_load_n)(uint32_t idx, void *p, uint32_t n);   /* the dock's numbered banks (NULL: only the first) */
    int (*bank_save_n)(uint32_t idx, const void *p, uint32_t n);
    uint32_t (*bank_free)(void);
} st_host_t;
enum { ST_EV_BTN_DOWN = 1, ST_EV_BTN_UP, ST_EV_ENC, ST_EV_KEY_DOWN, ST_EV_KEY_UP };
enum { ST_BTN_OCT_DOWN = 0, ST_BTN_OCT_UP = 1, ST_BTN_FX = 2, ST_BTN_SEL = 3, ST_BTN_ENV = 4, ST_BTN_LFO = 5,
       ST_BTN_EDIT = 6, ST_BTN_GLO = 7, ST_BTN_HOME = 8, ST_BTN_SAVE = 9, ST_BTN_ARP = 10, ST_BTN_SEQ = 11,
       ST_BTN_PLAY = 12, ST_BTN_REC = 13, ST_BTN_KNOB_BANK = 14, ST_BTN_FADER_BANK = 15, ST_BTN_LEFT = 16,
       ST_BTN_RIGHT = 17 };   /* 14..17: an SMK-37's own */
enum { ST_ENC_SELECT = 0, ST_ENC_ALGORITHM = 1, ST_ENC_KNOB1 = 2, ST_ENC_KNOB2, ST_ENC_KNOB3, ST_ENC_KNOB4, ST_ENC_PRESETS = 6 };
#define ST_LED_KEY(k) (14u + (k))
#define ST_LED_XBTN(id) (0x80u | (id))   /* an SMK-37's own buttons' lamps */
#define ST_LED_PAD(p) (0xA0u + (p))      /* an SMK-37's top-row pads, 0..7 (pads 9..16): 0 idle, 1 amber, 2 blue */
#define ST_PADS 16u

enum { ST_SOUND, ST_STEPS, ST_LIVE, ST_SONG, ST_MIX, ST_INSERTS, ST_RETURNS, ST_MASTER, ST_PROJECTS, ST_PAGES };
/* saved projects (M4-09, decision 018): slot 0 the primary bank, slot s the numbered bank s + ST_SLOT_BANK
 * (PERFORM has 1 and 2); the dock has 9 banks for every module, so a save may find none */
#define ST_SLOTS 6u
#define ST_SLOT_BANK 2u
enum { ST_SLOT_EMPTY, ST_SLOT_OK, ST_SLOT_NEWER, ST_SLOT_BAD };
enum { ST_ASK_LOAD = 1, ST_ASK_OVERWRITE, ST_ASK_ERASE };
enum { ST_ROW_NOTE, ST_ROW_CHORD, ST_ROW_FLAGS, ST_ROW_LOCK, ST_ROW_PATTERN, ST_ROW_EDIT, ST_ROW_REC, ST_STEP_ROWS };
enum { ST_SONG_SECTION, ST_SONG_MUTES, ST_SONG_EDIT, ST_SONG_ROWS };
enum { ST_KEY_NONE, ST_KEY_NOTE, ST_KEY_STEP, ST_KEY_MOD, ST_KEY_ENTRY };
#define ST_KEYS 27u
#define ST_ITEMS 72u
#define ST_SOUND_MAX 48u        /* the longest sound payload REC on SOUND keeps (a 2600's is 36) */

typedef struct {
    int16_t x, y, w;
    uint8_t kind, big;       /* kind 0 none, 1 text, 2 fill (big: its height) */
    uint8_t block;           /* the screen block it is in */
    uint16_t colour;
    char s[30];
} st_item_t;

typedef struct {
    const st_host_t *host;
    md_session_t *session;
    md_editor_t *editor;
    md_record_t *record;
    const md_project_env_t *env;
    md_instrument_t *const (*choices)[3];   /* the session's choices: choices[t][k] (NULL: none) */
    md_effect_t *const *slot_fx;            /* the processor in each MD_FX_SLOT_* (NULL: none) */
    uint8_t lcd_idle_running;               /* an SMK-37: no painting while the band plays (its host loop waits on the
                                             * LCD's transfers with the input), the screen again when it stops */
    struct st_budget *budget;               /* the audio budget its edits and live keys keep to (NULL: none) */
    uint8_t smk;                            /* an SMK-37: 1 its own buttons' lamps, 3 the top-row pads' lights too */
} st_config_t;

/* The audio budget (work/evidence/audio-budget.md, its supported set; decision 011): STUDIO reaches nothing the
 * band was not measured with. The editor's sink is wrapped (st_budget_sink): an edit that leaves a drum pattern
 * denser than the densest single factory rhythm (Beguine, lever B: six of the kit's sounds, five hits on a step;
 * tools/ measure in decision 011), or than that pattern was when STUDIO made the project, is refused before it is
 * made, from any route (a key, a knob, a paste, a recorded pass). A chord pattern's chords do not overlap (a gate
 * over 100 % into the next chord's attack doubles the voices); the effects box's patterns stay MONO, one sound a
 * step, as PERFORM plays it. A live key sounds within its track's cap: the
 * strings' four voices counting the chord pattern that plays; the drums' six sounds a bar counting the pattern's. */
#define ST_DRUM_SOUNDS 6u
#define ST_DRUM_HITS 5u
#define ST_ERR_BUDGET (-64)                 /* the budget's refusal (st_budget_t's why says which) */
typedef struct st_budget {
    md_edit_sink_t inner;
    uint8_t sounds[MD_TRACKS][MD_PATTERNS_PER_TRACK], hits[MD_TRACKS][MD_PATTERNS_PER_TRACK];   /* as made */
    uint8_t modes[MD_TRACKS][MD_PATTERNS_PER_TRACK], overlaps[MD_TRACKS][MD_PATTERNS_PER_TRACK];   /* as made */
    uint8_t live_cap[MD_TRACKS];            /* voices a live key may bring a track to (0: no cap); drums: sounds */
    uint8_t mono_only;                      /* tracks (a bit each) whose patterns stay MONO: the effects box, one
                                             * sound at a time as PERFORM plays it (set after st_budget_sink) */
    const char *why;
} st_budget_t;
/* the performance macros' rule (md_edit_sink_t.shape; decision 017): set it on the sink given to md_edit_init */
int st_shape(void *c, const int8_t *macro, uint32_t track, uint16_t target, uint32_t processor,
             const md_param_desc_t *d, int32_t *value);
/* the budget of a project (its drum patterns as they are: kept), wrapping a sink; give it to md_edit_init */
md_edit_sink_t st_budget_sink(st_budget_t *b, md_edit_sink_t inner, const md_project_t *start);

typedef struct {
    st_config_t c;
    uint8_t page, back, track, live_track, row, step_row, cursor, view, pattern[MD_TRACKS], fx_page;
    uint8_t ins_slot, bus, edit_op, lock_param, drum_voice, oct, entry;
    uint8_t sel_down, sel_used, fx_down, fx_used, home_down, home_used, oct_up_down, arp_down, arp_used;
    uint8_t section, song_op, song_go;      /* SONG: the section edited; its EDIT row's operation; a start waiting
                                             * for the song to reach audio (its section + 1) */
    uint8_t rec, rec_mode, count_in;        /* a pass armed (the recorder runs it); OVERDUB/REPLACE; bars */
    /* SOUND: each track's payload as its page found it, never written by REC, and the player's own while REC has put
     * the found one back (mine_n 0: none) */
    struct { uint32_t inst; uint8_t n, mine_n, found[ST_SOUND_MAX], mine[ST_SOUND_MAX]; } kept[MD_TRACKS];
    uint8_t sel_live;                       /* this hold of SEL opened LIVE from a sound's page: REC still copies */
    uint32_t sel_t, home_t, msg_t;
    char msg[30];
    md_step_t last[MD_TRACKS];              /* what a key writes into an empty step: the track's last written */
    struct { uint8_t kind, track, key; md_note_token_t token; } key[ST_KEYS];
    md_session_snapshot_t snap;
    uint8_t running, stale;
    uint8_t save_wait, save_now, load_now, load_ask;   /* SAVE: waiting for a stop; this frame said SAVING / LOADING
                                             * and the next does it; SEL + SAVE asked over unsaved changes */
    uint32_t saved_rev, load_ask_t;         /* the editor's revision when saved, loaded or made */
    uint8_t slot, pick, io_slot, name_at;   /* the slot the project is from; PROJECTS' choice; the save's or load's;
                                             * the name's letter that KNOB2 sets */
    uint8_t projects_back, projects_row;    /* the page PROJECTS was opened from, and its row */
    uint8_t ask_slot;                       /* the slot a question (load_ask) was asked about */
    uint8_t slot_state[ST_SLOTS], banks_free;   /* as PROJECTS last read them; the dock's banks a save could take */
    char slot_name[ST_SLOTS][MD_PROJECT_NAME_BYTES];
    int8_t macro_saved[MD_MACROS];          /* the macros then: REC on LIVE goes back to them */
    uint16_t live_drums;                    /* the drum sounds live keys struck this bar */
    uint32_t live_bar;
    /* the screen: what this frame draws, what is there */
    st_item_t item[ST_ITEMS], shown[ST_ITEMS];
    uint32_t items, shown_items, cleared;
    uint8_t led_sent[64];
    uint8_t pad_sent[8], xbtn_sent[4];      /* an SMK-37's top-row pads and own buttons, as sent */
} st_t;

/* The sounds the module last gave each processor whole (staged, or encoded before audio started): a payload whose
 * parameters a capture's bases then overwrite. choice[t][k] for a track's instruments, slot[MD_FX_SLOT_*] for its
 * effects; NULL bytes 0: the processor's first preset (instruments) or nothing (refused). */
typedef struct { const uint8_t *data; uint16_t version, bytes; } st_payload_t;
typedef struct {
    st_payload_t choice[MD_TRACKS][3];
    st_payload_t slot[MD_FX_SLOTS];
} st_sounds_t;
/* MAIN. The project of what plays: each track's bound instrument (the capture's choice) with its payload and the
 * capture's bases written into it, the session's effects (each slot as the session has it, bases written, bypass),
 * the mixer, the bank given (what the module published), the tempo and the snapshot's mutes, solos and patterns.
 * Validated (*p is written either way: use it only on MD_OK). The session's processor pointers are read: they are fixed at
 * its init. */
int st_project_from(md_project_t *p, const md_project_env_t *env, const md_session_t *s, const md_session_capture_t *cap,
                    const st_sounds_t *sounds, const md_seq_bank_t *bank, const md_session_snapshot_t *snap);
/* MAIN. A studio over an editor that holds the project (adopted or resynced by the caller). */
/* the pattern a track plays: the one queued for the next bar line once it lands (a launch PERFORM queued is kept) */
uint8_t st_pattern_of(const md_session_snapshot_t *snap, uint32_t t);
void st_init(st_t *st, const st_config_t *config);
void st_enter(st_t *st);                    /* shown again: everything repainted, the panel's lights its */
/* MAIN: a panel event (ST_EV_*, the control's id, clicks or velocity). Returns 1 when the player asked to go back
 * to PERFORM (a short HOME). */
int st_ui(st_t *st, uint32_t kind, uint32_t id, int32_t arg);
/* MAIN: a note from MIDI (channel ignored): the live track plays it, and step entry takes it */
void st_midi_note(st_t *st, uint8_t key, uint8_t velocity);
/* MAIN. An SMK-37's pad 0..15 (notes 36..51 on channel 10; velocity 0: its release) and fader 0..3 (CC 70..73, 0..127) */
void st_pad(st_t *st, uint32_t pad, uint8_t velocity);
void st_fader(st_t *st, uint32_t fader, uint32_t value);
/* MAIN: the main loop's turn: the pump, the clock, the hold of SEL, the screen and the lights */
void st_draw(st_t *st, uint32_t full);
/* MAIN: leaving: live notes off, step entry and recording stopped */
void st_leave(st_t *st);
#endif
