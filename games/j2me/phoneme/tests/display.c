#include "../display.h"
#include <assert.h>
#include <string.h>

enum { WIDTH = EAPP_SCREEN_WIDTH, HEIGHT = EAPP_SCREEN_HEIGHT, STRIDE = WIDTH + 1 };
static uint16_t java[HEIGHT][WIDTH];
static uint16_t surface[2][HEIGHT][STRIDE];

int main(void)
{
    struct eapp_framebuffer fb = {.width = WIDTH, .height = HEIGHT, .stride_pixels = STRIDE};
    memset(java, 0x11, sizeof java);
    phone_display_present(java[0], WIDTH, HEIGHT, 0, 0, WIDTH, HEIGHT);
    for (unsigned callback = 0; callback < 10; ++callback) {
        uint16_t (*draw)[STRIDE] = surface[callback % 2];
        memset(draw, 0xcc, sizeof surface[0]);
        if (callback == 3) {
            memset(java, 0x22, sizeof java);
            phone_display_present(java[0], WIDTH, HEIGHT, 0, 0, WIDTH, HEIGHT);
            memset(java, 0x33, sizeof java);  /* next Java paint is incomplete */
        }
        fb.pixels = draw[0];
        phone_display_draw(&fb);
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x)
                assert(draw[y][x] == (callback < 3 ? 0x1111 : 0x2222));
            assert(draw[y][WIDTH] == 0xcccc);
        }
    }

    fb.stride_pixels = WIDTH;
    phone_display_draw(&fb);
    for (int i = 0; i < WIDTH * HEIGHT; ++i) assert(fb.pixels[i] == 0x2222);

    phone_display_present(java[0], WIDTH, HEIGHT, 5, 6, 13, 9);
    phone_display_draw(&fb);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int changed = x >= 5 && x < 13 && y >= 6 && y < 9;
            assert(fb.pixels[y * WIDTH + x] == (changed ? 0x3333 : 0x2222));
        }
    }

    uint16_t square[128 * 128];
    for (unsigned i = 0; i < sizeof square / sizeof *square; ++i) square[i] = i + 1;
    phone_display_present(square, 128, 128, 0, 0, 128, 128);
    phone_display_draw(&fb);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int sx = x - (WIDTH - HEIGHT) / 2;
            uint16_t expected = sx < 0 || sx >= HEIGHT ? 0 :
                square[(y * 128 / HEIGHT) * 128 + sx * 128 / HEIGHT];
            assert(fb.pixels[y * WIDTH + x] == expected);
        }
    }
    /* Partial paints that start on odd and even columns. */
    static uint16_t before[WIDTH * HEIGHT];
    for (int x1 = 1; x1 < 9; ++x1) {
        int x2 = x1 + 40 + x1, y1 = 3, y2 = 90;
        memcpy(before, fb.pixels, sizeof before);
        for (unsigned i = 0; i < sizeof square / sizeof *square; ++i) square[i] = i * 3 + x1;
        phone_display_present(square, 128, 128, x1, y1, x2, y2);
        phone_display_draw(&fb);
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                int sx = x - (WIDTH - HEIGHT) / 2, sy = y * 128 / HEIGHT;
                int inside = sx >= 0 && sx < HEIGHT && sy >= y1 && sy < y2;
                sx = sx * 128 / HEIGHT;
                inside = inside && sx >= x1 && sx < x2;
                assert(fb.pixels[y * WIDTH + x] ==
                       (inside ? square[sy * 128 + sx] : before[y * WIDTH + x]));
            }
        }
    }
    uint16_t tower[208 * 160];
    memset(tower, 0x45, sizeof tower);
    phone_display_present(tower, 208, 160, 0, 0, 208, 160);
    memset(tower, 0x67, sizeof tower);
    phone_display_present(tower, 208, 160, 19, 7, 87, 160);
    phone_display_draw(&fb);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int sx = (x - 4) * 2 / 3;
            uint16_t expected = 0;
            if (x >= 4 && x < 316)
                expected = sx >= 19 && sx < 87 && y * 2 / 3 >= 7 ? 0x6767 : 0x4545;
            assert(fb.pixels[y * WIDTH + x] == expected);
        }
    }
    return 0;
}
