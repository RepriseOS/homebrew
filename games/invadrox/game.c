/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Ported from Rockbox apps/plugins/invadrox.c, the explosion mask of
 * apps/plugins/bitmaps/mono/invadrox_fire.8x8x1.bmp and
 * apps/plugins/lib/highscore.c: the simulation and the high score table.
 *
 * Copyright (C) 2006 Albert Veli
 * Copyright (C) 2005 Linus Nielsen Feltzing
 *
 * Modified for RepriseOS, 2026.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY
 * KIND, either express or implied.
 */

#include "eapp_draw.h"
#include "game.h"
#include "images.h"

#define LCD_WIDTH EAPP_SCREEN_WIDTH
#define LCD_HEIGHT EAPP_SCREEN_HEIGHT

#define ALIEN_WIDTH (EAPP_IMAGE_ALIENS_WIDTH / 2)
#define ALIEN_HEIGHT (EAPP_IMAGE_ALIENS_HEIGHT / 3)
#define SHIP_WIDTH EAPP_IMAGE_SHIPS_WIDTH
#define SHIP_HEIGHT (EAPP_IMAGE_SHIPS_HEIGHT / 3)
#define BOMB_WIDTH (EAPP_IMAGE_BOMBS_WIDTH / 3)
#define BOMB_HEIGHT (EAPP_IMAGE_BOMBS_HEIGHT / 6)
#define ALIEN_EXPLODE_WIDTH EAPP_IMAGE_ALIEN_EXPLODE_WIDTH
#define ALIEN_EXPLODE_HEIGHT EAPP_IMAGE_ALIEN_EXPLODE_HEIGHT
#define SHIELD_WIDTH EAPP_IMAGE_SHIELD_WIDTH
#define SHIELD_HEIGHT EAPP_IMAGE_SHIELD_HEIGHT
#define UFO_WIDTH EAPP_IMAGE_UFO_WIDTH
#define UFO_HEIGHT EAPP_IMAGE_UFO_HEIGHT
#define UFO_EXPLODE_WIDTH EAPP_IMAGE_UFO_EXPLODE_WIDTH
#define UFO_EXPLODE_HEIGHT EAPP_IMAGE_UFO_EXPLODE_HEIGHT
#define NUMBERS_WIDTH (EAPP_IMAGE_NUMBERS_WIDTH / 10)
#define FONT_HEIGHT EAPP_IMAGE_NUMBERS_HEIGHT
#define FIRE_WIDTH 8
#define FIRE_HEIGHT 8

/* The 320 x 240 layout: the arcade's 224-pixel playfield centred, 10 pixel
 * borders inside it, the UFO over the full 224. */
#define PLAYFIELD_X 48
#define LIVES_X 10
#define MAX_Y 18
#define SCORE_Y 0
#define MAX_LIVES 8
#define UFO_Y (SCORENUM_Y + FONT_HEIGHT + ALIEN_HEIGHT)
#define PLAYFIELD_Y (LCD_HEIGHT - SHIP_HEIGHT - 2)
#define PLAYFIELD_WIDTH (LCD_WIDTH - 2 * PLAYFIELD_X)
#define LEVEL_X (LCD_WIDTH - PLAYFIELD_X - LIVES_X - 2 * NUMBERS_WIDTH - 3 * NUM_SPACING)
#define SHIP_MIN_X (PLAYFIELD_X + PLAYFIELD_WIDTH / 5 - SHIELD_WIDTH / 2 - SHIP_WIDTH)
#define SHIP_MAX_X (PLAYFIELD_X + 4 * PLAYFIELD_WIDTH / 5 + SHIELD_WIDTH / 2)
#define SHIP_Y (PLAYFIELD_Y - 3 * SHIP_HEIGHT)
#define ALIEN_START_Y (UFO_Y + 3 * ALIEN_HEIGHT)
#define SCORENUM_X (PLAYFIELD_X + NUMBERS_WIDTH)
#define SCORENUM_Y (SCORE_Y + 2 * (FONT_HEIGHT + 1) + 1)
#define HISCORENUM_X (LCD_WIDTH - PLAYFIELD_X - 1 - 6 * NUMBERS_WIDTH - 5 * NUM_SPACING)
#define SHIELD_Y (PLAYFIELD_Y - 6 * SHIP_HEIGHT)
#define MAX_X ((LCD_WIDTH - LIVES_X * 2 - PLAYFIELD_X * 2 - ALIEN_WIDTH) / 2 - 1)

#define SHOT_HEIGHT 5
#define ALIEN_SPACING 4
#define ALIEN_SPEED 2
#define UFO_SPEED 1
#define NUM_SPACING 3
#define FIRE_SPEED 8
#define BOMB_SPEED 3
#define ALIENS 11

/* Hits are found by colour: an alien pixel is this white, a shield, ship or
 * bottom line pixel this green, nothing else is either. */
#define LCD_BLACK 0
#define LCD_WHITE 0xffff
#define SLIME_GREEN EAPP_RGB565(31, 254, 31)
#define UFO_RED EAPP_RGB565(254, 31, 31)

/* Alien states */
#define DEAD 0
#define ALIVE 1
#define BOMBER 2

/* Fire/bomb/ufo states */
#define S_IDLE 0
#define S_ACTIVE 1
#define S_SHOWSCORE 2
#define S_EXPLODE -9

