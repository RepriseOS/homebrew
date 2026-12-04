/* SPDX-License-Identifier: GPL-3.0-only */
#include "doom_saves.h"
#include "doomstat.h"
#include "eapp.h"
#include "m_menu.h"
#include "osos-2.0.5.h"
#include <stdlib.h>
#include <string.h>

static uint32_t wad_id;
static void *read_buffer;

static uint32_t hash(uint32_t seed, const void *bytes, size_t size)
{
    const unsigned char *p = bytes;
    while (size--)
        seed = (seed ^ *p++) * 16777619u;
    return seed;
}

void doom_select_wad(const char *path)
{
    /* FAT can return different letter case for the same package path. */
    wad_id = 2166136261u;
    while (*path) {
        unsigned char c = *path++;
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        wad_id = hash(wad_id, &c, 1);
    }
}

char *__wrap_P_SaveGameFile(int slot)
{
    static char name[32];
    snprintf(name, sizeof name, "%08lx-slot%d", (unsigned long)wad_id, slot + 1);
    return name;
}

struct header {
    uint32_t magic, generation, size, checksum;
};

enum { MAGIC = 0x314d4f44, MAX_SAVE = 2 * 1024 * 1024 };

static void copy_name(char *path, size_t size, const char *slot, int index)
{
    snprintf(path, size, "%s-%d.sav", slot, index);
}

/* Read and validate before choosing which generation to load or replace. */
static struct header *latest(const char *name, int *active, int *io_failed)
{
    struct header *best = NULL;
    *active = -1;
    *io_failed = 0;
    for (int i = 0; i < 2; ++i) {
        char path[48];
        copy_name(path, sizeof path, name, i);
        struct header h;
        int length = eapp_data_read(path, &h, sizeof h);
        if (length < 0) {
            if (eapp_file_error() != FileStatus_NotFound)
                *io_failed = 1;
            continue;
        }
        if (length < (int)sizeof h || h.magic != MAGIC || !h.size || h.size > MAX_SAVE ||
            h.size != (unsigned)length - sizeof h ||
            (best && (int32_t)(h.generation - best->generation) <= 0))
            continue;
        struct header *file = malloc(length);
        if (!file || eapp_data_read(path, file, length) != length) {
            *io_failed = 1;
            free(file);
            continue;
        }
        if (memcmp(file, &h, sizeof h) || h.checksum != hash(h.generation, file + 1, h.size)) {
            free(file);
            continue;
        }
        free(best);
        best = file;
        *active = i;
    }
    return best;
}

FILE *doom_read_slot(const char *name)
{
    int active, failed;
    struct header *file = latest(name, &active, &failed);
    if (!file)
        return NULL;
    FILE *stream = fmemopen(file + 1, file->size, "rb");
    if (stream)
        read_buffer = file;
    else
        free(file);
    return stream;
}

void doom_close_slot(FILE *file)
{
    fclose(file);
    free(read_buffer);
    read_buffer = NULL;
}

int doom_write_slot(const char *name, const char *bytes, size_t size)
{
    if (!size || size > MAX_SAVE)
        return 0;
    int active, failed;
    struct header *previous = latest(name, &active, &failed);
    uint32_t generation = previous ? previous->generation + 1 : 1;
    free(previous);
    if (failed)
        return 0;
    size_t length = sizeof(struct header) + size;
    struct header *file = malloc(length);
    if (!file)
        return 0;
    struct header expected = {MAGIC, generation, size, hash(generation, bytes, size)};
    *file = expected;
    memcpy(file + 1, bytes, size);
    char path[48];
    copy_name(path, sizeof path, name, active == 0 ? 1 : 0);
    int ok = eapp_data_write(path, file, length) == 0 &&
             eapp_data_read(path, file, length) == (int)length &&
             !memcmp(file, &expected, sizeof expected) && !memcmp(file + 1, bytes, size);
    free(file);
    return ok;
}

extern int mouseSensitivity, showMessages;
static struct settings {
    uint8_t version, sfx, music, detail, screen, messages, sensitivity;
} last_settings;
static int settings_ready;

void __real_M_LoadDefaults(void);
void __wrap_M_LoadDefaults(void)
{
    __real_M_LoadDefaults();
    struct settings s;
    if (eapp_data_read("settings.dat", &s, sizeof s) == sizeof s && s.version == 1 &&
        s.sfx <= 15 && s.music <= 15 && s.detail <= 1 && s.screen >= 3 && s.screen <= 11 &&
        s.messages <= 1 && s.sensitivity <= 9) {
        sfxVolume = s.sfx;
        musicVolume = s.music;
        detailLevel = s.detail;
        screenblocks = s.screen;
        showMessages = s.messages;
        mouseSensitivity = s.sensitivity;
        last_settings = s;
    }
    settings_ready = 1;
}

void doom_save_settings(void)
{
    struct settings s = {1, sfxVolume, musicVolume, detailLevel, screenblocks,
                         showMessages, mouseSensitivity};
    if (settings_ready && memcmp(&s, &last_settings, sizeof s) &&
        eapp_data_write("settings.dat", &s, sizeof s) == 0)
        last_settings = s;
}

void __wrap_M_SaveDefaults(void)
{
    doom_save_settings();
}
