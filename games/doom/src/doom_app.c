/* SPDX-License-Identifier: GPL-3.0-only */

#include "doom_port.h"
#include "doom_saves.h"
#include "i_sound.h"
#include "eapp_libc.h"
#include "eapp_ui.h"
#include "doomgeneric.h"
#include "doomkeys.h"
#include "i_system.h"
#include "m_controls.h"
#include "doomstat.h"
#include "g_game.h"

#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define KEY_QUEUE_SIZE 128

enum { MENU, PLAY, NEXT, PREVIOUS, CENTER, BUTTONS };

static const uint8_t button_ids[BUTTONS] = {
    EAPP_BUTTON_MENU,     EAPP_BUTTON_PLAY,   EAPP_BUTTON_NEXT,
    EAPP_BUTTON_PREVIOUS, EAPP_BUTTON_CENTER,
};

static uint8_t held[BUTTONS], active_keys[BUTTONS][2];
static int started, failed, error_visible;
static struct eapp_file_picker wad_picker;
static const char *selected_wad;

static void init(void)
{
    int result = eapp_file_picker_open(&wad_picker, "DOOM - SELECT WAD", "", ".wad");
    for (unsigned i = 0; i < wad_picker.menu.count; ++i) {
        const char *path = wad_picker.paths[i];
        if (!strcasecmp(path, "assets/doom1.wad"))
            wad_picker.items[i].label = "Doom Shareware";
        else if (!strcasecmp(path, "assets/freedoom1.wad"))
            wad_picker.items[i].label = "Freedoom: Phase 1";
        else if (!strcasecmp(path, "assets/freedoom2.wad"))
            wad_picker.items[i].label = "Freedoom: Phase 2";
    }
    if (result < 0) {
        const char *message =
            result == -2 ? "Too many WADs (max 64)\n" : "Cannot read WAD directory\n";
        doom_console_write(message, strlen(message));
        failed = 1;
    }
}

static void shutdown(void)
{
    doom_save_settings();
    I_ShutdownSound();
    eapp_file_picker_close(&wad_picker);
}

static uint32_t chord_start;
static int chord_active;
static int hold_known, hold_locked;
static jmp_buf exit_context;
static const struct eapp_framebuffer *framebuffer;

static struct {
    uint8_t key, pressed;
} keys[KEY_QUEUE_SIZE];

static unsigned key_read, key_write;

extern int messageToPrint;

static void push_key(uint8_t key, int pressed)
{
    if (!key)
        return;

    unsigned next = (key_write + 1) % KEY_QUEUE_SIZE;
    if (next == key_read)
        return;

    keys[key_write].key = key;
    keys[key_write].pressed = !!pressed;
    key_write = next;
}

static void input(const struct eapp_input_event *event)
{
    if ((event->type != EAPP_INPUT_RELEASE && event->type != EAPP_INPUT_PRESS) ||
        event->button == EAPP_BUTTON_WHEEL)
        return;

    if (failed) {
        if (error_visible)
            eapp_request_exit();
        return;
    }
    if (hold_locked)
        return;
    if (!started && !selected_wad) {
        enum eapp_menu_action action = eapp_menu_input(&wad_picker.menu, event);
        if (action == EAPP_MENU_BACK)
            eapp_request_exit();
        else if (action == EAPP_MENU_SELECT)
            selected_wad = wad_picker.paths[wad_picker.menu.selected];
        return;
    }
    if (!started)
        return;

    unsigned button;
    for (button = 0; button < BUTTONS; ++button)
        if (button_ids[button] == event->button)
            break;
    if (button == BUTTONS)
        return;

    int pressed = event->type == EAPP_INPUT_PRESS;
    if (held[button] == pressed)
        return;
    held[button] = pressed;

    if (!pressed) {
        for (unsigned i = 0; i < 2; ++i) {
            push_key(active_keys[button][i], 0);
            active_keys[button][i] = 0;
        }
        return;
    }

    uint8_t key;
    if (menuactive || messageToPrint) {
        const uint8_t mapping[] = {KEY_BACKSPACE, KEY_DOWNARROW, KEY_RIGHTARROW,
                                   KEY_LEFTARROW, KEY_ENTER};
        key = mapping[button];
        if (messageToPrint && button == MENU)
            key = key_menu_abort;
        if (messageToPrint && button == CENTER)
            key = key_menu_confirm;
    } else {
        const uint8_t mapping[] = {KEY_UPARROW, KEY_FIRE, KEY_RIGHTARROW, KEY_LEFTARROW,
                                   '='};
        key = mapping[button];
        if (button == MENU) {
            active_keys[button][1] = KEY_USE;
            push_key(KEY_USE, 1);
        }
    }

    active_keys[button][0] = key;
    push_key(key, 1);
}

