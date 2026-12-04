#include "jpeg.h"
#include "tjpgd.h"
#include <stdlib.h>
#include <string.h>

struct jpeg_reader {
    JDEC decoder;
    uint32_t workspace[1536];
    const uint8_t *next;
    size_t remaining;
    uint16_t *pixels;
};

static size_t read_bytes(JDEC *decoder, uint8_t *buffer, size_t size)
{
    struct jpeg_reader *reader = decoder->device;
    if (size > reader->remaining) size = reader->remaining;
    if (buffer) memcpy(buffer, reader->next, size);
    reader->next += size;
    reader->remaining -= size;
    return size;
}

static int write_block(JDEC *decoder, void *block, JRECT *rect)
{
    struct jpeg_reader *reader = decoder->device;
    const uint16_t *src = block;
    unsigned width = rect->right - rect->left + 1;
    for (unsigned y = rect->top; y <= rect->bottom; y++) {
        memcpy(reader->pixels + y * decoder->width + rect->left, src, width * sizeof *src);
        src += width;
    }
    return 1;
}

struct jpeg_reader *jpeg_open(const uint8_t *bytes, size_t size, int *width, int *height)
{
    struct jpeg_reader *reader = malloc(sizeof *reader);
    if (!reader) return NULL;
    reader->next = bytes;
    reader->remaining = size;
    if (jd_prepare(&reader->decoder, read_bytes, reader->workspace,
                   sizeof reader->workspace, reader) != JDR_OK) {
        free(reader);
        return NULL;
    }
    *width = reader->decoder.width;
    *height = reader->decoder.height;
    return reader;
}

bool jpeg_decode(struct jpeg_reader *reader, uint16_t *pixels)
{
    reader->pixels = pixels;
    return jd_decomp(&reader->decoder, write_block, 0) == JDR_OK;
}

void jpeg_close(struct jpeg_reader *reader)
{
    free(reader);
}
