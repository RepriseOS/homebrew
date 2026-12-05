#include "display.h"
#include <string.h>

/* The SDK swaps its borrowed surface on every callback, including Java sleeps. */
static _Alignas(4) uint16_t screen[EAPP_SCREEN_HEIGHT][EAPP_SCREEN_WIDTH];
static int source_width, source_height, draw_width, draw_height;
static uint16_t column[EAPP_SCREEN_WIDTH];
static unsigned row_offset[EAPP_SCREEN_HEIGHT];

static void copy_screen(uint16_t *dest, const uint16_t *src)
{
#if defined(__arm__) && !defined(__thumb__)
    _Static_assert(sizeof screen % 32 == 0, "full screen must contain whole copy blocks");
    if ((((uintptr_t)dest | (uintptr_t)src) & 3) == 0) {
        const uint16_t *end = src + sizeof screen / sizeof *src;
        __asm__ volatile(
            "1: ldmia %[src]!, {r3-r10}\n"
            "   stmia %[dest]!, {r3-r10}\n"
            "   cmp %[src], %[end]\n"
            "   bne 1b"
            : [src] "+&r"(src), [dest] "+&r"(dest)
            : [end] "r"(end)
            : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "cc", "memory");
        return;
    }
#endif
    memcpy(dest, src, sizeof screen);
}

void phone_display_present(const uint16_t *pixels, int width, int height)
{
    if (!pixels || width <= 0 || height <= 0 ||
        width > EAPP_SCREEN_WIDTH || height > EAPP_SCREEN_HEIGHT)
        return;

    if (width == EAPP_SCREEN_WIDTH && height == EAPP_SCREEN_HEIGHT) {
        source_width = width;
        source_height = height;
        copy_screen(screen[0], pixels);
        return;
    }

    if (source_width != width || source_height != height) {
        source_width = width;
        source_height = height;
        draw_width = EAPP_SCREEN_WIDTH;
        draw_height = draw_width * height / width;
        if (draw_height > EAPP_SCREEN_HEIGHT) {
            draw_height = EAPP_SCREEN_HEIGHT;
            draw_width = draw_height * width / height;
        }
        for (int x = 0; x < draw_width; ++x) column[x] = x * width / draw_width;
        for (int y = 0; y < draw_height; ++y) row_offset[y] = (y * height / draw_height) * width;
        memset(screen, 0, sizeof screen);
    }
    int left = (EAPP_SCREEN_WIDTH - draw_width) / 2;
    int top = (EAPP_SCREEN_HEIGHT - draw_height) / 2;
    for (int y = 0; y < draw_height; ++y) {
        const uint16_t *row = pixels + row_offset[y];
        for (int x = 0; x < draw_width; ++x)
            screen[top + y][left + x] = row[column[x]];
    }
}

void phone_display_draw(const struct eapp_framebuffer *fb)
{
    if (!fb->pixels || fb->width != EAPP_SCREEN_WIDTH ||
        fb->height != EAPP_SCREEN_HEIGHT || fb->stride_pixels < fb->width)
        return;
    if (fb->stride_pixels == EAPP_SCREEN_WIDTH) {
        copy_screen(fb->pixels, screen[0]);
        return;
    }
    for (unsigned y = 0; y < EAPP_SCREEN_HEIGHT; ++y)
        memcpy(fb->pixels + y * fb->stride_pixels, screen[y], sizeof screen[y]);
}
