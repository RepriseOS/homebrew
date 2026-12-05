#include "eapp.h"
#include "music.h"
#include <assert.h>
#include <string.h>

/* A MIDI resource, including harmless padding after its final track. */
static const uint8_t midi[] = {
    'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96,
    'M','T','r','k', 0,0,0,4, 0,0xff,0x2f,0, 0,0
};
enum { SOURCE = 32, BYTES = sizeof midi - 2, PCM = SOURCE + BYTES, SAMPLES = 9000, LONG_SAMPLES = 30000 };
static uint8_t file[PCM + 2 * LONG_SAMPLES];
struct eapp_file { unsigned offset; };
static struct eapp_file handle;
static unsigned reads;

struct eapp_file *eapp_file_open(const char *name)
{
    assert(strcmp(name, "music.pcm") == 0);
    handle.offset = 0;
    return &handle;
}
int eapp_file_read(struct eapp_file *f, void *out, size_t n)
{
    if (n > sizeof file - f->offset) return -1;
    ++reads;
    memcpy(out, file + f->offset, n);
    f->offset += n;
    return (int)n;
}
int eapp_file_seek(struct eapp_file *f, uint32_t offset)
{
    if (offset > sizeof file) return -1;
    f->offset = offset;
    return 0;
}
uint32_t eapp_file_position(const struct eapp_file *f) { return f->offset; }
uint32_t eapp_file_size(const struct eapp_file *f) { (void)f; return sizeof file; }
void eapp_file_close(struct eapp_file *f) { assert(f == &handle); }

int main(void)
{
    uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < BYTES; ++i) hash = (hash ^ midi[i]) * 16777619u;
    uint32_t header[] = {1, hash, BYTES, SOURCE, PCM, SAMPLES - 64, SAMPLES};
    memcpy(file, "PMM1", 4);
    memcpy(file + 4, header, sizeof header);
    memcpy(file + SOURCE, midi, BYTES);
    for (int i = 0; i < SAMPLES; ++i) {
        int16_t sample = 2 * (i - 4500);
        memcpy(file + PCM + i * 2, &sample, sizeof sample);
    }

    struct phone_music song = {0};
    file[SOURCE + 11] ^= 1;
    phone_music_attach(&song, midi, sizeof midi);
    assert(!song.window);
    file[SOURCE + 11] ^= 1;
    phone_music_attach(&song, midi, sizeof midi);
    assert(song.window);
    unsigned reads_after_prefetch = reads;
    int32_t mixed[SAMPLES + 1] = {0};
    phone_music_mix(&song, mixed, SAMPLES + 1, 16384);
    for (int i = 0; i < SAMPLES; ++i) assert(mixed[i] == i - 4500);
    assert(mixed[SAMPLES] == 0);
    phone_music_seek(&song, 100000);
    phone_music_mix(&song, mixed, 1, 16384);
    assert(mixed[0] == -4500 + 2205 - 4500);
    assert(reads == reads_after_prefetch);
    phone_music_close(&song);
    phone_music_shutdown();
    header[5] = header[6] = LONG_SAMPLES;
    memcpy(file + 4, header, sizeof header);
    phone_music_attach(&song, midi, sizeof midi);
    assert(song.window);
    unsigned reads_before_stream = reads;
    memset(mixed, 0, sizeof mixed);
    phone_music_mix(&song, mixed, SAMPLES, 16384);
    assert(reads - reads_before_stream == 2);
    for (int i = 0; i < SAMPLES; ++i) assert(mixed[i] == i - 4500);
    phone_music_close(&song);
    phone_music_shutdown();
    return 0;
}
