/* SPDX-License-Identifier: GPL-3.0-only */
/* ORRERY itself (module/orrery.c, included below) played offline on the Mac: a host of the module's own table
 * with a clock that follows the audio, so a setup can be heard and measured in a second, without Docker or the
 * emulator. The module's main loop (draw) runs between 64-frame blocks; everything renders on one core.
 *
 *   render_setups SETUP SECONDS OUT.wav [PART] [SCRIPT]
 *
 * SETUP 0.. (the PRESETS turns from the first), PART -1 everyone or 0 bass 1 lead 2 strings 3 drums 4 the effects box
 * alone (the others muted with the SMK-37's mute pads). SCRIPT: "ms:event,..." before PLAY at 500 ms and after:
 * bN / bN^ a button down / up, eN:clicks an encoder, kN / kN^ a note key, mHHHHHH a MIDI message (hex). Without one
 * the setup just plays. Prints the peak and the RMS; the screen's text goes to stderr with -v as the last argument.
 * ORRERY_BANK=file gives the module that file as its saved setups, ORRERY_BANK_OUT=file takes what SAVE writes;
 * ORRERY_SEQS / ORRERY_SEQS_OUT the same for the sequences' bank, ORRERY_RECORD / ORRERY_RECORD_OUT for the settings
 * record (written two seconds after a change). ORRERY_BOARD=smk37: the host is an SMK-37 (the module is told the
 * board and asked the note of its first key; its own buttons are b14 .. b17, its outer keys, pads, faders and wheels
 * MIDI messages).
 * Build and run: tools/listen.py (which also measures the parts against each other). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hb_module.h"
#undef HB_DESC
#define HB_DESC const hb_module_t orrery_module
#include "module/orrery.c"

#define SR 44100u
static uint64_t frames_done;
static int verbose;
static uint32_t h_ms(void) { return (uint32_t)(frames_done * 1000u / SR); }
static uint32_t h_ticks(void) { return (uint32_t)(frames_done * 544u); }
static void h_log(const char *s) { if (verbose) fprintf(stderr, "log: %s\n", s); }
static void h_log_u32(const char *s, uint32_t v) { if (verbose) fprintf(stderr, "log: %s %08x\n", s, v); }
static void h_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void h_text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t center)
{
    (void)w; (void)big; (void)fg; (void)center;
    if (verbose > 1) fprintf(stderr, "%6u text %3d,%3d %s\n", h_ms(), (int)x, (int)y, s);
}
static void h_led(uint32_t id, uint32_t on) { if (verbose > 1) fprintf(stderr, "%6u led %u %u\n", h_ms(), (unsigned)id, (unsigned)on); }
static void h_key_base(uint32_t n) { if (verbose > 1) fprintf(stderr, "%6u key_base %u\n", h_ms(), (unsigned)n); }
static uint32_t h_rand(void) { static uint32_t r = 1; r = r * 1664525u + 1013904223u; return r; }
/* the settings record: none, unless ORRERY_RECORD names a file (given only at the length it was saved with, as the
 * dock does); a save goes to ORRERY_RECORD_OUT when that is set */
static int h_load(void *p, uint32_t n)
{
    const char *name = getenv("ORRERY_RECORD");
    static uint8_t rec[240];
    FILE *f = name ? fopen(name, "rb") : 0;
    size_t got;
    if (!f) return 1;
    got = fread(rec, 1, sizeof rec, f);
    fclose(f);
    if (got != n) return 1;
    memcpy(p, rec, n);
    return 0;
}
static void h_save(const void *p, uint32_t n)
{
    const char *name = getenv("ORRERY_RECORD_OUT");
    FILE *f = name ? fopen(name, "wb") : 0;
    if (f) { fwrite(p, 1, n, f); fclose(f); }
}
/* the setups' bank: none, unless ORRERY_BANK names a file (read as the dock does: its length, or -1 when it is longer
 * than asked for); a save goes to ORRERY_BANK_OUT when that is set */
static int h_bank_load_n(uint32_t i, void *p, uint32_t n)
{
    const char *name = getenv(i == 1u ? "ORRERY_BANK" : "ORRERY_SEQS");
    static uint8_t bank[8176];
    FILE *f = name && (i == 1u || i == 2u) ? fopen(name, "rb") : 0;
    size_t got;
    if (!f) return -1;
    got = fread(bank, 1, sizeof bank, f);
    fclose(f);
    if (!got || got > n) return -1;
    memcpy(p, bank, got);
    return (int)got;
}
static int h_bank_save_n(uint32_t i, const void *p, uint32_t n)
{
    const char *name = getenv(i == 1u ? "ORRERY_BANK_OUT" : "ORRERY_SEQS_OUT");
    FILE *f = name && (i == 1u || i == 2u) ? fopen(name, "wb") : 0;
    if (f) { fwrite(p, 1, n, f); fclose(f); }
    return (int)n;
}

