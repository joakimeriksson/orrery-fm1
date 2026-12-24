/* SPDX-License-Identifier: GPL-3.0-only */
/* NIGHT FALL. Eight string voicings over a sustained low E. No melody.
 * Each unit is an eighth note. The first four beats are the count-in. */
typedef struct { uint8_t at, keys[4]; const char *label; } nf_chord_t;
static const nf_chord_t nf_chords[] = {
    { 0, {40,47,54,55}, "Em9"},
    {16, {40,48,55,59}, "Cmaj7/E"},
    {28, {40,45,48,54}, "Am6/E"},
    {40, {40,47,52,55}, "Em"},
    {56, {45,50,54,57}, "D/E"},
    {68, {43,48,52,55}, "C/E"},
    {80, {45,48,52,55}, "Am7/E"},
    {92, {40,47,52,57}, "Esus4"}
};
enum { NF_COUNT = sizeof nf_chords / sizeof nf_chords[0], NF_LENGTH = 104,
       NF_TOKEN = SKY_TOKEN + 4096 };
static volatile uint32_t nf_tick;       /* published by audio for the screen */
static uint32_t nf_phase, nf_index, nf_active;

static void nf_notes(uint32_t on, uint32_t bass_too)
{
    for (uint32_t i = 0; i < (bass_too ? 5u : 4u); i++) {
        md_event_t e = {.kind = on ? MD_EVENT_NOTE_ON : MD_EVENT_NOTE_OFF,
                        .source = MD_SOURCE_PANEL, .token = NF_TOKEN + i};
        if (on) {
            e.data.note.key = i == 4 ? 28 : nf_chords[nf_index].keys[i];
            e.data.note.velocity = (uint8_t)(i == 4 ? 80 : 69 - 4*i);
        }
        give(i == 4 ? TO_DRONE : TO_STRINGS, &e);
    }
}
static void nf_render(uint32_t n)
{
    if (!accompany || scene != NIGHT_FALL) {
        if (nf_active) nf_notes(0, 1);
        nf_active = nf_phase = nf_tick = nf_index = 0;
        return;
    }
    if (!nf_active) {
        nf_notes(1, 1);
        nf_active = 1;
    }
    nf_phase += n * (uint32_t)tempo;
    if (nf_phase < MD_SAMPLE_RATE * 30u) return;
    nf_phase -= MD_SAMPLE_RATE * 30u;
    uint32_t next = (nf_tick + 1u) % NF_LENGTH;
    uint32_t index = (nf_index + 1u) % NF_COUNT;
    if (next == nf_chords[index].at) {
        nf_notes(0, 0);
        nf_index = index;
        nf_notes(1, 0);
    }
    nf_tick = next;
}
static const char *nf_hint(void)
{
    static const char *const count[] = {"READY  4", "READY  3", "READY  2", "READY  1"};
    uint32_t t = nf_tick;
    if (!accompany) return "NIGHT FALL  PLAY";
    if (t < 8) return count[t/2];
    if (t >= 92 && t < 100) return "REC  FALL";
    uint32_t i = NF_COUNT - 1;
    while (i && t < nf_chords[i].at) i--;
    return nf_chords[i].label;
}
