/* SPDX-License-Identifier: GPL-3.0-only */
/* The screens, the controls, the sound effects and the saved scores around
 * game.c, after the flow of Rockbox's apps/plugins/spacerocks.c.
 * Copyright (C) 2006 Mat Holton, (C) 2005 Linus Nielsen Feltzing.
 * Modified for RepriseOS, 2026.
 * Rockbox is GPL-2.0-or-later; this version is GPL-3.0-only. */

#include "eapp.h"
#include "eapp_draw.h"
#include "eapp_ui.h"
#include "game.h"

#define MENU_BLACK 0x0001 /* the menu's black, where 0 means its default */
#define WHITE 0xffff
#define TEXT EAPP_RGB565(200, 200, 255) /* Rockbox's COL_TEXT */
#define HEADING EAPP_RGB565(255, 80, 80)
#define BAR EAPP_RGB565(40, 40, 100)

#define SPLASH_MS 2000
#define WHEEL_STEP 4 /* 96ths of a turn per ship rotation step */
#define MAX_STEPS_PER_FRAME 4
#define HOLD_CHECK_MS 500
#define SOUND_VOLUME 0x5000
#define MESSAGE_Y (EAPP_SCREEN_HEIGHT / 2 + EAPP_SCREEN_HEIGHT / 4 - 4)

#define SAVE_NAME "spacerocks"
#define SAVE_MAGIC 0x5350524bu /* "SPRK" */
#define SAVE_VERSION 1

enum state { MENU, PLAY, SPLASH, SCORES, HELP };
enum item { IT_RESUME, IT_NEW, IT_HELP, IT_SCORES, IT_SOUNDS, IT_QUIT };
enum sound { SND_FIRE, SND_THRUST, SND_EXPLODE, SND_SHIP, SND_UFO, SND_COUNT };

static const char *const item_labels[] = {"Resume Game", "Start New Game", "Help",
                                          "High Scores", "Sounds", "Quit"};
static const char *const sound_files[SND_COUNT] = {"fire.wav", "thrust.wav", "explode.wav",
                                                   "ship.wav", "ufo.wav"};
/* The score and stage columns end where their headings do. */
#define SCORE_RIGHT 118
#define STAGE_RIGHT 262
static const struct eapp_table_column score_columns[] = {
    {NULL, 24, 40, EAPP_ALIGN_LEFT},
    {"Score", 0, SCORE_RIGHT, EAPP_ALIGN_RIGHT},
    {"Stage", 0, STAGE_RIGHT, EAPP_ALIGN_RIGHT},
};
#define SCORE_COLUMNS 3
static const struct eapp_page_block help_blocks[] = {
    {"Aim", 1},
    {"Blow up the asteroids and avoid being hit by them. Watch out for the UFOs!", 0},
    {"Controls", 1},
    {"Wheel: turn\nCenter: fire\nNext: thrust\nPrevious: hyperspace\nPlay: pause\nMenu: menu", 0},
};

struct saved {
    struct highscore scores[NUM_SCORES];
    uint32_t sounds;
};

static struct highscore scores[NUM_SCORES];
static int sounds_on = 1;
static struct eapp_sound *sounds[SND_COUNT];
static int ufo_playing;

static enum state state;
static int ingame; /* a game to resume behind the menu */
static struct eapp_menu menu;
static struct eapp_menu_item items[6];
static enum item item_ids[6];
static const char *score_cells[NUM_SCORES * SCORE_COLUMNS];
static char score_text[NUM_SCORES][2][12];
static struct eapp_table score_table = {.title = "High Scores",
                                        .columns = score_columns,
                                        .column_count = SCORE_COLUMNS,
                                        .cells = score_cells,
                                        .rows = NUM_SCORES,
                                        .scale = 2,
                                        .text = TEXT,
                                        .title_text = WHITE,
                                        .heading_text = TEXT,
                                        .highlight = BAR,
                                        .highlight_text = WHITE};
