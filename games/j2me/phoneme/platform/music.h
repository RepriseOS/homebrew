#ifndef PHONEME_MUSIC_H
#define PHONEME_MUSIC_H

#include <stdint.h>

struct phone_music {
    uint32_t offset, body, samples, position, first, available;
    short *window;
};

void phone_music_attach(struct phone_music *, const uint8_t *, int);
void phone_music_seek(struct phone_music *, uint64_t usec);
void phone_music_mix(struct phone_music *, int32_t *, int count, int gain);
void phone_music_close(struct phone_music *);
void phone_music_shutdown(void);
#endif
