#include "renderer.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>

static unsigned reference(unsigned s, unsigned d, unsigned a)
{
    if (a == 255) return s;
    if (a <= 3) return d;
    unsigned w = a >> 3, v = a >> 2;
    unsigned r = ((s >> 11) * w + (d >> 11) * (31 - w)) >> 5;
    unsigned g = (((s >> 5) & 63) * v + ((d >> 5) & 63) * (63 - v)) >> 6;
    unsigned b = ((s & 31) * w + (d & 31) * (31 - w)) >> 5;
    return (r << 11) | (g << 5) | b;
}

static void test_blend(void)
{
    for (unsigned a = 4; a < 255; ++a) {
        for (unsigned s = 0; s < 64; ++s) {
            for (unsigned d = 0; d < 64; ++d) {
                unsigned src = ((s & 31) << 11) | (s << 5) | (31 - (s & 31));
                unsigned dst = ((d & 31) << 11) | (d << 5) | (31 - (d & 31));
                assert(phone_blend(src, dst, a) == reference(src, dst, a));
            }
        }
    }
}

static void test_copy(void)
{
    uint16_t src[324], dst[324], expected[324];
    for (int i = 0; i < 324; ++i) src[i] = i * 139;
    for (int n = 0; n <= 320; ++n) {
        for (int i = 0; i < 2; ++i) {
            for (int j = 1; j <= 2; ++j) {
                memset(dst, 0x55, sizeof dst);
                memcpy(expected, dst, sizeof dst);
                memcpy(expected + j, src + i, n * sizeof(*src));
                phone_copy_pixels(dst + j, src + i, n);
                assert(!memcmp(expected, dst, sizeof dst));
            }
        }
    }
}

enum { SIZE = 36, STRIDE = 35, WIDTH = 32, HEIGHT = 24 };
static uint16_t pixels[SIZE * SIZE];
static unsigned char alpha[SIZE * SIZE];

static void check_region(int dx, int dy, int transparent)
{
    uint16_t expected[HEIGHT * STRIDE], dst[HEIGHT * STRIDE];
    int start = SIZE + 2;
    if (dx < 0) start -= (WIDTH - 1) * dx;
    if (dy < 0) start -= (HEIGHT - 1) * dy;
    const unsigned char *mask = transparent ? alpha : NULL;
    memset(expected, 0x56, sizeof expected);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            int src = start + x * dx + y * dy;
            alpha[src] = x + y + 4;
            if (x < 8) alpha[src] = 3;
            else if (x < 20) alpha[src] = 255;
            expected[y * STRIDE + x] = reference(pixels[src], 0x5656, mask ? mask[src] : 255);
        }
    }

    phone_track_image(pixels);
    for (int i = 0; i < 5; ++i) {
        memset(dst, 0x56, sizeof dst);
        int hit = phone_draw_cached(dst, STRIDE, pixels, mask, start, dx, dy, WIDTH, HEIGHT);
        assert(hit == (i >= 2));
        if (hit) assert(!memcmp(expected, dst, sizeof dst));
    }
    assert(!phone_draw_cached(dst, STRIDE, pixels, mask, start, dx, dy, WIDTH - 1, HEIGHT));
    phone_forget_image(pixels);
    assert(!phone_draw_cached(dst, STRIDE, pixels, mask, start, dx, dy, WIDTH, HEIGHT));
}

int main(void)
{
    test_copy();
    test_blend();
    for (int i = 0; i < SIZE * SIZE; ++i) pixels[i] = i * 73;
    for (int cycle = 0; cycle < 3; ++cycle) {
        for (int x = -1; x <= 1; x += 2) {
            for (int y = -1; y <= 1; y += 2) {
                check_region(x, y * SIZE, 1);
                check_region(x * SIZE, y, 1);
                check_region(x * SIZE, y, 0);
            }
        }
    }
    uint16_t dst[HEIGHT * STRIDE] = {0};
    for (int i = 0; i < SIZE * SIZE; ++i) alpha[i] = i % 2 ? 255 : 0;
    phone_track_image(pixels);
    for (int i = 0; i < 4; ++i)
        assert(!phone_draw_cached(dst, STRIDE, pixels, alpha, 0, 1, SIZE, WIDTH, HEIGHT));
    phone_clear_images();
    return 0;
}