/* Fire/bomb targets */
#define TARGET_TOP 0
#define TARGET_SHIELD 1
#define TARGET_SHIP 2
#define TARGET_BOTTOM 3
#define TARGET_UFO 4

/* Rockbox's rb->sleep(HZ) after a lost life and its five score flashes at
 * the start, in steps. */
#define LIFE_LOST_STEPS 25
#define FLASH_STEPS 20
#define FLASH_PHASE_STEPS 2

/* Wheel motion arrives in bursts; each frame the cannon covers a third of
 * what is owed, so a burst becomes a glide. */
#define WHEEL_GLIDE 3
#define WHEEL_MAX_MOVE (SHIP_WIDTH / 2) /* pixels a frame */

#define ABS(a) ((a) < 0 ? -(a) : (a))

/* Physical x is at PLAYFIELD_X + LIVES_X + x * ALIEN_SPEED
 * Physical y is at y * ALIEN_HEIGHT
 */
struct alien {
    int x;               /* x-coordinate (0 - 95) */
    int y;               /* y-coordinate (0 - 18) */
    unsigned char type;  /* 0 (Kang), 1 (Kodos), 2 (Serak) */
    unsigned char state; /* Dead, alive or bomber */
};

/* Aliens box 5 rows * ALIENS aliens in each row */
static struct alien aliens[5 * ALIENS];

#define MAX_BOMBS 4
struct bomb {
    int x, y;
    unsigned char type;
    unsigned char frame;  /* Current animation frame */
    unsigned char frames; /* Number of frames in animation */
    unsigned char target; /* Remember target during explosion frames */
    int state;            /* 0 (IDLE) = inactive, 1 (FIRE) or negative, exploding */
};
static struct bomb bombs[MAX_BOMBS];
/* Increase max_bombs at higher levels */
static int max_bombs;

static int lives;
static int score;
static const int alien_scores[3] = {30, 20, 10};
static int level;
static uint32_t hiscore;
static int game_over;
static int paused;
static int ship_x, old_ship_x, ship_dir, ship_acc, max_ship_speed;
static int ship_frame, ship_frame_counter;
static int ship_hit;
static int fire, fire_target, fire_x, fire_y;
static int curr_alien, aliens_paralyzed, gamespeed;
static int ufo_state, ufo_x, ufo_speed, ufo_counter;
static int level_finished;
static int aliens_down, aliens_right, hit_left_border, hit_right_border;
static int exploding_alien = -1;

static int held;          /* the Previous (bit 0) and Next (bit 1) buttons */
static int pending_nudge; /* wheel pixels not yet applied */
static int wait_steps;    /* the pause after a lost life */
static int wait_bomb;     /* its bomb, erased when the pause ends */
static int flash_steps;   /* the score flash at the start */
static unsigned events;

/* The picture every step draws into, and Rockbox's bitmaps. */
static struct eapp_framebuffer *pic;
static struct eapp_pack *art;
static const struct eapp_bitmap *invadrox_background, *invadrox_aliens, *invadrox_ships,
    *invadrox_bombs, *invadrox_shield, *invadrox_ufo, *invadrox_ufo_explode,
    *invadrox_alien_explode, *invadrox_numbers;

/* Rockbox's invadrox_fire.8x8x1.bmp, the explosion stamp, a row per byte. */
static const uint8_t invadrox_fire[FIRE_HEIGHT] = {0x99, 0x3e, 0x7c, 0x3d,
                                                   0xbc, 0x7e, 0x3c, 0x89};

static void fillrect(int x, int y, int width, int height)
{
    eapp_fill_rect(pic, x, y, width, height, LCD_BLACK);
}

/* Both ends included, like Rockbox's lcd_vline and lcd_hline. */
static void vline(int x, int y1, int y2, uint16_t color)
{
    eapp_draw_line_pixel(pic, x, y1, x, y2, color);
}

static void hline(int x1, int x2, int y, uint16_t color)
{
    eapp_draw_line_pixel(pic, x1, y, x2, y, color);
}

static void blit_part(const struct eapp_bitmap *bitmap, int src_x, int src_y, int x, int y,
                        int width, int height)
{
    eapp_draw_bitmap_part(pic, x, y, bitmap, src_x, src_y, width, height);
}

static void blit(const struct eapp_bitmap *bitmap, int x, int y)
{
    eapp_draw_bitmap(pic, x, y, bitmap);
}

static uint32_t get_pixel(int x, int y)
{
    return (uint32_t)eapp_read_pixel(pic, x, y);
}

static int rnd(void)
{
    return (int)(eapp_random() >> 1);
}

/* Draw "digits" least significant digits of num at (x,y) */
static void draw_number(int x, int y, int num, int digits)
{
    int i;
    int d;

    for (i = digits - 1; i >= 0; i--) {
        d = num % 10;
        num = num / 10;
        blit_part(invadrox_numbers, d * NUMBERS_WIDTH, 0, x + i * (NUMBERS_WIDTH + NUM_SPACING),
                  y, NUMBERS_WIDTH, FONT_HEIGHT);
    }
}

static void draw_score(void)
{
    draw_number(SCORENUM_X, SCORENUM_Y, score, 4);
    if ((uint32_t)score > hiscore) {
        /* Draw new hiscore (same as score) */
        draw_number(HISCORENUM_X, SCORENUM_Y, score, 4);
    }
}

