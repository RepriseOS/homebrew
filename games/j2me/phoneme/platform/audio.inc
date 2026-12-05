#include "fka.h"
extern int ipod_audio_start(void (*render)(int16_t *, int));
extern void ipod_audio_stop(void);
int fka_output_open(void) { return ipod_audio_start(fka_render); }
void fka_output_close(void) { ipod_audio_stop(); }
/* Both the mixer and Java code run on the eApp thread. */
void fka_lock(void) {}
void fka_unlock(void) {}
