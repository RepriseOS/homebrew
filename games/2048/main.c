/* SPDX-License-Identifier: GPL-3.0-only */
/* The screens, the wheel, the saved board and the high scores around game.c,
 * after the flow of Rockbox's apps/plugins/2048.c.
 * Copyright (C) 2014 Franklin Wei. Modified for RepriseOS, 2026.
 * Rockbox is GPL-2.0-or-later; this version is GPL-3.0-only. */

#include "eapp.h"
#include "eapp_ui.h"
#include "game.h"
#include "images.h"

/* Rockbox's tile strip: 48 x 48 tiles from 131072 down to the empty cell. */
#define TILE 48
#define TILE_COUNT (EAPP_IMAGE_TILES_WIDTH / TILE)
#define BOARD_X 90
#define BOARD_Y 8
#define BOARD_SIDE 224
#define STEP_MS 50 /* one slide step, Rockbox's ANIM_SLEEPTIME */
#define SPLASH_MS 2000
#define MENU_TOP 64 /* the list below the tile logo */
#define RED 0xf800
#define WHITE 0xffff
/* Rockbox's page, board and text colours */
#define PAGE 0xffdd
#define BOARD 0xbd74
#define TEXT 0x736c

#define SAVE_NAME "2048"
#define SAVE_MAGIC 0x32303438u /* "2048" */
#define SAVE_VERSION 1

enum state { MENU, PLAY, SLIDE, PAUSE, CONFIRM, SPLASH, OVER, SCORES, HELP };
enum item { IT_RESUME, IT_NEW, IT_SCORES, IT_HELP, IT_DISCARD, IT_QUIT };
enum action { ACT_NEW_GAME, ACT_DISCARD };

static const unsigned cell_offset[GRID_SIZE] = {6, 61, 115, 170};
static const char *const item_labels[] = {"RESUME GAME", "NEW GAME", "HIGH SCORES",
                                          "HELP", "QUIT WITHOUT SAVING", "QUIT"};
static const struct eapp_page_block help_blocks[] = {
    {"AIM", 1},
    {"JOIN THE NUMBERS TO GET TO THE 2048 TILE", 0},
    {"HOW TO PLAY", 1},
    {"TOUCH THE TOP RIGHT BOTTOM OR LEFT OF THE WHEEL TO SLIDE THE TILES", 0},
    {"TILES WITH THE SAME NUMBER MERGE INTO ONE", 0},
    {"CENTER TAKES BACK A MOVE", 0},
    {"MENU PAUSES THE GAME", 0},
};
static const char *const confirm_options[] = {"YES", "NO"};
/* The score and level columns end where their headings do. */
#define SCORE_RIGHT 118
#define LEVEL_RIGHT 262
static const struct eapp_table_column score_columns[] = {
    {NULL, 24, 40, EAPP_ALIGN_LEFT},
    {"SCORE", 0, SCORE_RIGHT, EAPP_ALIGN_RIGHT},
    {"LEVEL", 0, LEVEL_RIGHT, EAPP_ALIGN_RIGHT},
};
#define SCORE_COLUMNS 3

static struct game game;
static struct highscore scores[NUM_SCORES];
static uint32_t best;
static int have_game; /* a game to resume or save */
static struct eapp_bitmap *tiles;
static enum state state, back_state;
/* A move is a touch on the wheel without a click: the sector the finger landed
 * in counts when it lifts, unless a button was clicked meanwhile. */
static int touching, touch_clicked;
static uint8_t touch_directions;

static struct eapp_menu menu;
static struct eapp_menu_item items[6];
static enum item item_ids[6];
static const char *score_cells[NUM_SCORES * SCORE_COLUMNS];
static char score_text[NUM_SCORES][2][12];
static struct eapp_table score_table = {.title = "HIGH SCORES",
                                        .columns = score_columns,
                                        .column_count = SCORE_COLUMNS,
                                        .cells = score_cells,
                                        .rows = NUM_SCORES,
                                        .scale = 2,
                                        .background = PAGE,
                                        .text = TEXT,
                                        .title_text = TEXT,
                                        .heading_text = TEXT,
                                        .highlight = BOARD,
                                        .highlight_text = WHITE};