static int strafe_direction, wheel_motion;
static struct eapp_wheel_steps menu_steps;
static boolean wheel_in_menu;

static void release_inputs(void)
{
    const uint8_t bindings[] = {
        KEY_UPARROW, KEY_DOWNARROW, KEY_LEFTARROW, KEY_RIGHTARROW, KEY_FIRE, KEY_USE,
        '=', KEY_ENTER, KEY_BACKSPACE, 'y', 'n',
    };

    key_read = key_write = 0;
    strafe_direction = wheel_motion = 0;
    memset(held, 0, sizeof(held));
    memset(active_keys, 0, sizeof(active_keys));
    chord_active = 0;

    /* Menu handling can consume key-up events before they reach gameplay. */
    for (unsigned i = 0; i < sizeof(bindings); ++i) {
        event_t event = {.type = ev_keyup, .data1 = bindings[i]};
        G_Responder(&event);
    }
}

static void poll_hold(void)
{
    int locked = eapp_hold_locked();
    int changed = hold_known && locked != hold_locked;
    hold_known = 1;
    hold_locked = locked;
    if (changed && locked && started) {
        release_inputs();
        push_key(KEY_ESCAPE, 1);
        push_key(KEY_ESCAPE, 0);
    }
}

static void scroll(const struct eapp_frame *frame)
{
    if (menuactive != wheel_in_menu || hold_locked || messageToPrint) {
        menu_steps = (struct eapp_wheel_steps){0};
        wheel_motion = strafe_direction = 0;
        wheel_in_menu = menuactive;
        return;
    }
    if (menuactive) {
        int steps = eapp_wheel_steps_consume(&menu_steps, frame, 4);
        if (steps) {
            uint8_t key = steps > 0 ? KEY_DOWNARROW : KEY_UPARROW;
            push_key(key, 1);
            push_key(key, 0);
        }
        return;
    }
    if (paused || gamestate != GS_LEVEL) {
        wheel_motion = strafe_direction = 0;
        return;
    }

    /* Rockbox Classic accepts four of 96 positions as one scroll event.
     * Its Doom responder consumes only the latest direction on the next tic. */
    int64_t motion = (int64_t)wheel_motion + frame->wheel.delta;
    if (motion >= 4 || motion <= -4) {
        strafe_direction = motion > 0 ? 1 : -1;
        motion = 0;
    }
    wheel_motion = frame->wheel.touched ? (int)motion : 0;
}

void __real_G_BuildTiccmd(ticcmd_t *cmd, int maketic);

void __wrap_G_BuildTiccmd(ticcmd_t *cmd, int maketic)
{
    __real_G_BuildTiccmd(cmd, maketic);

    if (hold_locked) {
        cmd->forwardmove = cmd->sidemove = cmd->angleturn = 0;
        /* A pending menu save is carried in this tic as a special command. */
        if (!(cmd->buttons & BT_SPECIAL))
            cmd->buttons = 0;
        return;
    }
    if (menuactive || messageToPrint || paused || gamestate != GS_LEVEL) {
        wheel_motion = strafe_direction = 0;
        return;
    }
    if (strafe_direction) {
        cmd->sidemove = strafe_direction * 50;
        strafe_direction = 0;
    }
}

