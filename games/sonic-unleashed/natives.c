#include "vm/vm.h"

/* Palette formats from b.a(byte[], offset, width, height) in the pinned JAR. */
enum { INDEX1 = 512, INDEX2 = 1024, INDEX4 = 5632, INDEX8 = 22018,
       PACKED_RUN = 25840, REPEAT_OR_PIXEL = 10225, LITERAL_OR_REPEAT = 22258 };

static bool expand(const uint8_t *src, unsigned remaining, jint *out, unsigned capacity,
                   unsigned pixels, const jint *palette, unsigned colors, int format,
                   unsigned mask, unsigned shift)
{
    unsigned written = 0;
    while (written < pixels && remaining) {
        unsigned code = *src++, length = 1, index = code;
        --remaining;
        switch (format) {
        case INDEX1: case INDEX2: case INDEX4: {
            unsigned bits = format == INDEX1 ? 1u : (format == INDEX2 ? 2u : 4u);
            if (capacity - written < 8 / bits || colors < (1u << bits)) return false;
            for (unsigned left = 8; left; left -= bits)
                out[written++] = palette[(code >> (left - bits)) & ((1u << bits) - 1)];
            continue;
        }
        case INDEX8:
            break;
        case PACKED_RUN:
            index = code & mask;
            length = (code >> (shift & 31)) + 1;
            break;
        case REPEAT_OR_PIXEL:
            if (code > 127) {
                if (!remaining) return false;
                index = *src++;
                --remaining;
                length = code - 128;
            }
            break;
        case LITERAL_OR_REPEAT:
            if (code > 127) {
                length = code - 128;
                if (length > remaining || length > capacity - written) return false;
                remaining -= length;
                for (unsigned i = 0; i < length; ++i) {
                    index = *src++;
                    if (index >= colors) return false;
                    out[written++] = palette[index];
                }
                continue;
            }
            if (!remaining) return false;
            index = *src++;
            --remaining;
            length = code;
            break;
        default:
            return false;
        }
        if (index >= colors || length > capacity - written) return false;
        for (unsigned i = 0; i < length; ++i) out[written++] = palette[index];
    }
    return written >= pixels;
}

static int decode_pixels(Thread *thread, Slot *a, Slot *result)
{
    (void)thread;
    Object *stream = a[0].ref, *palette = a[3].ref, *out = a[4].ref;
    unsigned offset = a[1].i, pixels = a[2].i;
    if (stream && palette && out && offset <= (unsigned)ARRAY_LEN(stream) &&
        pixels <= (unsigned)ARRAY_LEN(out)) {
        result->i = expand(ARRAY_DATA(stream, uint8_t) + offset, ARRAY_LEN(stream) - offset,
                           ARRAY_DATA(out, jint), ARRAY_LEN(out), pixels, ARRAY_DATA(palette, jint),
                           ARRAY_LEN(palette), a[5].i, a[6].i, a[7].i);
    }
    return NATIVE_OK;
}

static struct {
    Field *mode, *maps, *mapping, *flags, *types, *palette, *images, *widths, *heights;
    Field *counts, *starts, *attributes, *modules, *palettes, *xs, *ys;
    Field *image_width, *image_height, *left, *top, *right, *bottom;
    Field *bounds_key, *cached_edges[4];
    NativeFn blit;
} fields;

