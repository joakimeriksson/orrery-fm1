/* SPDX-License-Identifier: GPL-3.0-only */
/* The CS-80 voice, from CS-1's cs1_voice.h (twochannels, GPL-3.0-only): its arithmetic and tables are engines/cs1_dsp.h
 * and cs1_tables.h as they are; the voice is written again as an instance with its inner loop in passes (a small
 * buffer through one stage at a time: this compiler has sixteen registers and keeps the rest on the stack).
 *
 * Time is counted here, not in the host's blocks: a block of 256 frames, eight ticks of 32. Whatever spans the frames
 * are asked for in, the same comes out. A note starts at the next tick (0.7 ms at most), and with it a step of what
 * otherwise moves once a block. */
#include "cs80.h"
#include "cs80_sounds.h"
#include "cs80_own.h"
#include "core/hot.h"
/* (CS-1's helpers are plain static inline: the compiler may leave one out of line, in the flash, where MD_HOT code
 * cannot call it) */
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define inline inline __attribute__((always_inline))
#include "engines/cs1_dsp.h"
#undef inline
#ifdef __clang__
#pragma clang diagnostic pop
#endif
_Static_assert(CS80_SOUND_COUNT==MD_CS80_CS1_SOUNDS && CS80_PATCH_BYTES==sizeof(md_cs80_patch_t),"the table is the sounds");
_Static_assert(MD_CS80_TICK==CTL,"CS-1's tables are for its control tick");
enum { WAVE_SAW, WAVE_PULSE };
enum { CHORUS_OFF, CHORUS_CHORUS, CHORUS_TREMOLO, CHORUS_FLANGE };
static const uint32_t rates[]={MD_SAMPLE_RATE};
static const char *const OFF_ON[]={"OFF","ON"};
static const char *const NAMES[MD_CS80_SOUNDS]={CS80_NAME_LIST CS80_OWN_NAME_LIST};
static const md_param_desc_t params[]={
    {.id=MD_CS80_SOUND,.flags=MD_PARAM_ENUM,.name="SOUND",.min=0,.max=MD_CS80_SOUNDS-1,.initial=0,
     .unit=MD_UNIT_INTEGER,.labels=NAMES,.label_count=MD_CS80_SOUNDS},
    {.id=MD_CS80_LEVEL,.flags=MD_PARAM_AUTOMATABLE,.name="LEVEL",.min=0,.max=200,.initial=100,.unit=MD_UNIT_PERCENT},
    {.id=MD_CS80_BRILLIANCE,.flags=MD_PARAM_AUTOMATABLE,.name="BRILL",.min=0,.max=127,.initial=60,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_RESONANCE,.flags=MD_PARAM_AUTOMATABLE,.name="RESO",.min=0,.max=127,.initial=70,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_GLIDE,.flags=MD_PARAM_AUTOMATABLE,.name="GLIDE",.min=0,.max=127,.initial=18,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_AUTO,.flags=MD_PARAM_ENUM,.name="AUTO AT",.min=0,.max=1,.initial=1,.unit=MD_UNIT_BOOLEAN,
     .labels=OFF_ON,.label_count=2},
    {.id=MD_CS80_VOICE_COUNT,.flags=0,.name="VOICES",.min=1,.max=MD_CS80_VOICES,.initial=MD_CS80_VOICES,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_TOUCH,.flags=MD_PARAM_AUTOMATABLE,.name="TOUCH",.min=0,.max=200,.initial=100,.unit=MD_UNIT_PERCENT},
    {.id=MD_CS80_VIBRATO,.flags=MD_PARAM_AUTOMATABLE,.name="VIBRATO",.min=0,.max=127,.initial=30,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_TOUCH_BRILL,.flags=MD_PARAM_AUTOMATABLE,.name="AT BRILL",.min=0,.max=127,.initial=0,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_BODY,.flags=MD_PARAM_AUTOMATABLE,.name="BODY",.min=0,.max=127,.initial=0,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_RIBBON,.flags=MD_PARAM_AUTOMATABLE,.name="RIBBON",.min=-MD_CS80_RIBBON_MAX,.max=MD_CS80_RIBBON_MAX,
     .initial=0,.unit=MD_UNIT_INTEGER},
    {.id=MD_CS80_SMOOTH,.flags=MD_PARAM_ENUM,.name="SMOOTH",.min=0,.max=1,.initial=0,.unit=MD_UNIT_BOOLEAN,
     .labels=OFF_ON,.label_count=2}
};
#define PARAMS (sizeof params/sizeof params[0])
_Static_assert(PARAMS==MD_CS80_SMOOTH && MD_CS80_SETTINGS_BYTES==MD_CS80_BODY,"the wire is the parameters before the ribbon");
const char *md_cs80_name(uint32_t sound){return sound<MD_CS80_SOUNDS ? NAMES[sound] : "";}