/* A host-side MODULE transfer, including a duplicate chunk and commit to model lost replies. */
static int send_scene_file(const char *path)
{
    uint8_t bytes[SCENE_FILE_SIZE + 1u], frame[5 + 96];
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return -1;
    size_t count = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    uint8_t begin[9] = {HB_FILE_BEGIN, (uint8_t)count, (uint8_t)(count >> 8)};
    int status = orrery_module.data(begin, sizeof begin);
    for (size_t at = 0; !status && at < count;) {
        size_t n = count - at < sizeof frame - 5u ? count - at : sizeof frame - 5u;
        frame[0] = HB_FILE_DATA;
        frame[1] = (uint8_t)at;
        frame[2] = (uint8_t)(at >> 8);
        frame[3] = frame[4] = 0;
        memcpy(frame + 5, bytes + at, n);
        status = orrery_module.data(frame, (uint32_t)(n + 5u));
        if (!status) status = orrery_module.data(frame, (uint32_t)(n + 5u));
        at += n;
    }
    uint8_t end = HB_FILE_END;
    if (!status) status = orrery_module.data(&end, 1);
    return status ? status : orrery_module.data(&end, 1);
}

static void event(const char *e)
{
    int up = e[strlen(e) - 1] == '^';
    if (e[0] == 'b') orrery_module.ui((up ? HB_EV_BTN_UP : HB_EV_BTN_DOWN) | (uint32_t)atoi(e + 1), 0);
    else if (e[0] == 'k') orrery_module.ui((up ? HB_EV_KEY_UP : HB_EV_KEY_DOWN) | (uint32_t)atoi(e + 1), up ? 0 : 100);
    else if (e[0] == 'e') { const char *c = strchr(e, ':'); orrery_module.ui(HB_EV_ENC | (uint32_t)atoi(e + 1), c ? atoi(c + 1) : 1); }
    else if (e[0] == 'm') { uint32_t v = (uint32_t)strtoul(e + 1, 0, 16); orrery_module.midi(v >> 16 & 255u, v >> 8 & 255u, v & 255u); }
    else if (!strcmp(e, "import")) fprintf(stderr, "scene import: %d\n", send_scene_file(getenv("ORRERY_SCENE")));
}
/* ORRERY_DUMP=ms,ms,... (up to eight): the session's settings at those times on stdout, after "DUMP ms": every
 * base parameter, the mixer, bypasses, returns and the bound instruments (tests/integration/studio_native.py
 * compares a STUDIO round trip with one without edits) */
