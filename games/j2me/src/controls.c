#include "controls.h"
#include "eapp_ui.h"
#include "osos-2.0.5.h"
#include "pal/pal.h"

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
static struct eapp_wheel_steps steps;
static uint32_t buttons, physical, suppress;
static bool chord, keypad_pulse;
static uint32_t keypad_frame;
static int wheel_key;
static uint32_t wheel_until;
static bool paused, locked;

static bool button_holds(uint32_t held, int key)
{
    for (unsigned i = EAPP_BUTTON_MENU; i <= EAPP_BUTTON_PLAY; i++)
        if ((held & bits[i]) && controls.key[i] == key) return true;
    return false;
}

static void sync_buttons(uint32_t held)
{
    const unsigned pair = WheelButton_Menu | WheelButton_Center;
    physical = held;
    if (controls.menu_center_key) {
        if (!chord && (held & pair) == pair) {
            chord = true;
            send_key(controls.menu_center_key, EV_KEY_DOWN);
        }
        if (chord) {
            if (!(held & pair)) {
                send_key(controls.menu_center_key, EV_KEY_UP);
                chord = false;
            }
            held &= ~pair;
        }
    }
    for (unsigned i = EAPP_BUTTON_MENU; i <= EAPP_BUTTON_PLAY; i++) {
        int key = controls.key[i];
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
    steps = (struct eapp_wheel_steps){0};
}

static void exit_game(void)
{
    if (controls.destroy_on_exit) {
        resume(0);
        send_key(0, EV_MIDLET_EXIT);
    } else {
        eapp_request_exit();
    }
}

void game_input(const struct eapp_input_event *event)
{
    if (locked) return;
    if (paused) {
        enum eapp_menu_action action = eapp_menu_input(&menu, event);
        if (action == EAPP_MENU_BACK) {
            if (menu.items == keypad) show_menu(false);
            else exit_game();
        } else if (action == EAPP_MENU_SELECT) {
            if (menu.items == keypad) resume(digits[menu.selected]);
            else switch (menu.selected) {
                case 0: resume(0); break;
                case 1: resume(-6); break;
                case 2: resume(-7); break;
                case 3: show_menu(true); break;
                case 4: exit_game(); break;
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
        steps = (struct eapp_wheel_steps){0};
        show_menu(false);
    }
    locked = hold;
    if (paused) {
        if (!locked) eapp_menu_scroll(&menu, frame);
        eapp_menu_draw(&menu, &frame->framebuffer);
        return false;
    }

    unsigned held = wheel_buttons();
    suppress &= held;
    sync_buttons(held & ~suppress);
    int delta = eapp_wheel_steps_consume(&steps, frame, 3);
    int key = delta < 0 ? -1 : -2;
    if (delta && controls.horizontal_wheel && controls.horizontal_wheel())
        key = delta < 0 ? -3 : -4;
    if (keypad_pulse) {
        int32_t elapsed = (int32_t)(frame->ticks_ms - wheel_until);
        if (elapsed < 0 || (game_present_count() == keypad_frame && elapsed < 400))
            return true;
        keypad_pulse = false;
        pulse(0, frame->ticks_ms);
    }
    if (delta && key) pulse(key, frame->ticks_ms);
    else if (wheel_key && (int32_t)(frame->ticks_ms - wheel_until) >= 0)
        pulse(0, frame->ticks_ms);
    return true;
}

void game_after_frame(void) {}
void game_reset(void)
{
    buttons = physical = suppress = 0;
    chord = keypad_pulse = false;
    wheel_key = 0;
    paused = locked = false;
    steps = (struct eapp_wheel_steps){0};
}