/* ---- settings */
/* TONE at CS-1's 100: the fixed roll-off, 2.4 kHz. Ours may lift it, and so does OPEN: it would hide what opens */
static void tone_set(md_cs80_state_t *s)
{
    int32_t air=s->air,lift=(int32_t)s->touch_brill*200/127;
    svf_t c;
    svf_coef(&c,135*16-600+(air>lift ? air : lift),4551);
    s->tone.a1=c.a1;s->tone.a2=c.a2;s->tone.a3=c.a3;s->tone.k=c.k;
}
void md_cs80_sound(uint32_t sound,md_cs80_sound_t *to)
{
    if(sound>=MD_CS80_SOUNDS)sound=0;
    if(sound>=MD_CS80_CS1_SOUNDS){*to=CS80_OWN[sound-MD_CS80_CS1_SOUNDS];return;}
    memcpy(&to->patch,CS80_SOUNDS[sound],sizeof to->patch);
    to->body=to->reach=0;to->air=0;
}
static void sound_put(md_cs80_state_t *s,const md_cs80_sound_t *from)
{
    s->patch=from->patch;s->body=from->body;s->reach=from->reach;s->air=from->air;
    tone_set(s);
}
static int32_t panel_knob(const md_cs80_state_t *s,uint32_t i)   /* panel_now's: where it goes */
{
    const md_cs80_chan_patch_t *h=&s->patch.ch[i>>2];
    uint32_t k=i&3u;
    return (k==0u ? h->hp_cut : k==1u ? h->hp_res : k==2u ? h->lp_cut : h->lp_res)*256;
}
static void panel_jump(md_cs80_state_t *s){for(uint32_t i=0;i<8u;i++)s->panel_now[i]=panel_knob(s,i);}
void md_cs80_sound_set(md_cs80_state_t *s,const md_cs80_sound_t *from)
{
    if(s->jumped){                               /* SOUND only led here: on from what is heard */
        for(uint32_t i=0;i<8u;i++)s->panel_now[i]=s->panel_was[i];
        s->brill_now=s->panel_was[8];s->reso_now=s->panel_was[9];
        s->jumped=0;
    }
    s->own=1;
    sound_put(s,from);
}
static void sound_load(md_cs80_state_t *s,uint32_t sound)
{
    md_cs80_sound_t t;
    md_cs80_sound(sound,&t);
    s->sound=(uint8_t)sound;
    if(!s->jumped){
        for(uint32_t i=0;i<8u;i++)s->panel_was[i]=s->panel_now[i];
        s->panel_was[8]=s->brill_now;s->panel_was[9]=s->reso_now;
    }
    s->jumped=1;s->own=0;
    s->brill_now=t.patch.brill*256;s->reso_now=t.patch.reso*256;
    sound_put(s,&t);
    panel_jump(s);
}
static void voices_set(md_cs80_state_t *s,uint32_t n)
{
    s->voices=(uint8_t)n;
    for(uint32_t i=n;i<MD_CS80_VOICES;i++){s->voice[i].gate=0;s->voice[i].token=0;}   /* those over it are let go */
}
static void param_set(md_cs80_state_t *s,uint32_t id,int32_t v)
{
    switch(id){
    case MD_CS80_SOUND:sound_load(s,(uint32_t)v);break;      /* what sounds goes on in the new sound, as on CS-1 */
    case MD_CS80_LEVEL:s->level=(uint8_t)v;break;
    case MD_CS80_BRILLIANCE:s->patch.brill=(uint8_t)v;break;
    case MD_CS80_RESONANCE:s->patch.reso=(uint8_t)v;break;
    case MD_CS80_GLIDE:s->patch.porta=(uint8_t)v;break;
    case MD_CS80_AUTO:s->automatic=(uint8_t)v;break;
    case MD_CS80_VOICE_COUNT:voices_set(s,(uint32_t)v);break;
    case MD_CS80_TOUCH:s->touch=(uint8_t)v;break;
    case MD_CS80_VIBRATO:s->patch.at_vco=(uint8_t)v;break;
    case MD_CS80_TOUCH_BRILL:s->touch_brill=(uint8_t)v;tone_set(s);break;
    case MD_CS80_BODY:s->body=(uint8_t)v;break;
    case MD_CS80_SMOOTH:s->smooth=(uint8_t)v;break;
    default:s->ribbon256=v;break;
    }
}
static int get_param(const void *state,md_param_id_t id,int32_t *value)
{
    if(!state || !value)return MD_ERR_ARGUMENT;
    const md_cs80_state_t *s=state;
    switch(id){
    case MD_CS80_SOUND:*value=s->sound;return MD_OK;
    case MD_CS80_LEVEL:*value=s->level;return MD_OK;
    case MD_CS80_BRILLIANCE:*value=s->patch.brill;return MD_OK;
    case MD_CS80_RESONANCE:*value=s->patch.reso;return MD_OK;
    case MD_CS80_GLIDE:*value=s->patch.porta;return MD_OK;
    case MD_CS80_AUTO:*value=s->automatic;return MD_OK;
    case MD_CS80_VOICE_COUNT:*value=s->voices;return MD_OK;
    case MD_CS80_TOUCH:*value=s->touch;return MD_OK;
    case MD_CS80_VIBRATO:*value=s->patch.at_vco;return MD_OK;
    case MD_CS80_TOUCH_BRILL:*value=s->touch_brill;return MD_OK;
    case MD_CS80_BODY:*value=s->body;return MD_OK;
    case MD_CS80_SMOOTH:*value=s->smooth;return MD_OK;
    case MD_CS80_RIBBON:*value=s->ribbon256;return MD_OK;
    default:return MD_ERR_NOT_FOUND;
    }
}
static int validate(const uint8_t *src,uint32_t bytes)
{
    if(!src)return MD_ERR_ARGUMENT;
    if(bytes!=MD_CS80_SETTINGS_BYTES)return MD_ERR_FORMAT;
    for(uint32_t i=0;i<MD_CS80_SETTINGS_BYTES;i++)
        if(src[i]<params[i].min || src[i]>params[i].max)return MD_ERR_RANGE;
    return MD_OK;
}
static int apply(void *state,const uint8_t *src,uint32_t bytes)
{
    if(!state)return MD_ERR_ARGUMENT;
    int result=validate(src,bytes);if(result)return result;
    for(uint32_t i=0;i<MD_CS80_SETTINGS_BYTES;i++)param_set(state,i+1u,src[i]);   /* (the sound first: the rest moves from it) */
    return MD_OK;
}
static int encode(const void *state,uint8_t *dst,uint32_t capacity)
{
    int result=md_adapter_encode_check(state,dst,capacity,MD_CS80_SETTINGS_BYTES);if(result)return result;
    for(uint32_t i=0;i<MD_CS80_SETTINGS_BYTES;i++){int32_t v=0;(void)get_param(state,(md_param_id_t)(i+1u),&v);dst[i]=(uint8_t)v;}
    return MD_CS80_SETTINGS_BYTES;
}
static void reset(void *state)                   /* silence; the controls stay */
{
    md_cs80_state_t *s=state;
    md_cs80_state_t *const z=s;
    md_cs80_patch_t patch=s->patch;
    uint8_t sound=s->sound,level=s->level,automatic=s->automatic,voices=s->voices,touch=s->touch,brill=s->touch_brill,body=s->body,reach=s->reach,smooth=s->smooth,own=s->own;
    md_cs80_filter_t tone=s->tone;
    int16_t air=s->air;
    memset(z,0,sizeof *z);
    s->patch=patch;s->sound=sound;s->level=level;s->automatic=automatic;s->voices=voices;s->touch=touch;s->touch_brill=brill;s->body=body;s->reach=reach;s->smooth=smooth;s->own=own;s->air=air;
    panel_jump(s);
    s->brill_now=patch.brill*256;s->reso_now=patch.reso*256;
    s->tone=tone;s->tone.s1=s->tone.s2=0;
    s->noise=0x12345678u;s->last256=60*256;
}
static int init(void *state,uint32_t rate)
{
    if(!state)return MD_ERR_ARGUMENT;
    if(rate!=MD_SAMPLE_RATE)return MD_ERR_UNSUPPORTED;
    md_cs80_state_t *s=state;
    memset(s,0,sizeof *s);
    sound_load(s,0);s->level=100;s->automatic=1;s->voices=MD_CS80_VOICES;s->touch=100;
    reset(s);
    return MD_OK;
}

