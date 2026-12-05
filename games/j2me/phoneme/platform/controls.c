#include "controls.h"
#include "eapp_ui.h"
#include "osos-2.0.5.h"

static const unsigned bits[] = {
    [EAPP_BUTTON_MENU] = WheelButton_Menu, [EAPP_BUTTON_CENTER] = WheelButton_Center,
    [EAPP_BUTTON_NEXT] = WheelButton_Next, [EAPP_BUTTON_PREVIOUS] = WheelButton_Previous,
    [EAPP_BUTTON_PLAY] = WheelButton_Play
};
static const struct eapp_menu_item actions[] = {
    {"Resume", NULL}, {"Left soft key", NULL}, {"Right soft key", NULL},
    {"Phone keypad", NULL}, {"Exit to iPod", NULL}
};
static const char digits[] = "123456789*0#";
static const struct eapp_menu_item keypad[] = {
    {"1", NULL}, {"2", NULL}, {"3", NULL}, {"4", NULL}, {"5", NULL}, {"6", NULL},
    {"7", NULL}, {"8", NULL}, {"9", NULL}, {"*", NULL}, {"0", NULL}, {"#", NULL}
};
static struct eapp_menu menu;
static uint32_t previous_motion, previous_contact;
static bool wheel_initialized;
static int remainder;
static uint32_t buttons, physical, suppress;
static bool chord, keypad_pulse;
static uint32_t keypad_frame;
static int wheel_key;
static uint32_t wheel_until;
static int pending_steps;
static uint32_t wheel_frame;
static bool paused, locked;

static bool button_holds(uint32_t held, int key)
{
    for (unsigned i = EAPP_BUTTON_MENU; i <= EAPP_BUTTON_PLAY; i++)
        if ((held & bits[i]) && controls->key[i] == key) return true;
    return false;
}

static void sync_buttons(uint32_t held)
{
    const unsigned pair = WheelButton_Menu | WheelButton_Center;
    physical = held;
    if (controls->menu_center_key) {
        if (!chord && (held & pair) == pair) {
            chord = true;
            send_key(controls->menu_center_key, EV_KEY_DOWN);
        }
        if (chord) {
            if (!(held & pair)) {
                send_key(controls->menu_center_key, EV_KEY_UP);
                chord = false;
            }
            held &= ~pair;
        }
    }
    for (unsigned i = EAPP_BUTTON_MENU; i <= EAPP_BUTTON_PLAY; i++) {
        int key = controls->key[i];
        if (!key || key == wheel_key || !((held ^ buttons) & bits[i])) continue;
        bool down = button_holds(held, key);
        if (down != button_holds(buttons, key))
            send_key(key, down ? EV_KEY_DOWN : EV_KEY_UP);
    }
    buttons = held;
}

static void pulse(int key, uint32_t now)
{
    if (wheel_key != key) {
        if (wheel_key && !button_holds(buttons, wheel_key)) send_key(wheel_key, EV_KEY_UP);
        if (key && !button_holds(buttons, key)) send_key(key, EV_KEY_DOWN);
        wheel_key = key;
    }
    wheel_until = now + 100;
}

static void show_menu(bool numbers)
{
    menu = (struct eapp_menu){.title = numbers ? "Phone keypad" : "Game menu",
        .items = numbers ? keypad : actions, .count = numbers ? 12 : 5,
        .width = EAPP_SCREEN_WIDTH, .height = EAPP_SCREEN_HEIGHT, .scale = 1};
    paused = true;
}

static void resume(int key)
{
    suppress = wheel_buttons();
    paused = false;
    if (key) {
        pulse(key, eapp_ticks_ms());
        keypad_frame = game_present_count();
        keypad_pulse = true;
    }
    wheel_initialized = false;
    remainder = 0;
    pending_steps = 0;
}

static int read_wheel_motion(void)
{
    /* The firmware keeps this cumulative counter across finger lifts, even
       when the SDK's relative-motion read cursor has already been reset. */
    uint32_t motion = *(const volatile uint32_t *)(ADDR_WheelState + WheelState_position);
    uint32_t contact = *(const volatile uint32_t *)(ADDR_WheelState + WheelState_touch_count);
    int delta = wheel_initialized ? (int32_t)(motion - previous_motion) : 0;
    if (contact != previous_contact) {
        menu.steps = (struct eapp_wheel_steps){0};
        remainder = 0;
    }
    previous_motion = motion;
    previous_contact = contact;
    wheel_initialized = true;
    return delta;
}