static struct eapp_page help = {.blocks = help_blocks,
                                .count = sizeof help_blocks / sizeof help_blocks[0],
                                .scale = 2,
                                .text = TEXT,
                                .heading_text = HEADING};

static uint32_t step_due; /* milliseconds owed to the simulation */
static int32_t wheel_remainder;
static uint32_t hold_checked_at;
static int fire_pending, thrust_pending;
static int center_down; /* the Center press that resumed a pause does not fire */

static const char *splash_text, *splash_then;
static uint32_t splash_until;
static enum state splash_next;
static char text_buffer[32];

static const char *format(const char *fmt, int value)
{
    eapp_format(text_buffer, sizeof text_buffer, fmt, value);
    return text_buffer;
}

/* Sound */

static void play(enum sound which)
{
    if (sounds_on && sounds[which])
        eapp_sound_play(sounds[which]);
}

static void ufo_sound(int on)
{
    if (on == ufo_playing)
        return;
    ufo_playing = on;
    if (!sounds[SND_UFO])
        return;
    if (on && sounds_on)
        eapp_sound_play(sounds[SND_UFO]);
    else
        eapp_sound_stop(sounds[SND_UFO]);
}

static void play_events(unsigned events)
{
    if (events & GAME_EVENT_SHIP)
        play(SND_SHIP);
    else if (events & (GAME_EVENT_ASTEROID | GAME_EVENT_ENEMY_EXPLODES))
        play(SND_EXPLODE);
    if (events & GAME_EVENT_ENEMY_APPEARS)
        ufo_sound(1);
    if (!game_enemy_exists())
        ufo_sound(0);
}

/* Saves: the scores and the Sounds setting, one record in the host's store. */

static int store(void)
{
    struct saved saved;
    for (unsigned i = 0; i < NUM_SCORES; ++i)
        saved.scores[i] = scores[i];
    saved.sounds = sounds_on;
    return eapp_save_record_write(SAVE_NAME, SAVE_MAGIC, SAVE_VERSION, &saved, sizeof saved);
}

static void restore(void)
{
    struct saved saved;
    if (!eapp_save_record_read(SAVE_NAME, SAVE_MAGIC, SAVE_VERSION, &saved, sizeof saved))
        return;
    for (unsigned i = 0; i < NUM_SCORES; ++i)
        scores[i] = saved.scores[i];
    sounds_on = saved.sounds != 0;
}

/* States */

static void open_menu(void)
{
    unsigned count = 0;
    if (ingame)
        item_ids[count++] = IT_RESUME;
    item_ids[count++] = IT_NEW;
    item_ids[count++] = IT_HELP;
    item_ids[count++] = IT_SCORES;
    item_ids[count++] = IT_SOUNDS;
    item_ids[count++] = IT_QUIT;
    for (unsigned i = 0; i < count; ++i)
        items[i] = (struct eapp_menu_item){
            item_labels[item_ids[i]],
            item_ids[i] == IT_SOUNDS ? (sounds_on ? "On" : "Off") : NULL};
    menu = (struct eapp_menu){.title = "Spacerocks",
                              .items = items,
                              .count = count,
                              .x = 12,
                              .y = 24,
                              .width = EAPP_SCREEN_WIDTH - 24,
                              .scale = 2,
                              .background = MENU_BLACK,
                              .text = TEXT,
                              .selected_background = BAR,
                              .selected_text = WHITE,
                              .title_text = WHITE};
    ufo_sound(0);
    state = MENU;
}

static void enter_play(void)
{
    step_due = 0;
    wheel_remainder = 0;
    fire_pending = thrust_pending = 0;
    hold_checked_at = eapp_ticks_ms();
    if (game_enemy_exists() && game_state_now() != PAUSE_MODE)
        ufo_sound(1);
    state = PLAY;
}

static void resume(void)
{
    game_set_paused(0);
    center_down = 1;
    enter_play();
}

static void pause(void)
{
    game_set_paused(1);
    if (game_state_now() == PAUSE_MODE)
        ufo_sound(0);
}