/* ---- notes */
static void note_on(md_cs80_state_t *s,md_note_token_t token,uint32_t note,uint32_t velocity)
{
    uint32_t pick=0,best=0xFFFFFFFFu;
    for(uint32_t i=0;i<s->voices;i++){           /* the same key's, else a free one, else the oldest let go, else the oldest */
        const md_cs80_voice_t *w=&s->voice[i];
        uint32_t score=w->note==note && w->gate ? 0u : w->gate ? 0xC0000000u+w->age :
            w->active || w->start ? 0x80000000u+w->age : w->age;
        if(score<best){best=score;pick=i;}
    }
    md_cs80_voice_t *w=&s->voice[pick];
    w->from256=w->seen ? (int32_t)w->note*256 : s->last256;   /* each voice glides from its own last note, as the cards do */
    w->token=token;w->note=(uint8_t)note;w->velocity=(uint8_t)velocity;
    w->age=++s->ages;w->pressure=0;w->hand=0;w->ease[0]=w->ease[1]=0;w->gate=1;w->start=1;
    if(!w->rng)w->rng=0x9E3779B9u*(pick+1u);
    s->last256=(int32_t)note*256;
    s->ring_start=1;
}
static int event(void *state,const md_event_t *ev)
{
    if(!state || !ev)return MD_ERR_ARGUMENT;
    md_cs80_state_t *s=state;
    if(ev->kind==MD_EVENT_PARAM){
        if(ev->flags)return MD_ERR_UNSUPPORTED;
        uint32_t id=ev->data.param.id;int32_t v=ev->data.param.value;
        if(id<1u || id>PARAMS)return MD_ERR_NOT_FOUND;
        if(v<params[id-1u].min || v>params[id-1u].max)return MD_ERR_RANGE;
        param_set(s,id,v);
        return MD_OK;
    }
    if(ev->kind==MD_EVENT_PANIC){reset(s);return MD_OK;}
    if(ev->kind==MD_EVENT_BEND){s->bend256=ev->data.value/256;return MD_OK;}
    if(ev->kind==MD_EVENT_PRESSURE){
        if(ev->data.value<0 || ev->data.value>127)return MD_ERR_RANGE;
        if(!ev->token){s->channel_pressure=(uint8_t)ev->data.value;return MD_OK;}
        for(uint32_t i=0;i<MD_CS80_VOICES;i++)if(s->voice[i].token==ev->token){
            s->voice[i].hand=1;s->voice[i].pressure=(uint8_t)ev->data.value;break;
        }
        return MD_OK;                            /* (a note whose voice was taken: nothing to press) */
    }
    if(ev->kind!=MD_EVENT_NOTE_ON && ev->kind!=MD_EVENT_NOTE_OFF)return MD_ERR_UNSUPPORTED;
    int result=md_adapter_note_check(ev);if(result)return result;
    for(uint32_t i=0;i<MD_CS80_VOICES;i++)if(s->voice[i].token==ev->token){
        if(ev->kind==MD_EVENT_NOTE_ON)return MD_ERR_STATE;
        s->voice[i].token=0;s->voice[i].gate=0;  /* (its pressure stays with it as it dies away) */
        return MD_OK;
    }
    if(ev->kind==MD_EVENT_NOTE_ON)note_on(s,ev->token,ev->data.note.key,ev->data.note.velocity);
    return MD_OK;
}

