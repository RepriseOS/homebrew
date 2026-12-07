/* SPDX-License-Identifier: GPL-3.0-only */
/* The simulation's interface: the step, draw and control calls around the
 * Rockbox code in game.c, with its high score row and game states.
 * Copyright (C) 2006 Mat Holton, (C) 2005 Linus Nielsen Feltzing.
 * Modified for RepriseOS, 2026.
 * Rockbox is GPL-2.0-or-later; this version is GPL-3.0-only. */

#ifndef GAME_H
#define GAME_H

#include "eapp.h"
#include <stdint.h>

#define NUM_SCORES 5
#define STEP_MS 30 /* one simulation step, Rockbox's CYCLETIME */

struct highscore {
    uint32_t score;
    uint32_t level;
};

enum game_state { GAME_OVER, SHOW_LEVEL, PLAY_MODE, PAUSE_MODE };

/* What happened during a step, for the sound effects. */
enum game_event {
    GAME_EVENT_ASTEROID = 1,
    GAME_EVENT_SHIP = 2,
    GAME_EVENT_ENEMY_APPEARS = 4,
    GAME_EVENT_ENEMY_EXPLODES = 8,
};

/* The star field, once per launch. */
void game_create_stars(void);
/* A new game at stage 1. */
void game_new(void);
/* One step of the simulation; the events of the step. Nothing moves while
 * paused. */
unsigned game_step(void);
/* The ship, lives, missiles, trail, stars, asteroids and enemy. */
void game_draw(const struct eapp_framebuffer *fb);

/* The controls: rotation one Rockbox step either way, fire and thrust with
 * their cooldowns (1 when they acted), hyperspace. */
void game_rotate(int clockwise);
int game_fire(void);
int game_thrust(void);
void game_hyperspace(void);
void game_set_paused(int paused);

enum game_state game_state_now(void);
int game_score(void);
int game_level(void);
int game_enemy_exists(void);

/* The row the score took in the table, or -1. */
int highscore_update(struct highscore *scores, uint32_t score, uint32_t level);

#endif