static void draw_level(void)
{
    draw_number(LEVEL_X + 2 * NUM_SPACING, PLAYFIELD_Y + 2, level, 2);
}

static void draw_lives(void)
{
    int i;
    /* Lives num */
    blit_part(invadrox_numbers, lives * NUMBERS_WIDTH, 0, PLAYFIELD_X + LIVES_X, PLAYFIELD_Y + 2,
              NUMBERS_WIDTH, FONT_HEIGHT);

    /* Ships */
    for (i = 0; i < (lives - 1); i++) {
        blit_part(invadrox_ships, 0, 0,
                  PLAYFIELD_X + LIVES_X + SHIP_WIDTH + i * (SHIP_WIDTH + NUM_SPACING),
                  PLAYFIELD_Y + 1, SHIP_WIDTH, SHIP_HEIGHT);
    }

    /* Erase ship to the right (if less than MAX_LIVES) */
    if (lives < MAX_LIVES) {
        fillrect(PLAYFIELD_X + LIVES_X + SHIP_WIDTH + i * (SHIP_WIDTH + NUM_SPACING),
                 PLAYFIELD_Y + 1, SHIP_WIDTH, SHIP_HEIGHT);
    }
}

static void draw_aliens(void)
{
    int i;

    for (i = 0; i < 5 * ALIENS; i++) {
        blit_part(invadrox_aliens, aliens[i].x & 1 ? ALIEN_WIDTH : 0,
                  aliens[i].type * ALIEN_HEIGHT, PLAYFIELD_X + LIVES_X + aliens[i].x * ALIEN_SPEED,
                  ALIEN_START_Y + aliens[i].y * ALIEN_HEIGHT, ALIEN_WIDTH, ALIEN_HEIGHT);
    }
}

/* Return false if there is no next alive alien (round is over) */
static int next_alien(void)
{
    int ret = 1;

    do {
        curr_alien++;
        if (curr_alien % ALIENS == 0) {
            /* End of this row. Move up one row. */
            curr_alien -= 2 * ALIENS;
            if (curr_alien < 0) {
                /* No more aliens in this round. */
                curr_alien = 4 * ALIENS;
                ret = 0;
            }
        }
    } while (aliens[curr_alien].state == DEAD && ret);

    if (!ret) {
        /* No more alive aliens. Round finished. */
        if (hit_right_border) {
            /* Move down-left next round */
            aliens_right = 0;
            aliens_down = 1;
            hit_right_border = 0;
        } else if (hit_left_border) {
            /* Move down-right next round */
            aliens_right = 1;
            aliens_down = 1;
            hit_left_border = 0;
        } else {
            /* Not left nor right. Set down to false. */
            aliens_down = 0;
        }
    }

    return ret;
}

/* All aliens have been moved.
 * Set curr_alien to first alive.
 * Return false if no-one is left alive.
 */
static int first_alien(void)
{
    int i, y;

    for (y = 4; y >= 0; y--) {
        for (i = y * ALIENS; i < (y + 1) * ALIENS; i++) {
            if (aliens[i].state != DEAD) {
                curr_alien = i;
                return 1;
            }
        }
    }

    /* All aliens dead. */
    level_finished = 1;

    return 0;
}

static int move_aliens(void)
{
    int x, y, old_x, old_y;

    /* Move current alien (curr_alien is pointing to a living alien) */

    old_x = aliens[curr_alien].x;
    old_y = aliens[curr_alien].y;

    if (aliens_down) {
        aliens[curr_alien].y++;
        if (aliens[curr_alien].y == MAX_Y) {
            /* Alien is at bottom. Game Over. */
            game_over = 1;
            return 0;
        }
    }

    if (aliens_right) {
        /* Moving right */
        if (aliens[curr_alien].x < MAX_X) {
            aliens[curr_alien].x++;
        }

        /* Now, after move, check if we hit the right border. */
        if (aliens[curr_alien].x == MAX_X) {
            hit_right_border = 1;
        }

    } else {
        /* Moving left */
        if (aliens[curr_alien].x > 0) {
            aliens[curr_alien].x--;
        }

        /* Now, after move, check if we hit the left border. */
        if (aliens[curr_alien].x == 0) {
            hit_left_border = 1;
        }
    }

    /* Erase old position */
    x = PLAYFIELD_X + LIVES_X + old_x * ALIEN_SPEED;
    y = ALIEN_START_Y + old_y * ALIEN_HEIGHT;
    if (aliens[curr_alien].y != old_y) {
        /* Moved in y-dir. Erase whole alien. */
        fillrect(x, y, ALIEN_WIDTH, ALIEN_HEIGHT);
    } else {
        if (aliens_right) {
            /* Erase left edge */
            fillrect(x, y, ALIEN_SPEED, ALIEN_HEIGHT);
        } else {
            /* Erase right edge */
            x += ALIEN_WIDTH - ALIEN_SPEED;
            fillrect(x, y, ALIEN_SPEED, ALIEN_HEIGHT);
        }
    }

    /* Draw alien at new pos */
    x = PLAYFIELD_X + LIVES_X + aliens[curr_alien].x * ALIEN_SPEED;
    y = ALIEN_START_Y + aliens[curr_alien].y * ALIEN_HEIGHT;
    blit_part(invadrox_aliens, aliens[curr_alien].x & 1 ? ALIEN_WIDTH : 0,
              aliens[curr_alien].type * ALIEN_HEIGHT, x, y, ALIEN_WIDTH, ALIEN_HEIGHT);

    if (!next_alien()) {
        /* Round finished. Set curr_alien to first alive from bottom. */
        if (!first_alien()) {
            /* Should never happen. Taken care of in move_fire(). */
            return 0;
        }
        events |= GAME_EVENT_MARCH;
    }

    return 1;
}

