/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MD_SONG_H
#define MD_SONG_H
/* Song sections over the sequencer (PLAN.md, songs; decision 009).
 *
 * A song is up to 32 sections. A section names, for each of the first four tracks (MD_PROJECT_TRACKS), a pattern
 * (it starts from its first step at the section's first bar), MD_PATTERN_HOLD (the track goes on as it was:
 * its pattern, its phase, its notes, and resting if it rested) or MD_PATTERN_REST (its sequenced notes are
 * released and it is silent); it lasts 1..64 bars of 4/4, whatever its patterns' lengths and divisions; its
 * transpose moves every pitched step of the four tracks; its mute mask silences tracks while they keep their
 * phase. The fifth track is not in a v1 section: it holds through the whole song. A HOLD with nothing before it
 * plays the pattern the track had selected when the song started, from the song's first bar.
 *
 * At its end the song loops to its first section, or stops: every track is silenced at the last bar line and
 * md_song_block reports MD_SONG_ENDED once (the caller stops the transport).
 *
 * The song asks the sequencer for each change at its exact position (md_seq_change), so a section's first step
 * lands on its bar line however the blocks fall. md_song_start reconstructs every track as if the song had been
 * played from its first bar (pass 0): pattern, step, visits (so probability and swing parity agree), the next
 * step's position and the lock of the step it is inside. Nothing is replayed and no audio is rendered for it.
 *
 * Audio context, like the sequencer: md_song_block before md_seq_begin, in the same thread. The section table is
 * immutable while the song uses it. No allocation, host calls or 64-bit division. */
#include "module/seq.h"

#define MD_UNITS_PER_BAR (4u * MD_UNITS_PER_QUARTER)
#define MD_SONG_NONE 0xffu   /* no section: the song's end when it does not loop */
enum { MD_SONG_ENDED = 1u << 0, MD_SONG_ADVANCED = 1u << 1 };

typedef struct {
    const md_section_t *section;
    const uint8_t *tag;               /* each section's tag (md_song_retable), or NULL: found by its place */
    md_position_t origin;             /* the transport position of the song's first bar, a bar line */
    md_position_t boundary;           /* where `next` starts */
    uint32_t start_bar, next_bar;     /* bars from origin: where `current` started, where `next` starts */
    uint32_t end_bar;                 /* where `current` ends, as it was when it started (an edit to its bars
                                       * while it plays is heard the next time round; a launch at its end uses this) */
    uint8_t count, loop, current, next;
    uint8_t initial[MD_TRACKS];       /* the patterns selected when the song started (HOLD with nothing before) */
    uint8_t rest, next_rest;          /* bit t: track t rests in the current section, in the next */
    uint8_t playing, ended, launched; /* launched: `next` was asked for, not the song's order */
    uint8_t request;                  /* a launch waiting for the line at the clock to be made, or MD_SONG_NONE */
    uint32_t request_bar;             /* its line (bars from origin), or 0: the end of the section it is in */
} md_song_t;

/* Check a table of count (1..32) sections as a project's are checked; the song is stopped. */
int md_song_init(md_song_t *, const md_section_t *sections, uint8_t count, uint8_t loop);
uint32_t md_song_bars(const md_song_t *);                            /* all its sections' bars */
uint32_t md_song_section_bar(const md_song_t *, uint8_t section);   /* the bar a section starts at in pass 0 */

/* Stopped: start the sequencer at transport position `at` (md_seq_start) and place every track where the song
 * has it `bar` bars and `unit` units (0..MD_UNITS_PER_BAR-1) into `section`, then ask for the next section's
 * change. `selected` is each track's selected pattern (the project's, not what a song left playing): a HOLD with
 * nothing before it plays it from the first bar, so a start is the same however often the song has played. The
 * song's first bar must fall on a bar line of the transport (at minus the song position). The caller starts its
 * transport at `at` too. */
int md_song_start(md_song_t *, md_seq_t *, md_position_t at, uint8_t section, uint32_t bar, uint32_t unit,
                  const uint8_t selected[MD_TRACKS]);
/* Running, before md_seq_begin of each block: when the clock is past the boundary (the sequencer has made its
 * change: a line at this block's start is made in this block), the next section is the current one and the one
 * after it, or a waiting launch, is asked for. Returns MD_SONG_ADVANCED / MD_SONG_ENDED bits, or a negative error
 * (the sequencer refused a change: the song stops). */
int md_song_block(md_song_t *, md_seq_t *, const md_transport_t *clock);
/* Running: play `section` next, from the next bar line after the clock (at_bar 1) or when the section playing
 * ends (0). A second request replaces the first. Asked at a boundary whose change the sequencer has not yet made
 * (the clock is on it), it waits for md_song_block and then counts from the section that line starts. Stopped:
 * MD_ERR_STATE (start it there instead). */
int md_song_launch(md_song_t *, md_seq_t *, const md_transport_t *clock, uint8_t section, uint32_t at_bar);
/* The song is switched off: nothing more is asked for, a change already asked for is withdrawn, and the tracks
 * lose the song's silence and transpose (md_seq_song_off). A transport stop and continue need nothing from the
 * song: its waiting change stays with the sequencer and is made when the clock gets there. */
int md_song_stop(md_song_t *, md_seq_t *);
/* A new table (checked as md_song_init does) for a song that may be playing: the section playing goes on to the end
 * it was given, and what follows it is the new table's (a launch asked for stays if its section is still in it). A
 * table with fewer sections than the one playing's index: the last section is taken as the one playing. Running,
 * call it after md_song_block and before md_seq_begin (the line in hand is not made yet). */
int md_song_retable(md_song_t *, md_seq_t *, const md_section_t *sections, const uint8_t *tags, uint8_t count,
                    uint8_t loop);
#endif
