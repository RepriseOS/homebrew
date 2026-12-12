#ifndef PHONEME_DISPLAY_H
#define PHONEME_DISPLAY_H

#include "eapp.h"

void phone_display_present(const uint16_t *pixels, int width, int height,
                           int x1, int y1, int x2, int y2);
void phone_display_draw(const struct eapp_framebuffer *framebuffer);

#endif