/* ---- once a block */
static int32_t lfo_shape(uint32_t ph,uint32_t wave)
{
    int32_t t;
    switch(wave){
    default:return sine_i(ph);
    case 1:t=(int32_t)(ph>>15);return t<65536 ? t-32768 : 98303-t;
    case 2:return (int32_t)(ph>>16)-32768;
    case 3:return 32767-(int32_t)(ph>>16);
    case 4:return ph<0x80000000u ? 32767 : -32767;
    }
}
static void knob_glide(int32_t *now,uint32_t knob,uint32_t smooth)
{
    int32_t to=(int32_t)knob*256,d=to-*now;
    *now=smooth && (d>=4 || d<=-4) ? *now+d/4 : to;
}
static void block_start(md_cs80_state_t *s)      /* what all the voices share */
{
    const md_cs80_patch_t *p=&s->patch;
    int32_t most=0;
    s->ribbon_now+=(s->ribbon256-s->ribbon_now)>>2;
    uint32_t heard=0;
    for(uint32_t i=0;i<MD_CS80_VOICES;i++)heard|=s->voice[i].active;
    knob_glide(&s->brill_now,s->patch.brill,s->smooth|(s->own && heard));
    knob_glide(&s->reso_now,s->patch.reso,s->smooth|(s->own && heard));
    s->jumped=0;s->heard=(uint8_t)heard;
    for(uint32_t i=0;s->own && i<8u;i++){        /* a click is 30/16 semitones: in some 40 ms, 1/8 at most at once */
        int32_t to=panel_knob(s,i),d=to-s->panel_now[i];
        s->panel_now[i]=heard && (d>=16 || d<=-16) ? s->panel_now[i]+d/16 : to;
    }
    for(uint32_t i=0;i<MD_CS80_VOICES;i++)
        if(s->voice[i].active && (s->voice[i].at_eff>>8)>most)most=s->voice[i].at_eff>>8;
    uint32_t speed=p->lfo_spd+((127u-p->lfo_spd)*(uint32_t)most*p->at_spd>>14);
    for(uint32_t t=0;t<MD_CS80_TICKS;t++){
        uint32_t was=s->lfo_phase;
        s->lfo_phase+=LFO_INC[speed>127u ? 127u : speed];
        if(s->lfo_phase<was)s->lfo_random=(int32_t)(noise32(&s->noise)&0xFFFEu)-32767;
        s->lfo[t]=p->lfo_wave==5u ? s->lfo_random : lfo_shape(s->lfo_phase,p->lfo_wave);
        for(uint32_t c=0;c<2u;c++){
            s->pwm_phase[c]+=LFO_INC[p->ch[c].pwm_spd];
            s->pwm[c][t]=lfo_shape(s->pwm_phase[c],1);
        }
    }
    uint32_t seed=s->noise;
    for(uint32_t i=0;i<MD_CS80_BLOCK;i++)s->hiss[i]=(int16_t)((int32_t)(noise32(&seed)>>17)-16384);
    s->noise=seed;
}
/* the pressure in effect: the hands' on this note (or on all), or, on a note no hand is on, the automatic curve: a
 * wait, a rise to its level, a fall once the key goes. The larger counts, so a hand takes over without a step */