static struct eapp_page help = {.blocks = help_blocks,
                                .count = sizeof help_blocks / sizeof help_blocks[0],
                                .scale = 2,
                                .background = PAGE,
                                .text = TEXT,
                                .heading_text = RED};
/* The question before a game is thrown away. */
static struct eapp_dialog confirm = {.title = "ARE YOU SURE",
                                     .message = "THIS WILL CLEAR THE CURRENT GAME",
                                     .options = confirm_options,
                                     .count = 2,
                                     .scale = 2,
                                     .background = PAGE,
                                     .text = TEXT,
                                     .title_text = TEXT,
                                     .selected_background = BOARD,
                                     .selected_text = WHITE};

static enum action pending;
static enum direction slide_direction;
static unsigned slide_steps;
static uint32_t slide_at;
static struct game undo;
static int undo_valid;
static int over_row;
static const char *splash_text;
static uint32_t splash_until;
static enum state splash_next;
static int splash_board, splash_exit;
static char number_buffer[12], splash_buffer[32];

static const char *number(uint32_t value)
{
    eapp_format(number_buffer, sizeof number_buffer, "%u", value);
    return number_buffer;
}

/* Saves: one record in the host's save store, the scores and the board to
 * resume, written again whenever one of them changes. */

struct saved {
    struct highscore scores[NUM_SCORES];
    uint32_t have_game;
    struct game game;
};

static int store(void)
{
    struct saved saved;
    for (unsigned i = 0; i < NUM_SCORES; ++i)
        saved.scores[i] = scores[i];
    saved.have_game = have_game;
    saved.game = game;
    return eapp_save_record_write(SAVE_NAME, SAVE_MAGIC, SAVE_VERSION, &saved, sizeof saved);
}

/* The record into `scores` and, when it holds a board, `game`; whether it
 * did. A damaged record reads as none and is replaced at the next store. */
static int restore(void)
{
    struct saved saved;
    if (!eapp_save_record_read(SAVE_NAME, SAVE_MAGIC, SAVE_VERSION, &saved, sizeof saved))
        return 0;
    for (unsigned i = 0; i < NUM_SCORES; ++i)
        scores[i] = saved.scores[i];
    if (!saved.have_game || !game_can_move(&saved.game))
        return 0;
    game = saved.game;
    return 1;
}

static int record_score(void)
{
    int row = highscore_update(scores, game.score, game_biggest(&game));
    store();
    return row;
}

/* States */

static void open_menu(enum state which)
{
    unsigned count = 0;
    if (which == PAUSE)
        item_ids[count++] = IT_RESUME;
    else if (have_game)
        item_ids[count++] = IT_RESUME;
    item_ids[count++] = IT_NEW;
    item_ids[count++] = IT_SCORES;
    item_ids[count++] = IT_HELP;
    if (which == PAUSE)
        item_ids[count++] = IT_DISCARD;
    item_ids[count++] = IT_QUIT;
    for (unsigned i = 0; i < count; ++i)
        items[i] = (struct eapp_menu_item){item_labels[item_ids[i]], NULL};
    menu = (struct eapp_menu){.items = items,
                              .count = count,
                              .x = 12,
                              .y = MENU_TOP,
                              .width = EAPP_SCREEN_WIDTH - 24,
                              .scale = 2,
                              .background = PAGE,
                              .text = TEXT,
                              .selected_background = BOARD,
                              .selected_text = WHITE};
    state = which;
}

