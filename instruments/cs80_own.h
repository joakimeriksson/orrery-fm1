/* SPDX-License-Identifier: GPL-3.0-only */
/* The CS-80's sounds that are this project's own (CS-1's are cs80_sounds.h). Beside the panel: `body` as in cs80.h, and
 * `air`, sixteenths of a semitone the fixed 2.4 kHz roll-off is lifted by, and `reach`, semitones a full lean opens the
 * filters beyond CS-1's three octaves (such a sound also rests quieter than CS-1's -6 dB).
 *
 * The three CS ones are fitted by tools/cs80_match.py to a real CS-80's tone presets as recorded by mogigrumbles
 * (freesound.org, CC BY-NC 3.0): measured, nothing of the recordings is here. Velocity 127, no pressure, notes 45, 57
 * and 69 (and judged on 51, 64 and 75): harmonics over the first 1.5 s differ by 1.5 (2.5) dB for BRASS 2, 2.1 (2.6)
 * for STRING 1, 3.2 (5.8) for BRASS 3. What touch does to them, and how they die away, is ours: it is not recorded. */
#ifndef CS80_OWN_H
#define CS80_OWN_H
#include "cs80.h"
typedef struct { md_cs80_patch_t patch; uint8_t body, reach; int16_t air; } cs80_own_t;
#define CS80_OWN_NAME_LIST "BLADE LEAD","CS BRASS 2","CS BRASS 3","CS STRING 1","HER VOICE","STAGE PIANO",
static const cs80_own_t CS80_OWN[MD_CS80_OWN_SOUNDS]={
    /* BLADE LEAD: BRASS 2's attack and keyboard, twice and a few cents apart, dark under a resting finger. A full lean
     * opens it to a nearly bare sawtooth, as the lead of Blade Runner's main titles does where it was measured (its
     * harmonics at the open moments of the held notes; no note of it is here). The high-pass is held, so that the note
     * keeps its chest. It swells too, the second voice most:
     * two equal ones a few cents apart beat, and a dark note all but went away at each beat. */
    {.patch={
        .ch={{.feet=1,.wave=0,.sine=8,.vcf_lv=127,.level=118,.hp_cut=6,.hp_res=40,.lp_cut=48,.lp_res=34,.f_il=40,.f_al=74,.f_a=74,.f_d=96,.f_r=70,
              .v_a=50,.v_d=108,.v_s=112,.v_r=66,.it_brill=16,.it_level=40,.at_brill=127,.at_level=70},
             {.feet=1,.wave=0,.vcf_lv=127,.level=118,.hp_cut=6,.hp_res=40,.lp_cut=51,.lp_res=34,.f_il=40,.f_al=76,.f_a=76,.f_d=98,.f_r=70,
              .v_a=54,.v_d=108,.v_s=112,.v_r=68,.it_brill=16,.it_level=40,.at_brill=124,.at_level=122}},
        .lfo_spd=62,.brill=64,.reso=64,.volume=100,.detune=68,.porta=16,.at_vco=26,
        .cho_mode=0,.aat_delay=60,.aat_rise=100,.aat_level=80,.aat_fall=70,.mix=64,.vintage=40,
        .kb_bl=127,.kb_bh=44,.kb_ll=64,.kb_lh=60},
     .body=127,.reach=14,.air=400},
    {.patch={                                    /* BRASS 2 */
        .ch={{.feet=0,.wave=0,.sine=0,.hp_cut=10,.hp_res=100,.lp_cut=84,.lp_res=27,.vcf_lv=127,.level=118,
              .f_il=36,.f_al=83,.f_a=74,.f_d=93,.v_a=49,.v_d=108,.v_s=102,.f_r=60,.v_r=50,.at_brill=50}},
        .lfo_spd=62,.brill=64,.reso=64,.volume=100,.detune=64,.at_vco=20,.mix=0,.vintage=30,
        .aat_delay=60,.aat_rise=100,.aat_level=60,.aat_fall=70,
        .kb_bl=103,.kb_bh=33,.kb_ll=64,.kb_lh=64},
     .body=64,.air=167},
    {.patch={                                    /* BRASS 3 */
        .ch={{.feet=0,.wave=0,.sine=34,.hp_cut=0,.hp_res=16,.lp_cut=43,.lp_res=9,.vcf_lv=127,.level=118,
              .f_il=82,.f_al=118,.f_a=49,.f_d=88,.v_a=38,.v_d=110,.v_s=39,.f_r=60,.v_r=50,.at_brill=90}},
        .lfo_spd=62,.brill=64,.reso=64,.volume=100,.detune=64,.at_vco=20,.mix=0,.vintage=30,
        .aat_delay=60,.aat_rise=100,.aat_level=60,.aat_fall=70,
        .kb_bl=70,.kb_bh=90,.kb_ll=64,.kb_lh=64},
     .body=64,.air=292},
    {.patch={                                    /* STRING 1 */
        .ch={{.feet=0,.wave=0,.sine=2,.hp_cut=67,.hp_res=67,.lp_cut=126,.lp_res=30,.vcf_lv=127,.level=118,
              .f_il=73,.f_al=79,.f_a=65,.f_d=88,.v_a=87,.v_d=28,.v_s=101,.f_r=60,.v_r=50,.at_brill=30}},
        .lfo_spd=62,.brill=64,.reso=64,.volume=100,.detune=64,.at_vco=20,.mix=0,.vintage=30,
        .aat_delay=60,.aat_rise=100,.aat_level=60,.aat_fall=70,
        .kb_bl=85,.kb_bh=51,.kb_ll=64,.kb_lh=64},
     .body=64,.air=309},
    /* HER VOICE: a wordless singer. Two resonances that stay where they are whatever the note (near 800 and 1200 Hz, an
     * open "ah"), breath, a slow start, and a vibrato that comes with pressure or the automatic curve. Ours, by ear of
     * the spectrogram: no recording is behind it. */
    {.patch={
        .ch={{.feet=1,.wave=0,.sine=30,.noise=6,.vcf_lv=127,.level=118,.hp_cut=0,.hp_res=16,.lp_cut=66,.lp_res=88,.f_il=60,.f_al=66,.f_a=60,.f_d=80,.f_r=70,
              .v_a=62,.v_d=100,.v_s=118,.v_r=66,.it_brill=8,.it_level=40,.at_brill=26,.at_level=50},
             {.feet=1,.wave=0,.noise=10,.vcf_lv=127,.level=104,.hp_cut=62,.hp_res=60,.lp_cut=76,.lp_res=92,.f_il=60,.f_al=66,.f_a=62,.f_d=80,.f_r=70,
              .v_a=66,.v_d=100,.v_s=116,.v_r=64,.it_brill=8,.it_level=40,.at_brill=30,.at_level=70}},
        .lfo_spd=60,.brill=64,.reso=64,.volume=100,.detune=66,.porta=20,.at_vco=44,
        .cho_mode=0,.aat_delay=62,.aat_rise=92,.aat_level=84,.aat_fall=70,.mix=64,.vintage=50,
        .kb_bl=64,.kb_bh=64,.kb_ll=64,.kb_lh=60},
     .body=127,.reach=0,.air=200},
    /* STAGE PIANO: a body that rings and a hard, bright strike that is gone in a second; how hard the key is hit sets both the
     * level and the brightness, and a lean adds nothing, as on a piano. Ours: no recording is behind it. */
    {.patch={
        .ch={{.feet=1,.wave=0,.sine=40,.vcf_lv=127,.level=127,.hp_cut=0,.hp_res=16,.lp_cut=62,.lp_res=10,.f_il=64,.f_al=96,.f_a=0,.f_d=84,.f_r=70,
              .v_a=0,.v_d=112,.v_s=0,.v_r=52,.it_brill=84,.it_level=124},
             {.feet=1,.wave=1,.pw=100,.vcf_lv=127,.level=127,.hp_cut=30,.hp_res=16,.lp_cut=88,.lp_res=10,.f_il=64,.f_al=104,.f_a=0,.f_d=72,.f_r=70,
              .v_a=0,.v_d=96,.v_s=0,.v_r=50,.it_brill=112,.it_level=127}},
        .lfo_spd=62,.brill=64,.reso=64,.volume=127,.detune=65,.mix=64,.vintage=10,
        .aat_delay=60,.aat_rise=100,.aat_level=0,.aat_fall=70,
        .kb_bl=64,.kb_bh=56,.kb_ll=64,.kb_lh=62},
     .body=127,.reach=0,.air=300},
};
#endif