/* The score table from the scores, the row of a new entry on its bar. */
static void show_scores(int row)
{
    static const char *const places[NUM_SCORES] = {"1.", "2.", "3.", "4.", "5."};
    for (unsigned i = 0; i < NUM_SCORES; ++i) {
        eapp_format(score_text[i][0], sizeof score_text[i][0], "%d", (int)scores[i].score);
        eapp_format(score_text[i][1], sizeof score_text[i][1], "%d", (int)scores[i].level);
        score_cells[i * SCORE_COLUMNS] = places[i];
        score_cells[i * SCORE_COLUMNS + 1] = score_text[i][0];
        score_cells[i * SCORE_COLUMNS + 2] = score_text[i][1];
    }
    score_table.highlighted = row;
}

static void open_help(void)
{
    help.offset = 0;
    help.steps = (struct eapp_wheel_steps){0};
    state = HELP;
}

static void splash(const char *text, const char *then, enum state next)
{
    splash_text = text;
    splash_then = then;
    splash_until = eapp_ticks_ms() + SPLASH_MS;
    splash_next = next;
    state = SPLASH;
}

static void end_splash(void)
{
    if (splash_then) {
        splash(splash_then, NULL, splash_next);
        return;
    }
    if (splash_next == MENU)
        open_menu();
    else
        state = splash_next;
}

static void game_over(void)
{
    int row = highscore_update(scores, (uint32_t)game_score(), (uint32_t)game_level());
    ingame = 0;
    ufo_sound(0);
    store();
    show_scores(row);
    if (row == 0)
        splash("Game Over", "New High Score", SCORES);
    else if (row > 0)
        splash("Game Over", NULL, SCORES);
    else
        splash("Game Over", NULL, MENU);
}

static void quit(void)
{
    store();
    eapp_request_exit();
}

static void choose(enum item item)
{
    switch (item) {
    case IT_RESUME:
        resume();
        break;
    case IT_NEW:
        game_new();
        ingame = 1;
        enter_play();
        break;
    case IT_HELP:
        open_help();
        break;
    case IT_SCORES:
        show_scores(-1);
        state = SCORES;
        break;
    case IT_SOUNDS:
        sounds_on = !sounds_on;
        items[menu.selected].value = sounds_on ? "On" : "Off";
        store();
        break;
    case IT_QUIT:
        quit();
        break;
    }
}

/* Drawing */

static void draw_message(const struct eapp_framebuffer *fb, const char *text)
{
    eapp_draw_text_in(fb, 0, MESSAGE_Y, fb->width, text, TEXT, 2, EAPP_ALIGN_CENTER);
}

static void draw_play(const struct eapp_framebuffer *fb)
{
    eapp_clear(fb, 0);
    game_draw(fb);
    eapp_draw_text(fb, 1, fb->height - 8, format("score %d", game_score()), TEXT, 1);
    if (game_state_now() == PAUSE_MODE)
        draw_message(fb, "pause");
    else if (game_state_now() == SHOW_LEVEL)
        draw_message(fb, format("stage %d", game_level()));
}

static void draw_splash(const struct eapp_framebuffer *fb)
{
    draw_play(fb);
    eapp_message_draw(fb, splash_text, 2, 0, TEXT, TEXT);
}

/* Callbacks */

static void init(void)
{
    restore();
    game_create_stars();
    for (unsigned i = 0; i < SND_COUNT; ++i) {
        sounds[i] = eapp_sound_load(sound_files[i]);
        if (sounds[i])
            eapp_sound_set_volume(sounds[i], SOUND_VOLUME);
    }
    if (sounds[SND_UFO])
        eapp_sound_set_play_count(sounds[SND_UFO], 0);
    open_menu();
}