static bool ready(Object *sprite)
{
    if (fields.blit) return true;
    Class *image = class_find_loaded("javax/microedition/lcdui/Image");
    if (!image) return false;
    Class *c = sprite->cls;
    fields.mode = class_find_field(c, "n", "I");
    fields.maps = class_find_field(c, "b", "[[S");
    fields.mapping = class_find_field(c, "p", "I");
    fields.flags = class_find_field(c, "q", "I");
    fields.types = class_find_field(c, "u", "[B");
    fields.palette = class_find_field(c, "t", "I");
    fields.images = class_find_field(c, "a", "[[Ljavax/microedition/lcdui/Image;");
    fields.widths = class_find_field(c, "e", "[S");
    fields.heights = class_find_field(c, "f", "[S");
    fields.counts = class_find_field(c, "j", "[B");
    fields.starts = class_find_field(c, "i", "[S");
    fields.attributes = class_find_field(c, "o", "[B");
    fields.modules = class_find_field(c, "m", "[B");
    fields.palettes = class_find_field(c, "n", "[B");
    fields.xs = class_find_field(c, "m", "[S");
    fields.ys = class_find_field(c, "n", "[S");
    fields.image_width = class_find_field(image, "width", "I");
    fields.image_height = class_find_field(image, "height", "I");
    fields.left = class_find_field(c, "w", "I");
    fields.top = class_find_field(c, "x", "I");
    fields.right = class_find_field(c, "y", "I");
    fields.bottom = class_find_field(c, "z", "I");
    fields.bounds_key = class_find_field(c, "boundsKey", "I");
    const char *names[] = {"boundsLeft", "boundsTop", "boundsRight", "boundsBottom"};
    for (int i = 0; i < 4; i++) fields.cached_edges[i] = class_find_field(c, names[i], "I");
    fields.blit = native_lookup("javax/microedition/lcdui/Graphics", "drawRegion0", NULL);
    return fields.blit != NULL;
}

static bool contains(Object *array, unsigned index)
{
    return array && index < (unsigned)ARRAY_LEN(array);
}

static bool cached_drawing(Slot *args)
{
    Object *b = args[0].ref;
    return args[1].ref && ready(b) && b->cls->statics[fields.mode->offset].i != 1 &&
           GET_INT(b, fields.mapping) < 0 && (GET_INT(b, fields.flags) & 0x1000000);
}

struct piece {
    Object *image;
    jint x, y, width, height, transform;
};

static bool bitmap(Object *b, unsigned module, unsigned palette, struct piece *piece)
{
    Object *types = GET_REF(b, fields.types), *images = GET_REF(b, fields.images);
    if (!contains(types, module) || ARRAY_DATA(types, uint8_t)[module] != 0 ||
        !contains(images, palette)) return false;
    Object *row = ARRAY_DATA(images, Object *)[palette];
    if (!contains(row, module)) return false;
    piece->image = ARRAY_DATA(row, Object *)[module];
    if (!piece->image) return false;
    piece->width = GET_INT(piece->image, fields.image_width);
    piece->height = GET_INT(piece->image, fields.image_height);
    Object *ws = GET_REF(b, fields.widths), *hs = GET_REF(b, fields.heights);
    return contains(ws, module) && contains(hs, module) &&
           piece->width == ARRAY_DATA(ws, uint16_t)[module] &&
           piece->height == ARRAY_DATA(hs, uint16_t)[module];
}

static void paint(Thread *thread, Slot graphics, const struct piece *p)
{
    static const int transforms[] = {0, 2, 1, 3, 5, 7, 4, 6};
    Slot args[] = {graphics, {.ref = p->image}, {0}, {0}, {.i = p->width}, {.i = p->height},
                   {.i = transforms[p->transform & 7]}, {.i = p->x}, {.i = p->y}};
    Slot unused = {0};
    fields.blit(thread, args, &unused);
}

static int draw_module(Thread *thread, Slot *a, Slot *result)
{
    Object *b = a[0].ref;
    struct piece p = {.x = a[3].i, .y = a[4].i, .transform = a[5].i};
    if (cached_drawing(a) && bitmap(b, a[2].i, GET_INT(b, fields.palette), &p)) {
        paint(thread, a[1], &p);
        result->i = 1;
    }
    return NATIVE_OK;
}

