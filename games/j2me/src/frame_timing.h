#ifndef J2ME_FRAME_TIMING_H
#define J2ME_FRAME_TIMING_H

#include <stdint.h>

#ifdef J2ME_FRAME_TIMING
void timing_pause(void);
void timing_finish(uint32_t start, uint32_t vm_end, uint32_t audio_end,
                   uint32_t sleep_ms, uint32_t frames);
void timing_save(void);
#else
#define timing_pause() ((void)0)
#define timing_finish(start, vm_end, audio_end, sleep_ms, frames) ((void)0)
#define timing_save() ((void)0)
#endif
#endif
