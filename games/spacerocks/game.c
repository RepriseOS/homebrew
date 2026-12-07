/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Ported from Rockbox apps/plugins/spacerocks.c and
 * apps/plugins/lib/highscore.c: the simulation and the high score table.
 *
 * Copyright (C) 2006 Mat Holton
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

#define LCD_WIDTH EAPP_SCREEN_WIDTH
#define LCD_HEIGHT EAPP_SCREEN_HEIGHT
#define RES LCD_WIDTH

/* Positions are in pixels times SCALE; a wrapped polygon is drawn again a
 * screen over when it sits within WRAP_GAP of the right or bottom edge. */
#define SCALE 5000
#define WRAP_GAP (LARGE * SCALE * 3)
#define POINT_SIZE 2
#define START_LEVEL 1
#define SHOW_LEVEL_TIME 50
#define EXPLOSION_LENGTH 20

#define MAX_NUM_ASTEROIDS 25
#define MAX_NUM_MISSILES 6
#define NUM_STARS 50
#define NUM_TRAIL_POINTS 70
#define MAX_LEVEL MAX_NUM_ASTEROIDS

#define NUM_ASTEROID_VERTICES 10
#define NUM_SHIP_VERTICES 4
#define NUM_ENEMY_VERTICES 8

#define INVULNERABLE_TIME 30
#define BLINK_TIME 10
#define EXTRA_LIFE 250
#define START_LIVES 3
#define MISSILE_LIFE_LENGTH 40
#define MISSILE_COOLDOWN 10
#define THRUST_COOLDOWN 5

#define ASTEROID_SPEED (RES / 20)
#define SPACE_CHECK_SIZE (30 * SCALE)
#define SIZE_SHIP_COLLISION (8 * SCALE)

#define LITTLE_SHIP 1
#define BIG_SHIP 2
#define ENEMY_BIG_PROBABILITY_START 10
#define ENEMY_APPEAR_PROBABILITY_START 35
#define ENEMY_APPEAR_TIMING_START 600
#define ENEMY_SPEED 4
#define ENEMY_MISSILE_LIFE_LENGTH (RES / 2)
#define SIZE_ENEMY_COLLISION (7 * SCALE)

/* Rotations as sine and cosine times SIN_COS_SCALE. */
#define SIN_COS_SCALE 10000

#define FAST_ROT_CW_SIN 873
#define FAST_ROT_CW_COS 9963
#define FAST_ROT_ACW_SIN -873
#define FAST_ROT_ACW_COS 9963

#define SLOW_ROT_CW_SIN 350
#define SLOW_ROT_CW_COS 9994
#define SLOW_ROT_ACW_SIN -350
#define SLOW_ROT_ACW_COS 9994

#define SHIP_ROT_CW_SIN 2419
#define SHIP_ROT_CW_COS 9702
#define SHIP_ROT_ACW_SIN -2419
#define SHIP_ROT_ACW_COS 9702

#define SCALED_WIDTH (LCD_WIDTH * SCALE)
#define SCALED_HEIGHT (LCD_HEIGHT * SCALE)
#define CENTER_LCD_X (LCD_WIDTH / 2)
#define CENTER_LCD_Y (LCD_HEIGHT / 2)

#define ASTEROID_R 230
#define ASTEROID_G 200
#define ASTEROID_B 100
#define SHIP_R 255
#define SHIP_G 255
#define SHIP_B 255
#define ENEMY_R 50
#define ENEMY_G 220
#define ENEMY_B 50
#define THRUST_R 200
#define THRUST_G 200
#define THRUST_B 0

#define COL_MISSILE EAPP_RGB565(200, 0, 0)
#define COL_PLAYER EAPP_RGB565(200, 200, 200)
#define COL_INVULN EAPP_RGB565(100, 100, 200)
#define COL_STARS EAPP_RGB565(255, 255, 255)
#define COL_ASTEROID EAPP_RGB565(ASTEROID_R, ASTEROID_G, ASTEROID_B)
#define COL_ENEMY EAPP_RGB565(ENEMY_R, ENEMY_G, ENEMY_B)

/* The array of points that make up an asteroid */
static const short asteroid_one[NUM_ASTEROID_VERTICES * 2] = {
    -2, -12, 4, -8, 8, -14, 16, -5, 14, 0, 20, 2, 12, 14, -4, 14, -10, 6, -10, -8,
};

static const short asteroid_two[NUM_ASTEROID_VERTICES * 2] = {
    -2, -12, 4, -16, 6, -14, 16, -8, 14, 0, 20, 2, 12, 14, -4, 14, -10, 6, -10, -8,
};

static const short asteroid_three[NUM_ASTEROID_VERTICES * 2] = {
    -2, -12, 4, -16, 6, -14, 2, -8, 14, 0, 20, 2, 12, 14, -4, 14, -16, 6, -10, -8,
};

/* The array of points the make up the ship */
static const short ship_vertices[NUM_SHIP_VERTICES * 2] = {
    0, -6, 4, 6, 0, 2, -4, 6,
};

/* The array of points the make up the bad spaceship */
static const short enemy_vertices[NUM_ENEMY_VERTICES * 2] = {
    -8, 0, -4, 4, 4, 4, 8, 0, -8, 0, 8, 0, 4, -4, -4, -4,
};

enum asteroid_type { SMALL = 2, MEDIUM = 4, LARGE = 6 };

