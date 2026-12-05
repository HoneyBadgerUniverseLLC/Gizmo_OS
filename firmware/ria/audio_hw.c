/* Experimental RIA stereo output, GPIO27 right / GPIO28 left.
 * Silent at boot; lazily initializes PWM on first valid note.
 * No allocation, finite notes, bounded sample ISR with overrun mute. */
#include "audio_hw.h"
#include "audio_synth.h"
#include "storage_service.h"
#include <hardware/pwm.h>
#include <hardware/irq.h>
#include <hardware/clocks.h>
#include <hardware/sync.h>
#include <hardware/address_mapped.h>
#include <pico/stdlib.h>
#define AUDIO_LEFT_PIN 28u
#define AUDIO_RIGHT_PIN 27u
static audio_synth_t synth={.master=192};
static bool ready;
static unsigned left_slice,right_slice;
static uint32_t period,actual_rate,overruns;
static unsigned consecutive;
static uint16_t duty(int16_t s){return (uint16_t)(((uint32_t)((int32_t)s+32768)*period)>>16);}
static void neutral(void){pwm_set_gpio_level(AUDIO_LEFT_PIN,(uint16_t)(period/2));pwm_set_gpio_level(AUDIO_RIGHT_PIN,(uint16_t)(period/2));}
static void quiet_locked(void){
    audio_mute(&synth);
    if(ready){pwm_set_irq_enabled(left_slice,false);pwm_clear_irq(left_slice);neutral();}
}
void audio_hw_mute(void){uint32_t irq=save_and_disable_interrupts();quiet_locked();restore_interrupts(irq);}
static bool playing(void){for(unsigned i=0;i<AUDIO_VOICES;i++)if(synth.voices[i].remaining)return true;return false;}
static void sample_irq(void){
    if(!(pwm_get_irq_status_mask()&(1u<<left_slice)))return;
    pwm_clear_irq(left_slice);
    int16_t l,r;audio_sample(&synth,&l,&r);
    pwm_set_gpio_level(AUDIO_LEFT_PIN,duty(l));pwm_set_gpio_level(AUDIO_RIGHT_PIN,duty(r));
    if(!playing()){quiet_locked();return;}
    if(pwm_get_irq_status_mask()&(1u<<left_slice)){
        overruns++;
        if(++consecutive>=8){quiet_locked();return;}
    }else consecutive=0;
}
static bool init_output(void){
    if(ready)return true;
    uint32_t hz=clock_get_hz(clk_sys);period=(hz+AUDIO_RATE/2)/AUDIO_RATE;
    if(period<2||period>65535)return false;
    actual_rate=hz/period;
    left_slice=pwm_gpio_to_slice_num(AUDIO_LEFT_PIN);right_slice=pwm_gpio_to_slice_num(AUDIO_RIGHT_PIN);
    if(left_slice==right_slice)return false;
    pwm_config cfg=pwm_get_default_config();pwm_config_set_wrap(&cfg,(uint16_t)(period-1));
    pwm_init(left_slice,&cfg,false);pwm_init(right_slice,&cfg,false);
    neutral();
    gpio_set_function(AUDIO_LEFT_PIN,GPIO_FUNC_PWM);gpio_set_function(AUDIO_RIGHT_PIN,GPIO_FUNC_PWM);
    pwm_set_counter(left_slice,0);pwm_set_counter(right_slice,0);
    pwm_clear_irq(left_slice);pwm_set_irq_enabled(left_slice,false);
    irq_add_shared_handler(PWM_IRQ_WRAP_0,sample_irq,PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
    irq_set_enabled(PWM_IRQ_WRAP_0,true);
    hw_set_bits(&pwm_hw->en,(1u<<left_slice)|(1u<<right_slice));
    ready=true;return true;
}
static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const uint8_t *p){return u16(p)|((uint32_t)u16(p+2)<<16);}
static void put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
uint8_t audio_hw_service(uint8_t *ram,uint8_t cmd){
    const uint8_t *q=ram+STORAGE_REQ_ADDR;uint8_t *r=ram+STORAGE_RESP_ADDR;r[0]=0;
    if(cmd==AUDIO_CAPS_CMD){r[0]=6;r[1]=1;r[2]=AUDIO_VOICES;put32(r+3,AUDIO_RATE);return 0;}
    if(cmd==AUDIO_MUTE_CMD){audio_hw_mute();return 0;}
    uint32_t irq=save_and_disable_interrupts();uint8_t rc=0;
    switch(cmd){
    case AUDIO_NOTE_CMD:
        if(q[0]!=14||u16(q+9)>10000u||!audio_note(&synth,q[1],(audio_wave_t)q[2],u32(q+3),q[7],q[8],u16(q+9),u16(q+11),u16(q+13)))rc=STORAGE_BAD_REQUEST;
        else if(!init_output()){quiet_locked();rc=STORAGE_IO;}
        else {consecutive=0;pwm_clear_irq(left_slice);pwm_set_irq_enabled(left_slice,true);}
        break;
    case AUDIO_MASTER_CMD:
        if(q[0]!=1)rc=STORAGE_BAD_REQUEST;else synth.master=q[1];break;
    case AUDIO_STATUS_CMD:
        r[0]=10;r[1]=ready;r[2]=playing();put32(r+3,actual_rate);put32(r+7,overruns);break;
    default:rc=STORAGE_UNSUPPORTED;
    }
    restore_interrupts(irq);return rc;
}
