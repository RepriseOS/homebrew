/* SPDX-License-Identifier: GPL-3.0-only */

#include "doom_port.h"

#include <stdio.h>
#include <stdlib.h>

#include "deh_str.h"
#include "i_sound.h"
#include "s_sound.h"
#include "sounds.h"
#include "w_wad.h"
#include "z_zone.h"

/* Bound by i_sound.c under FEATURE_SOUND; nothing resamples here. */
int use_libsamplerate = 0;
float libsamplerate_scale = 0.65f;

struct sfx_pcm {
    uint32_t rate, length;
    uint32_t holders; /* Channels playing the block. */
    uint8_t samples[];
};

/* The host mixer has eight voices. The soundtrack owns one. */
enum { SFX_CHANNELS = 7 };
static struct eapp_sound *channels[SFX_CHANNELS];
static struct sfx_pcm *channel_pcm[SFX_CHANNELS];
static boolean sfx_prefix;

static boolean sound_init(boolean use_sfx_prefix)
{
    if (snd_channels > SFX_CHANNELS)
        snd_channels = SFX_CHANNELS;
    sfx_prefix = use_sfx_prefix;
    return true;
}

/* Frees the channel's sound and lets the zone purge its block again. */
static void release(int channel)
{
    eapp_sound_free(channels[channel]);
    channels[channel] = NULL;
    struct sfx_pcm *pcm = channel_pcm[channel];
    if (pcm && !--pcm->holders)
        Z_ChangeTag(pcm, PU_CACHE);
    channel_pcm[channel] = NULL;
}

static void sound_shutdown(void)
{
    for (int i = 0; i < SFX_CHANNELS; ++i)
        release(i);
}

static void sound_name(sfxinfo_t *sfx, char name[9])
{
    if (sfx->link)
        sfx = sfx->link;
    snprintf(name, 9, sfx_prefix ? "ds%s" : "%s", DEH_String(sfx->name));
}

static int sound_lump(sfxinfo_t *sfx)
{
    char name[9];
    sound_name(sfx, name);
    return W_CheckNumForName(name);
}

static struct sfx_pcm *reserve_samples(sfxinfo_t *sfx, unsigned size, bool preload)
{
    if (size < 8 || size > UINT32_MAX - sizeof(struct sfx_pcm))
        return NULL;
    return doom_cache_alloc(sizeof(struct sfx_pcm) + size, &sfx->driver_data, preload);
}

static struct sfx_pcm *read_samples(sfxinfo_t *sfx, unsigned size)
{
    struct sfx_pcm *pcm = sfx->driver_data;
    uint8_t *raw = pcm->samples;
    W_ReadLump(sfx->lumpnum, raw);
    uint32_t length = raw[4] | raw[5] << 8 | raw[6] << 16 | (uint32_t)raw[7] << 24;
    if (raw[0] != 3 || raw[1] != 0 || length > size - 8 || length <= 48) {
        Z_Free(pcm);
        return NULL;
    }

    /* DMX has an 8-byte header and 16 padding samples at each end. */
    pcm->rate = raw[2] | raw[3] << 8;
    pcm->length = length - 32;
    pcm->holders = 0;
    for (unsigned i = 0; i < pcm->length; ++i)
        raw[i] = raw[i + 24] ^ 0x80;
    return pcm;
}

static struct sfx_pcm *sound_pcm(sfxinfo_t *sfx)
{
    if (sfx->link)
        sfx = sfx->link;
    if (sfx->driver_data)
        return sfx->driver_data;
    if (sfx->lumpnum < 0)
        sfx->lumpnum = sound_lump(sfx);
    if (sfx->lumpnum < 0)
        return NULL;
    unsigned size = W_LumpLength(sfx->lumpnum);
    if (!reserve_samples(sfx, size, false))
        return NULL;
    return read_samples(sfx, size);
}