enum explosion_type {
    EXPLOSION_SHIP,
    EXPLOSION_ASTEROID,
    EXPLOSION_ENEMY,
    EXPLOSION_THRUST,
};

struct Point {
    int x;
    int y;
    int dx;
    int dy;
};

struct TrailPoint {
    struct Point position;
    int alive;
    short r;
    short g;
    short b;
    short dec;
};

/* Asteroid structure, contains an array of points */
struct Asteroid {
    struct Point position;
    struct Point rotation;
    struct Point vertices[NUM_ASTEROID_VERTICES];
    int exists;
    int explode_countdown;
    enum asteroid_type type;
    int radius;
    long speed_cos;
    long speed_sin;
};

struct Ship {
    struct Point position;
    struct Point rotation;
    struct Point vertices[NUM_SHIP_VERTICES];
    int exists;
    int explode_countdown;
    int invulnerable_time;
};

struct Enemy {
    struct Point position;
    struct Point vertices[NUM_ENEMY_VERTICES];
    int exists;
    int explode_countdown;
    int appear_countdown;
    short size_probability;
    short appear_probability;
    short appear_timing;
};

struct Missile {
    struct Point position;
    struct Point oldpoint;
    int alive;
};

static enum game_state game_state;
static int asteroid_count;
static int next_missile_count;
static int next_thrust_count;
static int num_lives;
static int extra_life;
static int show_level_timeout;
static int current_level;
static int current_score;
static unsigned events;

static struct Ship ship;
static struct Point stars[NUM_STARS];
static struct Asteroid asteroids_array[MAX_NUM_ASTEROIDS];
static struct Missile missiles_array[MAX_NUM_MISSILES];
static struct Missile enemy_missile;
static struct Enemy enemy;
static struct Point lives_points[NUM_SHIP_VERTICES];
static struct TrailPoint trail_points[NUM_TRAIL_POINTS];

static int random_below(int count)
{
    return (int)eapp_random_below((uint32_t)count);
}

/*************************************************
** Handle polygon and point
*************************************************/

/* Check if point is in a polygon */
static int is_point_in_polygon(struct Point *vertices, int num_vertices, int x, int y)
{
    struct Point *pi;
    struct Point *pj;
    int n;
    int c = 0;

    if (x < -SCALED_WIDTH / 2)
        x += SCALED_WIDTH;
    else if (x > SCALED_WIDTH / 2)
        x -= SCALED_WIDTH;
    if (y < -SCALED_HEIGHT / 2)
        y += SCALED_HEIGHT;
    else if (y > SCALED_HEIGHT / 2)
        y -= SCALED_HEIGHT;

    pi = vertices;
    pj = vertices + num_vertices - 1;

    n = num_vertices;
    while (n--) {
        /* 64-bit: the product passes 2^31 for a large asteroid's edges. */
        if ((((pi->y <= y) && (y < pj->y)) || ((pj->y <= y) && (y < pi->y))) &&
            (x < (int64_t)(pj->x - pi->x) * (y - pi->y) / (pj->y - pi->y) + pi->x))
            c = !c;

        pj = pi;
        pi++;
    }

    return c;
}

/* Check if point is within a rectangle */
static int is_point_within_rectangle(struct Point *rect, struct Point *p, int size)
{
    int dx = p->x - rect->x;
    int dy = p->y - rect->y;
    if (dx < -SCALED_WIDTH / 2)
        dx += SCALED_WIDTH;
    else if (dx > SCALED_WIDTH / 2)
        dx -= SCALED_WIDTH;
    if (dy < -SCALED_HEIGHT / 2)
        dy += SCALED_HEIGHT;
    else if (dy > SCALED_HEIGHT / 2)
        dy -= SCALED_HEIGHT;
    return (dx > -size && dx < size && dy > -size && dy < size);
}

/* Rotate polygon */
static void rotate_polygon(struct Point *vertices, int num_vertices, struct Point *rotation,
                           int cos, int sin)
{
    struct Point *point;
    int n;
    long temp_x, temp_y;

    temp_x = rotation->x;
    temp_y = rotation->y;
    rotation->x = (temp_x * cos - temp_y * sin) / SIN_COS_SCALE;
    rotation->y = (temp_y * cos + temp_x * sin) / SIN_COS_SCALE;
#define MIN_SCALE (SIN_COS_SCALE - 10)
#define MAX_SCALE (SIN_COS_SCALE + 10)
    /* normalize vector. this is not accurate but would be enough. */
    temp_x = rotation->x * rotation->x + rotation->y * rotation->y;
    if (temp_x <= MIN_SCALE * MIN_SCALE) {
        rotation->x = rotation->x * SIN_COS_SCALE / MIN_SCALE;
        rotation->y = rotation->y * SIN_COS_SCALE / MIN_SCALE;
    } else if (temp_x >= MAX_SCALE * MAX_SCALE) {
        rotation->x = rotation->x * SIN_COS_SCALE / MAX_SCALE;
        rotation->y = rotation->y * SIN_COS_SCALE / MAX_SCALE;
    }
#undef MIN_SCALE
#undef MAX_SCALE

    point = vertices;
    n = num_vertices;
    while (n--) {
        point->x = (point->dx * rotation->x - point->dy * rotation->y) / SIN_COS_SCALE;
        point->y = (point->dy * rotation->x + point->dx * rotation->y) / SIN_COS_SCALE;
        point++;
    }
}

