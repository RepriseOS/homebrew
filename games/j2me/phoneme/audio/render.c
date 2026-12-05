#include "fka_song.h"
#include "fka_eas.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

/* Render the same 64-sample MIDI blocks as the runtime mixer. */
int main(int argc, char **argv)
{
    int linear_volume = argc == 5 && strcmp(argv[4], "--linear-volume") == 0;
    if (argc != 4 && !linear_volume) return 1;
    FILE *input = fopen(argv[2], "rb");
    if (!input || fseek(input, 0, SEEK_END)) return 1;
    long size = ftell(input);
    if (size <= 0 || size > 1 << 24 || fseek(input, 0, SEEK_SET)) return 1;
    unsigned char *data = malloc(size);
    if (!data || fread(data, 1, size, input) != (size_t)size) return 1;
    fclose(input);
    FkaSong song = {0};
    if (fka_parse_smf(data, size, &song) || !song.count ||
        song.duration > 900000000u || fka_eas_load_bank(argv[1])) return 1;
    free(data);
    void *synth = fka_eas_open();
    FILE *output = fopen(argv[3], "wb");
    if (!output || !synth) return 1;
    unsigned event = 0, samples = 0;
    while ((uint64_t)samples * 1000000 < (uint64_t)song.duration * 22050 || event < song.count) {
        uint64_t end = (uint64_t)(samples + 64) * 1000000 / 22050;
        while (event < song.count && song.ev[event].t <= end) {
            FkaEvent *e = &song.ev[event++];
            if (e->kind == FKA_EV_SHORT) {
                unsigned char message[] = {e->status, e->d1, e->d2};
                int status = e->status & 0xf0;
                /* Sonic uses CC7 values of 9 to 16. Match the previous iPod
                   port's linear response before TinySoundFont cubes CC7. */
                if (linear_volume && status == 0xb0 && e->d1 == 7)
                    message[2] = (unsigned char)lround(127 * cbrt(e->d2 / 127.0));
                fka_eas_write(synth, message, status == 0xc0 || status == 0xd0 ? 2 : 3);
            } else if (e->kind == FKA_EV_SYSEX) {
                fka_eas_write(synth, song.pool + e->d, e->d1 | (e->d2 << 8));
            }
        }
        short pcm[64];
        fka_eas_render(pcm);
        if (fwrite(pcm, sizeof(short), 64, output) != 64) return 1;
        samples += 64;
    }
    printf("%u\n", samples);
    fka_eas_silence(synth, 0);
    for (unsigned tail = 0; tail < 22050 * 2; tail += 64) {
        short pcm[64];
        int peak = 0;
        fka_eas_render(pcm);
        for (int i = 0; i < 64; ++i) if (abs(pcm[i]) > peak) peak = abs(pcm[i]);
        if (!peak && tail > 2205) break;
        if (fwrite(pcm, sizeof(short), 64, output) != 64) return 1;
    }
    fka_eas_close(synth);
    fka_eas_shutdown();
    fka_song_free(&song);
    return fclose(output) != 0;
}