static void draw_ship(void)
{
    /* Erase old ship */
    if (old_ship_x < ship_x) {
        /* Move right. Erase leftmost part of ship. */
        fillrect(old_ship_x, SHIP_Y, ship_x - old_ship_x, SHIP_HEIGHT);
    } else if (old_ship_x > ship_x) {
        /* Move left. Erase rightmost part of ship. */
        fillrect(ship_x + SHIP_WIDTH, SHIP_Y, old_ship_x - ship_x, SHIP_HEIGHT);
    }

    /* Draw ship */
    blit_part(invadrox_ships, 0, ship_frame * SHIP_HEIGHT, ship_x, SHIP_Y, SHIP_WIDTH,
              SHIP_HEIGHT);
    if (ship_hit) {
        /* Alternate between frame 1 and 2 during hit */
        ship_frame_counter++;
        if (ship_frame_counter > 2) {
            ship_frame_counter = 0;
            ship_frame++;
            if (ship_frame > 2) {
                ship_frame = 1;
            }
        }
    }

    /* Save ship_x for next time */
    old_ship_x = ship_x;
}

static void fire_alpha(int xc, int yc, uint16_t color)
{
    eapp_draw_mono_bitmap(pic, xc - (FIRE_WIDTH / 2), yc, invadrox_fire, FIRE_WIDTH, FIRE_HEIGHT,
                          color);
}

static void move_fire(void)
{
    int hit_green = 0;
    int hit_white = 0;
    int i, j;
    uint32_t pix;

    if (fire == S_IDLE) {
        return;
    }

    /* Alien hit. Wait until explosion is finished. */
    if (aliens_paralyzed < 0) {
        aliens_paralyzed++;
        if (aliens_paralyzed == 0) {
            /* Erase exploding_alien */
            fillrect(PLAYFIELD_X + LIVES_X + aliens[exploding_alien].x * ALIEN_SPEED,
                     ALIEN_START_Y + aliens[exploding_alien].y * ALIEN_HEIGHT, ALIEN_EXPLODE_WIDTH,
                     ALIEN_HEIGHT);
            fire = S_IDLE;
            /* Special case. We killed curr_alien. */
            if (exploding_alien == curr_alien) {
                if (!next_alien()) {
                    /* Round finished. Set curr_alien to first alive from bottom. */
                    first_alien();
                }
            }
        }
        return;
    }

    if (fire == S_ACTIVE) {

        /* Erase */
        vline(fire_x, fire_y, fire_y + SHOT_HEIGHT, LCD_BLACK);

        /* Check top */
        if (fire_y <= SCORENUM_Y + FONT_HEIGHT + 4) {
            fire = S_EXPLODE;
            fire_target = TARGET_TOP;
            fire_alpha(fire_x, fire_y, UFO_RED);
            return;
        }

        /* Move */
        fire_y -= FIRE_SPEED;

        /* Hit UFO? */
        if (ufo_state == S_ACTIVE) {
            if ((ABS(ufo_x + UFO_WIDTH / 2 - fire_x) <= UFO_WIDTH / 2) &&
                (fire_y <= UFO_Y + UFO_HEIGHT)) {
                ufo_state = S_EXPLODE;
                fire = S_EXPLODE;
                fire_target = TARGET_UFO;
                events |= GAME_EVENT_UFO_EXPLODES;
                /* Center explosion */
                ufo_x -= (UFO_EXPLODE_WIDTH - UFO_WIDTH) / 2;
                blit(invadrox_ufo_explode, ufo_x, UFO_Y - 1);
                return;
            }
        }

        /* Hit bomb? (check position, not pixel value) */
        for (i = 0; i < max_bombs; i++) {
            if (bombs[i].state == S_ACTIVE) {
                /* Count as hit if within BOMB_WIDTH pixels */
                if ((ABS(bombs[i].x - fire_x) < BOMB_WIDTH) &&
                    (fire_y - bombs[i].y < BOMB_HEIGHT)) {
                    /* Erase bomb */
                    fillrect(bombs[i].x, bombs[i].y, BOMB_WIDTH, BOMB_HEIGHT);
                    bombs[i].state = S_IDLE;
                    /* Explode ship fire */
                    fire = S_EXPLODE;
                    fire_target = TARGET_SHIELD;
                    fire_alpha(fire_x, fire_y, LCD_WHITE);
                    return;
                }
            }
        }

        /* Check for hit*/
        for (i = FIRE_SPEED; i >= 0; i--) {
            pix = get_pixel(fire_x, fire_y + i);
            if (pix == LCD_WHITE) {
                hit_white = 1;
                fire_y += i;
                break;
            }
            if (pix == SLIME_GREEN) {
                hit_green = 1;
                fire_y += i;
                break;
            }
        }

        if (hit_green) {
            /* Hit shield */
            fire = S_EXPLODE;
            fire_target = TARGET_SHIELD;
            /* Center explosion around hit pixel */
            fire_y -= FIRE_HEIGHT / 2;
            fire_alpha(fire_x, fire_y, SLIME_GREEN);
            return;
        }

        if (hit_white) {

            /* Hit alien? */
            for (i = 0; i < 5 * ALIENS; i++) {
                if (aliens[i].state != DEAD &&
                    (ABS(fire_x - (PLAYFIELD_X + LIVES_X + aliens[i].x * ALIEN_SPEED +
                                   ALIEN_WIDTH / 2)) <= ALIEN_WIDTH / 2) &&
                    (ABS(fire_y - (ALIEN_START_Y + aliens[i].y * ALIEN_HEIGHT +
                                   ALIEN_HEIGHT / 2)) <= ALIEN_HEIGHT / 2)) {

                    events |= GAME_EVENT_ALIEN;

                    if (aliens[i].state == BOMBER) {
                        /* Set (possible) alien above to bomber */
                        for (j = i - ALIENS; j >= 0; j -= ALIENS) {
                            if (aliens[j].state != DEAD) {
                                aliens[j].state = BOMBER;
                                break;
                            }
                        }
                    }
                    aliens[i].state = DEAD;
                    exploding_alien = i;
                    score += alien_scores[aliens[i].type];
                    draw_score();

                    /* Paralyze aliens S_EXPLODE frames */
                    aliens_paralyzed = S_EXPLODE;
                    blit(invadrox_alien_explode, PLAYFIELD_X + LIVES_X + aliens[i].x * ALIEN_SPEED,
                         ALIEN_START_Y + aliens[i].y * ALIEN_HEIGHT);
                    /* Since alien is 1 pixel taller than explosion sprite, erase bottom line */
                    hline(PLAYFIELD_X + LIVES_X + aliens[i].x * ALIEN_SPEED,
                          PLAYFIELD_X + LIVES_X + aliens[i].x * ALIEN_SPEED + ALIEN_WIDTH,
                          ALIEN_START_Y + (aliens[i].y + 1) * ALIEN_HEIGHT - 1, LCD_BLACK);
                    return;
                }
            }
        }

        /* Draw shot */
        vline(fire_x, fire_y, fire_y + SHOT_HEIGHT, LCD_WHITE);
    } else if (fire < S_IDLE) {
        /* Count up towards S_IDLE, then erase explosion */
        fire++;
        if (fire == S_IDLE) {
            /* Erase explosion */
            if (fire_target == TARGET_TOP) {
                fillrect(fire_x - (FIRE_WIDTH / 2), fire_y, FIRE_WIDTH, FIRE_HEIGHT);
            } else if (fire_target == TARGET_SHIELD) {
                /* Draw explosion with black pixels */
                fire_alpha(fire_x, fire_y, LCD_BLACK);
            }
        }
    }
}