/* Draw polygon */
static void draw_polygon(const struct eapp_framebuffer *fb, struct Point *vertices,
                         int num_vertices, int px, int py, uint16_t color)
{
    int n, new_x, new_y, old_x, old_y;
    struct Point *p;
    int draw_wrap;

    if (px > SCALED_WIDTH - WRAP_GAP)
        px -= SCALED_WIDTH;
    if (py > SCALED_HEIGHT - WRAP_GAP)
        py -= SCALED_HEIGHT;

    draw_wrap = (px < WRAP_GAP || py < WRAP_GAP);

    p = vertices + num_vertices - 1;
    old_x = (p->x + px) / SCALE;
    old_y = (p->y + py) / SCALE;
    p = vertices;
    n = num_vertices;
    while (n--) {
        new_x = (p->x + px) / SCALE;
        new_y = (p->y + py) / SCALE;

        eapp_draw_line(fb, old_x, old_y, new_x, new_y, color);
        if (draw_wrap) {
            eapp_draw_line(fb, old_x + LCD_WIDTH, old_y, new_x + LCD_WIDTH, new_y, color);
            eapp_draw_line(fb, old_x, old_y + LCD_HEIGHT, new_x, new_y + LCD_HEIGHT, color);
            eapp_draw_line(fb, old_x + LCD_WIDTH, old_y + LCD_HEIGHT, new_x + LCD_WIDTH,
                           new_y + LCD_HEIGHT, color);
        }
        old_x = new_x;
        old_y = new_y;
        p++;
    }
}

static void move_point(struct Point *point)
{
    point->x += point->dx;
    point->y += point->dy;

    /* Check bounds on the x-axis: */
    point->x %= SCALED_WIDTH;
    if (point->x < 0)
        point->x += SCALED_WIDTH;

    /* Check bounds on the y-axis: */
    point->y %= SCALED_HEIGHT;
    if (point->y < 0)
        point->y += SCALED_HEIGHT;
}

/*************************************************
** Handle trail blaiz.
*************************************************/

static void create_ship_trail(struct TrailPoint *tpoint)
{
    tpoint->position.x += ship.vertices[2].x;
    tpoint->position.y += ship.vertices[2].y;
    tpoint->position.dx = -(ship.vertices[0].x - ship.vertices[2].x) / 10;
    tpoint->position.dy = -(ship.vertices[0].y - ship.vertices[2].y) / 10;
}

static void create_explosion_trail(struct TrailPoint *tpoint)
{
    tpoint->position.dx = random_below(5001) - 2500;
    tpoint->position.dy = random_below(5001) - 2500;
}

static void create_trail_blaze(int colour, struct Point *position)
{
    int numtoadd;
    struct TrailPoint *tpoint;
    int n;

    if (colour != EXPLOSION_SHIP) {
        numtoadd = NUM_TRAIL_POINTS / 5;
    } else {
        numtoadd = NUM_TRAIL_POINTS / 8;
    }

    /* give the point a random countdown timer, so they dissapears at different
       times */
    tpoint = trail_points;
    n = NUM_TRAIL_POINTS;
    while (n--) {
        /* find a space in the array of trail_points that is NULL or DEAD or
           whatever and place this one here. */
        if (tpoint->alive <= 0) {
            /* take a random point near the position. */
            tpoint->position.x = random_below(18000) - 9000 + position->x;
            tpoint->position.y = random_below(18000) - 9000 + position->y;

            switch (colour) {
            case EXPLOSION_SHIP:
                create_explosion_trail(tpoint);
                tpoint->alive = 51;
                tpoint->r = SHIP_R;
                tpoint->g = SHIP_G;
                tpoint->b = SHIP_B;
                tpoint->dec = 2;
                break;
            case EXPLOSION_ASTEROID:
                create_explosion_trail(tpoint);
                tpoint->alive = 51;
                tpoint->r = ASTEROID_R;
                tpoint->g = ASTEROID_G;
                tpoint->b = ASTEROID_B;
                tpoint->dec = 2;
                break;
            case EXPLOSION_ENEMY:
                create_explosion_trail(tpoint);
                tpoint->alive = 51;
                tpoint->r = ENEMY_R;
                tpoint->g = ENEMY_G;
                tpoint->b = ENEMY_B;
                tpoint->dec = 2;
                break;
            case EXPLOSION_THRUST:
                create_ship_trail(tpoint);
                tpoint->alive = 17;
                tpoint->r = THRUST_R;
                tpoint->g = THRUST_G;
                tpoint->b = THRUST_B;
                tpoint->dec = 4;
                break;
            }

            /* give the points a speed based on direction of travel
               - i.e. opposite */
            tpoint->position.dx += position->dx;
            tpoint->position.dy += position->dy;

            numtoadd--;
            if (numtoadd <= 0)
                break;
        }
        tpoint++;
    }
}

static void draw_trail_blaze(const struct eapp_framebuffer *fb)
{
    struct TrailPoint *tpoint;
    int n;

    tpoint = trail_points;
    n = NUM_TRAIL_POINTS;
    while (n--) {
        if (tpoint->alive > 0)
            eapp_draw_pixel(fb, tpoint->position.x / SCALE, tpoint->position.y / SCALE,
                            EAPP_RGB565(tpoint->r, tpoint->g, tpoint->b));
        tpoint++;
    }
}

