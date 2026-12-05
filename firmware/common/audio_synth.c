#include "audio_synth.h"
#include <string.h>
void audio_init(audio_synth_t *s){memset(s,0,sizeof *s);s->master=192;}
bool audio_note(audio_synth_t *s,unsigned voice,audio_wave_t wave,uint32_t millihz,unsigned volume,unsigned pan,unsigned ms,unsigned attack_ms,unsigned release_ms){
    if(voice>=AUDIO_VOICES||(unsigned)wave>AUDIO_NOISE||millihz<1000||millihz>8000000||volume>255||pan>255||!ms||ms>60000||attack_ms>ms||release_ms>ms||attack_ms+release_ms>ms)return false;
    audio_voice_t *v=&s->voices[voice];
    *v=(audio_voice_t){.increment=(uint32_t)(((uint64_t)millihz<<32)/(AUDIO_RATE*1000u)),.remaining=ms*32u,.attack=attack_ms*32u,.release=release_ms*32u,.noise=0x9e3779b9u^(voice+1u),.volume=(uint8_t)volume,.pan=(uint8_t)pan,.wave=(uint8_t)wave};
    return true;
}
void audio_stop(audio_synth_t *s,unsigned voice){if(voice<AUDIO_VOICES)s->voices[voice].remaining=0;}
void audio_mute(audio_synth_t *s){for(unsigned i=0;i<AUDIO_VOICES;i++)audio_stop(s,i);}
static int wave(audio_voice_t *v){
    uint32_t old=v->phase;v->phase+=v->increment;
    unsigned p=old>>24;
    switch(v->wave){
        case AUDIO_SQUARE:return p<128?127:-127;
        case AUDIO_TRIANGLE:return p<128?(int)p*2-127:383-(int)p*2;
        case AUDIO_SAW:return (int)p-128;
        default:if(v->phase<old){uint32_t n=v->noise;n^=n<<13;n^=n>>17;n^=n<<5;v->noise=n;}return (v->noise&1)?127:-127;
    }
}
void audio_sample(audio_synth_t *s,int16_t *left,int16_t *right){
    int32_t l=0,r=0;
    for(unsigned i=0;i<AUDIO_VOICES;i++){
        audio_voice_t *v=&s->voices[i];if(!v->remaining)continue;
        unsigned level=v->volume;
        if(v->attack&&v->age<v->attack)level=level*v->age/v->attack;
        if(v->release&&v->remaining<=v->release)level=level*(v->remaining-1u)/v->release;
        int32_t a=wave(v)*(int32_t)level;
        l+=a*(255-(int)v->pan)/255;r+=a*(int)v->pan/255;
        v->age++;v->remaining--;
    }
    /* Normalize by maximum voices before master gain. No integer clipping. */
    *left=(int16_t)(l/(int32_t)AUDIO_VOICES*s->master/255);
    *right=(int16_t)(r/(int32_t)AUDIO_VOICES*s->master/255);
}
