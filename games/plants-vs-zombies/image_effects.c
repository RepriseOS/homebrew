#include "vm/vm.h"
#include <stdlib.h>

static bool fits(Object *array, int width, int height)
{
    return array && width > 0 && height > 0 && (int64_t)width * height <= ARRAY_LEN(array);
}

/* The E71 filter uses a linear source index even at the right edge, so the
 * last two columns can sample the following row. Preserve this in the port. */
static int blur(Thread *t, Slot *a, Slot *ret)
{
    Object *source = a[0].ref, *weights = a[3].ref;
    int w = a[1].i, h = a[2].i;
    static const jint kernel[] = {1, 2, 1, 2, 4, 2, 1, 2, 1};
    if (w < 3 || !fits(source, w, h) || !weights || ARRAY_LEN(weights) != 9 ||
        memcmp(ARRAY_DATA(weights, jint), kernel, sizeof kernel)) return NATIVE_OK;
    Array *result = vm_new_prim_array(t, 'I', ARRAY_LEN(source));
    if (!result) return NATIVE_OK;
    const uint32_t *in = ARRAY_DATA(source, uint32_t);
    uint32_t *out = ARRAY_DATA(result, uint32_t);
    int count = w * h;
    for (int i = 0; i < count; i++) {
        unsigned rb = 0, green = 0;
        for (int j = 0; j < 9; j++) {
            size_t index = (size_t)i + (j / 3) * (size_t)w + j % 3;
            if (index >= (unsigned)count) break;
            uint32_t pixel = in[index];
            rb += (pixel & 0x00ff00ffu) * kernel[j];
            green += ((pixel >> 8) & 255) * kernel[j];
        }
        out[i] = (in[i] & 0xff000000u) | ((rb >> 4) & 0x00ff00ffu) | ((green >> 4) << 8);
    }
    ret->ref = (Object *)result;
    return NATIVE_OK;
}

static int sharpen(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    int w = a[2].i, h = a[3].i, strength = a[4].i;
    if (!fits(a[0].ref, w, h) || !fits(a[1].ref, w, h) ||
        strength < -32768 || strength > 32768) return NATIVE_OK;
    const uint32_t *in = ARRAY_DATA(a[0].ref, uint32_t);
    uint32_t *out = ARRAY_DATA(a[1].ref, uint32_t);
    for (int i = 0; i < w * h; i++) {
        uint32_t src = in[i], blurred = out[i], result = src & 0xff000000u;
        for (int shift = 0; shift < 24; shift += 8) {
            int channel = (src >> shift) & 255;
            int delta = channel - (int)((blurred >> shift) & 255);
            int value = channel + strength * delta / 4096;
            if (value < 0) value = 0;
            if (value > 255) value = 255;
            result |= (unsigned)value << shift;
        }
        out[i] = result;
    }
    ret->i = 1;
    return NATIVE_OK;
}

static uint32_t filtered(const uint32_t *in, int w, int h, int fx, int fy,
                         int unit, uint32_t background)
{
    int x = unit == 65536 ? fx >> 16 : fx / 100;
    int y = unit == 65536 ? fy >> 16 : fy / 100;
    if (x < -1 || x >= w || y < -1 || y >= h) return background;
    unsigned u = fx - x * unit, v = fy - y * unit;
    int x1 = x < w - 1 ? x + 1 : x, y1 = y < h - 1 ? y + 1 : y;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    uint32_t p[] = {in[y*w+x], in[y*w+x1], in[y1*w+x], in[y1*w+x1]};
    if (unit == 65536) {
        /* The rotation fades the samples that coincide with an image edge. */
        if (x == x1) {
            if (!x) p[0] = p[2] = 0;
            if (x == w - 1) p[1] = p[3] = 0;
        }
        if (y == y1) {
            if (!y) p[0] = p[1] = 0;
            if (y == h - 1) p[2] = p[3] = 0;
        }
    }
    uint64_t weights[] = {(uint64_t)(unit-u)*(unit-v), (uint64_t)u*(unit-v),
                          (uint64_t)(unit-u)*v, (uint64_t)u*v};
    uint64_t alpha = 0;
    for (int i = 0; i < 4; i++) {
        weights[i] *= p[i] >> 24;
        alpha += weights[i];
    }
    uint32_t result = (uint32_t)(unit == 65536 ? alpha >> 32 : alpha / 10000) << 24;
    for (int shift = 0; shift < 24; shift += 8) {
        uint64_t sum = 0;
        for (int i = 0; i < 4; i++) sum += weights[i] * ((p[i] >> shift) & 255);
        unsigned channel = unit == 65536 ? (unsigned)(sum >> 32) / 255 : (unsigned)(sum / 2550000);
        result |= channel << shift;
    }
    return result;
}

static int resample(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    int w = a[1].i, h = a[2].i;
    Object *source = a[0].ref, *dest = a[3].ref, *config = a[5].ref;
    if (!a[4].i || source == dest || !fits(source, w, h) || w > 2048 || h > 2048 ||
        !config || ARRAY_LEN(config) < 4) return NATIVE_OK;
    const jint *p = ARRAY_DATA(config, jint);
    int dw, dh, xx, xy, yx, yy, ox = 0, oy = 0, unit;
    if (p[0] == 2 && p[1] > 0 && p[1] <= 400 && p[2] > 0 && p[2] <= 400) {
        dw = w * p[1] / 100; dh = h * p[2] / 100;
        xx = 10000 / p[1]; yy = 10000 / p[2]; xy = yx = 0;
        unit = 100;
    } else if (p[0] == 1 && p[1] >= -65536 && p[1] <= 65536 && p[2] >= -65536 && p[2] <= 65536) {
        xx = yy = p[2]; yx = p[1]; xy = -p[1];
        dw = (abs(xx) * w + abs(yx) * h + 65535) >> 16;
        dh = (abs(xy) * w + abs(yy) * h + 65535) >> 16;
        ox = w * 32768 - dw * xx / 2 - dh * yx / 2;
        oy = h * 32768 - 65536 + dw * yx / 2 - dh * yy / 2;
        unit = 65536;
    } else return NATIVE_OK;
    if (!fits(dest, dw, dh)) return NATIVE_OK;
    const uint32_t *in = ARRAY_DATA(source, uint32_t);
    uint32_t *out = ARRAY_DATA(dest, uint32_t);
    uint32_t background = p[3] > 0 ? (uint32_t)p[3] : 0;
    for (int y = 0; y < dh; y++) {
        int fx = ox + y * yx, fy = oy + y * yy;
        for (int x = 0; x < dw; x++, fx += xx, fy += xy)
            *out++ = filtered(in, w, h, fx, fy, unit, background);
    }
    Class *v = class_find_loaded("v");
    v->statics[class_find_field(v, "c", "I")->offset].i = dw;
    v->statics[class_find_field(v, "d", "I")->offset].i = dh;
    ret->i = 1;
    return NATIVE_OK;
}

void register_image_effects(void)
{
    static const NativeEntry table[] = {
        {"v", "blur", "([III[I)[I", blur},
        {"v", "sharpen", "([I[IIII)Z", sharpen},
        {"v", "resample", "([III[IZ[I)Z", resample},
        {NULL, NULL, NULL, NULL}
    };
    native_register(table);
}
