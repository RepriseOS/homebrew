#include "resources.h"
#include "eapp.h"
#include <string.h>
#include <strings.h>
#include "resource_index.h"

extern void *ipod_alloc(size_t size);
extern void ipod_free(void *block);
static unsigned char *contents;
static struct eapp_file *graphics;
static const unsigned count = sizeof resources / sizeof resources[0];

static uint32_t checksum(const unsigned char *data, unsigned size)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < size; ++i)
        hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

bool phone_resources_load(void)
{
    if (contents) return true;
    unsigned char *data = ipod_alloc(RESOURCE_BYTES);
    if (!data) return false;

    if (eapp_file_read_all("resources.pak", data, RESOURCE_BYTES) == RESOURCE_BYTES &&
        checksum(data, RESOURCE_BYTES) == RESOURCE_CHECKSUM) {
        contents = data;
        return true;
    }
    ipod_free(data);
    return false;
}

void phone_resources_free(void)
{
    if (graphics) eapp_file_close(graphics);
    graphics = NULL;
    ipod_free(contents);
    contents = NULL;
}

bool phone_resource_directory(const char *path)
{
    return (!strncasecmp(path, "lib", 3) && (path[3] == '/' || !path[3])) ||
           (!strncasecmp(path, "appdb", 5) && (path[5] == '/' || !path[5]));
}

const struct phone_resource *phone_resource_find(const char *path)
{
    for (unsigned i = 0; i < count; ++i)
        if (!strcasecmp(resources[i].path, path)) return &resources[i];
    return NULL;
}

const unsigned char *phone_resource_data(const struct phone_resource *resource)
{
    if (!resource || resource->offset < 0 || !contents) return NULL;
    return contents + resource->offset;
}

const char *phone_resource_next(const char *folder, unsigned *index)
{
    size_t length = strlen(folder);
    while (*index < count) {
        const char *path = resources[(*index)++].path;
        if (strncasecmp(path, folder, length) || path[length] != '/') continue;
        const char *name = path + length + 1;
        if (!strchr(name, '/')) return name;
    }
    return NULL;
}

struct cached_png {
    const char *path;
    unsigned offset, size, hash;
};
static const struct cached_png images[] = {
#include "graphics_index.h"
    {NULL, 0, 0, 0}
};

int ipod_load_cached_png(const unsigned short *name, int length, unsigned char **raw)
{
    if (length <= 0 || name[0] != '/') return -1;
    for (const struct cached_png *entry = images; entry->path; ++entry) {
        int i = 0;
        while (i < length && entry->path[i] && entry->path[i] == name[i]) ++i;
        if (i != length || entry->path[i]) continue;

        if (!graphics) graphics = eapp_file_open("graphics.pak");
        if (!graphics) return -1;

        unsigned char *data = ipod_alloc(entry->size);
        if (!data) return -1;
        if ((eapp_file_position(graphics) == entry->offset || !eapp_file_seek(graphics, entry->offset)) &&
            eapp_file_read(graphics, data, entry->size) == (int)entry->size &&
            checksum(data, entry->size) == entry->hash) {
            *raw = data;
            return entry->size;
        }
        ipod_free(data);
        return -1;
    }
    return -1;
}
