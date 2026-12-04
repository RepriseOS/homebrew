#ifndef REPRISE_JPEG_H
#define REPRISE_JPEG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct jpeg_reader;
struct jpeg_reader *jpeg_open(const uint8_t *bytes, size_t size, int *width, int *height);
bool jpeg_decode(struct jpeg_reader *reader, uint16_t *pixels);
void jpeg_close(struct jpeg_reader *reader);
#endif