static void input(const struct eapp_input_event *event)
{
    if (event->button == EAPP_BUTTON_CENTER && event->type == EAPP_INPUT_RELEASE)
        center_down = 0;
    if (event->type != EAPP_INPUT_PRESS || event->button == EAPP_BUTTON_WHEEL)
        return;

    switch (state) {
    case MENU: {
        enum eapp_menu_action action = eapp_menu_input(&menu, event);
        if (action == EAPP_MENU_SELECT)
            choose(item_ids[menu.selected]);
        else if (action == EAPP_MENU_BACK && ingame)
            enter_play();
        else if (action == EAPP_MENU_BACK)
            quit();
        break;
    }
    case PLAY:
        switch (event->button) {
        case EAPP_BUTTON_MENU:
            open_menu();
            break;
        case EAPP_BUTTON_CENTER:
            if (game_state_now() == PAUSE_MODE)
                resume();
            else
                fire_pending = 1;
            break;
        case EAPP_BUTTON_NEXT:
            thrust_pending = 1;
            break;
        case EAPP_BUTTON_PREVIOUS:
            game_hyperspace();
            break;
        case EAPP_BUTTON_PLAY:
            if (game_state_now() == PAUSE_MODE)
                resume();
            else
                pause();
            break;
        }
        break;
    case SPLASH:
        if (event->button == EAPP_BUTTON_CENTER)
            end_splash();
        break;
    case SCORES:
        open_menu();
        break;
    case HELP:
        if (eapp_page_input(&help, event) == EAPP_MENU_BACK || event->button == EAPP_BUTTON_CENTER)
            open_menu();
        break;
    }
}

static void run_play(const struct eapp_frame *frame)
{
    uint32_t now = frame->ticks_ms;

    if (game_state_now() == PLAY_MODE && now - hold_checked_at >= HOLD_CHECK_MS) {
        hold_checked_at = now;
        if (eapp_hold_locked())
            pause();
    }

    /* A rotation step per WHEEL_STEP 96ths; the rest is dropped at a lift. */
    if (frame->wheel.touched) {
        wheel_remainder += frame->wheel.delta;
        while (wheel_remainder >= WHEEL_STEP) {
            game_rotate(1);
            wheel_remainder -= WHEEL_STEP;
        }
        while (wheel_remainder <= -WHEEL_STEP) {
            game_rotate(0);
            wheel_remainder += WHEEL_STEP;
        }
    } else {
        wheel_remainder = 0;
    }

    step_due += frame->delta_ms;
    for (unsigned steps = 0; step_due >= STEP_MS; ++steps) {
        step_due -= STEP_MS;
        if (steps == MAX_STEPS_PER_FRAME) {
            step_due = 0;
            break;
        }
        if (fire_pending || (!center_down && (frame->held & EAPP_HELD(EAPP_BUTTON_CENTER)))) {
            if (game_fire())
                play(SND_FIRE);
            fire_pending = 0;
        }
        if (thrust_pending || (frame->held & EAPP_HELD(EAPP_BUTTON_NEXT))) {
            if (game_thrust())
                play(SND_THRUST);
            thrust_pending = 0;
        }
        play_events(game_step());
        if (game_state_now() == GAME_OVER) {
            game_over();
            return;
        }
    }
}

static void frame(const struct eapp_frame *frame)
{
    const struct eapp_framebuffer *fb = &frame->framebuffer;
    if (!fb->pixels)
        return;

    switch (state) {
    case MENU:
        eapp_menu_scroll(&menu, frame);
        eapp_clear(fb, 0);
        eapp_menu_draw(&menu, fb);
        break;
    case PLAY:
        run_play(frame);
        if (state == PLAY)
            draw_play(fb);
        else
            draw_splash(fb);
        break;
    case SPLASH:
        draw_splash(fb);
        if ((int32_t)(frame->ticks_ms - splash_until) >= 0)
            end_splash();
        break;
    case SCORES:
        eapp_table_draw(&score_table, fb);
        break;
    case HELP:
        eapp_page_scroll(&help, frame);
        eapp_page_draw(&help, fb);
        break;
    }
}

static void shutdown(void)
{
    store();
    for (unsigned i = 0; i < SND_COUNT; ++i)
        eapp_sound_free(sounds[i]);
}

const struct eapp eapp_application = {
    .init = init,
    .input = input,
    .frame = frame,
    .shutdown = shutdown,
    .handles_music_buttons = 1,
};