static int draw_frame(Thread *thread, Slot *a, Slot *result)
{
    Object *b = a[0].ref;
    if (!ready(b) || GET_INT(b, fields.mapping) >= 0) return NATIVE_OK;
    Slot *statics = b->cls->statics;
    bool measuring = statics[fields.mode->offset].i == 1 && !a[1].ref;
    if (!measuring && !cached_drawing(a)) return NATIVE_OK;
    unsigned frame = a[2].i;
    Object *counts = GET_REF(b, fields.counts), *starts = GET_REF(b, fields.starts);
    if (!contains(counts, frame) || !contains(starts, frame)) return NATIVE_OK;
    unsigned count = ARRAY_DATA(counts, uint8_t)[frame];
    int first = ARRAY_DATA(starts, int16_t)[frame];
    struct piece pieces[32];
    if (!count || count > sizeof pieces / sizeof *pieces || first < 0) return NATIVE_OK;

    Object *flags = GET_REF(b, fields.attributes), *modules = GET_REF(b, fields.modules);
    Object *xs = GET_REF(b, fields.xs), *ys = GET_REF(b, fields.ys);
    Object *palettes = GET_REF(b, fields.palettes);
    bool per_piece_palette = (GET_INT(b, fields.flags) & 0x4000) != 0;
    unsigned last = (unsigned)first + count - 1;
    if (!contains(flags, last) || !contains(modules, last) || !contains(xs, last) ||
        !contains(ys, last) || (per_piece_palette && !contains(palettes, last))) return NATIVE_OK;

    /* Validate the whole flat frame before drawing: a nested frame, shape or
     * uncached image must run through Java without drawing the prefix twice. */
    Object *widths = GET_REF(b, fields.widths), *heights = GET_REF(b, fields.heights);
    jint left = INT32_MAX, top = INT32_MAX, right = INT32_MIN, bottom = INT32_MIN;
    unsigned palette = GET_INT(b, fields.palette);
    for (unsigned j = 0; j < count; ++j) {
        unsigned k = first + j;
        unsigned attr = ARRAY_DATA(flags, uint8_t)[k];
        if (attr & 16) return NATIVE_OK;
        unsigned module = ARRAY_DATA(modules, uint8_t)[k] | ((attr & 192) << 2);
        if (per_piece_palette) palette = ARRAY_DATA(palettes, uint8_t)[k];
        struct piece *p = &pieces[j];
        if (measuring) {
            if (!contains(widths, module) || !contains(heights, module)) return NATIVE_OK;
            p->width = ARRAY_DATA(widths, uint16_t)[module];
            p->height = ARRAY_DATA(heights, uint16_t)[module];
        } else if (!bitmap(b, module, palette, p)) {
            return NATIVE_OK;
        }
        int x = ARRAY_DATA(xs, int16_t)[k], y = ARRAY_DATA(ys, int16_t)[k];
        if (a[5].i & 1) x = -x - p->width;
        if (a[5].i & 2) y = -y - p->height;
        p->x = (uint32_t)a[3].i + (uint32_t)x;
        p->y = (uint32_t)a[4].i + (uint32_t)y;
        if (measuring) {
            jint x2 = (uint32_t)p->x + (uint32_t)p->width;
            jint y2 = (uint32_t)p->y + (uint32_t)p->height;
            if (p->x < left) left = p->x;
            if (p->y < top) top = p->y;
            if (x2 > right) right = x2;
            if (y2 > bottom) bottom = y2;
        } else {
            p->transform = a[5].i ^ (attr & 15);
        }
    }
    if (per_piece_palette) SET_INT(b, fields.palette, palette);
    if (measuring) {
        if (left < statics[fields.left->offset].i) statics[fields.left->offset].i = left;
        if (top < statics[fields.top->offset].i) statics[fields.top->offset].i = top;
        if (right > statics[fields.right->offset].i) statics[fields.right->offset].i = right;
        if (bottom > statics[fields.bottom->offset].i) statics[fields.bottom->offset].i = bottom;
    } else {
        for (unsigned j = 0; j < count; ++j) paint(thread, a[1], &pieces[j]);
    }
    result->i = 1;
    return NATIVE_OK;
}

/* The first pass of i.G checks every level object, including objects well
 * outside both camera rectangles. Leave active actors and unusual sprites to
 * the original loop, including its draw ordering and activation rules. */