static void accumulate_wheel(int delta)
{
    if (!delta) return;
    if ((delta < 0 && remainder > 0) || (delta > 0 && remainder < 0))
        remainder = 0;
    int threshold = controls->fixed_wheel_threshold ? (int)controls->fixed_wheel_threshold : 5;
    remainder += delta;
    int steps = remainder / threshold;
    remainder %= threshold;
    if (steps && controls->wheel_steps) controls->wheel_steps(steps);

    /* Handset menus poll held keys. Limit repeats after a slow frame. */
    if ((delta < 0 && pending_steps > 0) || (delta > 0 && pending_steps < 0))
        pending_steps = 0;
    pending_steps += steps;
    if (pending_steps > 2) pending_steps = 2;
    if (pending_steps < -2) pending_steps = -2;
}

void game_input(const struct eapp_input_event *event)
{
    if (locked) return;
    if (paused) {
        enum eapp_menu_action action = eapp_menu_input(&menu, event);
        if (action == EAPP_MENU_BACK) {
            if (menu.items == keypad) show_menu(false);
            else eapp_request_exit();
        } else if (action == EAPP_MENU_SELECT) {
            if (menu.items == keypad) resume(digits[menu.selected]);
            else switch (menu.selected) {
                case 0: resume(0); break;
                case 1: resume(-6); break;
                case 2: resume(-7); break;
                case 3: show_menu(true); break;
                case 4: eapp_request_exit(); break;
            }
        }
        return;
    }
    if (event->button < EAPP_BUTTON_MENU || event->button > EAPP_BUTTON_PLAY) return;
    unsigned bit = bits[event->button];
    if (event->type == EAPP_INPUT_RELEASE) {
        suppress &= ~bit;
        sync_buttons(physical & ~bit);
    } else if (event->type == EAPP_INPUT_PRESS && !(suppress & bit)) {
        if (controls->wheel_steps) accumulate_wheel(read_wheel_motion());
        pending_steps = 0;
        sync_buttons(physical | bit);
    }
}

bool game_before_frame(const struct eapp_frame *frame)
{
    bool hold = eapp_hold_locked();
    if (hold && !locked) {
        keypad_pulse = false;
        sync_buttons(0);
        pulse(0, frame->ticks_ms);
        wheel_initialized = false;
        remainder = 0;
        pending_steps = 0;
        show_menu(false);
    }
    locked = hold;
    int delta = read_wheel_motion();
    if (paused) {
        if (!locked) {
            struct eapp_frame input = *frame;
            input.wheel.delta = delta;
            eapp_menu_scroll(&menu, &input);
        }
        eapp_menu_draw(&menu, &frame->framebuffer);
        return false;
    }

    accumulate_wheel(delta);
    unsigned held = wheel_buttons();
    suppress &= held;
    sync_buttons(held & ~suppress);
    if (keypad_pulse) {
        int32_t elapsed = (int32_t)(frame->ticks_ms - wheel_until);
        if (elapsed < 0 || (game_present_count() == keypad_frame && elapsed < 400))
            return true;
        keypad_pulse = false;
        pulse(0, frame->ticks_ms);
    }
    /* Completed menu steps survive a finger lift. A reverse turn or a
       physical selection cancels repeats that have not been delivered. */
    /* Polling games need one update to see a press. Static LCDUI menus
       can stop painting, so also retire the press on a short timeout. */
    uint32_t now = frame->ticks_ms;
    uint32_t frame_id = game_present_count();
    if (wheel_key && (frame_id != wheel_frame || (int32_t)(now - wheel_until) >= 0))
        pulse(0, now);
    if (pending_steps && !wheel_key) {
        int dir = pending_steps < 0 ? -1 : 1;
        int key = dir < 0 ? -1 : -2;
        if (controls->wheel_up_key) key = dir < 0 ? controls->wheel_up_key : controls->wheel_down_key;
        pulse(key, now);
        wheel_until = now + 60;
        wheel_frame = frame_id;
        pending_steps -= dir;
    }
    return true;
}
