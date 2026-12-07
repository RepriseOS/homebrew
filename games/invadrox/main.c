/* SPDX-License-Identifier: GPL-3.0-only */
/* The screens, the controls, the sound effects and the saved scores around
 * game.c, after the flow of Rockbox's apps/plugins/invadrox.c.
 * Copyright (C) 2006 Albert Veli, (C) 2005 Linus Nielsen Feltzing.
 * Modified for RepriseOS, 2026.
 * Rockbox is GPL-2.0-or-later; this version is GPL-3.0-only. */

#include "eapp.h"
#include "eapp_draw.h"
#include "eapp_ui.h"
#include "game.h"

#define MENU_BLACK 0x0001 /* the menu's black, where 0 means its default */
#define WHITE 0xffff
#define TEXT EAPP_RGB565(200, 200, 200)
#define HEADING EAPP_RGB565(31, 254, 31) /* the game's shield green */
#define BAR EAPP_RGB565(40, 90, 40)

#define SPLASH_MS 2000
/* Cannon pixels per wheel position unit, 256 to a turn, as a fraction: 3/4
 * makes a turn 192 pixels. */
#define WHEEL_PIXELS_NUM 3
#define WHEEL_PIXELS_DEN 4
#define MAX_STEPS_PER_FRAME 4
#define HOLD_CHECK_MS 500
#define SOUND_VOLUME 0x5000
/* The four notes of the invader march, one buffer at four speeds. */
#define MARCH_NOTES 4
static const uint16_t march_speeds[MARCH_NOTES] = {1000, 890, 794, 707};
#define MARCH_GAP_MS 140 /* the slowest note's length (90 ms at 707) and a rest */

#define SAVE_NAME "invadrox"
#define SAVE_MAGIC 0x494e5658u /* "INVX" */
#define SAVE_VERSION 1

enum state { MENU, PLAY, SPLASH, SCORES, HELP };
enum item { IT_RESUME, IT_NEW, IT_HELP, IT_SCORES, IT_SOUNDS, IT_TAP_FIRE, IT_QUIT };
enum sound { SND_SHOT, SND_ALIEN, SND_SHIP, SND_UFO, SND_MARCH, SND_COUNT };

static const char *const item_labels[] = {"Resume Game", "Start New Game", "Help",
                                          "High Scores", "Sounds", "Tap Menu to Fire",
                                          "Quit"};
static const char *const sound_files[SND_COUNT] = {"shot.wav", "alien.wav", "ship.wav",
                                                   "ufo.wav", "march.wav"};
/* The score and level columns end where their headings do. */
#define SCORE_RIGHT 118
#define LEVEL_RIGHT 262
static const struct eapp_table_column score_columns[] = {
    {NULL, 24, 40, EAPP_ALIGN_LEFT},
    {"Score", 0, SCORE_RIGHT, EAPP_ALIGN_RIGHT},
    {"Level", 0, LEVEL_RIGHT, EAPP_ALIGN_RIGHT},
};
#define SCORE_COLUMNS 3
static const char *const controls =
    "Wheel: move\nPrevious, Next: move\nCenter: fire\nPlay: pause\nMenu: menu";
static const char *const controls_tap_fire = "Wheel: move\nPrevious, Next: move\nCenter: fire\n"
                                             "Tap Menu: fire\nPlay: pause\nMenu: menu";
static struct eapp_page_block help_blocks[] = {
    {"Aim", 1},
    {"Shoot the invaders before they land. The shields wear away under fire. Hit the UFO for "
     "a bonus.",
     0},
    {"Controls", 1},
    {NULL, 0}, /* controls or controls_tap_fire, picked when Help opens */
};

struct saved {
    struct highscore scores[NUM_SCORES];
    uint32_t sounds;
    uint32_t tap_fire;
};

static struct highscore scores[NUM_SCORES];
static int sounds_on = 1;
static int tap_fire; /* a touch landing on Menu fires, off by default */
static struct eapp_sound *sounds[SND_COUNT];
static int ufo_playing;
static unsigned march_note;
static uint32_t march_at;

static enum state state;
static int ingame; /* a game to resume behind the menu */
static struct eapp_menu menu;
static struct eapp_menu_item items[7];
static enum item item_ids[7];
static const char *score_cells[NUM_SCORES * SCORE_COLUMNS];
static char score_text[NUM_SCORES][2][12];
static struct eapp_table score_table = {.title = "High Scores",
                                        .columns = score_columns,
                                        .column_count = SCORE_COLUMNS,
                                        .cells = score_cells,
                                        .rows = NUM_SCORES,
                                        .scale = 2,
                                        .text = TEXT,
                                        .title_text = HEADING,
                                        .heading_text = TEXT,
                                        .highlight = BAR,
                                        .highlight_text = WHITE};
static struct eapp_page help = {.blocks = help_blocks,
                                .count = sizeof help_blocks / sizeof help_blocks[0],
                                .scale = 2,
                                .text = TEXT,
                                .heading_text = HEADING};

static uint32_t step_due; /* milliseconds owed to the simulation */
static uint32_t hold_checked_at;
static int fire_pending;
static int touching;
/* The cannon follows the change in the wheel's absolute position, which no
 * other reader of the wheel can consume, unlike its delta. */