static void move_trail_blaze(void)
{
    struct TrailPoint *tpoint;
    int n;

    /* loop through, if alive then move.
       countdown its timer, if zero kill it! */
    tpoint = trail_points;
    n = NUM_TRAIL_POINTS;
    while (n--) {
        if (tpoint->alive > 0) {
            tpoint->alive--;
            move_point(&(tpoint->position));
            if (tpoint->r >= tpoint->dec)
                tpoint->r -= tpoint->dec;
            if (tpoint->g >= tpoint->dec)
                tpoint->g -= tpoint->dec;
            if (tpoint->b >= tpoint->dec)
                tpoint->b -= tpoint->dec;
        }
        tpoint++;
    }
}

/*************************************************
** Handle asteroid.
*************************************************/

static void rotate_asteroid(struct Asteroid *asteroid)
{
    rotate_polygon(asteroid->vertices, NUM_ASTEROID_VERTICES, &asteroid->rotation,
                   asteroid->speed_cos, asteroid->speed_sin);
}

/* Initialise the passed Asteroid.
 * if position is NULL, place it at the random loacation
 * where ship doesn't exist
 */
static void initialise_asteroid(struct Asteroid *asteroid, enum asteroid_type type,
                                struct Point *position)
{
    const short *asteroid_vertices;
    struct Point *point;
    int n;

    asteroid->exists = 1;
    asteroid->explode_countdown = 0;
    asteroid->type = type;

    /* Set the radius of the asteroid: */
    asteroid->radius = (int)type * SCALE * 3;

    /* shall we move Clockwise and Fast */
    n = random_below(100);
    if (n < 25) {
        asteroid->speed_cos = FAST_ROT_CW_COS;
        asteroid->speed_sin = FAST_ROT_CW_SIN;
    } else if (n < 50) {
        asteroid->speed_cos = FAST_ROT_ACW_COS;
        asteroid->speed_sin = FAST_ROT_ACW_SIN;
    } else if (n < 75) {
        asteroid->speed_cos = SLOW_ROT_ACW_COS;
        asteroid->speed_sin = SLOW_ROT_ACW_SIN;
    } else {
        asteroid->speed_cos = SLOW_ROT_CW_COS;
        asteroid->speed_sin = SLOW_ROT_CW_SIN;
    }

    n = random_below(99);
    if (n < 33)
        asteroid_vertices = asteroid_one;
    else if (n < 66)
        asteroid_vertices = asteroid_two;
    else
        asteroid_vertices = asteroid_three;

    point = asteroid->vertices;
    for (n = 0; n < NUM_ASTEROID_VERTICES * 2; n += 2) {
        point->x = asteroid_vertices[n];
        point->y = asteroid_vertices[n + 1];
        point->x *= asteroid->radius / 20;
        point->y *= asteroid->radius / 20;
        /* dx and dy are used when rotate polygon */
        point->dx = point->x;
        point->dy = point->y;
        point++;
    }

    if (!position) {
        do {
            /* Set the position randomly: */
            asteroid->position.x = random_below(SCALED_WIDTH);
            asteroid->position.y = random_below(SCALED_HEIGHT);
        } while (is_point_within_rectangle(&ship.position, &asteroid->position,
                                           SPACE_CHECK_SIZE));
    } else {
        asteroid->position.x = position->x;
        asteroid->position.y = position->y;
    }

    do {
        asteroid->position.dx = random_below(ASTEROID_SPEED) - ASTEROID_SPEED / 2;
    } while (asteroid->position.dx == 0);

    do {
        asteroid->position.dy = random_below(ASTEROID_SPEED) - ASTEROID_SPEED / 2;
    } while (asteroid->position.dy == 0);

    asteroid->position.dx *= SCALE / 10;
    asteroid->position.dy *= SCALE / 10;

    asteroid->rotation.x = SIN_COS_SCALE;
    asteroid->rotation.y = 0;

    /* Now rotate the asteroid a bit, so they all look a bit different */
    for (n = random_below(30) + 2; n--;)
        rotate_asteroid(asteroid);

    /* great, we've created an asteroid, don't forget to increment the total: */
    asteroid_count++;
}

/*
 * Creates a new asteroid of the given 4type (size) and at the given location.
 */
static void create_asteroid(enum asteroid_type type, struct Point *position)
{
    struct Asteroid *asteroid;
    int n;

    asteroid = asteroids_array;
    n = MAX_NUM_ASTEROIDS;
    while (n--) {
        if (!asteroid->exists && asteroid->explode_countdown <= 0) {
            initialise_asteroid(asteroid, type, position);
            break;
        }
        asteroid++;
    }
}

static void draw_asteroids(const struct eapp_framebuffer *fb)
{
    struct Asteroid *asteroid;
    int n;

    asteroid = asteroids_array;
    n = MAX_NUM_ASTEROIDS;
    while (n--) {
        if (asteroid->exists)
            draw_polygon(fb, asteroid->vertices, NUM_ASTEROID_VERTICES, asteroid->position.x,
                         asteroid->position.y, COL_ASTEROID);
        asteroid++;
    }
}

static void move_asteroids(void)
{
    struct Asteroid *asteroid;
    int n;

    asteroid = asteroids_array;
    n = MAX_NUM_ASTEROIDS;
    while (n--) {
        if (asteroid->exists) {
            move_point(&asteroid->position);
            rotate_asteroid(asteroid);
        } else if (asteroid->explode_countdown > 0) {
            asteroid->explode_countdown--;
        }
        asteroid++;
    }
}