static struct {
    Class *world, *actor;
    Field *actors, *count, *view, *activation, *scratch;
    Field *order, *kind, *state, *x, *y, *visibility, *params, *box;
    Field *sprite, *flags, *sequence, *step;
    Field *lengths, *starts, *frame, *attributes, *dx, *dy;
} level;

static bool actor_fields(void)
{
    if (level.actors) return true;
    Class *i = class_find_loaded("i"), *g = class_find_loaded("g");
    Class *a = class_find_loaded("a"), *b = class_find_loaded("b");
    if (!i || !g || !a || !b || g->state != CLS_INITIALIZED) return false;
    level.world = i;
    level.actor = g;
    level.count = class_find_field(i, "w", "I");
    level.view = class_find_field(i, "c", "[I");
    level.activation = class_find_field(i, "d", "[I");
    level.scratch = class_find_field(g, "e", "[I");
    level.order = class_find_field(g, "l", "I");
    level.state = class_find_field(g, "o", "I");
    level.kind = class_find_field(g, "k", "I");
    level.x = class_find_field(g, "f", "I");
    level.y = class_find_field(g, "g", "I");
    level.visibility = class_find_field(g, "m", "I");
    level.params = class_find_field(g, "b", "[I");
    level.box = class_find_field(g, "a", "[I");
    level.sprite = class_find_field(a, "a", "Lb;");
    level.flags = class_find_field(a, "c", "I");
    level.sequence = class_find_field(a, "f", "I");
    level.step = class_find_field(a, "g", "I");
    level.lengths = class_find_field(b, "p", "[B");
    level.starts = class_find_field(b, "a", "[S");
    level.frame = class_find_field(b, "q", "[B");
    level.attributes = class_find_field(b, "s", "[B");
    level.dx = class_find_field(b, "o", "[S");
    level.dy = class_find_field(b, "p", "[S");
    level.actors = class_find_field(i, "a", "[Lg;");
    return level.actors != NULL;
}

struct geometry {
    Object *counts, *starts, *attributes, *modules, *palettes, *xs, *ys;
    Object *widths, *heights, *remap;
    bool per_palette;
    jint palette, edges[4];
};

/* Offsets of flipped pieces use the original module size. The bounds of the
 * piece itself use its remapped size, as in b.b(Graphics, ...). */
static bool measure_frame(struct geometry *g, unsigned frame, jint x, jint y, unsigned flags,
                          unsigned depth)
{
    if (depth > 12 || !contains(g->counts, frame) || !contains(g->starts, frame)) return false;
    int start = ARRAY_DATA(g->starts, int16_t)[frame];
    unsigned count = ARRAY_DATA(g->counts, uint8_t)[frame];
    if (!count) return true;
    unsigned last = (unsigned)start + count - 1;
    if (start < 0 || !contains(g->attributes, last) || !contains(g->modules, last) ||
        !contains(g->xs, last) || !contains(g->ys, last) ||
        (g->per_palette && !contains(g->palettes, last))) return false;
    for (unsigned j = start; j <= last; j++) {
        unsigned attr = ARRAY_DATA(g->attributes, uint8_t)[j];
        unsigned module = ARRAY_DATA(g->modules, uint8_t)[j] | ((attr & 192) << 2);
        if (g->per_palette) g->palette = ARRAY_DATA(g->palettes, uint8_t)[j];
        int dx = ARRAY_DATA(g->xs, int16_t)[j], dy = ARRAY_DATA(g->ys, int16_t)[j];
        jint px = (uint32_t)x + ((flags & 1) ? -dx : dx);
        jint py = (uint32_t)y + ((flags & 2) ? -dy : dy);
        if (attr & 16) {
            if (!measure_frame(g, module, px, py, flags ^ (attr & 15), depth + 1)) return false;
            continue;
        }
        if (!contains(g->widths, module) || !contains(g->heights, module)) return false;
        if (flags & 1) px -= (uint32_t)ARRAY_DATA(g->widths, uint16_t)[module];
        if (flags & 2) py -= (uint32_t)ARRAY_DATA(g->heights, uint16_t)[module];
        if (g->remap) {
            if (!contains(g->remap, module)) return false;
            module = ARRAY_DATA(g->remap, int16_t)[module];
            if (!contains(g->widths, module) || !contains(g->heights, module)) return false;
        }
        jint right = (uint32_t)px + ARRAY_DATA(g->widths, uint16_t)[module];
        jint bottom = (uint32_t)py + ARRAY_DATA(g->heights, uint16_t)[module];
        if (px < g->edges[0]) g->edges[0] = px;
        if (py < g->edges[1]) g->edges[1] = py;
        if (right > g->edges[2]) g->edges[2] = right;
        if (bottom > g->edges[3]) g->edges[3] = bottom;
    }
    return true;
}

