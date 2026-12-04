/* SPDX-License-Identifier: GPL-3.0-only */
#include "doom_score.h"
#include <stdlib.h>
#include <string.h>

/* A MIDI track needs just its next tick and cursor. The IWAD lump stays
 * pinned by Doom until UnRegisterSong, including when playback loops. */
struct track {
    const uint8_t *start, *end, *next;
    uint32_t tick;
    unsigned status;
};

struct score {
    unsigned tracks, division;
    uint32_t tempo, tick;
    uint64_t credit;
    struct track track[];
};

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (unsigned)p[2] << 8 | p[3];
}

static bool varlen(struct track *t, uint32_t *value)
{
    *value = 0;
    for (unsigned i = 0; i < 4 && t->next < t->end; ++i) {
        uint8_t b = *t->next++;
        *value = (*value << 7) | (b & 127);
        if (!(b & 128))
            return true;
    }
    return false;
}

static void advance(struct track *t)
{
    uint32_t delta;
    if (!varlen(t, &delta) || delta > UINT32_MAX - t->tick)
        t->next = t->end;
    else
        t->tick += delta;
}

void score_rewind(struct score *s)
{
    s->tick = 0;
    s->tempo = 500000;
    s->credit = 0;
    for (unsigned i = 0; i < s->tracks; ++i) {
        struct track *t = &s->track[i];
        t->next = t->start;
        t->tick = t->status = 0;
        advance(t);
    }
}

struct score *score_open(const void *midi, size_t length)
{
    const uint8_t *p = midi;
    if (length < 14 || memcmp(p, "MThd", 4))
        return NULL;
    unsigned header = be32(p + 4), format = p[8] << 8 | p[9];
    unsigned tracks = p[10] << 8 | p[11], division = p[12] << 8 | p[13];
    if (header < 6 || header > length - 8 || format > 1 || !tracks || !division ||
        tracks > (length - 8 - header) / 8 || ((division & 0x8000) && !(division & 255)))
        return NULL;
    struct score *s = calloc(1, sizeof *s + tracks * sizeof(struct track));
    if (!s)
        return NULL;
    s->division = division;
    size_t pos = 8 + header;
    while (s->tracks < tracks && length - pos >= 8) {
        const uint8_t *chunk = p + pos;
        unsigned size = be32(chunk + 4);
        pos += 8;
        if (size > length - pos)
            break;
        if (!memcmp(chunk, "MTrk", 4)) {
            s->track[s->tracks++] = (struct track){.start = p + pos, .end = p + pos + size};
        }
        pos += size;
    }
    if (s->tracks != tracks) {
        free(s);
        return NULL;
    }
    score_rewind(s);
    return s;
}

static bool event(struct score *s, struct track *t, void (*emit)(const NjaEvent *))
{
    unsigned status = *t->next;
    if (status & 128)
        ++t->next;
    else
        status = t->status;
    if (status >= 0x80 && status < 0xf0) {
        t->status = status;
        unsigned count = (status >> 4 == 12 || status >> 4 == 13) ? 1 : 2;
        if (t->end - t->next < (int)count || t->next[0] >= 128 ||
            (count == 2 && t->next[1] >= 128))
            return false;
        NjaEvent e = {.status = status, .d1 = t->next[0]};
        if (count == 2) e.d2 = t->next[1];
        emit(&e);
        t->next += count;
        return true;
    }
    if (status != 0xff && status != 0xf0 && status != 0xf7)
        return false;
    t->status = 0;
    int type = -1;
    if (status == 0xff) {
        if (t->next == t->end)
            return false;
        type = *t->next++;
    }
    uint32_t size;
    if (!varlen(t, &size) || size > (size_t)(t->end - t->next) || type == 0x2f)
        return false;
    if (type == 0x51 && size == 3) {
        unsigned tempo = t->next[0] << 16 | t->next[1] << 8 | t->next[2];
        if (tempo)
            s->tempo = tempo;
    }
    t->next += size;
    return true;
}

bool score_tick(struct score *s, unsigned ms, void (*emit)(const NjaEvent *))
{
    unsigned scale = s->division, unit = 1000;
    if (s->division & 0x8000) {
        unsigned fps = 256 - (s->division >> 8);
        scale = (s->division & 255) * (fps == 29 ? 30000 : fps);
        unit = fps == 29 ? 1001000 : 1000;
    }
    s->credit += (uint64_t)ms * scale * ((s->division & 0x8000) ? 1 : 1000);
    for (;;) {
        struct track *first = NULL;
        for (unsigned i = 0; i < s->tracks; ++i) {
            struct track *t = &s->track[i];
            if (t->next < t->end && (!first || t->tick < first->tick))
                first = t;
        }
        if (!first)
            return false;
        uint64_t cost = (uint64_t)(first->tick - s->tick) *
                        ((s->division & 0x8000) ? unit : s->tempo);
        if (cost > s->credit)
            return true;
        s->credit -= cost;
        s->tick = first->tick;
        if (event(s, first, emit))
            advance(first);
        else
            first->next = first->end;
    }
}