static void frame(const struct eapp_frame *frame)
{
    framebuffer = &frame->framebuffer;
    if (!framebuffer->pixels)
        return;

    if (failed) {
        doom_console_draw(framebuffer);
        error_visible = 1;
        return;
    }
    poll_hold();
    if (!selected_wad) {
        if (!hold_locked)
            eapp_menu_scroll(&wad_picker.menu, frame);
        eapp_menu_draw(&wad_picker.menu, framebuffer);
        if (!wad_picker.menu.count)
            eapp_draw_text(framebuffer, 12, 80, "COPY IWADS INTO REPRISE-DOOM", 0x8410, 1);
        eapp_sleep_ms(16);
        return;
    }
    scroll(frame);

    uint32_t now = eapp_ticks_ms();
    if (held[PREVIOUS] && held[NEXT]) {
        if (!chord_active) {
            chord_active = 1;
            chord_start = now;
        }
        if (now - chord_start >= 1500) {
            eapp_request_exit();
            return;
        }
    } else {
        chord_active = 0;
    }

    int result = setjmp(exit_context);
    if (result) {
        if (result == 1)
            eapp_request_exit();
        else {
            failed = 1;
            doom_console_draw(framebuffer);
            error_visible = 1;
        }
        return;
    }

    if (!started) {
        static char *argv[] = {"doom",     "-iwad",    NULL,     "-nogui",
                               "-gfxmode", "rgb565", NULL};

        argv[2] = (char *)selected_wad;

        setvbuf(stdout, NULL, _IONBF, 0);
        setvbuf(stderr, NULL, _IONBF, 0);
        doom_select_wad(selected_wad);
        wheel_motion = strafe_direction = 0;
        started = 1;
        doomgeneric_Create(sizeof(argv) / sizeof(argv[0]) - 1, argv);

        key_menu_incscreen = 0;
        key_menu_decscreen = 0;
        key_nextweapon = '=';
    } else {
        int was_menu = menuactive;
        doomgeneric_Tick();
        if (was_menu && !menuactive)
            doom_save_settings();
    }

    framebuffer = NULL;
}

const struct eapp eapp_application = {
    .init = init,
    .shutdown = shutdown,
    .input = input,
    .frame = frame,
    .handles_music_buttons = 1,
};

void doom_present(const uint8_t *pixels, const uint16_t *palette)
{
    if (!framebuffer || !framebuffer->pixels)
        return;

    uint16_t *row = framebuffer->pixels;
    unsigned stride = framebuffer->stride_pixels;
    for (unsigned y = 0; y < 200; ++y) {
        for (unsigned x = 0; x < 320; x += 4) {
            row[x] = palette[pixels[x]];
            row[x + 1] = palette[pixels[x + 1]];
            row[x + 2] = palette[pixels[x + 2]];
            row[x + 3] = palette[pixels[x + 3]];
        }
        pixels += 320;
        if (y % 5 == 0) {
            memcpy(row + stride, row, 320 * sizeof(*row));
            row += stride;
        }
        row += stride;
    }
}

void DG_SleepMs(uint32_t ms)
{
    eapp_sleep_ms(ms);
}

uint32_t DG_GetTicksMs(void)
{
    return eapp_ticks_ms();
}

void DG_SetWindowTitle(const char *title)
{
    (void)title;
}

int DG_GetKey(int *pressed, unsigned char *key)
{
    if (key_read == key_write)
        return 0;

    *pressed = keys[key_read].pressed;
    *key = keys[key_read].key;
    key_read = (key_read + 1) % KEY_QUEUE_SIZE;
    return 1;
}

_Noreturn void doom_exit(int status)
{
    longjmp(exit_context, status ? 2 : 1);
}

void eapp_libc_write(const char *text, size_t size)
{
    doom_console_write(text, size);
}

_Noreturn void eapp_libc_exit(int status)
{
    doom_exit(status);
}

void __wrap_I_Quit(void)
{
    extern void __real_I_Quit(void);
    __real_I_Quit();
    doom_exit(0);
}