/* Return a BOMBER alien */
static int random_bomber(void)
{
    int i, col;

    col = rnd() % ALIENS;
    for (i = col + 4 * ALIENS; i >= 0; i -= ALIENS) {
        if (aliens[i].state == BOMBER) {
            return i;
        }
    }

    /* No BOMBER found in this col */

    for (i = 0; i < 5 * ALIENS; i++) {
        if (aliens[i].state == BOMBER) {
            return i;
        }
    }

    /* No BOMBER found at all (error?) */

    return -1;
}

static void draw_bomb(int i)
{
    blit_part(invadrox_bombs, bombs[i].type * BOMB_WIDTH, bombs[i].frame * BOMB_HEIGHT,
              bombs[i].x, bombs[i].y, BOMB_WIDTH, BOMB_HEIGHT);
    /* Advance frame */
    bombs[i].frame++;
    if (bombs[i].frame == bombs[i].frames) {
        bombs[i].frame = 0;
    }
}

static void move_bombs(void)
{
    int i, j, bomber;
    int abort;

    for (i = 0; i < max_bombs; i++) {

        switch (bombs[i].state) {

        case S_IDLE:
            if (ship_hit) {
                continue;
            }
            bomber = random_bomber();
            if (bomber < 0) {
                continue;
            }
            /* x, y */
            bombs[i].x = PLAYFIELD_X + LIVES_X + aliens[bomber].x * ALIEN_SPEED + ALIEN_WIDTH / 2;
            bombs[i].y = ALIEN_START_Y + (aliens[bomber].y + 1) * ALIEN_HEIGHT;

            /* Check for duplets in x and y direction */
            abort = 0;
            for (j = i - 1; j >= 0; j--) {
                if ((bombs[j].state == S_ACTIVE) &&
                    ((bombs[i].x == bombs[j].x) || (bombs[i].y == bombs[j].y))) {
                    abort = 1;
                    break;
                }
            }
            if (abort) {
                /* Skip this one, continue with next bomb */
                continue;
            }

            /* Passed, set type */
            bombs[i].type = rnd() % 3;
            bombs[i].frame = 0;
            if (bombs[i].type == 0) {
                bombs[i].frames = 3;
            } else if (bombs[i].type == 1) {
                bombs[i].frames = 4;
            } else {
                bombs[i].frames = 6;
            }

            /* Bombs away */
            bombs[i].state = S_ACTIVE;
            draw_bomb(i);
            continue;

        case S_ACTIVE:
            /* Erase old position */
            fillrect(bombs[i].x, bombs[i].y, BOMB_WIDTH, BOMB_HEIGHT);

            /* Move */
            bombs[i].y += BOMB_SPEED;

            /* Check if bottom hit */
            if (bombs[i].y + BOMB_HEIGHT >= PLAYFIELD_Y) {
                bombs[i].y = PLAYFIELD_Y - FIRE_HEIGHT + 1;
                fire_alpha(bombs[i].x, bombs[i].y, LCD_WHITE);
                bombs[i].state = S_EXPLODE;
                bombs[i].target = TARGET_BOTTOM;
                break;
            }

            /* Check for green (ship or shield) */
            for (j = BOMB_HEIGHT; j >= BOMB_HEIGHT - BOMB_SPEED; j--) {
                bombs[i].target = 0;
                if (get_pixel(bombs[i].x + BOMB_WIDTH / 2, bombs[i].y + j) == SLIME_GREEN) {
                    /* Move to hit pixel */
                    bombs[i].x += BOMB_WIDTH / 2;
                    bombs[i].y += j;

                    /* Check if ship is hit */
                    if (bombs[i].y > SHIELD_Y + SHIELD_HEIGHT && bombs[i].y < PLAYFIELD_Y) {
                        events |= GAME_EVENT_SHIP;
                        ship_hit = 1;
                        ship_frame = 1;
                        ship_frame_counter = 0;
                        bombs[i].state = S_EXPLODE * 4;
                        bombs[i].target = TARGET_SHIP;
                        blit_part(invadrox_ships, 0, 1 * SHIP_HEIGHT, ship_x, SHIP_Y, SHIP_WIDTH,
                                  SHIP_HEIGHT);
                        break;
                    }
                    /* Shield hit */
                    bombs[i].state = S_EXPLODE;
                    bombs[i].target = TARGET_SHIELD;
                    /* Center explosion around hit pixel in shield */
                    bombs[i].y -= FIRE_HEIGHT / 2;
                    fire_alpha(bombs[i].x, bombs[i].y, SLIME_GREEN);
                    break;
                }
            }

            if (bombs[i].target != 0) {
                /* Hit ship or shield, continue */
                continue;
            }

            draw_bomb(i);
            break;

        default:
            /* If we get here state should be < 0, exploding */
            bombs[i].state++;
            if (bombs[i].state == S_IDLE) {
                if (ship_hit) {
                    /* Erase explosion */
                    fillrect(ship_x, SHIP_Y, SHIP_WIDTH, SHIP_HEIGHT);
                    ship_hit = 0;
                    ship_frame = 0;
                    ship_x = PLAYFIELD_X + 2 * LIVES_X;
                    lives--;
                    if (lives == 0) {
                        game_over = 1;
                        return;
                    }
                    draw_lives();
                    /* The pause that gives the player time to examine the
                     * lives left; the explosion is erased when it ends. */
                    wait_steps = LIFE_LOST_STEPS;
                    wait_bomb = i;
                    continue;
                }
                /* Erase explosion (even if ship hit, might be another bomb) */
                fire_alpha(bombs[i].x, bombs[i].y, LCD_BLACK);
            }
            break;
        }
    }
}