static void touch_step(md_cs80_state_t *s,md_cs80_voice_t *w)
{
    const md_cs80_patch_t *p=&s->patch;
    uint32_t wait=(uint32_t)p->aat_delay*p->aat_delay*5512u>>14;
    int32_t target=(int32_t)p->aat_level<<17,cur=w->aat;
    if(s->automatic && !w->hand && target && w->gate){
        if(w->aat_t<0xFFFFu)w->aat_t++;
        if(w->aat_t*MD_CS80_TICKS>wait){
            int32_t step=target/(int32_t)(2u+((uint32_t)p->aat_rise*p->aat_rise*881u>>14));
            cur=cur+step>target ? target : cur+step;
        }
    }else if(cur){
        cur-=cur/(int32_t)(1u+((uint32_t)p->aat_fall*p->aat_fall*881u>>14))+1;
        if(cur<0)cur=0;
    }
    w->aat=cur;
    int32_t hand=w->pressure>s->channel_pressure ? w->pressure : s->channel_pressure;
    hand=hand*258*(int32_t)s->touch/100;
    if(hand>127*258)hand=127*258;
    if(s->smooth){                               /* a key's pressure comes a hundred times a second, a MIDI one in 128 steps:
                                                  * heard as a staircase in the filter. Two lags of four blocks round it off */
        int32_t to=hand*256;
        for(uint32_t i=0;i<2u;i++){
            int32_t d=to-w->ease[i];
            w->ease[i]=d<1024 && d>-1024 ? to : w->ease[i]+d/4;
            to=w->ease[i];
        }
        hand=to>>8;
    }
    cur>>=9;
    w->at_eff=cur>hand ? cur : hand;
}
static const int8_t FEET_SEMIS[6]={-12,0,7,12,19,24};
static void voice_step(md_cs80_state_t *s,md_cs80_voice_t *w)
{
    const md_cs80_patch_t *p=&s->patch;
    int32_t bend=s->bend256+s->ribbon_now,target=(int32_t)w->note*256+bend+(((w->drift>>8)*(int32_t)p->vintage)>>7);
    if(w->start){
        w->start=0;w->seen=1;w->aat_t=0;
        w->pitch256=p->porta ? w->from256+bend : target;
        w->pb256=-(((int32_t)w->velocity*p->pbend)>>5);
        for(uint32_t c=0;c<2u;c++){              /* the envelopes from the start; the level from where it was: no click */
            md_cs80_chan_t *q=&w->c[c];const md_cs80_chan_patch_t *h=&p->ch[c];
            int32_t il=((int32_t)h->f_il-64)*4096,al=((int32_t)h->f_al-64)*4096;
            q->fenv=il;q->fenv_inc=(((al-il)>>4)*(int32_t)ATT_Q16[h->f_a])>>12;
            if(!q->fenv_inc)q->fenv_inc=al>=il ? 1 : -1;
            q->fstage=0;q->vstage=1;
        }
    }
    if(p->porta){                                /* two seconds an octave at the longest */
        int32_t step=(12*256*(int32_t)MD_CS80_BLOCK)/(int32_t)(2u*MD_SAMPLE_RATE*p->porta*p->porta/16129u+1u),d=target-w->pitch256;
        w->pitch256=d>step ? w->pitch256+step : d<-step ? w->pitch256-step : target;
        if(p->gliss && w->pitch256!=target)w->pitch256=(w->pitch256+128)&~255;
    }else w->pitch256=target;
    w->pb256-=w->pb256>>4;
    touch_step(s,w);
    w->at_from=w->at_to;w->at_to=w->at_eff;
    if(p->vintage){                              /* the drift: a few cents, towards a new place now and then */
        uint32_t r=noise32(&w->rng);
        if((r&255u)<2u)w->drift_to=((int32_t)((r>>8)&63u)-32)*256;
        w->drift+=(w->drift_to-w->drift)>>6;
    }else w->drift=w->drift_to=0;
    if(!(w->c[0].vstage|w->c[1].vstage|w->c[0].amp|w->c[1].amp))return;   /* silent: the rest is for the drawing */
    int32_t low=w->note<60u ? 60-(int32_t)w->note : 0,high=w->note>60u ? (int32_t)w->note-60 : 0;
    int32_t kb=((int32_t)p->kb_bl-64)*low+((int32_t)p->kb_bh-64)*high;
    kb=kb<0 ? -((-kb*10923)>>16) : (kb*10923)>>16;
    int32_t kb_level=clamp(32767+(((int32_t)p->kb_ll-64)*low+((int32_t)p->kb_lh-64)*high)*14,0,32767);
    int32_t cut=((s->brill_now-64*256)*12>>8)+((int32_t)w->note-60)*16+kb;
    for(uint32_t c=0;c<2u;c++){
        md_cs80_chan_t *q=&w->c[c];const md_cs80_chan_patch_t *h=&p->ch[c];
        int32_t lever=c ? (p->mix<64u ? p->mix*2 : 127) : (p->mix>64u ? (127-p->mix)*2 : 127);
        q->level=mulq15(mulq15(h->level*258,lever*258),kb_level);
        q->velocity=32767-mulq15(h->it_level*258,(127-(int32_t)w->velocity)*258);
        q->cut16=cut+((((int32_t)w->velocity-64)*h->it_brill*6)>>7);
        q->pitch256=w->pitch256+w->pb256+FEET_SEMIS[h->feet]*256+(c ? ((int32_t)p->detune-64)*2 : 0);
        q->mute=!q->level && !q->amp;            /* (its envelopes run on: the level may come back) */
    }
}

