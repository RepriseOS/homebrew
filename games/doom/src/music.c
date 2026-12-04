/* SPDX-License-Identifier: GPL-3.0-only */
#include "i_sound.h"
#include "mus2mid.h"
#include "doom_score.h"
#include "eapp.h"
#include <stdlib.h>
#include <string.h>

/* One native sound handle mixes all MIDI voices. Wave and noise tables have
 * power-of-two lengths; their phase is measured in 16.16 sample positions. */
enum {
    RATE = 16000, TICK_MS = 5, BLOCK = RATE * TICK_MS / 1000,
    RING = 72 * BLOCK, TARGET = 56 * BLOCK, MAX_BATCH = 16 * BLOCK
};
static struct voice {
    const int8_t *wave;
    uint32_t mask, phase, step;
    int volume;
} voices[SYNTH_CHANNELS];
static int8_t noise_table[256];
static struct eapp_sound_stream *stream;
struct song {
    struct score *score;
    MEMFILE *converted;
};
static struct song *current;
static int sequence_done;
static int looping, paused_song, volume = 100;
static int16_t output[MAX_BATCH];

static void set_rate(int ch, uint32_t rate)
{
    voices[ch].step = (uint32_t)(((uint64_t)rate << 16) / RATE);
}

static void wave(int ch, const int8_t *data, int len, uint32_t rate, int vol, int pan)
{
    (void)pan;
    voices[ch] = (struct voice){.wave = data, .mask = len - 1, .volume = vol};
    set_rate(ch, rate);
}

static void noise(int ch, uint32_t rate, int vol, int pan)
{
    wave(ch, noise_table, sizeof noise_table, rate, vol, pan);
}

static void set_volume(int ch, int vol, int pan)
{
    (void)pan;
    voices[ch].volume = vol;
}

static void silence(int ch) { voices[ch].wave = NULL; }
static bool active(int ch) { return voices[ch].wave != NULL; }

static boolean init(void)
{
    static const SynthHw hw = {.wave = wave, .noise = noise, .volume = set_volume,
                               .rate = set_rate, .stop = silence, .active = active};
    uint32_t seed = 1;
    for (unsigned i = 0; i < sizeof noise_table; ++i) {
        seed = seed * 1664525u + 1013904223u;
        noise_table[i] = (int8_t)(seed >> 24);
    }
    synth_init(&hw);
    return true;
}

static void *register_song(void *data, int length)
{
    if (!data || length < 4)
        return NULL;
    struct song *song = calloc(1, sizeof *song);
    if (!song)
        return NULL;
    if (!memcmp(data, "MUS\x1a", 4)) {
        MEMFILE *mus = mem_fopen_read(data, length);
        song->converted = mem_fopen_write();
        if (!mus2mid(mus, song->converted)) {
            void *midi;
            size_t bytes;
            mem_get_buf(song->converted, &midi, &bytes);
            song->score = score_open(midi, bytes);
        }
        mem_fclose(mus);
    } else {
        song->score = score_open(data, length);
    }
    if (song->score)
        return song;
    if (song->converted)
        mem_fclose(song->converted);
    free(song);
    return NULL;
}

static void close_stream(void)
{
    eapp_sound_stream_free(stream);
    stream = NULL;
}

static void pause_song(void)
{
    paused_song = 1;
    close_stream();
}

static void resume_song(void)
{
    paused_song = 0;
    if (current && volume && !stream)
        stream = eapp_sound_stream_create(RATE, 1, 16, RING);
}

static void stop(void)
{
    if (current)
        synth_stop(0);
    current = NULL;
    pause_song();
}

static void unregister_song(void *handle)
{
    if (!handle)
        return;
    if (handle == current)
        stop();
    struct song *song = handle;
    free(song->score);
    if (song->converted)
        mem_fclose(song->converted);
    free(song);
}

static void play(void *handle, boolean loop)
{
    stop();
    if (!handle)
        return;
    current = handle;
    looping = loop;
    sequence_done = 0;
    score_rewind(current->score);
    synth_song(0, NULL, 0, 0, volume);
    resume_song();
}

static void music_volume(int value)
{
    volume = value * 100 / 127;
    if (current) {
        synth_volume(0, volume);
        if (!volume)
            close_stream();
        else if (!paused_song && !stream)
            resume_song();
    }
}

static boolean playing(void)
{
    return current && (looping || !sequence_done);
}

static void emit(const NjaEvent *event)
{
    synth_stream_event(0, event);
}

static void render(int16_t *out)
{
    int32_t mix[BLOCK] = {0};
    if (sequence_done && looping) {
        score_rewind(current->score);
        synth_song(0, NULL, 0, 0, volume);
        sequence_done = 0;
    }
    if (!sequence_done && !score_tick(current->score, TICK_MS, emit)) {
        sequence_done = 1;
        synth_stop(0);
    }
    synth_tick(TICK_MS);
    for (unsigned i = 0; i < SYNTH_CHANNELS; ++i) {
        struct voice *v = &voices[i];
        if (!v->wave)
            continue;
        uint32_t phase = v->phase;
        if (v->volume) {
            for (int j = 0; j < BLOCK; ++j) {
                mix[j] += v->wave[(phase >> 16) & v->mask] * v->volume;
                phase += v->step;
            }
        } else {
            phase += BLOCK * v->step;
        }
        v->phase = phase;
    }
    for (int j = 0; j < BLOCK; ++j) {
        int sample = mix[j] / 2;
        if (sample < -32768) sample = -32768;
        if (sample > 32767) sample = 32767;
        out[j] = sample;
    }
}

static void poll(void)
{
    if (!current || paused_song || !stream)
        return;
    unsigned queued = RING - eapp_sound_stream_space(stream);
    if (queued >= TARGET)
        return;
    unsigned frames = (TARGET - queued) / BLOCK * BLOCK;
    if (frames > MAX_BATCH)
        frames = MAX_BATCH;
    for (unsigned i = 0; i < frames; i += BLOCK)
        render(output + i);
    if (frames)
        eapp_sound_stream_write(stream, output, frames);
}

music_module_t DG_music_module = {
    .Init = init, .Shutdown = stop, .SetMusicVolume = music_volume, .PauseMusic = pause_song,
    .ResumeMusic = resume_song, .RegisterSong = register_song, .UnRegisterSong = unregister_song,
    .PlaySong = play, .StopSong = stop, .MusicIsPlaying = playing, .Poll = poll,
};
