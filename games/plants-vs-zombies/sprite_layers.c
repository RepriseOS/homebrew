#include "vm/vm.h"

/* The E71 animation stores a group's ordered tracks in five-int records.
 * Each track selects a positioned image for the current animation frame. */
static struct {
    Class *resources, *image;
    Field *counts, *order, *groups, *images, *tracks, *frames;
    Field *image_id, *x, *y, *width, *height;
    NativeFn draw;
} layers;

static bool ready(void)
{
    if (layers.draw) return true;
    Class *ar = class_find_loaded("ar"), *ac = class_find_loaded("ac");
    Class *af = class_find_loaded("af"), *cn = class_find_loaded("cn");
    Class *bi = class_find_loaded("bi"), *bk = class_find_loaded("bk");
    Class *img = class_find_loaded("javax/microedition/lcdui/Image");
    if (!ar || !ac || !af || !cn || !img || !bi || !bk ||
        ar->state != CLS_INITIALIZED || bi->state != CLS_INITIALIZED || bk->state != CLS_INITIALIZED)
        return false;
    layers.resources = ar;
    layers.image = img;
    layers.counts = class_find_field(ar, "a", "[I");
    layers.order = class_find_field(ar, "a", "[[I");
    layers.groups = class_find_field(ar, "a", "[Lac;");
    layers.images = class_find_field(ar, "a", "[Ljavax/microedition/lcdui/Image;");
    layers.tracks = class_find_field(ac, "a", "[Laf;");
    layers.frames = class_find_field(af, "a", "[Lcn;");
    layers.image_id = class_find_field(cn, "h", "I");
    layers.x = class_find_field(cn, "a", "I");
    layers.y = class_find_field(cn, "b", "I");
    layers.width = class_find_field(img, "width", "I");
    layers.height = class_find_field(img, "height", "I");
    if (!layers.counts || !layers.order || !layers.groups || !layers.images ||
        !layers.tracks || !layers.frames || !layers.image_id || !layers.x ||
        !layers.y || !layers.width || !layers.height) return false;
    layers.draw = native_lookup("javax/microedition/lcdui/Graphics", "drawRegion", NULL);
    return layers.draw != NULL;
}

static Object *element(Object *array, unsigned index)
{
    if (!array || index >= (unsigned)ARRAY_LEN(array)) return NULL;
    return ARRAY_DATA(array, Object *)[index];
}

static int draw_layers(Thread *t, Slot *a, Slot *ret)
{
    if (!a[0].ref || !ready()) return NATIVE_OK;
    Slot *statics = layers.resources->statics;
    unsigned group = a[1].i, frame = a[2].i;
    Object *counts = statics[layers.counts->offset].ref;
    if (!counts || group >= (unsigned)ARRAY_LEN(counts) / 3) return NATIVE_OK;
    int count = ARRAY_DATA(counts, jint)[group * 3 + 2];
    Object *order = element(statics[layers.order->offset].ref, group);
    Object *animation = element(statics[layers.groups->offset].ref, group);
    enum { MAX_TRACKS = 55 };
    if (!order || !animation || count < 0 || count > MAX_TRACKS || count > ARRAY_LEN(order) / 5)
        return NATIVE_OK;
    Object *tracks = GET_REF(animation, layers.tracks);
    Object *images = statics[layers.images->offset].ref;
    const jint *entries = ARRAY_DATA(order, jint);
    struct { Object *image; unsigned x, y; } parts[MAX_TRACKS];
    unsigned used = 0;
    bool mirror = a[8].i != 0;

    /* Validate before drawing so the original Java path can handle unusual
     * data without painting a translucent layer twice. */
    for (int i = 0; i < count; ++i, entries += 5) {
        if (entries[4]) continue;
        unsigned track_id = entries[0], bit = track_id - (unsigned)a[5].i;
        if (a[5].i != -1 && a[6].i != -1 && bit < 32 && ((unsigned)a[6].i & (1u << bit))) continue;
        Object *track = element(tracks, track_id);
        Object *pose = track ? element(GET_REF(track, layers.frames), frame) : NULL;
        if (!pose) return NATIVE_OK;
        int id = GET_INT(pose, layers.image_id);
        if (id < 0) continue;
        Object *image = element(images, id);
        if (!image || image->cls != layers.image) return NATIVE_OK;
        jint x = GET_INT(pose, layers.x), y = GET_INT(pose, layers.y);
        if (x == INT32_MIN || y == INT32_MIN) return NATIVE_OK;
        parts[used].image = image;
        parts[used].x = (unsigned)a[3].i + (mirror ? -(x / 4096) : x / 4096);
        parts[used].y = (unsigned)a[4].i + y / 4096;
        used++;
    }

    unsigned flags = a[7].i;
    int transform = ((flags & 1) << 1) | ((flags & 2) >> 1);
    for (unsigned i = 0; i < used; ++i) {
        Object *image = parts[i].image;
        Slot region[] = {a[0], {.ref = image}, {0}, {0}, {.i = GET_INT(image, layers.width)},
                         {.i = GET_INT(image, layers.height)}, {.i = transform},
                         {.i = parts[i].x}, {.i = parts[i].y}, {.i = mirror ? 24 : 20}};
        layers.draw(t, region, ret);
        if (t->exception) return NATIVE_OK;
    }
    ret->i = 1;
    return NATIVE_OK;
}

void register_sprite_layers(void)
{
    static const NativeEntry table[] = {
        {"ce", "drawLayers", "(Ljavax/microedition/lcdui/Graphics;IIIIIIIZ)Z", draw_layers},
        {NULL, NULL, NULL, NULL}
    };
    memset(&layers, 0, sizeof layers);
    native_register(table);
}
