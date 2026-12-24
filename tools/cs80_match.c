/* SPDX-License-Identifier: GPL-3.0-only */
/* One note of the CS-80 with any panel, for tools/cs80_match.py (which builds this as a library). Mono, no drift. */
#include "instruments/cs80.c"
int cs80_note(const uint8_t *panel,int body,int air,int note,int velocity,int pressure,int hold,int total,float *out);
int cs80_note(const uint8_t *panel,int body,int air,int note,int velocity,int pressure,int hold,int total,float *out)
{
    static md_cs80_state_t s;                    /* (a process each: tools/cs80_match.py) */
    static md_instrument_t in;
    if(md_instrument_init(&in,&MD_CS80,&s,sizeof s,MD_SAMPLE_RATE))return -1;
    memcpy(&s.patch,panel,sizeof s.patch);
    s.patch.vintage=0;s.patch.cho_mode=0;s.patch.porta=0;s.body=(uint8_t)body;s.automatic=0;
    svf_t c;svf_coef(&c,135*16-600+air,4551);
    s.tone.a1=c.a1;s.tone.a2=c.a2;s.tone.a3=c.a3;s.tone.k=c.k;
    md_event_t e={.kind=MD_EVENT_NOTE_ON,.source=MD_SOURCE_PANEL,.token=1};
    e.data.note.key=(uint8_t)note;e.data.note.velocity=(uint8_t)velocity;
    if(md_instrument_event(&in,&e))return -1;
    e=(md_event_t){.kind=MD_EVENT_PRESSURE,.source=MD_SOURCE_PANEL,.token=1};e.data.value=pressure;
    if(md_instrument_event(&in,&e))return -1;
    for(int at=0,held=1;at<total;at+=256){
        int32_t x[512]={0};
        if(held && at>=hold){held=0;e=(md_event_t){.kind=MD_EVENT_NOTE_OFF,.source=MD_SOURCE_PANEL,.token=1};(void)md_instrument_event(&in,&e);}
        md_instrument_render_add(&in,x,256);
        for(int i=0;i<256 && at+i<total;i++)out[at+i]=(float)x[2*i];
    }
    return 0;
}
