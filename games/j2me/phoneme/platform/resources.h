#ifndef PHONE_RESOURCES_H
#define PHONE_RESOURCES_H

#include <stdbool.h>

struct phone_resource {
    const char *path;
    int offset; /* -1 for a file shipped separately */
    unsigned size;
};

bool phone_resources_load(void);
void phone_resources_free(void);
bool phone_resource_directory(const char *path);
const struct phone_resource *phone_resource_find(const char *path);
const unsigned char *phone_resource_data(const struct phone_resource *resource);
const char *phone_resource_next(const char *folder, unsigned *index);

#endif
