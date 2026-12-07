/* SPDX-License-Identifier: GPL-3.0-only */
/* The simulation's interface: the step, draw and control calls around the
 * Rockbox code in game.c, with its high score row and game states.
 * Copyright (C) 2006 Albert Veli, (C) 2005 Linus Nielsen Feltzing.
 * Modified for RepriseOS, 2026.
 * Rockbox is GPL-2.0-or-later; this version is GPL-3.0-only. */

#ifndef GAME_H
#define GAME_H

#include "eapp.h"
#include <stdint.h>

#define NUM_SCORES 5
#define STEP_MS 40 /* one simulation step, Rockbox's CYCLETIME */

struct highscore {
    uint32_t score;
    uint32_t level;
};

enum game_state { GAME_OVER, PLAY_MODE, PAUSE_MODE };

/* What happened during a step, for the sound effects. */
enum game_event {
    GAME_EVENT_ALIEN = 1,
    GAME_EVENT_SHIP = 2,
    GAME_EVENT_UFO_APPEARS = 4,
    GAME_EVENT_UFO_EXPLODES = 8,
    GAME_EVENT_MARCH = 16, /* the formation finished a pass */
};

/* The picture and the art, once per launch; 0 when the heap or the pack
 * is missing. */
int game_open(void);
void game_close(void);
/* A new game at level 1; `best` is the score shown as the hi-score. */
void game_new(uint32_t best);
/* One step of the simulation; the events of the step. Nothing moves while
 * paused. */
unsigned game_step(void);
/* The whole picture onto the frame. */
void game_draw(const struct eapp_framebuffer *fb);

/* The controls: Previous (left) and Next (right) held; pixels of wheel
 * motion, once per frame (clockwise positive, 0 when none, dropped while
 * nothing moves), which the cannon covers over the next frames; fire (1
 * when a shot left). */
void game_hold(int left, int right);
void game_nudge(int pixels);
int game_fire(void);
void game_set_paused(int paused);

enum game_state game_state_now(void);
int game_score(void);
int game_level(void);
int game_ufo_exists(void);

/* The row the score took in the table, or -1. */
int highscore_update(struct highscore *scores, uint32_t score, uint32_t level);

#endif
