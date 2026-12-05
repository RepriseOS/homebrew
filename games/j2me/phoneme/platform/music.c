#include "music.h"
#include "eapp.h"
#include <stdlib.h>
#include <string.h>

enum { WINDOW = 8192, SHORT_CUE_SAMPLES = 24576, MAX_TRACKS = 128 };
struct entry { uint32_t hash, size, source, samples, body, length; };
static struct eapp_file *bank;
static struct entry table[MAX_TRACKS];
static unsigned count;
static int checked;

static int read_at(unsigned offset, void *dest, unsigned bytes)
{
    if (eapp_file_position(bank) != offset && eapp_file_seek(bank, offset)) return 0;
    return eapp_file_read(bank, dest, bytes) == (int)bytes;
}

static void open_bank(void)
{
    uint32_t header[2];
    checked = 1;
    bank = eapp_file_open("music.pcm");
    if (!bank) return;
    if (read_at(0, header, sizeof header) && !memcmp(header, "PMM1", 4) &&
        header[1] <= MAX_TRACKS && read_at(sizeof header, table, header[1] * sizeof *table)) {
        count = header[1];
    } else {
        eapp_file_close(bank);
        bank = NULL;
    }
}

void phone_music_attach(struct phone_music *music, const uint8_t *data, int size)
{
    if (size < 14 || memcmp(data, "MThd", 4)) return;
    if (!checked) open_bank();
    if (!bank) return;
    /* Some handset resource readers include padding after the last MIDI track. */
    unsigned end = 14, tracks = (data[10] << 8) | data[11];
    if (memcmp(data + 4, "\0\0\0\6", 4)) return;
    while (tracks--) {
        if ((unsigned)size - end < 8 || memcmp(data + end, "MTrk", 4)) return;
        uint32_t len = ((uint32_t)data[end+4] << 24) | (data[end+5] << 16) |
                       (data[end+6] << 8) | data[end+7];
        end += 8;
        if (len > (unsigned)size - end) return;
        end += len;
    }
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < end; i++) hash = (hash ^ data[i]) * 16777619u;
    for (unsigned i = 0; i < count; ++i) {
        const struct entry *e = &table[i];
        if (e->hash != hash || e->size != end) continue;
        unsigned capacity = eapp_file_size(bank);
        if (e->source > capacity || end > capacity - e->source ||
            e->samples > capacity || e->length > (capacity - e->samples) / 2 ||
            !e->body || e->body > e->length) continue;
        uint8_t check[512];
        unsigned copied = 0;
        while (copied < end) {
            unsigned n = end - copied;
            if (n > sizeof check) n = sizeof check;
            if (!read_at(e->source + copied, check, n) || memcmp(check, data + copied, n)) break;
            copied += n;
        }
        if (copied != end) continue;
        /* A short cue can restart from RAM, including its release tail. */
        if (e->length <= SHORT_CUE_SAMPLES) {
            unsigned bytes = e->length * sizeof(short);
            music->window = malloc(bytes);
            if (music->window && read_at(e->samples, music->window, bytes)) {
                music->available = e->length;
            } else {
                free(music->window);
                music->window = NULL;
            }
        }
        if (!music->window) music->window = malloc(WINDOW * sizeof(short));
        if (!music->window) return;
        music->offset = e->samples;
        music->body = e->body;
        music->samples = e->length;
        return;
    }
}

void phone_music_seek(struct phone_music *music, uint64_t usec)
{
    uint64_t sample = usec * 22050 / 1000000;
    music->position = sample > music->body ? music->body : (unsigned)sample;
}

void phone_music_mix(struct phone_music *music, int32_t *out, int count, int gain)
{
    while (count && music->position < music->samples) {
        unsigned offset = music->position - music->first;
        if (offset >= music->available) {
            unsigned n = music->samples - music->position;
            if (n > WINDOW) n = WINDOW;
            if (!read_at(music->offset + 2 * music->position, music->window, n * 2)) return;
            music->first = music->position;
            music->available = n;
            offset = 0;
        }
        unsigned n = music->available - offset;
        if (n > (unsigned)count) n = (unsigned)count;
        const short *input = music->window + offset;
        for (unsigned i = 0; i < n; ++i) *out++ += (input[i] * gain) >> 15;
        music->position += n;
        count -= (int)n;
    }
}
void phone_music_close(struct phone_music *music)
{
    free(music->window);
    memset(music, 0, sizeof *music);
}
void phone_music_shutdown(void)
{
    if (bank) eapp_file_close(bank);
    bank = NULL;
    checked = 0;
    count = 0;
}