static void sound_params(int channel, int vol, int sep)
{
    if (channel < 0 || channel >= SFX_CHANNELS || !channels[channel])
        return;
    eapp_sound_set_volume(channels[channel], (uint32_t)vol * EAPP_SOUND_VOLUME_MAX / 127);
    int pan = sep < 1 ? -127 : sep > 255 ? 127 : sep - 128; /* NORM_SEP is 128. */
    eapp_sound_set_pan(channels[channel], pan * EAPP_SOUND_PAN_MAX / 127);
}

static int sound_start(sfxinfo_t *sfx, int channel, int vol, int sep)
{
    if (channel < 0 || channel >= SFX_CHANNELS)
        return -1;
    release(channel);
    struct sfx_pcm *pcm = sound_pcm(sfx);
    if (!pcm)
        return -1;
    if (!pcm->holders++)
        Z_ChangeTag(pcm, PU_STATIC);
    channel_pcm[channel] = pcm;
    channels[channel] = eapp_sound_create(pcm->samples, pcm->length, pcm->rate, 1, 8);
    if (!channels[channel]) {
        release(channel);
        return -1;
    }
    sound_params(channel, vol, sep);
    eapp_sound_play(channels[channel]);
    return channel;
}

static void sound_stop(int channel)
{
    if (channel >= 0 && channel < SFX_CHANNELS)
        release(channel);
}

static boolean sound_playing(int channel)
{
    return channel >= 0 && channel < SFX_CHANNELS && eapp_sound_playing(channels[channel]);
}

static void sound_update(void)
{
    for (int i = 0; i < SFX_CHANNELS; ++i)
        if (channels[i] && !eapp_sound_playing(channels[i]))
            release(i);
}

struct sound_candidate {
    sfxinfo_t *sfx;
    unsigned size;
    int offset;
};

static int by_size(const void *left, const void *right)
{
    const struct sound_candidate *a = left, *b = right;
    return (a->size > b->size) - (a->size < b->size);
}

static int by_offset(const void *left, const void *right)
{
    const struct sound_candidate *a = left, *b = right;
    return (a->offset > b->offset) - (a->offset < b->offset);
}

static void sound_cache(sfxinfo_t *sounds, int count)
{
    struct sound_candidate candidates[NUMSFX];
    unsigned total = 0, pending = 0;
    for (int i = 1; i < count && i < NUMSFX; ++i) {
        sfxinfo_t *sfx = &sounds[i];
        if (sfx->link)
            continue;
        int lump = sfx->lumpnum = sound_lump(sfx);
        if (lump >= 0)
            candidates[total++] = (struct sound_candidate){sfx, W_LumpLength(lump),
                                                           lumpinfo[lump].position};
    }

    /* Fit as many effects as possible in the space left by this map. */
    qsort(candidates, total, sizeof *candidates, by_size);
    for (unsigned i = 0; i < total; ++i) {
        struct sound_candidate item = candidates[i];
        struct sfx_pcm *pcm = item.sfx->driver_data;
        if (pcm) {
            doom_keep_preloaded(pcm);
        } else if (reserve_samples(item.sfx, item.size, true)) {
            candidates[pending++] = item;
        }
    }

    /* Reservations survive until every WAD read below completes. */
    qsort(candidates, pending, sizeof *candidates, by_offset);
    for (unsigned i = 0; i < pending; ++i)
        read_samples(candidates[i].sfx, candidates[i].size);
}

static snddevice_t sound_devices[] = {
    SNDDEVICE_SB,   SNDDEVICE_PAS,         SNDDEVICE_GUS,
    SNDDEVICE_WAVEBLASTER, SNDDEVICE_SOUNDCANVAS, SNDDEVICE_AWE32,
};

sound_module_t DG_sound_module = {
    sound_devices, sizeof sound_devices / sizeof sound_devices[0],
    sound_init,    sound_shutdown,
    sound_lump,    sound_update,
    sound_params,  sound_start,
    sound_stop,    sound_playing,
    sound_cache,
};
