/* SPDX-License-Identifier: GPL-3.0-only */
#include "wave_bass.h"
#include "wave_bass_tables.h"
#include "core/hot.h"
#define MD_WAVE_GAIN 48                          /* as loud at LEVEL 100 as the bass sounds it stands beside */
static const uint32_t rates[]={MD_SAMPLE_RATE};
static const md_param_desc_t params[MD_WAVE_PARAMS]={
    {.id=MD_WAVE_BRIGHT,.flags=MD_PARAM_AUTOMATABLE,.name="BRIGHT",.min=0,.max=127,.initial=64,.unit=MD_UNIT_INTEGER},
    {.id=MD_WAVE_LEVEL,.flags=MD_PARAM_AUTOMATABLE,.name="LEVEL",.min=0,.max=200,.initial=100,.unit=MD_UNIT_PERCENT},
    {.id=MD_WAVE_LENGTH,.flags=MD_PARAM_AUTOMATABLE,.name="LENGTH",.min=0,.max=127,.initial=64,.unit=MD_UNIT_INTEGER},
    {.id=MD_WAVE_DETUNE,.flags=MD_PARAM_AUTOMATABLE,.name="DETUNE",.min=0,.max=127,.initial=64,.unit=MD_UNIT_INTEGER},
    {.id=MD_WAVE_PUNCH,.flags=MD_PARAM_AUTOMATABLE,.name="PUNCH",.min=0,.max=127,.initial=64,.unit=MD_UNIT_INTEGER}
};
static void reset(void *state)
{
    md_wave_bass_state_t *s=state;
    s->at=s->next=0;s->pop=0;
    for(uint32_t i=0;i<MD_WAVE_VOICES;i++)s->voice[i]=(md_wave_voice_t){0};
}
static int init(void *state,uint32_t rate)
{
    if(!state)return MD_ERR_ARGUMENT;
    if(rate!=MD_SAMPLE_RATE)return MD_ERR_UNSUPPORTED;
    md_wave_bass_state_t *s=state;
    for(uint32_t i=0;i<MD_WAVE_PARAMS;i++)s->v[i]=(uint8_t)params[i].initial;
    reset(s);
    return MD_OK;
}
/* half a key's frequency as a phase step: the table's period is two cycles of the note */
static uint32_t step_of(uint32_t key)
{
    static const uint32_t TOP[12]={815363807u,863847786u,915214800u,969636260u,1027293793u,1088379822u,1153098213u,1221664957u,1294308883u,1371272433u,1452812467u,1539201123u};
    return TOP[key%12u]>>(11u-key/12u);          /* (keys 120 to 131, an octave down) */
}
static void note_on(md_wave_bass_state_t *s,uint32_t key,uint32_t velocity)
{
    static const uint32_t MOST[WAVE_BASS_BANDS-1u]={13300000u,26600000u,55300000u,110600000u};   /* f0 of 137, 273, 568, 1136 Hz */
    md_wave_voice_t *w=0;
    for(uint32_t i=0;i<MD_WAVE_VOICES && !w;i++){
        md_wave_voice_t *q=&s->voice[(s->next+i)%MD_WAVE_VOICES];
        if(!q->on)w=q;
    }
    if(!w){                                      /* all ring: the oldest goes */
        w=&s->voice[0];
        for(uint32_t i=1;i<MD_WAVE_VOICES;i++)if(s->voice[i].age>w->age)w=&s->voice[i];
        s->pop+=w->last;
    }
    uint32_t n=s->next++%3u,band=0,inc=step_of(key);
    while(band<WAVE_BASS_BANDS-1u && inc>MOST[band])band++;
    *w=(md_wave_voice_t){.a=n*109296201u,.b=n*109296201u+46000000u,.inc=inc,.gain=(int32_t)velocity,.band=(uint8_t)band,.on=1};
}
static int event(void *state,const md_event_t *ev)
{
    if(!state || !ev)return MD_ERR_ARGUMENT;
    md_wave_bass_state_t *s=state;
    if(ev->kind==MD_EVENT_PARAM){
        uint32_t id=ev->data.param.id;int32_t v=ev->data.param.value;
        if(ev->flags)return MD_ERR_UNSUPPORTED;
        if(id<1u || id>MD_WAVE_PARAMS)return MD_ERR_NOT_FOUND;
        if(v<params[id-1u].min || v>params[id-1u].max)return MD_ERR_RANGE;
        s->v[id-1u]=(uint8_t)v;
        return MD_OK;
    }
    if(ev->kind==MD_EVENT_PANIC){reset(s);return MD_OK;}
    if(ev->kind!=MD_EVENT_NOTE_ON && ev->kind!=MD_EVENT_NOTE_OFF)return MD_ERR_UNSUPPORTED;
    int result=md_adapter_note_check(ev);if(result)return result;
    if(ev->kind==MD_EVENT_NOTE_ON)note_on(s,ev->data.note.key,ev->data.note.velocity);
    return MD_OK;
}
typedef struct { const int16_t *open,*soft; uint32_t shift,ia,ib; int32_t o,os,d,ds,gain; } draw_t;   /* o, d: Q12 with 8 bits more, and a frame's step */
MD_HOT static int32_t voice_draw(md_wave_voice_t *w,const draw_t *q,int32_t *mix,uint32_t n)
{
    const int16_t *open=q->open,*soft=q->soft;
    uint32_t a=w->a,b=w->b,shift=q->shift,ia=q->ia,ib=q->ib;
    int32_t o=q->o,d=q->d,x=0;
    for(uint32_t i=0;i<n;i++,a+=ia,b+=ib,o+=q->os,d+=q->ds){
        uint32_t p=a>>shift,r=b>>shift;
        int32_t f=(int32_t)(a>>(shift-8u)&255u),g=(int32_t)(b>>(shift-8u)&255u);
        int32_t y=open[p]+open[r]+(((open[p+1u]-open[p])*f+(open[r+1u]-open[r])*g)>>8);
        int32_t z=soft[p]+soft[r]+(((soft[p+1u]-soft[p])*f+(soft[r+1u]-soft[r])*g)>>8);
        x=((y*(o>>8)>>12)+(z*(d>>8)>>12))*q->gain>>8;
        mix[i]+=x;
    }
    w->a=a;w->b=b;
    return x;
}
static void envelope(const md_wave_bass_state_t *s,uint32_t age,int32_t *open,int32_t *soft)
{
    uint32_t i=age>>16;int32_t f=(int32_t)(age>>8&255u),bright=s->v[MD_WAVE_BRIGHT-1];
    if(i>=WAVE_BASS_POINTS-1u){*open=*soft=0;return;}
    int32_t o=WAVE_BASS_OPEN_ENV[i]*(256-f)+WAVE_BASS_OPEN_ENV[i+1u]*f,d=WAVE_BASS_SOFT_ENV[i]*(256-f)+WAVE_BASS_SOFT_ENV[i+1u]*f,by;
    if(bright<64){by=o/64*(64-bright);o-=by;d+=by;}
    else{by=d/63*(bright-64);o+=by;d-=by;}
    *open=o;*soft=d;
}
static void render(void *state,int32_t *out,uint32_t frames)
{
    static const uint16_t FROM[WAVE_BASS_BANDS]={0,2049,3074,3587,3844};
    md_wave_bass_state_t *s=state;
    while(frames){
        int32_t mix[MD_WAVE_TICK];
        uint32_t from=s->at%MD_WAVE_TICK,n=MD_WAVE_TICK-from;
        int32_t length=s->v[MD_WAVE_LENGTH-1],detune=s->v[MD_WAVE_DETUNE-1],punch=s->v[MD_WAVE_PUNCH-1];
        /* the envelope's pace, a tick: half a point; four times as fast at 0, about four times as slow at 127 */
        uint32_t pace=(uint32_t)(length<64 ? 1024+(64-length)*48 : 1024-(length-64)*12)*MD_WAVE_TICK;
        if(n>frames)n=frames;
        md_clear32(mix,n);
        for(uint32_t i=0;i<MD_WAVE_VOICES;i++){
            md_wave_voice_t *w=&s->voice[i];
            if(!w->on || (w->on==1u && from))continue;   /* (it begins on a tick) */
            draw_t q;
            int32_t o,d;
            if(!from){
                envelope(s,w->age,&w->open,&w->soft);
                w->on=2;
            }
            envelope(s,w->age+pace,&o,&d);
            q.os=(o-w->open)/(int32_t)MD_WAVE_TICK;q.ds=(d-w->soft)/(int32_t)MD_WAVE_TICK;
            q.o=w->open+q.os*(int32_t)from;q.d=w->soft+q.ds*(int32_t)from;
            uint32_t p=w->age>>16,inc=w->inc+(p<24u ? (w->inc>>11)*(24u-p)/64u*(uint32_t)punch : 0u);
            q.ia=inc-(inc>>14)*(uint32_t)detune;q.ib=inc+(inc>>15)*(uint32_t)detune;   /* at 64: 1/256 under, 1/512 over */
            q.open=WAVE_BASS_OPEN+FROM[w->band];q.soft=WAVE_BASS_SOFT+FROM[w->band];q.shift=21u+w->band;
            q.gain=w->gain*s->v[MD_WAVE_LEVEL-1]*MD_WAVE_GAIN>>12;
            w->last=MD_FAR(voice_draw)(w,&q,mix,n);
            if(from+n==MD_WAVE_TICK){
                w->age+=pace;
                if(w->age>>16>=WAVE_BASS_POINTS-1u)w->on=0;
            }
        }
        for(uint32_t i=0;i<n;i++){
            int32_t x=mix[i]+s->pop;
            s->pop-=s->pop/32+(s->pop>0)-(s->pop<0);
            out[2u*i]+=x;out[2u*i+1u]+=x;
        }
        s->at=(s->at+n)%MD_WAVE_TICK;out+=2u*n;frames-=n;
    }
}
static int get_param(const void *state,md_param_id_t id,int32_t *value)
{
    if(!state || !value)return MD_ERR_ARGUMENT;
    if(id<1u || id>MD_WAVE_PARAMS)return MD_ERR_NOT_FOUND;
    *value=((const md_wave_bass_state_t *)state)->v[id-1u];
    return MD_OK;
}
static int validate(const uint8_t *src,uint32_t bytes)
{
    if(!src)return MD_ERR_ARGUMENT;
    if(bytes!=MD_WAVE_PARAMS)return MD_ERR_FORMAT;
    for(uint32_t i=0;i<bytes;i++)if(src[i]>params[i].max)return MD_ERR_RANGE;
    return MD_OK;
}
static int apply(void *state,const uint8_t *src,uint32_t bytes)
{
    if(!state)return MD_ERR_ARGUMENT;
    int result=validate(src,bytes);if(result)return result;
    memcpy(((md_wave_bass_state_t *)state)->v,src,bytes);
    return MD_OK;
}
static int encode(const void *state,uint8_t *dst,uint32_t capacity)
{
    int result=md_adapter_encode_check(state,dst,capacity,MD_WAVE_PARAMS);if(result)return result;
    memcpy(dst,((const md_wave_bass_state_t *)state)->v,MD_WAVE_PARAMS);
    return MD_WAVE_PARAMS;
}
const md_instrument_desc_t MD_WAVE_BASS={
    .processor={.id=MD_INSTRUMENT_WAVE_BASS,.api_version=MD_API_VERSION,.settings_version=1,.name="WAVE BASS",
        .state_bytes=sizeof(md_wave_bass_state_t),.state_alignment=_Alignof(md_wave_bass_state_t),
        .sample_rates=rates,.sample_rate_count=1,.params=params,.param_count=MD_WAVE_PARAMS,.max_settings_bytes=MD_WAVE_PARAMS},
    .capabilities=MD_CAP_POLY|MD_CAP_VELOCITY,.max_polyphony=MD_WAVE_VOICES,
    .init=init,.event=event,.get_param=get_param,.render_add=render,.reset=reset,.encode=encode,.validate=validate,.apply=apply
};
