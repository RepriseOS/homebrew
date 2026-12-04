#include "vm/vm.h"

/* Each inclusive UTF-16 range occupies two code units in the E71 bitmap font.
 * Every glyph has three metrics in the parallel string. */
static int glyph_offset(Thread *thread, Slot *args, Slot *result)
{
    Object *ranges = args[0].ref;
    if (!ranges) {
        NPE(thread);
        return NATIVE_OK;
    }
    const jchar *pairs = str_chars(ranges);
    int length = str_length(ranges);
    int glyph = 0, ch = args[1].i;
    for (int i = 0; i + 1 < length; i += 2) {
        int first = pairs[i], last = pairs[i + 1];
        if (ch >= first && ch <= last) {
            result->i = (glyph + ch - first) * 3;
            return NATIVE_OK;
        }
        glyph += last - first + 1;
    }
    if (length & 1)
        vm_throw_newf(thread, "java/lang/StringIndexOutOfBoundsException", "String index out of range: %d", length);
    result->i = -1;
    return NATIVE_OK;
}

static struct {
    Class *font, *resources, *image;
    Field *ranges, *metrics, *upper, *heights, *atlases, *images, *bitmap;
    Field *image_width, *image_height;
    NativeFn blit;
} fonts;

static bool font_fields(void)
{
    if (fonts.blit) return true;
    Class *ai = class_find_loaded("ai"), *au = class_find_loaded("au");
    Class *p = class_find_loaded("p"), *img = class_find_loaded("javax/microedition/lcdui/Image");
    if (!ai || !au || !p || !img || au->state != CLS_INITIALIZED) return false;
    fonts.font = ai;
    fonts.resources = au;
    fonts.image = img;
    fonts.ranges = class_find_field(ai, "b", "[Ljava/lang/String;");
    fonts.metrics = class_find_field(ai, "a", "[Ljava/lang/String;");
    fonts.upper = class_find_field(ai, "a", "[Z");
    fonts.heights = class_find_field(ai, "b", "[I");
    fonts.atlases = class_find_field(ai, "a", "[I");
    fonts.images = class_find_field(au, "a", "[Lp;");
    fonts.bitmap = class_find_field(p, "a", "Ljava/lang/Object;");
    fonts.image_width = class_find_field(img, "width", "I");
    fonts.image_height = class_find_field(img, "height", "I");
    fonts.blit = native_lookup("javax/microedition/lcdui/Graphics", "drawRegion0", NULL);
    return fonts.blit != NULL;
}

static bool has_index(Object *a, unsigned i)
{
    return a && i < (unsigned)ARRAY_LEN(a);
}

/* The E71 font stores x, y and advance as triples in UTF-16 strings.
 * Resolve them from the current font arrays so resource reloads take effect. */
static bool metrics(unsigned font, unsigned ch, int *x, int *y, int *width)
{
    if (!font_fields()) return false;
    Slot *s = fonts.font->statics;
    Object *ranges = s[fonts.ranges->offset].ref, *upper = s[fonts.upper->offset].ref;
    Object *data = s[fonts.metrics->offset].ref;
    if (!has_index(ranges, font) || !has_index(upper, font) || !has_index(data, font)) return false;
    Object *range = ARRAY_DATA(ranges, Object *)[font], *metric = ARRAY_DATA(data, Object *)[font];
    if (!range || !metric || (str_length(range) & 1)) return false;
    if (ARRAY_DATA(upper, uint8_t)[font] &&
        ((ch >= 'a' && ch <= 'z') || (ch >= 0xe0 && ch <= 0xfe && ch != 0xf7))) ch -= 32;
    const jchar *pairs = str_chars(range);
    unsigned offset = 0;
    for (int i = 0; i < str_length(range); i += 2) {
        unsigned lo = pairs[i], hi = pairs[i + 1];
        if (ch >= lo && ch <= hi) {
            unsigned k = 3 * (offset + ch - lo);
            if (k + 2 >= (unsigned)str_length(metric)) return false;
            const jchar *m = str_chars(metric) + k;
            *x = m[0]; *y = m[1]; *width = m[2];
            return true;
        }
        offset += hi - lo + 1;
    }
    *x = -1;
    *width = ch == ' ' ? 4 : 0;
    return true;
}