static bool measure_animation(Object *sprite, int animation, int step, jint x, jint y,
                              unsigned flags, jint *rect)
{
    if (!ready(sprite) || !actor_fields()) return false;
    Object *starts = GET_REF(sprite, level.starts);
    if (!contains(starts, animation)) return false;
    unsigned index = (unsigned)ARRAY_DATA(starts, int16_t)[animation] + step;
    int mapping = GET_INT(sprite, fields.mapping);
    bool per_palette = (GET_INT(sprite, fields.flags) & 0x4000) != 0;
    /* Local geometry is immutable after loading the sprite. Palette-changing
     * frames and live module remaps continue through the full calculation. */
    unsigned key = 0;
    Field *edges[] = {fields.left, fields.top, fields.right, fields.bottom};
    Slot *statics = sprite->cls->statics;
    if (!x && !y && mapping < 0 && !per_palette && index < 65536) {
        key = 1 + index * 4 + (flags & 3);
        if (GET_INT(sprite, fields.bounds_key) == (jint)key) {
            for (int i = 0; i < 4; i++)
                statics[edges[i]->offset].i = rect[i] = GET_INT(sprite, fields.cached_edges[i]);
            statics[fields.mode->offset].i = 0;
            return true;
        }
    }
    Object *frames = GET_REF(sprite, level.frame), *attrs = GET_REF(sprite, level.attributes);
    Object *xs = GET_REF(sprite, level.dx), *ys = GET_REF(sprite, level.dy);
    if (!contains(frames, index) || !contains(attrs, index) ||
        !contains(xs, index) || !contains(ys, index)) return false;
    unsigned attr = ARRAY_DATA(attrs, uint8_t)[index];
    unsigned frame = ARRAY_DATA(frames, uint8_t)[index] | ((attr & 192) << 2);
    int dx = ARRAY_DATA(xs, int16_t)[index], dy = ARRAY_DATA(ys, int16_t)[index];
    struct geometry g = {
        .counts = GET_REF(sprite, fields.counts), .starts = GET_REF(sprite, fields.starts),
        .attributes = GET_REF(sprite, fields.attributes), .modules = GET_REF(sprite, fields.modules),
        .palettes = GET_REF(sprite, fields.palettes), .xs = GET_REF(sprite, fields.xs),
        .ys = GET_REF(sprite, fields.ys), .widths = GET_REF(sprite, fields.widths),
        .heights = GET_REF(sprite, fields.heights), .palette = GET_INT(sprite, fields.palette),
        .per_palette = per_palette,
        .edges = {INT32_MAX, INT32_MAX, INT32_MIN, INT32_MIN},
    };
    if (mapping >= 0) {
        Object *maps = GET_REF(sprite, fields.maps);
        if (!contains(maps, mapping)) return false;
        g.remap = ARRAY_DATA(maps, Object *)[mapping];
        if (!g.remap) return false;
    }
    if (!measure_frame(&g, frame, (uint32_t)x + ((flags & 1) ? -dx : dx),
                       (uint32_t)y + ((flags & 2) ? -dy : dy), flags ^ (attr & 15), 0)) return false;
    if (key) {
        for (int i = 0; i < 4; i++) SET_INT(sprite, fields.cached_edges[i], g.edges[i]);
        SET_INT(sprite, fields.bounds_key, (jint)key);
    }
    for (int i = 0; i < 4; i++) statics[edges[i]->offset].i = rect[i] = g.edges[i];
    statics[fields.mode->offset].i = 0;
    if (g.per_palette) SET_INT(sprite, fields.palette, g.palette);
    return true;
}

