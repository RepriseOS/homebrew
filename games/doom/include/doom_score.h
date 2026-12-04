/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOOM_SCORE_H
#define DOOM_SCORE_H
#include "synth.h"
#include <stddef.h>

struct score;
struct score *score_open(const void *midi, size_t length);
void score_rewind(struct score *score);
bool score_tick(struct score *score, unsigned ms, void (*emit)(const NjaEvent *));
void synth_stream_event(int slot, const NjaEvent *event);
#endif
