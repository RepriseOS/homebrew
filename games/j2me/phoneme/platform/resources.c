#include "resources.h"
#include "eapp.h"
#include <string.h>
#include <strings.h>
#include "resource_index.h"

extern void *ipod_alloc(size_t size);
extern void ipod_free(void *block);
static unsigned char *contents;
static const unsigned count = sizeof resources / sizeof resources[0];

bool phone_resources_load(void)
{
    if (contents) return true;
    unsigned char *data = ipod_alloc(RESOURCE_BYTES);
    if (!data) return false;

    if (eapp_file_read_all("resources.pak", data, RESOURCE_BYTES) == RESOURCE_BYTES) {
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < RESOURCE_BYTES; ++i)
            hash = (hash ^ data[i]) * 16777619u;
        if (hash == RESOURCE_CHECKSUM) {
            contents = data;
            return true;
        }
    }
    ipod_free(data);
    return false;
}

void phone_resources_free(void)
{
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