static int sprite_bounds(Thread *t, Slot *a, Slot *ret)
{
    (void)t;
    if (contains(a[1].ref, 3))
        ret->i = measure_animation(a[0].ref, a[2].i, a[3].i, a[4].i, a[5].i, a[6].i,
                                   ARRAY_DATA(a[1].ref, jint));
    return NATIVE_OK;
}

static bool animated_bounds(Object *actor, Object *sprite, jint *rect)
{
    int animation = GET_INT(actor, level.sequence), step = GET_INT(actor, level.step);
    if (animation < 0) animation = step = 0;
    else {
        Object *lengths = GET_REF(sprite, level.lengths);
        if (!contains(lengths, animation)) return false;
        int length = ARRAY_DATA(lengths, uint8_t)[animation];
        if (step >= length) step = length - 1;
        if (step < 0) step = 0;
    }
    if (!measure_animation(sprite, animation, step, 0, 0, GET_INT(actor, level.flags), rect))
        return false;
    for (int i = 0; i < 4; i++) {
        uint32_t origin = GET_INT(actor, (i & 1) ? level.y : level.x);
        rect[i] = origin + ((uint32_t)rect[i] << 8);
    }
    return true;
}

static bool intersects(const jint *r, const jint *view)
{
    return r[0] <= view[2] && r[2] >= view[0] && r[1] <= view[3] && r[3] >= view[1];
}

static bool between(jint value, jint a, jint b)
{
    return a < b ? value >= a && value <= b : value >= b && value <= a;
}

enum actor_result { USE_JAVA, ALREADY_VISIBLE, SKIP_ACTOR };

static enum actor_result classify_actor(Object *actor, jint *rect, const jint *view, const jint *activation)
{
    int kind = GET_INT(actor, level.kind), flags = GET_INT(actor, level.flags);
    if (kind == 44 && !GET_INT(actor, level.state)) return USE_JAVA;
    int x = GET_INT(actor, level.x), y = GET_INT(actor, level.y);
    bool trigger = kind == 40 || kind == 43 || kind == 47 || kind == 48 || kind == 57;
    if (trigger || kind == 37 || kind == 38 || kind == 39) {
        Object *box = GET_REF(actor, level.box), *params = GET_REF(actor, level.params);
        if (!contains(box, 3)) return USE_JAVA;
        jint *r = ARRAY_DATA(box, jint);
        if (kind == 39) {
            r[0] = x; r[1] = y; r[2] = (uint32_t)x + 5120; r[3] = (uint32_t)y + 5120;
        } else if (kind == 37 || kind == 38 || kind == 40) {
            unsigned k = kind == 40 ? 5 : 0;
            if (!contains(params, k + 1)) return USE_JAVA;
            const jint *p = ARRAY_DATA(params, jint);
            r[0] = x; r[1] = y;
            if (kind == 40) {
                r[0] += (uint32_t)p[3] << 8;
                r[1] += (uint32_t)p[4] << 8;
            }
            r[2] = r[0] + ((uint32_t)p[k] << 8);
            r[3] = r[1] + ((uint32_t)p[k + 1] << 8);
        } else {
            if (!contains(params, 3)) return USE_JAVA;
            memcpy(r, ARRAY_DATA(params, jint), 4 * sizeof *r);
        }
        memmove(rect, r, 4 * sizeof *r);
    } else {
        Object *sprite = GET_REF(actor, level.sprite);
        if (sprite && !animated_bounds(actor, sprite, rect)) return USE_JAVA;
    }
    int visible = intersects(rect, view);
    if ((between(x, activation[0], activation[2]) && between(y, activation[1], activation[3])) ||
        (trigger && intersects(rect, activation))) visible |= 2;
    if ((kind == 43 || kind == 57) && intersects(rect, activation)) visible |= 1;
    SET_INT(actor, level.visibility, visible);
    if (flags & 0x40000) return SKIP_ACTOR;
    if (kind == 65547 || (flags & 0xc0000000u)) return ALREADY_VISIBLE;
    if (((flags & 0x200000) || kind == 44) && ((visible & 1) || (flags & 0x400000)))
        return ALREADY_VISIBLE;
    if ((flags & 0x200000) && ((visible & 2) || (flags & 0x400000)))
        return ALREADY_VISIBLE;
    return SKIP_ACTOR;
}