static void move_ship(void)
{
    ship_dir += ship_acc;
    if (ship_dir > max_ship_speed) {
        ship_dir = max_ship_speed;
    }
    if (ship_dir < -max_ship_speed) {
        ship_dir = -max_ship_speed;
    }
    ship_x += ship_dir;
    if (ship_x < SHIP_MIN_X) {
        ship_x = SHIP_MIN_X;
    }
    if (ship_x > SHIP_MAX_X) {
        ship_x = SHIP_MAX_X;
    }

    draw_ship();
}

/* Unidentified Flying Object */
static void move_ufo(void)
{
    int mystery_score;

    switch (ufo_state) {

    case S_IDLE:

        if (rnd() % 500 == 0) {
            /* Uh-oh, it's time to launch a mystery UFO */
            events |= GAME_EVENT_UFO_APPEARS;

            if (rnd() % 2) {
                ufo_speed = UFO_SPEED;
                ufo_x = PLAYFIELD_X;
            } else {
                ufo_speed = -UFO_SPEED;
                ufo_x = LCD_WIDTH - PLAYFIELD_X - UFO_WIDTH;
            }
            ufo_state = S_ACTIVE;
            /* UFO will be drawn next frame */
        }
        break;

    case S_ACTIVE:
        /* Erase old pos */
        fillrect(ufo_x, UFO_Y, UFO_WIDTH, UFO_HEIGHT);
        /* Move */
        ufo_x += ufo_speed;
        /* Check bounds */
        if (ufo_x < PLAYFIELD_X || ufo_x > LCD_WIDTH - PLAYFIELD_X - UFO_WIDTH) {
            ufo_state = S_IDLE;
            break;
        }
        /* Draw new pos */
        blit(invadrox_ufo, ufo_x, UFO_Y);
        break;

    case S_SHOWSCORE:
        ufo_counter++;
        if (ufo_counter == S_IDLE) {
            /* Erase mystery number */
            fillrect(ufo_x, UFO_Y, 3 * NUMBERS_WIDTH + 2 * NUM_SPACING, FONT_HEIGHT);
            ufo_state = S_IDLE;
        }
        break;

    default:
        /* Exploding */
        ufo_state++;
        if (ufo_state == S_IDLE) {
            /* Erase explosion */
            fillrect(ufo_x, UFO_Y - 1, UFO_EXPLODE_WIDTH, UFO_EXPLODE_HEIGHT);
            ufo_state = S_SHOWSCORE;
            ufo_counter = S_EXPLODE * 4;
            /* Draw mystery_score, sleep, increase score and continue */
            mystery_score = 50 + (rnd() % 6) * 50;
            if (mystery_score < 100) {
                draw_number(ufo_x, UFO_Y, mystery_score, 2);
            } else {
                draw_number(ufo_x, UFO_Y, mystery_score, 3);
            }
            score += mystery_score;
            draw_score();
        }
        break;
    }
}

