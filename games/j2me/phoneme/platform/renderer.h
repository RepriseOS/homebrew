#ifndef PHONE_RENDERER_H
#define PHONE_RENDERER_H

/* The two 5-bit channels have room for independent products. Keep phoneME's
   original 31/32 and 63/64 weights, including its rounding at low alpha. */
static inline unsigned short phone_blend(unsigned s, unsigned d, unsigned a)
{
    unsigned rb = d & 0xf81f;
    unsigned g = d & 0x07e0;
    rb = ((s & 0xf81f) - rb) * (a >> 3) + (rb << 5) - rb;
    g = ((s & 0x07e0) - g) * (a >> 2) + (g << 6) - g;
    return ((rb >> 5) & 0xf81f) | ((g >> 6) & 0x07e0);
}

void phone_copy_pixels(unsigned short *dst, const unsigned short *src, int count);
void phone_track_image(void *pixels);
void phone_forget_image(void *pixels);
void phone_clear_images(void);
int phone_draw_cached(unsigned short *dst, int stride, const unsigned short *pixels,
                      const unsigned char *alpha, int offset, int dx, int dy,
                      int width, int height);

#endif