/* The score table from the scores, the row of a new entry on its bar. */
static void show_scores(int row)
{
    static const char *const places[NUM_SCORES] = {"1:", "2:", "3:", "4:", "5:"};
    for (unsigned i = 0; i < NUM_SCORES; ++i) {
        eapp_format(score_text[i][0], sizeof score_text[i][0], "%u", scores[i].score);
        eapp_format(score_text[i][1], sizeof score_text[i][1], "%u", scores[i].level);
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
    back_state = state;
    state = HELP;
}

static void open_confirm(enum action action)
{
    confirm.selected = 1;
    confirm.steps = (struct eapp_wheel_steps){0};
    pending = action;
    back_state = state;
    state = CONFIRM;
}

static void enter_play(void)
{
    touching = 1; /* a finger still down from a menu does not move */
    touch_clicked = 1;
    state = PLAY;
}

static void leave_to(enum state which)
{
    if (which == PLAY)
        enter_play();
    else
        state = which;
}

static void splash(const char *text, enum state next, int board)
{
    splash_text = text;
    splash_until = eapp_ticks_ms() + SPLASH_MS;
    splash_next = next;
    splash_board = board;
    splash_exit = 0;
    state = SPLASH;
}

static void end_splash(void)
{
    if (splash_exit)
        eapp_request_exit();
    else
        leave_to(splash_next);
}

static void start_new_game(void)
{
    game_new(&game);
    have_game = 1;
    undo_valid = 0;
    best = scores[0].score;
    enter_play();
}

static void quit_saving(void)
{
    if (store() < 0) {
        splash("COULD NOT SAVE", MENU, 0);
        splash_exit = 1;
        return;
    }
    eapp_request_exit();
}

static void run_action(void)
{
    if (pending == ACT_NEW_GAME) {
        record_score();
        start_new_game();
    } else {
        have_game = 0;
        record_score();
        eapp_request_exit();
    }
}

static void choose(enum item item)
{
    switch (item) {
    case IT_RESUME:
        enter_play();
        break;
    case IT_NEW:
        if (have_game)
            open_confirm(ACT_NEW_GAME);
        else
            start_new_game();
        break;
    case IT_SCORES:
        show_scores(-1);
        back_state = state;
        state = SCORES;
        break;
    case IT_HELP:
        open_help();
        break;
    case IT_DISCARD:
        open_confirm(ACT_DISCARD);
        break;
    case IT_QUIT:
        quit_saving();
        break;
    }
}

static void begin_slide(enum direction direction)
{
    undo = game;
    undo_valid = 1;
    game_begin_move(&game);
    slide_direction = direction;
    slide_steps = 0;
    slide_at = eapp_ticks_ms() - STEP_MS;
    state = SLIDE;
}

/* The move a lifted touch asked for, when it was one of the four sectors. */
static void slide_for(uint8_t directions)
{
    if (directions == EAPP_DIRECTION_UP)
        begin_slide(DIR_UP);
    else if (directions == EAPP_DIRECTION_DOWN)
        begin_slide(DIR_DOWN);
    else if (directions == EAPP_DIRECTION_LEFT)
        begin_slide(DIR_LEFT);
    else if (directions == EAPP_DIRECTION_RIGHT)
        begin_slide(DIR_RIGHT);
}

static void finish_move(void)
{
    if (!game_end_move(&game))
        undo_valid = 0;
    if (!game_can_move(&game)) {
        have_game = 0;
        over_row = record_score();
        splash("GAME OVER", OVER, 1);
        return;
    }
    if (!game.already_won && game_biggest(&game) >= WINNING_TILE) {
        game.already_won = 1;
        splash("YOU WIN", PLAY, 1);
        return;
    }
    enter_play();
}

static void resolve_over(void)
{
    if (over_row >= 0) {
        show_scores(over_row);
        back_state = MENU;
        eapp_format(splash_buffer, sizeof splash_buffer, "NEW HIGH SCORE: %u", game.score);
        open_menu(MENU);
        splash(splash_buffer, SCORES, 0);
    } else {
        open_menu(MENU);
    }
}

/* Drawing */

static void draw_tile(const struct eapp_framebuffer *fb, int x, int y, uint32_t value)
{
    unsigned index = 0;
    for (uint32_t v = value; v > 1; v >>= 1)
        ++index;
    if (index >= TILE_COUNT)
        index = TILE_COUNT - 1;
    if (tiles)
        eapp_draw_bitmap_part(fb, x, y, tiles, (int)(TILE_COUNT - 1 - index) * TILE, 0, TILE,
                              TILE);
}

static void draw_board(const struct eapp_framebuffer *fb)
{
    eapp_clear(fb, PAGE);
    eapp_fill_rect(fb, BOARD_X, BOARD_Y, BOARD_SIDE, BOARD_SIDE, BOARD);
    for (int x = 0; x < GRID_SIZE; ++x)
        for (int y = 0; y < GRID_SIZE; ++y)
            draw_tile(fb, BOARD_X + cell_offset[x], BOARD_Y + cell_offset[y], game.grid[x][y]);
    draw_tile(fb, 21, 8, WINNING_TILE);
    eapp_draw_text(fb, 12, 70, "SCORE", TEXT, 1);
    eapp_draw_text(fb, 12, 80, number(game.score), TEXT, 2);
    eapp_draw_text(fb, 12, 106, "BEST", TEXT, 1);
    eapp_draw_text(fb, 12, 116, number(best), TEXT, 2);
    eapp_draw_text(fb, 12, 220, "MENU: PAUSE", TEXT, 1);
}

static void draw_menu(const struct eapp_framebuffer *fb)
{
    eapp_clear(fb, PAGE);
    draw_tile(fb, 12, 10, WINNING_TILE);
    eapp_menu_draw(&menu, fb);
}

/* Callbacks */

static void init(void)
{
    tiles = eapp_bitmap_load(EAPP_IMAGE_TILES);
    have_game = restore();
    best = scores[0].score;
    if (have_game && game.score > best)
        best = game.score;
    open_menu(MENU);
}

static void input(const struct eapp_input_event *event)
{
    if (event->type != EAPP_INPUT_PRESS || event->button == EAPP_BUTTON_WHEEL)
        return;

    switch (state) {
    case MENU:
    case PAUSE: {
        enum eapp_menu_action action = eapp_menu_input(&menu, event);
        if (action == EAPP_MENU_SELECT)
            choose(item_ids[menu.selected]);
        else if (action == EAPP_MENU_BACK && state == PAUSE)
            enter_play();
        else if (action == EAPP_MENU_BACK)
            quit_saving();
        break;
    }
    case PLAY:
        touch_clicked = 1;
        if (event->button == EAPP_BUTTON_MENU) {
            open_menu(PAUSE);
        } else if (event->button == EAPP_BUTTON_CENTER && undo_valid) {
            game = undo;
            undo_valid = 0;
        }
        break;
    case SLIDE:
    case OVER:
        break;
    case CONFIRM: {
        enum eapp_dialog_action action = eapp_dialog_input(&confirm, event);
        if (action == EAPP_DIALOG_CHOOSE && confirm.selected == 0)
            run_action();
        else if (action != EAPP_DIALOG_NONE)
            state = back_state;
        break;
    }
    case SPLASH:
        if (event->button == EAPP_BUTTON_CENTER)
            end_splash();
        break;
    case SCORES:
        leave_to(back_state);
        break;
    case HELP:
        if (eapp_page_input(&help, event) == EAPP_MENU_BACK || event->button == EAPP_BUTTON_CENTER)
            leave_to(back_state);
        break;
    }
}

static void frame(const struct eapp_frame *frame)
{
    const struct eapp_framebuffer *fb = &frame->framebuffer;
    if (!fb->pixels)
        return;
    const struct eapp_wheel *wheel = &frame->wheel;
    uint32_t now = frame->ticks_ms;

    switch (state) {
    case MENU:
    case PAUSE:
        eapp_menu_scroll(&menu, frame);
        draw_menu(fb);
        break;
    case PLAY:
        if (wheel->touched && !touching) {
            touching = 1;
            touch_clicked = 0;
            touch_directions = eapp_wheel_directions(wheel, EAPP_WHEEL_TOP_POSITION);
        } else if (!wheel->touched && touching) {
            touching = 0;
            if (!touch_clicked)
                slide_for(touch_directions);
        }
        draw_board(fb);
        break;
    case SLIDE:
        if (now - slide_at >= STEP_MS) {
            int moved = game_step(&game, slide_direction);
            if (game.score > best)
                best = game.score;
            slide_at = now;
            if (!moved || ++slide_steps == GRID_SIZE - 1)
                finish_move();
        }
        draw_board(fb);
        break;
    case CONFIRM:
        eapp_dialog_scroll(&confirm, frame);
        eapp_dialog_draw(&confirm, fb);
        break;
    case SPLASH:
        if (splash_board)
            draw_board(fb);
        else
            eapp_clear(fb, 0);
        eapp_message_draw(fb, splash_text, 2, PAGE, TEXT, TEXT);
        if ((int32_t)(now - splash_until) >= 0)
            end_splash();
        break;
    case OVER:
        resolve_over();
        draw_board(fb);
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
    eapp_bitmap_free(tiles);
}

const struct eapp eapp_application = {
    .init = init,
    .input = input,
    .frame = frame,
    .shutdown = shutdown,
};
