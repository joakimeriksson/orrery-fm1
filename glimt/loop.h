/* SPDX-License-Identifier: GPL-3.0-only */
/* PLAY: a scene goes round its own chords (NIGHT FALL has a clock of its own, night_fall.h). All in the audio interrupt, on
 * the sixteenths of play_scene(), so that a chord and the line that follows it change together. A scene that starts QUIET
 * goes on to BUILD and to FULL by itself, a part each time round, until SEQ is pressed. */
enum { LOOP_TOKEN = NF_TOKEN + 16 };
static uint32_t loop_on, loop_seen, loop_i, loop_left, loop_drone;
static volatile uint32_t part_hand;              /* SEQ has been pressed: the parts are the player's */
static void loop_note(uint32_t to, uint32_t token, uint32_t key, uint32_t velocity)   /* velocity 0: its end */
{
    md_event_t e = {.kind = velocity ? MD_EVENT_NOTE_ON : MD_EVENT_NOTE_OFF, .source = MD_SOURCE_PANEL, .token = token};
    if (velocity) { e.data.note.key = (uint8_t)key; e.data.note.velocity = (uint8_t)velocity; }
    give(to, &e);
}
static void loop_bass(uint32_t want)             /* 0 none, 1 the drone, 2 a held bass: the root and its octave */
{
    uint32_t key = (uint32_t)root + (SCENES[scene].held ? 12u : 0u);
    if (loop_drone) loop_note(TO_DRONE, DRONE_TOKEN, 0, 0);
    if (loop_drone == 2u) loop_note(TO_DRONE, OCTAVE_TOKEN, 0, 0);
    if (want) loop_note(TO_DRONE, DRONE_TOKEN, key, 80);
    if (want == 2u) loop_note(TO_DRONE, OCTAVE_TOKEN, key + 12u, 80);
    loop_drone = want;
}
static uint32_t loop_wants(void) { return SCENES[scene].held ? 2u : !has[LOW]; }
static void loop_chord(uint32_t i)
{
    uint32_t m = 0, low;
    int32_t was = root;
    if (i >= CHORDS || !live.ch[i].beats) i = 0;
    for (uint32_t k = 0; k < 4u; k++) loop_note(TO_STRINGS, LOOP_TOKEN + k, 0, 0);
    for (uint32_t k = 0; k < 4u; k++) {
        uint32_t key = live.ch[i].key[k];
        if (!key) continue;
        loop_note(TO_STRINGS, LOOP_TOKEN + k, key, 82);
        tones[m++] = (uint8_t)key;
    }
    if (!m) tones[m++] = 45;                     /* (taken away this moment: the bass goes on) */
    tone_n = (uint8_t)m;
    for (low = tones[0]; low >= 40u; low -= 12u) {}
    while (low < 28u) low += 12u;
    root = (int32_t)low;
    if (root != was || loop_drone != loop_wants()) loop_bass(loop_wants());
    loop_i = i;
    loop_at = i + 1u;
    loop_left = 4u * (live.ch[i].beats ? live.ch[i].beats : 1u);
}
static void loop_move(void)                      /* every block: starts, stops */
{
    uint32_t want = accompany && scene != NIGHT_FALL && scene != SONG;
    if (loop_on && (!want || loop_seen != loop_ask)) {
        for (uint32_t k = 0; k < 4u; k++) loop_note(TO_STRINGS, LOOP_TOKEN + k, 0, 0);
        loop_bass(0);
        root = -1;
        loop_on = loop_at = 0;
    }
    if (want && !loop_on) {
        loop_on = 1;
        loop_seen = loop_ask;
        loop_chord(0);
        step = 0; again = 0;
        step_at = MD_SAMPLE_RATE * 15u;
    }
}
static void loop_step(void)                      /* a sixteenth begins */
{
    if (!loop_left) {
        uint32_t i = loop_i + 1u;
        if (i >= CHORDS || !live.ch[i].beats) {
            i = 0;
            if (SCENES[scene].start && !part_hand && part_ask < FULL) part_ask++;
        }
        loop_chord(i);
    } else if (loop_drone != loop_wants()) loop_bass(loop_wants());   /* (the line was just written, or cleared) */
    loop_left--;
}
