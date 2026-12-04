/* SPDX-License-Identifier: GPL-3.0-only */

#include "eapp.h"
#include "w_file.h"
#include "z_zone.h"

struct wad_stream {
    wad_file_t wad;
    struct eapp_file *file;
};

/* DoomGeneric selects this backend by symbol for its default file class. */
extern wad_file_class_t stdc_wad_file;

static wad_file_t *open_wad(char *path)
{
    struct eapp_file *file = eapp_file_open(path);
    if (!file)
        return NULL;

    struct wad_stream *stream = Z_Malloc(sizeof *stream, PU_STATIC, NULL);
    stream->wad = (wad_file_t){.file_class = &stdc_wad_file, .length = eapp_file_size(file)};
    stream->file = file;
    return &stream->wad;
}

static void close_wad(wad_file_t *wad)
{
    struct wad_stream *stream = (struct wad_stream *)wad;
    eapp_file_close(stream->file);
    Z_Free(stream);
}

static size_t read_wad(wad_file_t *wad, unsigned offset, void *buffer, size_t length)
{
    struct wad_stream *stream = (struct wad_stream *)wad;
    struct eapp_file *file = stream->file;
    if (!length || offset >= wad->length)
        return 0;
    if (offset != eapp_file_position(file) && eapp_file_seek(file, offset) < 0)
        return 0;
    if (length > wad->length - offset)
        length = wad->length - offset;

    size_t done = 0;
    while (done < length) {
        int count = eapp_file_read(file, (uint8_t *)buffer + done, length - done);
        if (count <= 0)
            break;
        done += (size_t)count;
    }
    return done;
}

wad_file_class_t stdc_wad_file = {open_wad, close_wad, read_wad};