static void draw_background(void)
{
    blit(invadrox_background, 0, 0);
}

static void new_level(void)
{
    int i;

    draw_background();
    /* Give an extra life for each new level */
    if (lives < MAX_LIVES) {
        lives++;
    }
    draw_lives();

    /* Score */
    draw_score();
    draw_number(HISCORENUM_X, SCORENUM_Y, (int)hiscore, 4);

    level++;
    draw_level();
    level_finished = 0;

    ufo_state = S_IDLE;

    /* Init alien positions and states */
    for (i = 0; i < 4 * ALIENS; i++) {
        aliens[i].x = 0 + (i % ALIENS) * ((ALIEN_WIDTH + ALIEN_SPACING) / ALIEN_SPEED);
        aliens[i].y = 2 * (i / ALIENS);
        aliens[i].state = ALIVE;
    }
    /* Last row, bombers */
    for (i = 4 * ALIENS; i < 5 * ALIENS; i++) {
        aliens[i].x = 0 + (i % ALIENS) * ((ALIEN_WIDTH + ALIEN_SPACING) / ALIEN_SPEED);
        aliens[i].y = 2 * (i / ALIENS);
        aliens[i].state = BOMBER;
    }

    /* Init bombs to inactive (S_IDLE) */
    for (i = 0; i < MAX_BOMBS; i++) {
        bombs[i].state = S_IDLE;
    }

    /* Start aliens closer to earth from level 2 */
    for (i = 0; i < 5 * ALIENS; i++) {
        if (level < 6) {
            aliens[i].y += level - 1;
        } else {
            aliens[i].y += 5;
        }
    }

    /* Max concurrent bombs */
    max_bombs = 1;

    gamespeed = 2;

    if (level > 1) {
        max_bombs++;
    }

    /* Increase speed */
    if (level > 2) {
        gamespeed++;
    }

    if (level > 3) {
        max_bombs++;
    }

    /* Increase speed more */
    if (level > 4) {
        gamespeed++;
    }

    if (level > 5) {
        max_bombs++;
    }

    /* 4 shields */
    for (i = 1; i <= 4; i++) {
        blit(invadrox_shield, PLAYFIELD_X + i * PLAYFIELD_WIDTH / 5 - SHIELD_WIDTH / 2, SHIELD_Y);
    }

    /* Bottom line */
    hline(PLAYFIELD_X, LCD_WIDTH - PLAYFIELD_X, PLAYFIELD_Y, SLIME_GREEN);

    ship_x = PLAYFIELD_X + 2 * LIVES_X;
    if (level == 1) {
        old_ship_x = ship_x;
    }
    ship_dir = 0;
    ship_acc = 0;
    ship_frame = 0;
    ship_hit = 0;
    fire = S_IDLE;
    /* Start moving the bottom row left to right */
    curr_alien = 4 * ALIENS;
    aliens_paralyzed = 0;
    aliens_right = 1;
    aliens_down = 0;
    hit_left_border = 0;
    hit_right_border = 0;
    max_ship_speed = 3; /* Rockbox moves 2 pixels a step */

    draw_aliens();
}

/* The score flash at the start: five times hidden, then shown. */
static void flash_score(void)
{
    flash_steps--;
    if ((flash_steps / FLASH_PHASE_STEPS) & 1)
        fillrect(SCORENUM_X, SCORENUM_Y, 4 * NUMBERS_WIDTH + 3 * NUM_SPACING, FONT_HEIGHT);
    else
        draw_number(SCORENUM_X, SCORENUM_Y, score, 4);
}

/* Rockbox's handle_buttons: a held direction leans the acceleration its
 * way, the ship slows while none is held or during the explosion. */
static void handle_buttons(void)
{
    if (ship_hit) {
        /* Don't allow ship movement during explosion */
        pending_nudge = 0;
    }
    ship_acc = ship_hit ? 0 : ((held & 2) ? 1 : 0) - ((held & 1) ? 1 : 0);
    if (ship_acc == 0) {
        /* No button pressed. Stop ship. */
        if (ship_dir > 0) {
            ship_dir--;
        }
        if (ship_dir < 0) {
            ship_dir++;
        }
    }
}