static int glyph_width(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    int x, y, width;
    ret->i = metrics(a[1].i, a[0].i, &x, &y, &width) ? width : -1;
    return NATIVE_OK;
}

static int draw_glyph(Thread *t, Slot *a, Slot *ret)
{
    int x, y, width;
    unsigned font = a[4].i;
    if (!a[0].ref || !metrics(font, a[1].i, &x, &y, &width)) return NATIVE_OK;
    if (x >= 0) {
        Slot *s = fonts.font->statics;
        Object *heights = s[fonts.heights->offset].ref, *atlases = s[fonts.atlases->offset].ref;
        if (!has_index(heights, font) || !has_index(atlases, font)) return NATIVE_OK;
        int height = ARRAY_DATA(heights, jint)[font];
        unsigned id = ARRAY_DATA(atlases, jint)[font];
        Object *images = fonts.resources->statics[fonts.images->offset].ref;
        if (!has_index(images, id)) return NATIVE_OK;
        Object *entry = ARRAY_DATA(images, Object *)[id];
        if (entry) {
            Object *img = GET_REF(entry, fonts.bitmap);
            if (!img || img->cls != fonts.image) return NATIVE_OK;
            int w = GET_INT(img, fonts.image_width) - x, h = GET_INT(img, fonts.image_height) - y;
            if (width > w) width = w;
            if (height > h) height = h;
            if (width > 0 && height > 0) {
                Slot region[] = {a[0], {.ref = img}, {.i = x}, {.i = y}, {.i = width},
                                 {.i = height}, {0}, a[2], a[3]};
                fonts.blit(t, region, ret);
            }
        }
    }
    ret->i = 1;
    return NATIVE_OK;
}

static int next_set_bit(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    int start = a[1].i;
    unsigned bits = (unsigned)(a[0].i >> (start & 31));
    ret->i = start < 32 && bits ? (jint)((unsigned)start + __builtin_ctz(bits)) : -1;
    return NATIVE_OK;
}

/* Entities use fixed-stride slots. Plants store a cell number and zombies a row. */
static int next_in_row(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    Object *slots = a[0].ref;
    int stride = a[1].i, field = a[2].i, index = a[3].i, limit = a[4].i;
    int row = a[5].i;
    ret->i = index;
    if (!slots || stride <= 0 || (unsigned)field >= (unsigned)stride ||
        index < 0 || index >= limit || (int64_t)stride * limit > ARRAY_LEN(slots))
        return NATIVE_OK;
    const jint *data = ARRAY_DATA(slots, jint);
    for (; index < limit; index++) {
        const jint *slot = data + index * stride;
        if (slot[0] == -1) continue;
        int cell = slot[field];
        if ((a[6].i ? cell / 9 : cell) == row) break;
    }
    ret->i = index;
    return NATIVE_OK;
}

static int contains_frame(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    unsigned bit = (unsigned)a[0].i - (unsigned)a[1].i;
    ret->i = bit < 32 && ((unsigned)a[2].i & (1u << bit));
    return NATIVE_OK;
}

void register_image_effects(void);
void register_sprite_layers(void);

void game_register_natives(void)
{
    static const NativeEntry table[] = {
        {"ar", "a", "(III)Z", contains_frame},
        {"r", "nextInRow", "([IIIIIIZ)I", next_in_row},
        {"b", "a", "(II)I", next_set_bit},
        {"ai", "glyphWidth", "(CI)I", glyph_width},
        {"ai", "drawGlyph", "(Ljavax/microedition/lcdui/Graphics;CIII)Z", draw_glyph},
        {"ai", "glyphOffset", "(Ljava/lang/String;C)I", glyph_offset},
        {NULL, NULL, NULL, NULL}
    };
    memset(&fonts, 0, sizeof fonts);
    register_image_effects();
    register_sprite_layers();
    native_register(table);
}