static void explode_asteroid(struct Asteroid *asteroid)
{
    struct Point p;
    p.dx = asteroid->position.dx;
    p.dy = asteroid->position.dy;
    p.x = asteroid->position.x;
    p.y = asteroid->position.y;

    asteroid_count--;
    asteroid->exists = 0;
    events |= GAME_EVENT_ASTEROID;

    switch (asteroid->type) {
    case SMALL:
        asteroid->explode_countdown = EXPLOSION_LENGTH;
        create_trail_blaze(EXPLOSION_ASTEROID, &p);
        break;

    case MEDIUM:
        create_asteroid(SMALL, &p);
        create_asteroid(SMALL, &p);
        break;

    case LARGE:
        create_asteroid(MEDIUM, &p);
        create_asteroid(MEDIUM, &p);
        break;
    }
}

/*************************************************
** Handle ship.
*************************************************/

/* Initialise the ship */
static void initialise_ship(void)
{
    struct Point *point;
    struct Point *lives_point;
    int n;

    ship.position.x = CENTER_LCD_X * SCALE;
    ship.position.y = CENTER_LCD_Y * SCALE;
    ship.position.dx = 0;
    ship.position.dy = 0;
    ship.rotation.x = SIN_COS_SCALE;
    ship.rotation.y = 0;
    ship.exists = 1;
    ship.explode_countdown = 0;
    ship.invulnerable_time = INVULNERABLE_TIME;

    point = ship.vertices;
    lives_point = lives_points;
    for (n = 0; n < NUM_SHIP_VERTICES * 2; n += 2) {
        point->x = ship_vertices[n];
        point->y = ship_vertices[n + 1];
        point->x *= SCALE;
        point->y *= SCALE;
        /* dx and dy are used when rotate polygon */
        point->dx = point->x;
        point->dy = point->y;
        /* grab a copy of the ships points for the lives display: */
        lives_point->x = point->x;
        lives_point->y = point->y;

        point++;
        lives_point++;
    }
}

static void draw_ship(const struct eapp_framebuffer *fb)
{
    uint16_t color;
    if (ship.invulnerable_time > BLINK_TIME || ship.invulnerable_time % 2 != 0)
        color = COL_INVULN;
    else
        color = COL_PLAYER;

    if (ship.exists)
        draw_polygon(fb, ship.vertices, NUM_SHIP_VERTICES, ship.position.x, ship.position.y,
                     color);
}

/* Moves the ship and creates a new one if it's finished exploding. */
static void move_ship(void)
{
    if (ship.exists) {
        if (ship.invulnerable_time > 0)
            ship.invulnerable_time--;
        move_point(&ship.position);
    } else if (ship.explode_countdown > 0) {
        ship.explode_countdown--;
        if (ship.explode_countdown <= 0) {
            num_lives--;
            if (num_lives <= 0) {
                game_state = GAME_OVER;
            } else {
                initialise_ship();
            }
        }
    }
}

static void explode_ship(void)
{
    if (!ship.invulnerable_time) {
        /* if not invulnerable, blow up ship */
        ship.explode_countdown = EXPLOSION_LENGTH;
        ship.exists = 0;
        events |= GAME_EVENT_SHIP;
        create_trail_blaze(EXPLOSION_SHIP, &ship.position);
    }
}

/* Rotate the ship using the passed sin & cos values */
static void rotate_ship(int cos, int sin)
{
    if (ship.exists) {
        rotate_polygon(ship.vertices, NUM_SHIP_VERTICES, &ship.rotation, cos, sin);
    }
}

static void thrust_ship(void)
{
    if (ship.exists) {
        ship.position.dx += (ship.vertices[0].x - ship.vertices[2].x) / 20;
        ship.position.dy += (ship.vertices[0].y - ship.vertices[2].y) / 20;

        /* if dx and dy are below a certain threshold, then set 'em to 0
           but to do this we need to ascertain if the spacehip as moved on
           screen for more than a certain amount. */

        create_trail_blaze(EXPLOSION_THRUST, &ship.position);
    }
}

/* stop movement of ship, 'cos that's what happens when you go into hyperspace. */
static void hyperspace(void)
{
    if (ship.exists) {
        ship.position.dx = ship.position.dy = 0;
        ship.position.x = random_below(SCALED_WIDTH);
        ship.position.y = random_below(SCALED_HEIGHT);
    }
}

static void draw_lives(const struct eapp_framebuffer *fb)
{
    int n;
    int px = (LCD_WIDTH - 1 - 4) * SCALE;
    int py = (LCD_HEIGHT - 1 - 6) * SCALE;

    /* One ship per life in reserve; none once the last is lost. */
    for (n = num_lives - 1; n > 0; n--) {
        draw_polygon(fb, lives_points, NUM_SHIP_VERTICES, px, py, COL_PLAYER);
        px -= 8 * SCALE;
    }
}

/*
 * missile
 */

/* Initialise a missile */
static void initialise_missile(struct Missile *missile)
{
    missile->position.x = ship.position.x + ship.vertices[0].x;
    missile->position.y = ship.position.y + ship.vertices[0].y;
    missile->position.dx = (ship.vertices[0].x - ship.vertices[2].x) / 2;
    missile->position.dy = (ship.vertices[0].y - ship.vertices[2].y) / 2;
    missile->alive = MISSILE_LIFE_LENGTH;
    missile->oldpoint.x = missile->position.x;
    missile->oldpoint.y = missile->position.y;
}

/* Fire the next missile */
static int fire_missile(void)
{
    struct Missile *missile;
    int n;

    if (ship.exists) {
        missile = missiles_array;
        n = MAX_NUM_MISSILES;
        while (n--) {
            if (missile->alive <= 0) {
                initialise_missile(missile);
                return 1;
            }
            missile++;
        }
    }
    return 0;
}

