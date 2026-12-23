/* SPDX-License-Identifier: GPL-3.0-only */
/* tools/project.py's deep check (M5-03, decision 014): a project image decoded as ORRERY decodes it, with the
 * module's own instruments and effects (module/orrery.c studio_env), so a backup that passes here is one STUDIO's
 * SEL + SAVE takes (the audio budget aside: that is the scene's, on the unit).
 *
 *   project_check FILE           decode FILE (exactly MD_PROJECT_BYTES): prints what it holds, exit 0; or why not, 1
 *   project_check --sample OUT   a valid project image (the module's band, a few steps, two sections) into OUT
 *
 * Built by tools/project.py with the host's cc from the sources it names. */
#include <stdio.h>
#include <string.h>
#include "core/project_codec.h"
#include "instruments/arp.h"
#include "instruments/electronic_fx.h"
#include "instruments/eminent.h"
#include "instruments/ensemble.h"
#include "instruments/harmonic.h"
#include "instruments/minipops.h"
#include "instruments/synthex.h"
#include "effects/effects.h"

static const md_instrument_desc_t *const items[] = {&MD_ARP2600, &MD_SYNTHEX, &MD_HARMONIC, &MD_EMINENT, &MD_ENSEMBLE,
                                                    &MD_MINIPOPS, &MD_ELECTRONIC_FX};
static const md_instrument_registry_t reg = {items, 7};
static const md_project_env_t env = {&reg, &MD_FX_REGISTRY};
static md_project_t P;
static uint8_t image[MD_PROJECT_BYTES + 1u];

static const char *why(int s)
{
    switch (s) {
    case MD_ERR_FORMAT: return "damaged: its frame, CRC or a reserved byte";
    case MD_ERR_VERSION: return "another schema (a newer ORRERY's)";
    case MD_ERR_NOT_FOUND: return "an instrument or effect this ORRERY does not have";
    case MD_ERR_RANGE: return "a value out of range";
    case MD_ERR_CAPACITY: return "more than the project holds";
    default: return "refused by the model";
    }
}
static const char *inst_name(uint32_t id)
{
    for (uint32_t i = 0; i < reg.count; i++) if (items[i]->processor.id == id) return items[i]->processor.name;
    return "?";
}
static int sample(const char *out)
{
    const uint32_t band[MD_TRACKS] = {MD_ARP2600.processor.id, MD_ARP2600.processor.id, MD_EMINENT.processor.id,
                                      MD_MINIPOPS.processor.id, MD_ELECTRONIC_FX.processor.id};
    if (md_project_init(&P, &env, band, 0)) return 1;
    memcpy(P.name, "BACKUP TEST", 12);
    P.bpm_q8 = 132u * 256u;
    for (uint32_t k = 0; k < 16u; k += 4u)
        P.bank.pattern[0][0].step[k] = (md_step_t){.payload = (uint16_t)(36u + k), .velocity = 100, .gate = 50, .probability = 100};
    P.song_count = 2;
    for (uint32_t i = 0; i < 2u; i++) {
        P.section[i].bars = (uint8_t)(2u + i);
        P.section[i].pattern[0] = (uint8_t)i;
    }
    if (md_project_validate(&P, &env)) return 1;
    if (md_project_encode(&P, &env, image)) return 1;
    FILE *f = fopen(out, "wb");
    if (!f) return 1;
    int bad = fwrite(image, 1, MD_PROJECT_BYTES, f) != MD_PROJECT_BYTES;
    return fclose(f) || bad;
}
int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--sample")) return sample(argv[2]);
    if (argc != 2) { fprintf(stderr, "project_check FILE | --sample OUT\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    size_t n = fread(image, 1, sizeof image, f);
    fclose(f);
    if (n != MD_PROJECT_BYTES) { printf("refused: %zu bytes, not %u\n", n, (unsigned)MD_PROJECT_BYTES); return 1; }
    int s = md_project_decode(image, (uint32_t)n, &env, &P);
    if (s) { printf("refused: %s (%d)\n", why(s), s); return 1; }
    char name[MD_PROJECT_NAME_BYTES + 1];
    memcpy(name, P.name, MD_PROJECT_NAME_BYTES);
    name[MD_PROJECT_NAME_BYTES] = 0;
    printf("ok: \"%s\", %u BPM, %u sections%s, %u locks\n", name, (unsigned)(P.bpm_q8 / 256u), (unsigned)P.song_count,
           P.loop ? " (looping)" : "", (unsigned)P.bank.lock_count);
    for (uint32_t t = 0; t < MD_TRACKS; t++) {
        uint32_t notes = 0;
        for (uint32_t p = 0; p < MD_PATTERNS_PER_TRACK; p++)
            for (uint32_t k = 0; k < P.bank.pattern[t][p].meta.length; k++) notes += P.bank.pattern[t][p].step[k].gate != 0;
        printf("  track %u: %s, %u steps with notes\n", (unsigned)t + 1u, inst_name(P.track[t].instrument), (unsigned)notes);
    }
    return 0;
}
