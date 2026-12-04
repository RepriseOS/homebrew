#ifndef GD_SAVES_H
#define GD_SAVES_H

#include <stddef.h>
#include <stdint.h>

/* Returns the RMS payload size, or zero on first launch. Caller frees *payload. */
size_t saves_load(uint8_t **payload);
void saves_write(const uint8_t *payload, size_t size);

#endif