static void draw_missiles(const struct eapp_framebuffer *fb)
{
    struct Missile *missile;
    struct Point vertices[2];
    int n;

    missile = missiles_array;
    n = MAX_NUM_MISSILES;
    while (n--) {
        if (missile->alive > 0) {
            vertices[0].x = 0;
            vertices[0].y = 0;
            vertices[1].x = -missile->position.dx;
            vertices[1].y = -missile->position.dy;
            draw_polygon(fb, vertices, 2, missile->position.x, missile->position.y,
                         COL_MISSILE);
        }
        missile++;
    }
}

static void move_missiles(void)
{
    struct Missile *missile;
    int n;

    missile = missiles_array;
    n = MAX_NUM_MISSILES;
    while (n--) {
        if (missile->alive > 0) {
            missile->oldpoint.x = missile->position.x;
            missile->oldpoint.y = missile->position.y;
            move_point(&missile->position);
            missile->alive--;
        }
        missile++;
    }
}

/*************************************************
** Handle enemy.
*************************************************/

static void initialise_enemy(void)
{
    struct Point *point;
    int n;
    int size;

    if (random_below(100) > enemy.size_probability) {
        size = BIG_SHIP;
        enemy.size_probability++;
        if (enemy.size_probability > 90) {
            enemy.size_probability = ENEMY_BIG_PROBABILITY_START;
        }
    } else {
        size = LITTLE_SHIP;
        enemy.size_probability = ENEMY_BIG_PROBABILITY_START;
    }

    enemy.exists = 1;
    enemy.explode_countdown = 0;
    enemy.appear_countdown = enemy.appear_timing;
    events |= GAME_EVENT_ENEMY_APPEARS;

    point = enemy.vertices;
    for (n = 0; n < NUM_ENEMY_VERTICES * 2; n += 2) {
        point->x = enemy_vertices[n];
        point->y = enemy_vertices[n + 1];
        point->x *= size * SCALE / 2;
        point->y *= size * SCALE / 2;
        point++;
    }

    if (ship.position.x >= SCALED_WIDTH / 2) {
        enemy.position.dx = ENEMY_SPEED;
        enemy.position.x = 0;
    } else {
        enemy.position.dx = -ENEMY_SPEED;
        enemy.position.x = SCALED_WIDTH;
    }

    if (ship.position.y >= SCALED_HEIGHT / 2) {
        enemy.position.dy = ENEMY_SPEED;
        enemy.position.y = 0;
    } else {
        enemy.position.dy = -ENEMY_SPEED;
        enemy.position.y = SCALED_HEIGHT;
    }

    enemy.position.dx *= SCALE / 10;
    enemy.position.dy *= SCALE / 10;
}

static void draw_enemy(const struct eapp_framebuffer *fb)
{
    if (enemy.exists)
        draw_polygon(fb, enemy.vertices, NUM_ENEMY_VERTICES, enemy.position.x,
                     enemy.position.y, COL_ENEMY);

    if (enemy_missile.alive > 0)
        eapp_fill_rect(fb, enemy_missile.position.x / SCALE, enemy_missile.position.y / SCALE,
                       POINT_SIZE, POINT_SIZE, COL_ENEMY);
}

static void move_enemy(void)
{
    if (enemy.exists) {
        enemy.position.x += enemy.position.dx;
        enemy.position.y += enemy.position.dy;

        if (enemy.position.x > SCALED_WIDTH || enemy.position.x < 0)
            enemy.exists = 0;

        enemy.position.y %= SCALED_HEIGHT;
        if (enemy.position.y < 0)
            enemy.position.y += SCALED_HEIGHT;

        if (random_below(1000) < 10)
            enemy.position.dy = -enemy.position.dy;
    } else if (enemy.explode_countdown > 0) {
        enemy.explode_countdown--;
    } else {
        if (enemy.appear_countdown > 0)
            enemy.appear_countdown--;
        else if (random_below(100) >= enemy.appear_probability)
            initialise_enemy();
    }

    if (enemy_missile.alive <= 0) {
        /* if no missile and the enemy is here and not exploding..
           then shoot baby! */
        if (enemy.exists && ship.exists && game_state == PLAY_MODE && random_below(10) >= 5) {
            int dx = ship.position.x - enemy.position.x;
            int dy = ship.position.y - enemy.position.y;

            if (dx < -SCALED_WIDTH / 2)
                dx += SCALED_WIDTH;
            else if (dx > SCALED_WIDTH / 2)
                dx -= SCALED_WIDTH;
            if (dy < -SCALED_HEIGHT / 2)
                dy += SCALED_HEIGHT;
            else if (dy > SCALED_HEIGHT / 2)
                dy -= SCALED_HEIGHT;

            enemy_missile.position.x = enemy.position.x;
            enemy_missile.position.y = enemy.position.y;

            /* lame, needs to be sorted - it's trying to shoot at the ship */
            if (dx < -5 * SCALE)
                enemy_missile.position.dx = -1;
            else if (dx > 5 * SCALE)
                enemy_missile.position.dx = 1;
            else
                enemy_missile.position.dx = 0;

            if (dy < -5 * SCALE)
                enemy_missile.position.dy = -1;
            else if (dy > 5 * SCALE)
                enemy_missile.position.dy = 1;
            else
                enemy_missile.position.dy = 0;

            while (enemy_missile.position.dx == 0 && enemy_missile.position.dy == 0) {
                enemy_missile.position.dx = random_below(2) - 1;
                enemy_missile.position.dy = random_below(2) - 1;
            }

            enemy_missile.position.dx *= SCALE;
            enemy_missile.position.dy *= SCALE;
            enemy_missile.alive = ENEMY_MISSILE_LIFE_LENGTH;
        }
    } else {
        move_point(&enemy_missile.position);
        enemy_missile.alive--;
    }
}

