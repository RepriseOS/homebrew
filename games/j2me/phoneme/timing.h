#ifndef PHONEME_TIMING_H
#define PHONEME_TIMING_H

#include <stdint.h>
#include "osos-2.0.5.h"

static inline uint32_t phone_time_us(void)
{
    return *(const volatile uint32_t *)ClockRegister_Microseconds;
}
enum phone_timing_phase { PHONE_COMPILE, PHONE_GC, PHONE_FILE, PHONE_PHASES };
extern uint32_t phone_phase_us[PHONE_PHASES];
extern uint16_t phone_audio_player;
void phone_timing_record(uint32_t time, uint32_t frame, uint32_t buttons,
                         uint32_t vm_us, uint32_t audio_us, uint32_t blit_us, uint32_t timer_wait_us);
void phone_timing_save(void);

#endif