static uint8_t wheel_last;
static int wheel_remainder;
static int wheel_resync; /* the first frame after the menu only reads the wheel */

static const char *splash_text, *splash_then;
static uint32_t splash_until;
static enum state splash_next;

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
    else if (events & (GAME_EVENT_ALIEN | GAME_EVENT_UFO_EXPLODES))
        play(SND_ALIEN);
    if ((events & GAME_EVENT_MARCH) && sounds[SND_MARCH] &&
        eapp_ticks_ms() - march_at >= MARCH_GAP_MS) {
        march_at = eapp_ticks_ms();
        eapp_sound_set_speed(sounds[SND_MARCH], march_speeds[march_note]);
        march_note = (march_note + 1) % MARCH_NOTES;
        play(SND_MARCH);
    }
    if (events & GAME_EVENT_UFO_APPEARS)
        ufo_sound(1);
    if (!game_ufo_exists())
        ufo_sound(0);
}

/* Saves: the scores and the Sounds and Tap Menu to Fire settings, one record
 * in the host's store. */

static int store(void)
{
    struct saved saved;
    for (unsigned i = 0; i < NUM_SCORES; ++i)
        saved.scores[i] = scores[i];
    saved.sounds = sounds_on;
    saved.tap_fire = tap_fire;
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
    tap_fire = saved.tap_fire != 0;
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
    item_ids[count++] = IT_TAP_FIRE;
    item_ids[count++] = IT_QUIT;
    for (unsigned i = 0; i < count; ++i)
        items[i] = (struct eapp_menu_item){
            item_labels[item_ids[i]],
            item_ids[i] == IT_SOUNDS     ? (sounds_on ? "On" : "Off")
            : item_ids[i] == IT_TAP_FIRE ? (tap_fire ? "On" : "Off")
                                         : NULL};
    menu = (struct eapp_menu){.title = "Invadrox",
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
                              .title_text = HEADING};
    ufo_sound(0);
    state = MENU;
}

static void enter_play(void)
{
    step_due = 0;
    fire_pending = 0;
    wheel_resync = 1;
    hold_checked_at = eapp_ticks_ms();
    if (game_ufo_exists() && game_state_now() != PAUSE_MODE)
        ufo_sound(1);
    state = PLAY;
}

static void resume(void)
{
    game_set_paused(0);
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
    help_blocks[3].text = tap_fire ? controls_tap_fire : controls;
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
        eapp_random_seed(eapp_ticks_ms());
        game_new(scores[0].score);
        march_note = 0;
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
    case IT_TAP_FIRE:
        tap_fire = !tap_fire;
        items[menu.selected].value = tap_fire ? "On" : "Off";
        store();
        break;
    case IT_QUIT:
        quit();
        break;
    }
}

/* Drawing */

/* A message in a framed black box over the playfield. */
static void draw_message(const struct eapp_framebuffer *fb, const char *text)
{
    eapp_message_draw(fb, text, 2, 0, HEADING, WHITE);
}

static void draw_play(const struct eapp_framebuffer *fb)
{
    game_draw(fb);
    if (game_state_now() == PAUSE_MODE)
        draw_message(fb, "pause");
}

static void draw_splash(const struct eapp_framebuffer *fb)
{
    game_draw(fb);
    draw_message(fb, splash_text);
}

/* Callbacks */

static void init(void)
{
    restore();
    if (!game_open()) {
        eapp_request_exit();
        return;
    }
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

    game_hold(frame->held & EAPP_HELD(EAPP_BUTTON_PREVIOUS),
              frame->held & EAPP_HELD(EAPP_BUTTON_NEXT));

    int pixels = 0;
    if (wheel_resync) {
        wheel_resync = 0;
        wheel_last = frame->wheel.position;
        wheel_remainder = 0;
    } else if (frame->wheel.touched && !touching) {
        if (tap_fire &&
            eapp_wheel_directions(&frame->wheel, EAPP_WHEEL_TOP_POSITION) == EAPP_DIRECTION_UP)
            fire_pending = 1;
        wheel_last = frame->wheel.position;
        wheel_remainder = 0;
    } else if (frame->wheel.touched) {
        /* Positions grow anticlockwise; the step wraps at a half turn. */
        int units = (int8_t)(uint8_t)(wheel_last - frame->wheel.position);
        wheel_last = frame->wheel.position;
        wheel_remainder += units * WHEEL_PIXELS_NUM;
        pixels = wheel_remainder / WHEEL_PIXELS_DEN;
        wheel_remainder -= pixels * WHEEL_PIXELS_DEN;
    }
    touching = frame->wheel.touched;
    game_nudge(pixels);

    step_due += frame->delta_ms;
    for (unsigned steps = 0; step_due >= STEP_MS; ++steps) {
        step_due -= STEP_MS;
        if (steps == MAX_STEPS_PER_FRAME) {
            step_due = 0;
            break;
        }
        if (fire_pending) {
            if (game_fire())
                play(SND_SHOT);
            fire_pending = 0;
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
    game_close();
}

const struct eapp eapp_application = {
    .init = init,
    .input = input,
    .frame = frame,
    .shutdown = shutdown,
    .handles_music_buttons = 1,
};