/*************************************************
** Check collisions.
*************************************************/

/* Add score if missile hit asteroid or enemy */
static void add_score(int val)
{
    current_score += val;
    if (current_score >= extra_life) {
        num_lives++;
        extra_life += EXTRA_LIFE;
    }
}

static int is_point_within_asteroid(struct Asteroid *asteroid, struct Point *point)
{
    if (is_point_within_rectangle(&asteroid->position, point, asteroid->radius) &&
        is_point_in_polygon(asteroid->vertices, NUM_ASTEROID_VERTICES,
                            point->x - asteroid->position.x, point->y - asteroid->position.y)) {
        explode_asteroid(asteroid);
        return 1;
    } else
        return 0;
}

static int is_point_within_ship(struct Point *point)
{
    if (is_point_within_rectangle(&ship.position, point, SIZE_SHIP_COLLISION) &&
        is_point_in_polygon(ship.vertices, NUM_SHIP_VERTICES, point->x - ship.position.x,
                            point->y - ship.position.y)) {
        return 1;
    } else
        return 0;
}

static int is_point_within_enemy(struct Point *point)
{
    if (is_point_within_rectangle(&enemy.position, point, SIZE_ENEMY_COLLISION)) {
        add_score(5);
        enemy.explode_countdown = EXPLOSION_LENGTH;
        enemy.exists = 0;
        events |= GAME_EVENT_ENEMY_EXPLODES;
        create_trail_blaze(EXPLOSION_ENEMY, &enemy.position);
        return 1;
    } else
        return 0;
}

static int is_ship_within_asteroid(struct Asteroid *asteroid)
{
    struct Point p;

    if (!is_point_within_rectangle(&asteroid->position, &ship.position,
                                   asteroid->radius + SIZE_SHIP_COLLISION))
        return 0;

    p.x = ship.position.x + ship.vertices[0].x;
    p.y = ship.position.y + ship.vertices[0].y;
    if (is_point_within_asteroid(asteroid, &p))
        return 1;

    p.x = ship.position.x + ship.vertices[1].x;
    p.y = ship.position.y + ship.vertices[1].y;
    if (is_point_within_asteroid(asteroid, &p))
        return 1;

    p.x = ship.position.x + ship.vertices[3].x;
    p.y = ship.position.y + ship.vertices[3].y;
    if (is_point_within_asteroid(asteroid, &p))
        return 1;

    return 0;
}

/* Check for collsions between the missiles and the asteroids and the ship */
static void check_collisions(void)
{
    struct Missile *missile;
    struct Asteroid *asteroid;
    int m, n;
    int asteroids_onscreen = 0;

    asteroid = asteroids_array;
    m = MAX_NUM_ASTEROIDS;
    while (m--) {
        /* if the asteroids exists then test missile collision: */
        if (asteroid->exists) {
            missile = missiles_array;
            n = MAX_NUM_MISSILES;
            while (n--) {
                /* if the missiles exists: */
                if (missile->alive > 0) {
                    /* has the missile hit the asteroid? */
                    if (is_point_within_asteroid(asteroid, &missile->position) ||
                        is_point_within_asteroid(asteroid, &missile->oldpoint)) {
                        add_score(1);
                        missile->alive = 0;
                        break;
                    }
                }
                missile++;
            }

            /* now check collision with ship: */
            if (asteroid->exists && ship.exists) {
                if (is_ship_within_asteroid(asteroid)) {
                    add_score(1);
                    explode_ship();
                }
            }

            /* has the enemy missile blown something up? */
            if (asteroid->exists && enemy_missile.alive > 0) {
                if (is_point_within_asteroid(asteroid, &enemy_missile.position)) {
                    enemy_missile.alive = 0;
                }
            }
        }

        /* is an asteroid still exploding? */
        if (asteroid->explode_countdown > 0)
            asteroids_onscreen = 1;

        asteroid++;
    }

    /* now check collision between ship and enemy */
    if (enemy.exists && ship.exists) {
        /* has the enemy collided with the ship? */
        if (is_point_within_enemy(&ship.position)) {
            explode_ship();
            create_trail_blaze(EXPLOSION_ENEMY, &enemy.position);
        }

        if (enemy.exists) {
            /* Now see if the enemy has been shot at by the ships missiles: */
            missile = missiles_array;
            n = MAX_NUM_MISSILES;
            while (n--) {
                if (missile->alive > 0 && is_point_within_enemy(&missile->position)) {
                    missile->alive = 0;
                    break;
                }
                missile++;
            }
        }
    }

    /* test collision with enemy missile and ship: */
    if (enemy_missile.alive > 0 && is_point_within_ship(&enemy_missile.position)) {
        explode_ship();
        enemy_missile.alive = 0;
        enemy_missile.position.x = enemy_missile.position.y = 0;
    }

    /* if all asteroids cleared then start again: */
    if (asteroid_count == 0 && !asteroids_onscreen && !enemy.exists &&
        enemy.explode_countdown <= 0) {
        current_level++;
        if (current_level > MAX_LEVEL)
            current_level = START_LEVEL;
        enemy.appear_probability += 5;
        if (enemy.appear_probability >= 100)
            enemy.appear_probability = ENEMY_APPEAR_PROBABILITY_START;
        enemy.appear_timing -= 30;
        if (enemy.appear_timing < 30)
            enemy.appear_timing = 30;
        game_state = SHOW_LEVEL;
        show_level_timeout = SHOW_LEVEL_TIME;
    }
}

