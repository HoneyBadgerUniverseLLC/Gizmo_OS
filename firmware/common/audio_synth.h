/* Fixed-rate, bounded stereo synthesizer; no allocation or device I/O. */
#ifndef GIZMO_AUDIO_SYNTH_H
#define GIZMO_AUDIO_SYNTH_H
#include <stdint.h>
#include <stdbool.h>
#define AUDIO_RATE 32000u
#define AUDIO_VOICES 8u
typedef enum { AUDIO_SQUARE,AUDIO_TRIANGLE,AUDIO_SAW,AUDIO_NOISE } audio_wave_t;
typedef struct {
    uint32_t phase,increment,remaining,age,attack,release,noise;
    uint8_t volume,pan,wave;
} audio_voice_t;
typedef struct {audio_voice_t voices[AUDIO_VOICES];uint8_t master;} audio_synth_t;
void audio_init(audio_synth_t *s);
bool audio_note(audio_synth_t *s,unsigned voice,audio_wave_t wave,uint32_t millihz,unsigned volume,unsigned pan,unsigned ms,unsigned attack_ms,unsigned release_ms);
void audio_stop(audio_synth_t *s,unsigned voice);
void audio_mute(audio_synth_t *s);
void audio_sample(audio_synth_t *s,int16_t *left,int16_t *right);
#endif
