#include "display.h"
#include <string.h>

/* The SDK swaps its borrowed surface on every callback, including Java sleeps. */
static _Alignas(4) uint16_t screen[EAPP_SCREEN_HEIGHT][EAPP_SCREEN_WIDTH];
static int source_width, source_height, draw_width, draw_height;
/* The byte offset in a source row of each drawn column. */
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

typedef uint32_t __attribute__((may_alias)) pixel_pair;

static uint32_t source_pixel(const uint16_t *row, unsigned offset)
{
    return *(const uint16_t *)((const char *)row + offset);
}

/* Draws the columns from `first` up to `last` of a row. Eight at a time go two
 * pixels per store, the rest one by one. */
static void scale_row(uint16_t *out, const uint16_t *row, int first, int last)
{
    int x = first;
    if (x < last && ((uintptr_t)(out + x) & 2)) {
        out[x] = source_pixel(row, column[x]);
        ++x;
    }
    for (; last - x >= 8; x += 8) {
        pixel_pair *pair = (pixel_pair *)(out + x);
        const uint16_t *from = column + x;
        pair[0] = source_pixel(row, from[0]) | source_pixel(row, from[1]) << 16;
        pair[1] = source_pixel(row, from[2]) | source_pixel(row, from[3]) << 16;
        pair[2] = source_pixel(row, from[4]) | source_pixel(row, from[5]) << 16;
        pair[3] = source_pixel(row, from[6]) | source_pixel(row, from[7]) << 16;
    }
    for (; x < last; ++x)
        out[x] = source_pixel(row, column[x]);
}

void phone_display_present(const uint16_t *pixels, int width, int height,
                           int x1, int y1, int x2, int y2)
{
    if (!pixels || width <= 0 || height <= 0 ||
        width > EAPP_SCREEN_WIDTH || height > EAPP_SCREEN_HEIGHT)
        return;

    int resized = source_width != width || source_height != height;
    if (resized || x1 < 0 || y1 < 0 || x2 > width || y2 > height || x1 >= x2 || y1 >= y2) {
        x1 = y1 = 0;
        x2 = width;
        y2 = height;
    }
    source_width = width;
    source_height = height;

    if (width == EAPP_SCREEN_WIDTH && height == EAPP_SCREEN_HEIGHT) {
        if (x2 - x1 == width && y2 - y1 == height) {
            copy_screen(screen[0], pixels);
        } else {
            for (int y = y1; y < y2; ++y)
                memcpy(&screen[y][x1], pixels + y * width + x1, (x2 - x1) * sizeof(*pixels));
        }
        return;
    }

    if (resized) {
        draw_width = EAPP_SCREEN_WIDTH;
        draw_height = draw_width * height / width;
        if (draw_height > EAPP_SCREEN_HEIGHT) {
            draw_height = EAPP_SCREEN_HEIGHT;
            draw_width = draw_height * width / height;
        }
        for (int x = 0; x < draw_width; ++x) column[x] = x * width / draw_width * sizeof(*pixels);
        for (int y = 0; y < draw_height; ++y) row_offset[y] = (y * height / draw_height) * width;
        memset(screen, 0, sizeof screen);
    }
    int left = (EAPP_SCREEN_WIDTH - draw_width) / 2;
    int top = (EAPP_SCREEN_HEIGHT - draw_height) / 2;
    int first = (x1 * draw_width + width - 1) / width;
    int last = (x2 * draw_width + width - 1) / width;
    int begin = (y1 * draw_height + height - 1) / height;
    int end = (y2 * draw_height + height - 1) / height;
    for (int y = begin; y < end; ++y) {
        uint16_t *out = screen[top + y] + left;
        if (y > begin && row_offset[y] == row_offset[y - 1]) {
            memcpy(out + first, screen[top + y - 1] + left + first, (last - first) * sizeof(*out));
            continue;
        }
        const uint16_t *row = pixels + row_offset[y];
        scale_row(out, row, first, last);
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