/*
 * stars
 */

void game_create_stars(void)
{
    struct Point *p;
    int n;

    p = stars;
    n = NUM_STARS;
    while (n--) {
        p->x = random_below(LCD_WIDTH);
        p->y = random_below(LCD_HEIGHT);
        p++;
    }
}

static void drawstars(const struct eapp_framebuffer *fb)
{
    struct Point *p;
    int n;

    p = stars;
    n = NUM_STARS;
    while (n--) {
        eapp_draw_pixel(fb, p->x, p->y, COL_STARS);
        p++;
    }
}

/*************************************************
** Creates start_num number of new asteroids of
** full size.
**************************************************/
static void initialise_level(int start_num)
{
    struct Asteroid *asteroid;
    struct Missile *missile;
    struct TrailPoint *tpoint;
    int n;
    asteroid_count = next_missile_count = next_thrust_count = 0;

    /* no enemy */
    enemy.exists = 0;
    enemy.explode_countdown = 0;
    enemy_missile.alive = 0;

    /* clear asteroids */
    asteroid = asteroids_array;
    n = MAX_NUM_ASTEROIDS;
    while (n--) {
        asteroid->exists = 0;
        asteroid++;
    }

    /* make some LARGE asteroids */
    for (n = 0; n < start_num; n++)
        initialise_asteroid(&asteroids_array[n], LARGE, NULL);

    /* ensure all missiles are out of action: */
    missile = missiles_array;
    n = MAX_NUM_MISSILES;
    while (n--) {
        missile->alive = 0;
        missile++;
    }

    tpoint = trail_points;
    n = NUM_TRAIL_POINTS;
    while (n--) {
        tpoint->alive = 0;
        tpoint++;
    }
}

void game_new(void)
{
    enemy.appear_probability = ENEMY_APPEAR_PROBABILITY_START;
    enemy.appear_timing = ENEMY_APPEAR_TIMING_START;
    enemy.appear_countdown = enemy.appear_timing;
    enemy.size_probability = ENEMY_BIG_PROBABILITY_START;
    current_level = START_LEVEL;
    num_lives = START_LIVES;
    extra_life = EXTRA_LIFE;
    current_score = 0;
    initialise_ship();
    initialise_level(0);
    game_state = SHOW_LEVEL;
    show_level_timeout = SHOW_LEVEL_TIME;
}

/* The Rockbox loop body in its order: missiles, collisions, ship, trail,
 * asteroids, enemy, then the cooldowns, which run while paused too. */
unsigned game_step(void)
{
    events = 0;
    switch (game_state) {
    case PLAY_MODE:
        move_missiles();
        check_collisions();
        move_ship();
        break;
    case SHOW_LEVEL:
        move_ship();
        show_level_timeout--;
        if (show_level_timeout <= 0) {
            initialise_level(current_level);
            game_state = PLAY_MODE;
        }
        break;
    case GAME_OVER:
        return 0;
    case PAUSE_MODE:
        break;
    }
    if (game_state != PAUSE_MODE) {
        move_trail_blaze();
        move_asteroids();
        move_enemy();
    }

    if (next_missile_count > 0)
        next_missile_count--;
    if (next_thrust_count > 0)
        next_thrust_count--;
    return events;
}

void game_draw(const struct eapp_framebuffer *fb)
{
    if (game_state != SHOW_LEVEL)
        draw_missiles(fb);
    draw_lives(fb);
    draw_ship(fb);
    draw_trail_blaze(fb);
    drawstars(fb);
    draw_asteroids(fb);
    draw_enemy(fb);
}

void game_rotate(int clockwise)
{
    if (game_state != PLAY_MODE && game_state != SHOW_LEVEL)
        return;
    if (clockwise)
        rotate_ship(SHIP_ROT_CW_COS, SHIP_ROT_CW_SIN);
    else
        rotate_ship(SHIP_ROT_ACW_COS, SHIP_ROT_ACW_SIN);
}

int game_fire(void)
{
    if (game_state != PLAY_MODE || next_missile_count > 0)
        return 0;
    next_missile_count = MISSILE_COOLDOWN;
    return fire_missile();
}

int game_thrust(void)
{
    if ((game_state != PLAY_MODE && game_state != SHOW_LEVEL) || next_thrust_count > 0 ||
        !ship.exists)
        return 0;
    next_thrust_count = THRUST_COOLDOWN;
    thrust_ship();
    return 1;
}

void game_hyperspace(void)
{
    if (game_state == PLAY_MODE)
        hyperspace();
}

void game_set_paused(int paused)
{
    if (paused && game_state == PLAY_MODE)
        game_state = PAUSE_MODE;
    else if (!paused && game_state == PAUSE_MODE)
        game_state = PLAY_MODE;
}

enum game_state game_state_now(void)
{
    return game_state;
}

int game_score(void)
{
    return current_score;
}

int game_level(void)
{
    return current_level;
}

int game_enemy_exists(void)
{
    return enemy.exists;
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