int game_open(void)
{
    pic = eapp_framebuffer_create(LCD_WIDTH, LCD_HEIGHT);
    art = eapp_pack_load(EAPP_PACK_ART);
    if (!pic || !art)
        return 0;
    invadrox_background = eapp_pack_bitmap(art, EAPP_PACK_ART_BACKGROUND);
    invadrox_aliens = eapp_pack_bitmap(art, EAPP_PACK_ART_ALIENS);
    invadrox_ships = eapp_pack_bitmap(art, EAPP_PACK_ART_SHIPS);
    invadrox_bombs = eapp_pack_bitmap(art, EAPP_PACK_ART_BOMBS);
    invadrox_shield = eapp_pack_bitmap(art, EAPP_PACK_ART_SHIELD);
    invadrox_ufo = eapp_pack_bitmap(art, EAPP_PACK_ART_UFO);
    invadrox_ufo_explode = eapp_pack_bitmap(art, EAPP_PACK_ART_UFO_EXPLODE);
    invadrox_alien_explode = eapp_pack_bitmap(art, EAPP_PACK_ART_ALIEN_EXPLODE);
    invadrox_numbers = eapp_pack_bitmap(art, EAPP_PACK_ART_NUMBERS);
    return 1;
}

void game_close(void)
{
    eapp_pack_free(art);
    eapp_framebuffer_free(pic);
    art = NULL;
    pic = NULL;
}

void game_new(uint32_t best)
{
    int i;

    hiscore = best;
    lives = 2;
    score = 0;
    level = 0;
    game_over = 0;
    paused = 0;
    held = 0;
    pending_nudge = 0;
    wait_steps = 0;
    exploding_alien = -1;
    events = 0;

    /* Init alien types in aliens array */
    for (i = 0; i < 1 * ALIENS; i++) {
        aliens[i].type = 0; /* Kang */
    }
    for (; i < 3 * ALIENS; i++) {
        aliens[i].type = 1; /* Kodos */
    }
    for (; i < 5 * ALIENS; i++) {
        aliens[i].type = 2; /* Serak */
    }

    new_level();

    /* Flash score at start */
    flash_steps = FLASH_STEPS;
}

unsigned game_step(void)
{
    int i;

    events = 0;
    if (paused || game_over)
        return 0;

    if (flash_steps > 0) {
        flash_score();
        return 0;
    }

    if (wait_steps > 0) {
        if (--wait_steps == 0)
            fire_alpha(bombs[wait_bomb].x, bombs[wait_bomb].y, LCD_BLACK);
        return 0;
    }

    handle_buttons();

    /* Animate */
    move_ship();
    move_fire();

    /* Check if level is finished (marked by move_fire) */
    if (level_finished) {
        new_level();
    }

    move_ufo();

    /* Move aliens */
    if (!aliens_paralyzed && !ship_hit) {
        for (i = 0; i < gamespeed; i++) {
            if (!move_aliens()) {
                if (game_over) {
                    return events;
                }
            }
        }
    }

    /* Move alien bombs */
    move_bombs();

    return events;
}

void game_draw(const struct eapp_framebuffer *fb)
{
    eapp_copy_rect(fb, 0, 0, pic, 0, 0, LCD_WIDTH, LCD_HEIGHT);
}

void game_hold(int left, int right)
{
    held = (left ? 1 : 0) | (right ? 2 : 0);
}

void game_nudge(int pixels)
{
    int move;

    if (paused || flash_steps || wait_steps || ship_hit || game_over) {
        pending_nudge = 0;
        return;
    }
    pending_nudge += pixels;
    if (!pending_nudge)
        return;
    move = pending_nudge / WHEEL_GLIDE;
    if (!move)
        move = pending_nudge > 0 ? 1 : -1;
    /* Bombs test one column per step; a ship that jumps its own width
     * could pass through one. */
    if (move > WHEEL_MAX_MOVE)
        move = WHEEL_MAX_MOVE;
    if (move < -WHEEL_MAX_MOVE)
        move = -WHEEL_MAX_MOVE;
    pending_nudge -= move;
    ship_x += move;
    if (ship_x < SHIP_MIN_X) {
        ship_x = SHIP_MIN_X;
        pending_nudge = 0;
    }
    if (ship_x > SHIP_MAX_X) {
        ship_x = SHIP_MAX_X;
        pending_nudge = 0;
    }
    draw_ship();
}

int game_fire(void)
{
    if (fire != S_IDLE || ship_hit || wait_steps || flash_steps || paused || game_over)
        return 0;
    /* Fire shot */
    fire_x = ship_x + SHIP_WIDTH / 2;
    fire_y = SHIP_Y - SHOT_HEIGHT;
    fire = S_ACTIVE;
    return 1;
}

void game_set_paused(int on)
{
    paused = on && !game_over;
}

enum game_state game_state_now(void)
{
    if (game_over)
        return GAME_OVER;
    return paused ? PAUSE_MODE : PLAY_MODE;
}

int game_score(void)
{
    return score;
}

int game_level(void)
{
    return level;
}

int game_ufo_exists(void)
{
    return ufo_state == S_ACTIVE;
}

int highscore_update(struct highscore *scores, uint32_t score, uint32_t level)
{
    if (score <= scores[NUM_SCORES - 1].score)
        return -1;
    int pos = NUM_SCORES - 1;
    while (pos > 0 && score > scores[pos - 1].score) {
        scores[pos] = scores[pos - 1];
        pos--;
    }
    scores[pos].score = score;
    scores[pos].level = level;
    return pos;
}
