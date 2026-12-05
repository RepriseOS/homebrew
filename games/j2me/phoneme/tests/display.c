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
    phone_display_present(java[0], WIDTH, HEIGHT);
    for (unsigned callback = 0; callback < 10; ++callback) {
        uint16_t (*draw)[STRIDE] = surface[callback % 2];
        memset(draw, 0xcc, sizeof surface[0]);
        if (callback == 3) {
            memset(java, 0x22, sizeof java);
            phone_display_present(java[0], WIDTH, HEIGHT);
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

    uint16_t square[128 * 128];
    for (unsigned i = 0; i < sizeof square / sizeof *square; ++i) square[i] = i + 1;
    phone_display_present(square, 128, 128);
    phone_display_draw(&fb);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int sx = x - (WIDTH - HEIGHT) / 2;
            uint16_t expected = sx < 0 || sx >= HEIGHT ? 0 :
                square[(y * 128 / HEIGHT) * 128 + sx * 128 / HEIGHT];
            assert(fb.pixels[y * WIDTH + x] == expected);
        }
    }
    return 0;
}
