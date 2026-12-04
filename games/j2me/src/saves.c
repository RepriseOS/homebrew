#include "saves.h"
#include "eapp.h"
#include "osos-2.0.5.h"
#include "pal/pal.h"
#include <stdbool.h>
#include <string.h>

/* A serialized RMS payload must fit in the game's Java heap. */
enum { MAX_PAYLOAD = 656 * 1024 };

/* A failed SDK rename can leave a complete, checksummed snapshot in .tmp. */
static const char *const copies[] = {"records.0", "records.1", "records.0.tmp", "records.1.tmp"};
static const char *const legacy[] = {"records.bin", "records.bin.tmp"};
static int active;
static uint32_t generation;

/* Little-endian on the iPod. The checksum covers the generation and payload. */
struct header {
    char magic[4];
    uint32_t generation, size, checksum;
};

static uint32_t checksum(uint32_t serial, const uint8_t *bytes, size_t size)
{
    uint32_t hash = (2166136261u ^ serial) * 16777619u;
    for (size_t i = 0; i < size; i++)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* Legacy files have no checksum. Walk both the suite's keys and the embedded
 * Nano Java record stores before accepting an interrupted write as a save. */
static bool valid_records(const uint8_t *p, size_t size)
{
    while (size) {
        if (size < 6) return false;
        size_t key = ((unsigned)p[0] << 8) | p[1];
        if (!key || key > size - 6) return false;
        uint32_t blob = be32(p + 2 + key);
        p += 6 + key;
        size -= 6 + key;
        if (blob < 27 || blob > size || memcmp(p, "NJRS\1", 5)) return false;
        uint32_t next_id = be32(p + 19);
        uint32_t count = be32(p + 23);
        size_t pos = 27;
        uint32_t previous = 0;
        for (uint32_t i = 0; i < count; i++) {
            if (blob - pos < 8) return false;
            uint32_t id = be32(p + pos);
            uint32_t length = be32(p + pos + 4);
            pos += 8;
            if (id <= previous || id >= next_id || length > blob - pos) return false;
            previous = id;
            pos += length;
        }
        if (pos != blob || !next_id) return false;
        p += blob;
        size -= blob;
    }
    return true;
}

/* A missing file leaves *seen clear. A malformed file counts as seen so
 * damage to every copy cannot look like a first launch. */
static uint8_t *read_file(const char *name, size_t *size, bool *seen)
{
    uint8_t prefix[512];
    int length = eapp_data_read(name, prefix, sizeof prefix);
    if (length < 0) {
        if (eapp_file_error() != FileStatus_NotFound) pal_fatal("Cannot read saved records");
        return NULL;
    }
    *seen = true;
    if (!length || (size_t)length > MAX_PAYLOAD + sizeof(struct header)) return NULL;
    uint8_t *data = eapp_alloc(length);
    if (!data) pal_fatal("Out of memory reading save");
    if ((size_t)length <= sizeof prefix)
        memcpy(data, prefix, length);
    else if (eapp_data_read(name, data, length) != length)
        pal_fatal("Incomplete save read");
    *size = length;
    return data;
}

size_t saves_load(uint8_t **payload)
{
    active = -1;
    generation = 0;
    *payload = NULL;
    size_t chosen_size = 0;
    bool seen = false;
    for (unsigned i = 0; i < sizeof copies / sizeof copies[0]; i++) {
        size_t size;
        uint8_t *file = read_file(copies[i], &size, &seen);
        if (!file) continue;
        struct header h;
        if (size >= sizeof h) {
            memcpy(&h, file, sizeof h);
            uint8_t *bytes = file + sizeof h;
            uint32_t distance = h.generation - generation;
            if (!memcmp(h.magic, "GDS1", 4) && h.size == size - sizeof h &&
                h.checksum == checksum(h.generation, bytes, h.size) && valid_records(bytes, h.size) &&
                (active < 0 || (distance && distance < 0x80000000u))) {
                if (*payload) eapp_free(*payload);
                memmove(file, bytes, h.size);
                *payload = file;
                chosen_size = h.size;
                active = i % 2;
                generation = h.generation;
                continue;
            }
        }
        eapp_free(file);
    }
    if (active >= 0) return chosen_size;

    for (unsigned i = 0; i < 2; i++) {
        size_t size;
        uint8_t *file = read_file(legacy[i], &size, &seen);
        if (!file) continue;
        if (valid_records(file, size)) {
            *payload = file;
            return size;
        }
        eapp_free(file);
    }
    if (seen) pal_fatal("No valid save copy found");
    return 0;
}

void saves_write(const uint8_t *payload, size_t size)
{
    if (size > MAX_PAYLOAD || !valid_records(payload, size)) pal_fatal("Invalid game save");
    int target = active == 0 ? 1 : 0;
    struct header h = {{'G', 'D', 'S', '1'}, generation + 1, size, 0};
    h.checksum = checksum(h.generation, payload, size);
    size_t length = sizeof h + size;
    uint8_t *file = eapp_alloc(length);
    if (!file) pal_fatal("Out of memory saving game");
    memcpy(file, &h, sizeof h);
    memcpy(file + sizeof h, payload, size);
    bool ok = eapp_data_write(copies[target], file, length) == 0;
    if (ok) {
        /* Reuse the buffer to verify what the host actually persisted. */
        ok = eapp_data_read(copies[target], file, length) == (int)length &&
             !memcmp(file, &h, sizeof h) && !memcmp(file + sizeof h, payload, size);
    }
    eapp_free(file);
    if (!ok) pal_fatal("Game save failed");
    active = target;
    generation = h.generation;
}