/* ---- once a tick */
static void envelopes(md_cs80_chan_t *q,const md_cs80_chan_patch_t *h,uint32_t gate)
{
    int32_t target,d,al=((int32_t)h->f_al-64)*4096,il=((int32_t)h->f_il-64)*4096;
    if(!gate && q->vstage && q->vstage<4u)q->vstage=4;
    switch(q->vstage){
    case 1:
        q->venv+=(32768*(int32_t)ATT_Q16[h->v_a])>>7;
        if(q->venv>=(1<<24)){q->venv=1<<24;q->vstage=2;}
        break;
    case 2:
        target=(int32_t)h->v_s<<17;d=target-q->venv;
        q->venv+=((d>>9)*(int32_t)DEC_Q16[h->v_d])>>7;
        if(q->venv-target<2048 && q->venv-target>-2048){q->venv=target;q->vstage=3;}
        break;
    case 4:
        q->venv-=((q->venv>>9)*(int32_t)DEC_Q16[h->v_r])>>7;
        if(q->venv<4096){q->venv=0;q->vstage=0;}
        break;
    default:break;
    }
    if(!gate && q->fstage<3u)q->fstage=3;
    switch(q->fstage){
    case 0:
        q->fenv+=q->fenv_inc;
        if((q->fenv_inc>=0 && q->fenv>=al) || (q->fenv_inc<0 && q->fenv<=al)){q->fenv=al;q->fstage=1;}
        break;
    case 1:
        q->fenv-=((q->fenv>>6)*(int32_t)DEC_Q16[h->f_d])>>10;
        if(q->fenv<64 && q->fenv>-64){q->fenv=0;q->fstage=2;}
        break;
    case 3:q->fenv+=(((il-q->fenv)>>6)*(int32_t)DEC_Q16[h->f_r])>>10;break;
    default:break;
    }
}
static void filter_set(md_cs80_filter_t *f,int32_t cut,int32_t k)
{
    int32_t key=cut*16384+k;                     /* (a held note: most ticks skip the division) */
    if(key==f->key)return;
    svf_t c;
    svf_coef(&c,cut,k);
    f->key=key;f->a1=c.a1;f->a2=c.a2;f->a3=c.a3;f->k=c.k;
}
static void voice_tick(md_cs80_state_t *s,md_cs80_voice_t *w,uint32_t t)
{
    const md_cs80_patch_t *p=&s->patch;
    int32_t lfo=s->lfo[t],at=w->at_from+(((w->at_to-w->at_from)*(int32_t)(t+1u))>>3),reso=(s->reso_now>>8)-64;
    int32_t vco=clamp((int32_t)p->lfo_vco+(mulq15(at,p->at_vco*258)>>8),0,127);   /* pressure brings vibrato */
    int32_t vcf=clamp((int32_t)p->lfo_vcf+(mulq15(at,p->at_vcf*258)>>8),0,127);
    /* OPEN moves the low-pass beyond what the sound does: a resting finger closes it by up to four octaves, a full
     * lean opens it by up to one. (The
     * high-pass stays: the note keeps its low end.) */
    int32_t wide=(((at*(60*16))>>15)-48*16)*(int32_t)s->touch_brill/127;
    int32_t wave_pitch=(lfo*((vco*vco*16645)>>23))>>11,wave_cut=(lfo*((vcf*vcf*24967)>>20))>>15;
    for(uint32_t c=0;c<2u;c++){
        md_cs80_chan_t *q=&w->c[c];const md_cs80_chan_patch_t *h=&p->ch[c];const int32_t *now=s->panel_now+4u*c;
        envelopes(q,h,w->gate);
        q->on=0;
        if(q->mute)continue;
        q->amp_from=q->amp;
        if(!q->vstage && !q->amp)continue;
        int32_t amp=mulq15(mulq15(mulq15(q->venv>>9,q->velocity),32767-mulq15(h->at_level*(s->reach ? 190 : 129),32767-at)),q->level);
        if(p->lfo_vca)amp=mulq15(amp,32767-mulq15(p->lfo_vca*258,(32767-lfo)>>1));
        q->amp=q->vstage ? amp : 0;
        q->on=1;
        q->inc=pitch_inc256(q->pitch256+wave_pitch);
        q->width=0x80000000u+(uint32_t)clamp(h->pw*7598415+mulq15(s->pwm[c][t],h->pwm)*7598415,-966367641,966367641);
        int32_t cut=(q->fenv>>8)+q->cut16+wave_cut,lift=(mulq15(at,h->at_brill*258)*(576+16*s->reach))>>15;
        filter_set(&q->hp,128+(now[0]*15>>8)+cut+(s->body ? lift*(127-s->body)/127 : lift),SVF_K(clamp((now[1]>>8)+reso,0,127)));
        filter_set(&q->lp,256+(now[2]*15>>8)+cut+lift+wide,SVF_K(clamp((now[3]>>8)+reso,0,127)));
    }
    w->active=(w->c[0].vstage|w->c[1].vstage)!=0;
}
static void ring_tick(md_cs80_state_t *s)        /* the ring modulator's rate, pushed up by its envelope */
{
    const md_cs80_patch_t *p=&s->patch;
    if(s->ring_start){s->ring_start=0;s->ring_stage=1;}
    if(s->ring_stage==1u){
        s->ring_env+=(32768*(int32_t)ATT_Q16[p->rm_a])>>16;
        if(s->ring_env>=32767){s->ring_env=32767;s->ring_stage=2;}
    }else if(s->ring_stage==2u){
        s->ring_env-=(s->ring_env*(int32_t)DEC_Q16[p->rm_d])>>16;
        if(s->ring_env<64){s->ring_env=0;s->ring_stage=0;}
    }
    uint32_t i=p->rm_spd+((uint32_t)s->ring_env*p->rm_depth>>15);
    s->ring_inc=(int32_t)RM_INC[i>127u ? 127u : i];
}
static void tick(md_cs80_state_t *s)
{
    uint32_t t=s->at/MD_CS80_TICK;
    if(!t)block_start(s);
    for(uint32_t i=0;i<MD_CS80_VOICES;i++){
        md_cs80_voice_t *w=&s->voice[i];
        if(!t || w->start)voice_step(s,w);
        if(w->c[0].vstage|w->c[1].vstage|w->c[0].amp|w->c[1].amp|w->c[0].on|w->c[1].on)voice_tick(s,w,t);
    }
    ring_tick(s);
}

