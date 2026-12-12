#include "renderer.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void phone_copy_pixels(unsigned short *dst, const unsigned short *src, int count)
{
    if ((((uintptr_t)dst ^ (uintptr_t)src) & 2) == 0) {
        memcpy(dst, src, count * sizeof(*dst));
        return;
    }

    if (count && ((uintptr_t)dst & 2)) {
        *dst++ = *src++;
        --count;
    }

#if defined(__arm__) && !defined(__thumb__) && defined(__ARMEL__)
    /* Carry one pixel across aligned eight-word loads. The 17th pixel
       belongs to the row, so even the last load stays inside the image. */
    if (count >= 17) {
        __asm__ volatile(
            "ldrh r3, [%[src]], #2\n"
            "1: ldmia %[src]!, {r4-r10, ip}\n"
            "orr r3, r3, r4, lsl #16\n"
            "mov r4, r4, lsr #16\n"
            "orr r4, r4, r5, lsl #16\n"
            "mov r5, r5, lsr #16\n"
            "orr r5, r5, r6, lsl #16\n"
            "mov r6, r6, lsr #16\n"
            "orr r6, r6, r7, lsl #16\n"
            "mov r7, r7, lsr #16\n"
            "orr r7, r7, r8, lsl #16\n"
            "mov r8, r8, lsr #16\n"
            "orr r8, r8, r9, lsl #16\n"
            "mov r9, r9, lsr #16\n"
            "orr r9, r9, r10, lsl #16\n"
            "mov r10, r10, lsr #16\n"
            "orr r10, r10, ip, lsl #16\n"
            "stmia %[dst]!, {r3-r10}\n"
            "mov r3, ip, lsr #16\n"
            "sub %[n], %[n], #16\n"
            "cmp %[n], #17\n"
            "bge 1b\n"
            "strh r3, [%[dst]], #2\n"
            : [dst] "+&r"(dst), [src] "+&r"(src), [n] "+&r"(count)
            :
            : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "ip", "cc", "memory");
        --count;
    }
#endif
    while (count >= 4) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = src[3];
        dst += 4;
        src += 4;
        count -= 4;
    }
    while (count-- > 0) *dst++ = *src++;
}

/* Only native immutable buffers have stable addresses across CLDC collections.
   A collision discards the old optimisation, never the original pixels. */
enum { SLOTS = 256, CACHE_BYTES = 32768, SKIP = 0, COPY = 64, BLEND = 128 };
struct sprite {
    const unsigned short *pixels;
    int offset, dx, dy, width, height;
    unsigned char *runs;
    unsigned hits;
};
static struct sprite sprites[SLOTS];
static unsigned char *cache;
static unsigned used;

static struct sprite *slot(const void *p)
{
    uintptr_t key = (uintptr_t)p;
    return &sprites[((key >> 3) ^ (key >> 12)) % SLOTS];
}

void phone_track_image(void *pixels)
{
    if (pixels) *slot(pixels) = (struct sprite){.pixels = pixels};
}

void phone_forget_image(void *pixels)
{
    if (pixels && slot(pixels)->pixels == pixels) slot(pixels)->pixels = NULL;
}

void phone_clear_images(void)
{
    free(cache);
    cache = NULL;
    used = 0;
    memset(sprites, 0, sizeof sprites);
}

static unsigned operation(unsigned a)
{
    if (a <= 3) return SKIP;
    if (a == 255) return COPY;
    return BLEND;
}

static unsigned char *prepare(const struct sprite *s, const unsigned char *alpha)
{
    int area = s->width * s->height;
    int transformed = s->dx != 1;
    unsigned data = transformed ? area * (alpha ? 3 : 2) : 0;
    /* One byte per run. Leave fragmented masks to the regular blitter. */
    unsigned limit = area / 4;
    if (data + limit > CACHE_BYTES / 2) return NULL;
    if (!cache) cache = malloc(CACHE_BYTES);
    if (!cache) return NULL;

    if (used + data + limit > CACHE_BYTES) {
        for (int i = 0; i < SLOTS; ++i) {
            if (sprites[i].runs) {
                sprites[i].runs = NULL;
                sprites[i].hits = 0;
            }
        }
        used = 0;
    }

    unsigned char *base = cache + used;
    unsigned short *pixels = (unsigned short *)base;
    unsigned char *runs = base + data;
    unsigned count = 0;
    for (int y = 0; y < s->height; ++y) {
        int pos = s->offset + y * s->dy;
        unsigned last = 255;
        for (int x = 0; x < s->width; ++x, pos += s->dx) {
            unsigned a = alpha ? alpha[pos] : 255;
            if (transformed) {
                int i = y * s->width + x;
                pixels[i] = s->pixels[pos];
                if (alpha) base[area * 2 + i] = a;
            }
            unsigned op = operation(a);
            if (last == op && (runs[count - 1] & 63) != 63) {
                ++runs[count - 1];
            } else {
                if (count == limit) return NULL;
                runs[count++] = op;
                last = op;
            }
        }
    }
    used += (data + count + 3) & ~3u;
    return base;
}

int phone_draw_cached(unsigned short *dst, int stride, const unsigned short *pixels,
                      const unsigned char *alpha, int offset, int dx, int dy,
                      int width, int height)
{
    struct sprite *s = slot(pixels);
    if (s->pixels != pixels || width < 8 || width > 320 || height < 1 || height > 240)
        return 0;

    if (s->offset != offset || s->dx != dx || s->dy != dy ||
        s->width != width || s->height != height) {
        *s = (struct sprite){pixels, offset, dx, dy, width, height, NULL, 1};
        return 0;
    }
    if (!s->runs) {
        if (s->hits >= 3) return 0;
        ++s->hits;
        if (s->hits < 3) return 0;
        s->runs = prepare(s, alpha);
        if (!s->runs) return 0;
    }

    const unsigned char *runs = s->runs;
    if (dx != 1) {
        pixels = (const unsigned short *)runs;
        runs += width * height * 2;
        if (alpha) {
            alpha = runs;
            runs += width * height;
        }
        offset = 0;
        dy = width;
    }

    for (int y = 0; y < height; ++y) {
        int src = offset + y * dy;
        for (int x = 0; x < width;) {
            unsigned command = *runs++;
            int n = (command & 63) + 1;
            if (command >= BLEND) {
                for (int i = x; i < x + n; ++i)
                    dst[i] = phone_blend(pixels[src + i], dst[i], alpha[src + i]);
            } else if (command >= COPY) {
                if (n < 12) {
                    for (int i = x; i < x + n; ++i) dst[i] = pixels[src + i];
                } else {
                    phone_copy_pixels(dst + x, pixels + src + x, n);
                }
            }
            x += n;
        }
        if (y + 1 < height) dst += stride;
    }
    return 1;
}