static void dump_state(uint32_t ms)
{
    uint32_t s, i, t;
    printf("DUMP %u\n", ms);
    for (s = 0; s < MD_SESSION_SLOTS; s++) {
        printf("base %u:", s);
        for (i = 0; i < MD_SESSION_MAX_PARAMS; i++) printf(" %d", (int)S.base[s][i]);
        printf("\n");
    }
    for (t = 0; t < MD_TRACKS; t++) {
        printf("mix %u:", t);
        for (i = 0; i < MD_MIX_TRACK_PARAM_COUNT; i++) printf(" %d", (int)S.mix_base[t][i]);
        printf(" | bypass %u %u | %s\n", S.mixer.track[t].insert[0].bypass, S.mixer.track[t].insert[1].bypass,
               S.instrument[t] ? S.instrument[t]->desc->processor.name : "-");
    }
    printf("master bypass %u returns %d %d\n", S.mixer.master.bypass, (int)S.mixer.return_level[0], (int)S.mixer.return_level[1]);
    {   /* what plays, and in STUDIO the project it edits: the song, its sections, every pattern's steps */
        md_session_snapshot_t n;
        (void)md_session_snapshot(&S, &n);
        printf("play bpm %u running %u bar %u song %u current %u next %u bar %u/%u ends %u patterns", n.bpm_q8 / 256u, n.running,
               n.position.quarter / 4u, n.song_playing, n.song_current, n.song_next, n.song_bar, n.song_bars, n.song_ends);
        for (t = 0; t < MD_TRACKS; t++) printf(" %u", n.pattern[t]);
        printf(" mutes %u solos %u\n", n.mute_mask, n.solo_mask);
    }
    if (studio_mode == STU_ON) {
        const md_project_t *p = md_edit_project(&studio_ed);
        printf("studio page %u track %u rec %u entry %u undo %u\n", studio.page, studio.track, studio.rec, studio.entry,
               md_edit_can_undo(&studio_ed));
        printf("song %u loop %u\n", p->song_count, p->loop);
        for (i = 0; i < p->song_count; i++)
            printf("section %u: %u %u %u %u bars %u transpose %d mutes %u\n", i, p->section[i].pattern[0], p->section[i].pattern[1],
                   p->section[i].pattern[2], p->section[i].pattern[3], p->section[i].bars, p->section[i].transpose, p->section[i].mute_mask);
        for (t = 0; t < MD_TRACKS; t++)
            for (s = 0; s < MD_PATTERNS_PER_TRACK; s++) {
                const md_seq_pattern_t *q = &p->bank.pattern[t][s];
                printf("pattern %u %u: mode %u length %u division %u swing %u transpose %d |", t, s, q->meta.mode, q->meta.length,
                       q->meta.division, q->meta.swing, q->meta.transpose);
                for (i = 0; i < q->meta.length; i++)
                    if (q->step[i].gate) printf(" %u:%u/%u/%u", i, q->step[i].payload, q->step[i].gate, q->step[i].flags);
                printf("\n");
            }
        printf("locks %u\n", p->bank.lock_count);
    }
    printf("END\n");
    fflush(stdout);
}
static void dump_at(uint32_t now)
{
    static const char *spec;
    static uint8_t done[8], read;
    uint32_t idx = 0;
    if (!read) { spec = getenv("ORRERY_DUMP"); read = 1; }
    for (const char *p = spec; p && *p && idx < 8u; idx++) {
        uint32_t ms = (uint32_t)strtoul(p, (char **)&p, 10);
        if (*p == ',') p++;
        if (!done[idx] && now >= ms) { done[idx] = 1; dump_state(ms); }
    }
}
int main(int argc, char **argv)
{
    static hb_host_t host;
    static int32_t block[2 * 64];
    static struct { uint32_t ms; char e[24]; } script[1024];
    uint32_t n_script = 0, at = 0, setup, seconds, k, started = 0;
    int part;
    int16_t *pcm;
    double sum = 0;
    int32_t peak = 0;
    FILE *f;
    if (argc < 4) { fprintf(stderr, "render_setups SETUP SECONDS OUT.wav [PART] [SCRIPT] [-v]\n"); return 2; }
    setup = (uint32_t)atoi(argv[1]); seconds = (uint32_t)atoi(argv[2]); part = argc > 4 ? atoi(argv[4]) : -1;
    for (k = 1; k < (uint32_t)argc; k++) if (!strcmp(argv[k], "-v")) verbose = 1; else if (!strcmp(argv[k], "-vv")) verbose = 2;
    if (argc > 5 && argv[5][0] != '-') {
        char *s = argv[5], *tok;
        for (tok = strtok(s, ","); tok && n_script < 1024u; tok = strtok(0, ",")) {
            char *c = strchr(tok, ':');
            if (!c) continue;
            script[n_script].ms = (uint32_t)atoi(tok);
            snprintf(script[n_script].e, sizeof script[n_script].e, "%s", c + 1);
            n_script++;
        }
    }
    host.abi = HB_ABI;
    host.size = (uint32_t)__builtin_offsetof(hb_host_t, c1_run);   /* a host before the second core and the room */
    host.ms = h_ms; host.ticks = h_ticks; host.log = h_log; host.log_u32 = h_log_u32; host.fill = h_fill; host.text = h_text;
    host.led = h_led; host.rand = h_rand; host.load = h_load; host.save = h_save;
    host.bank_load_n = h_bank_load_n; host.bank_save_n = h_bank_save_n;
    if (getenv("ORRERY_BOARD") && !strcmp(getenv("ORRERY_BOARD"), "smk37")) {   /* (no second core: its calls stay 0) */
        host.size = (uint32_t)sizeof host;
        host.board = HB_BOARD_SMK37;
        host.key_base = h_key_base;
    }
    if (orrery_module.init(&host)) { fprintf(stderr, "init failed\n"); return 1; }
    pcm = malloc(sizeof(int16_t) * 2u * SR * seconds);
    if (!pcm) return 1;
    orrery_module.draw(1);
    if (setup) orrery_module.ui(HB_EV_ENC | HB_ENC_PRESETS, (int32_t)setup);
    for (frames_done = 0; frames_done < (uint64_t)SR * seconds; frames_done += 64u) {
        uint32_t now = h_ms();
        if (!started && now >= 300u) {            /* the setup is sent: the mutes, then PLAY at half a second */
            for (k = 0; part >= 0 && k < 5u; k++) if ((int)k != part) orrery_module.midi(0x99, 36u + k, 100);
            started = 1;
        }
        if (started == 1 && now >= 500u) { if (!n_script || script[0].ms >= 500u) event("b12"); started = 2; }
        while (at < n_script && script[at].ms <= now) event(script[at++].e);
        dump_at(now);
        orrery_module.draw(0);
        memset(block, 0, sizeof block);
        orrery_module.render(block, 64);
        for (k = 0; k < 128u; k++) {
            int32_t v = block[k];
            if ((v < 0 ? -v : v) > peak) peak = v < 0 ? -v : v;
            sum += (double)v * v;
            pcm[frames_done * 2u + k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    f = fopen(argv[3], "wb");
    if (!f) return 1;
    {
        uint32_t bytes = 4u * SR * seconds, h[11] = {0x46464952u, 36u + bytes, 0x45564157u, 0x20746d66u, 16u, 0x00020001u, SR, SR * 4u,
                                                     0x00100004u, 0x61746164u, bytes};
        fwrite(h, 4, 11, f);
        fwrite(pcm, 2, 2u * SR * seconds, f);
    }
    fclose(f);
    {
        double rms = 0;
        uint64_t n = (uint64_t)SR * seconds * 2u;
        rms = n ? sum / (double)n : 0;
        printf("setup %u %s part %d: peak %d rms2 %.0f clipped %u\n", setup, SETUP_NAME, part, (int)peak, rms,
               (unsigned)(snap.meters.clipped != 0));
    }
    return 0;
}