/* ---- the samples */
/* a sawtooth into x. The correction is only near its edge: the rest is a phase and a shift */
MD_INLINE void saw_pass(int32_t *x,uint32_t n,uint32_t ph,uint32_t inc)
{
    uint32_t end=0xFFFFFFFFu-inc;
    for(uint32_t i=0;i<n;i++,ph+=inc){
        int32_t y=(int32_t)(ph>>16)-32768;
        if(ph<inc || ph>end)y-=blep(ph,inc);
        x[i]=y;
    }
}
/* a filter over x in place: its low-pass out, or its high-pass held to what the next can take */
MD_INLINE void filter_pass(md_cs80_filter_t *f,int32_t *x,uint32_t n,uint32_t high)
{
    int32_t a1=f->a1,a2=f->a2,a3=f->a3,k=f->k,s1=f->s1,s2=f->s2;
    for(uint32_t i=0;i<n;i++){
        int32_t in=x[i],v3=in-s2;
        int32_t v1=(a1*s1+a2*v3+4096)>>13,v2=s2+((a2*s1+a3*v3+4096)>>13);
        s1=clamp(2*v1-s1,-150000,150000);
        s2=clamp(2*v2-s2,-150000,150000);
        x[i]=high ? clamp(in-((k*v1)>>12)-v2,-65535,65535) : v2;
    }
    f->s1=s1;f->s2=s2;
}
MD_HOT static void chan_draw(md_cs80_chan_t *q,const md_cs80_chan_patch_t *h,const int16_t *hiss,int32_t *mix,
                             uint32_t from,uint32_t n)
{
    int32_t x[MD_CS80_TICK];
    uint32_t ph=q->phase,inc=q->inc,i;
    saw_pass(x,n,ph,inc);
    if(h->wave!=WAVE_SAW){                       /* the pulse is this sawtooth less another, later by its width */
        int32_t y[MD_CS80_TICK];
        saw_pass(y,n,ph+q->width,inc);
        if(h->wave==WAVE_PULSE)for(i=0;i<n;i++)x[i]=(x[i]-y[i])>>1;
        else for(i=0;i<n;i++)x[i]=(x[i]+((x[i]-y[i])>>1))>>1;
    }
    if(h->noise){
        int32_t g=h->noise*258;
        for(i=0;i<n;i++)x[i]+=mulq15(hiss[i],g);
    }
    filter_pass(&q->hp,x,n,1);
    filter_pass(&q->lp,x,n,0);
    int32_t g=h->vcf_lv*258;
    for(i=0;i<n;i++)x[i]=mulq15(soft_knee(x[i],24000),g);
    if(h->sine){                                 /* (the rising sawtooth's fundamental is a falling sine) */
        uint32_t at=ph;
        g=h->sine*258;
        for(i=0;i<n;i++,at+=inc)x[i]-=mulq15(sine_i(at),g);
    }
    int32_t a0=q->amp_from,d=q->amp-a0,ramp=d*(int32_t)from;
    for(i=0;i<n;i++,ramp+=d)mix[i]+=mulq15(clamp(x[i],-65535,65535),a0+(ramp>>5));
    q->phase=ph+inc*n;
}
/* the voices' sum through the tone roll-off, a DC blocker, the knee, the ring modulator and the chorus, into out */
MD_HOT static void sum_draw(md_cs80_state_t *s,int32_t *x,int32_t *out,uint32_t n)
{
    const md_cs80_patch_t *p=&s->patch;
    uint32_t i,mode=p->cho_mode;
    int32_t volume=p->volume*258,level=(int32_t)s->level*4096/100;
    for(i=0;i<n;i++)x[i]>>=2;
    filter_pass(&s->tone,x,n,0);
    int32_t dx=s->dc_x,dy=s->dc_y;
    for(i=0;i<n;i++){
        int32_t y=(x[i]-dx)*64+dy-leak10(dy);
        dx=x[i];dy=y;
        x[i]=mulq15(soft_knee(y>>6,14000),volume);
    }
    s->dc_x=dx;s->dc_y=dy;
    if(p->rm_mod){
        int32_t mod=p->rm_mod*258,dry=32767-mod;
        uint32_t ph=s->ring_phase,inc=(uint32_t)s->ring_inc;
        for(i=0;i<n;i++,ph+=inc)x[i]=mulq15(x[i],dry)+mulq15(mulq15(x[i],sine_i(ph)),mod);
        s->ring_phase=ph;
    }else s->ring_phase+=(uint32_t)s->ring_inc*n;
    if(!mode){
        for(i=0;i<n;i++){int32_t y=(soft_knee(x[i],16000)*level)>>12;out[2u*i]+=y;out[2u*i+1u]+=y;}
        return;
    }
    uint32_t speed=p->cho_spd*100u/127u,w=s->chorus_w,ph=s->chorus_phase;
    int32_t depth=p->cho_depth*258,base=(14*441/10)*256,fb=s->chorus_fb;
    int32_t swing=mode==CHORUS_CHORUS ? (depth*2816)>>10 : ((depth>>2)*2816)>>10,trem=mode==CHORUS_TREMOLO ? depth>>1 : depth>>4;
    if(mode==CHORUS_FLANGE){base=66*256;swing=(depth*13568)>>15;trem=0;speed=(speed*3u)>>2;}
    uint32_t step=LFO_INC[speed]*8u/CTL,at=s->at;
    int32_t lf=sine_i(ph);
    swing=(swing>>8)*256;
    /* a player's sound: the depth goes to where its knob is, for a delay that jumps is a click. A sound as made is there */
    int32_t far=swing-s->swing_now,by=far/2048;
    if(by>-2 && by<2)by=far<0 ? -2 : 2;
    if(!s->own || !s->heard || s->swing_mode!=mode || (far<0 ? -far : far)<=(int32_t)n*2){s->swing_now=swing;by=0;}
    s->swing_mode=(uint8_t)mode;
    swing=s->swing_now;
    for(i=0;i<n;i++){
        if(!((at+i)&7u)){ph+=step;lf=sine_i(ph);}
        s->line[w&(MD_CS80_CHORUS-1u)]=(int16_t)clamp(x[i]+(mode==CHORUS_FLANGE ? mulq15(fb,20000) : 0),-32767,32767);
        int32_t move=((swing>>4)*lf)>>11,d=base+move,y,l,r;
        swing+=by;
        uint32_t back=w-(uint32_t)(d>>8);
        l=s->line[back&(MD_CS80_CHORUS-1u)];l+=((s->line[(back-1u)&(MD_CS80_CHORUS-1u)]-l)*(d&255))>>8;
        d=base-move;back=w-(uint32_t)(d>>8);
        r=s->line[back&(MD_CS80_CHORUS-1u)];r+=((s->line[(back-1u)&(MD_CS80_CHORUS-1u)]-r)*(d&255))>>8;
        fb=l;w++;
        y=mulq15((x[i]+l)>>1,32767-mulq15(trem,(32767-lf)>>1));
        out[2u*i]+=(soft_knee(y,16000)*level)>>12;
        y=mulq15((x[i]+r)>>1,32767-mulq15(trem,(32767+lf)>>1));
        out[2u*i+1u]+=(soft_knee(y,16000)*level)>>12;
    }
    s->swing_now=swing;s->chorus_w=w;s->chorus_phase=ph;s->chorus_fb=fb;
}
static void render(void *state,int32_t *out,uint32_t frames)
{
    md_cs80_state_t *s=state;
    while(frames){
        int32_t mix[MD_CS80_TICK];
        uint32_t from=s->at%MD_CS80_TICK,n=MD_CS80_TICK-from;
        if(!from)tick(s);
        if(n>frames)n=frames;
        md_clear32(mix,n);
        for(uint32_t i=0;i<MD_CS80_VOICES;i++)for(uint32_t c=0;c<2u;c++)
            if(s->voice[i].c[c].on)MD_FAR(chan_draw)(&s->voice[i].c[c],&s->patch.ch[c],s->hiss+s->at,mix,from,n);
        MD_FAR(sum_draw)(s,mix,out,n);
        s->at=(s->at+n)%MD_CS80_BLOCK;out+=2u*n;frames-=n;
    }
}
/* (it holds more notes than it has voices: a new one takes the oldest's, and the token of that one goes stale) */
const md_instrument_desc_t MD_CS80={
    .processor={.id=MD_INSTRUMENT_CS80,.api_version=MD_API_VERSION,.settings_version=MD_CS80_SETTINGS_VERSION,
        .name="CS-80",.state_bytes=sizeof(md_cs80_state_t),.state_alignment=_Alignof(md_cs80_state_t),
        .sample_rates=rates,.sample_rate_count=1,.params=params,.param_count=PARAMS,
        .max_settings_bytes=MD_CS80_SETTINGS_BYTES},
    .capabilities=MD_CAP_POLY|MD_CAP_VELOCITY|MD_CAP_PRESSURE|MD_CAP_POLY_PRESSURE|MD_CAP_BEND,.max_polyphony=16,
    .init=init,.event=event,.get_param=get_param,.render_add=render,.reset=reset,.encode=encode,.validate=validate,.apply=apply
};