static int skip_dormant(Thread *t, Slot *args, Slot *ret)
{
    (void)t;
    jint index = args[0].i;
    ret->i = index;
    if (!actor_fields()) return NATIVE_OK;
    Slot *world = level.world->statics;
    Object *actors = world[level.actors->offset].ref;
    Object *view = world[level.view->offset].ref, *activation = world[level.activation->offset].ref;
    Object *scratch = level.actor->statics[level.scratch->offset].ref;
    jint count = world[level.count->offset].i;
    if (!actors || index < 0 || count > ARRAY_LEN(actors) ||
        !scratch || ARRAY_LEN(scratch) != 4 || !contains(view, 3) || !contains(activation, 3))
        return NATIVE_OK;
    while (index < count) {
        Object *actor = ARRAY_DATA(actors, Object *)[index];
        if (actor) {
            enum actor_result result = classify_actor(actor, ARRAY_DATA(scratch, jint),
                ARRAY_DATA(view, jint), ARRAY_DATA(activation, jint));
            if (result == USE_JAVA) break;
            if (result == ALREADY_VISIBLE) {
                /* A complemented index resumes Java immediately after g.f(). */
                ret->i = ~index;
                return NATIVE_OK;
            }
        }
        index++;
    }
    ret->i = index;
    return NATIVE_OK;
}

static int sort_actors(Thread *t, Slot *args, Slot *ret)
{
    (void)t;
    Object *array = args[0].ref;
    int count = args[1].i;
    if (!array || count < 0 || count > ARRAY_LEN(array) || !actor_fields()) return NATIVE_OK;
    Object **actors = ARRAY_DATA(array, Object *);
    bool sorted = true;
    for (int i = 0; i < count; i++) {
        if (!actors[i]) return NATIVE_OK;
        if (i && GET_INT(actors[i - 1], level.order) > GET_INT(actors[i], level.order))
            sorted = false;
    }
    /* Preserve the JAR's exchange order for actors with equal sort keys. */
    if (!sorted) {
        for (int i = 0; i + 1 < count; i++) {
            for (int j = i + 1; j < count; j++) {
                if (GET_INT(actors[i], level.order) <= GET_INT(actors[j], level.order)) continue;
                Object *temp = actors[i];
                actors[i] = actors[j];
                actors[j] = temp;
            }
        }
    }
    ret->i = 1;
    return NATIVE_OK;
}

void game_register_natives(void)
{
    static const NativeEntry table[] = {
        {"i", "sortActors", "([Lg;I)Z", sort_actors},
        {"i", "skipDormant", "(I)I", skip_dormant},
        {"b", "decodePixels", "([BII[I[IIII)Z", decode_pixels},
        {"b", "drawModule", "(Lb;Ljavax/microedition/lcdui/Graphics;IIII)Z", draw_module},
        {"b", "spriteBounds", "(Lb;[IIIIII)Z", sprite_bounds},
        {"b", "drawFrame", "(Lb;Ljavax/microedition/lcdui/Graphics;IIII)Z", draw_frame},
        {NULL, NULL, NULL, NULL}
    };
    memset(&level, 0, sizeof level);
    memset(&fields, 0, sizeof fields);
    native_register(table);
}
