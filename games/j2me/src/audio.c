#include "audio.h"
#include "eapp.h"
#include "pal/pal.h"

#ifdef J2ME_SOUND
enum { RATE = 16000, BLOCK = 80, RING = 32 * BLOCK, TARGET = 20 * BLOCK };

static struct voice {
    const int8_t *wave;
    const int16_t *pcm;
    uint32_t length, phase, step;
    int volume;
} voices[SYNTH_CHANNELS];
static int8_t noise_table[256];
static struct eapp_sound_stream *stream;
static bool initialized, resume_stream;

static void set_rate(int ch, uint32_t rate)
{
    voices[ch].step = (uint32_t)(((uint64_t)rate << 16) / RATE);
}

static void wave(int ch, const int8_t *data, int count, uint32_t rate, int vol, int pan)
{
    (void)pan;
    voices[ch] = (struct voice){.wave = data, .length = count, .volume = vol};
    set_rate(ch, rate);
}

static void noise(int ch, uint32_t rate, int vol, int pan)
{
    wave(ch, noise_table, sizeof noise_table, rate, vol, pan);
}

static void pcm(int ch, const int16_t *data, uint32_t count, uint32_t rate, int vol, int pan)
{
    (void)pan;
    voices[ch] = (struct voice){.pcm = data, .length = count, .volume = vol};
    set_rate(ch, rate);
}

static void volume(int ch, int vol, int pan)
{
    (void)pan;
    voices[ch].volume = vol;
}

static void stop(int ch) { voices[ch] = (struct voice){0}; }
static bool active(int ch) { return voices[ch].pcm || voices[ch].wave; }

static void open_stream(void)
{
    if (!initialized) {
        static const SynthHw hw = {wave, noise, pcm, volume, set_rate, stop, active};
        uint32_t seed = 1;
        for (unsigned i = 0; i < sizeof noise_table; i++) {
            seed = seed * 1664525u + 1013904223u;
            noise_table[i] = (int8_t)(seed >> 24);
        }
        synth_init(&hw);
        initialized = true;
    }
    if (!stream) stream = eapp_sound_stream_create(RATE, 1, 16, RING);
}

void audio_close(void)
{
    if (stream) eapp_sound_stream_free(stream);
    stream = NULL;
}

void audio_pause(void)
{
    resume_stream = stream != NULL;
    audio_close();
}

void audio_resume(void)
{
    if (resume_stream) open_stream();
    resume_stream = false;
}

static void render(int16_t *out)
{
    int32_t mix[BLOCK] = {0};
    synth_tick(1000 * BLOCK / RATE);
    for (unsigned ch = 0; ch < SYNTH_CHANNELS; ch++) {
        struct voice *v = &voices[ch];
        if (v->wave) {
            for (unsigned i = 0; i < BLOCK; i++) {
                mix[i] += v->wave[(v->phase >> 16) & (v->length - 1)] * v->volume;
                v->phase += v->step;
            }
        } else if (v->pcm) {
            for (unsigned i = 0; i < BLOCK && v->pcm; i++) {
                mix[i] += (*v->pcm * v->volume) >> 8;
                v->phase += v->step;
                unsigned consumed = v->phase >> 16;
                if (consumed >= v->length) stop(ch);
                else {
                    v->pcm += consumed;
                    v->length -= consumed;
                    v->phase &= 0xffff;
                }
            }
        }
    }
    for (unsigned i = 0; i < BLOCK; i++) {
        int value = mix[i] / 2;
        if (value > 32767) value = 32767;
        if (value < -32768) value = -32768;
        out[i] = (int16_t)value;
    }
}

void audio_pump(void)
{
    if (!stream) return;
    unsigned queued = RING - eapp_sound_stream_space(stream);
    if (queued >= TARGET) return;
    static int16_t buffer[TARGET];
    unsigned frames = (TARGET - queued) / BLOCK * BLOCK;
    for (unsigned i = 0; i < frames; i += BLOCK) render(buffer + i);
    if (frames) eapp_sound_stream_write(stream, buffer, frames);
}

bool pal_audio_available(void) { return true; }
void pal_audio_stop(int slot) { if (initialized) synth_stop(slot); }
void pal_audio_volume(int slot, int value) { if (initialized) synth_volume(slot, value); }
void pal_audio_song(int slot, const NjaEvent *events, uint32_t count, uint32_t start, int value)
{
    open_stream();
    synth_song(slot, events, count, start, value);
}
void pal_audio_pcm(int slot, const int16_t *data, uint32_t count, uint32_t rate, uint32_t start, int value)
{
    open_stream();
    synth_pcm(slot, data, count, rate, start, value);
}
#else
bool pal_audio_available(void) { return false; }
void pal_audio_stop(int slot) { (void)slot; }
void pal_audio_volume(int slot, int volume) { (void)slot; (void)volume; }
void pal_audio_song(int slot, const NjaEvent *events, uint32_t count, uint32_t start, int volume)
{
    (void)slot; (void)events; (void)count; (void)start; (void)volume;
}
void pal_audio_pcm(int slot, const int16_t *pcm, uint32_t count, uint32_t rate, uint32_t start, int volume)
{
    (void)slot; (void)pcm; (void)count; (void)rate; (void)start; (void)volume;
}

void audio_pump(void) {}
void audio_close(void) {}
void audio_pause(void) {}
void audio_resume(void) {}
#endif
