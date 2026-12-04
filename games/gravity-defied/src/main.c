#include "port.h"
#include "osos-2.0.5.h"
#include "vm/vm.h"
#include "midp/midp.h"

static struct {
    int direction;
    int remainder;
    uint32_t last_step_ms;
    bool stepped;
} menu_wheel;
static const Slot *menu_flag;
static int pressed_keys[EAPP_BUTTON_PLAY + 1];
static bool was_in_menu;
static uint32_t held_on_race_entry;
static const struct {
    uint32_t wheel_bit;
    int key;
} race_buttons[EAPP_BUTTON_PLAY + 1] = {
    [EAPP_BUTTON_CENTER]   = {WheelButton_Center, '2'},
    [EAPP_BUTTON_PREVIOUS] = {WheelButton_Previous, '4'},
    [EAPP_BUTTON_NEXT]     = {WheelButton_Next, '6'},
    [EAPP_BUTTON_PLAY]     = {WheelButton_Play, '8'},
};

static bool in_menu(void)
{
    return menu_flag && menu_flag->i;
}

static void set_button_key(unsigned button, int key)
{
    int previous = pressed_keys[button];
    if (previous == key) return;
    if (previous) send_key(previous, EV_KEY_UP);
    if (key) send_key(key, EV_KEY_DOWN);
    pressed_keys[button] = key;
}

static void sync_race_buttons(void)
{
    uint32_t held = wheel_buttons();
    held_on_race_entry &= held;
    held &= ~held_on_race_entry;
    for (unsigned i = EAPP_BUTTON_CENTER; i <= EAPP_BUTTON_PLAY; i++) {
        set_button_key(i, (held & race_buttons[i].wheel_bit) ? race_buttons[i].key : 0);
    }
}

static void sync_menu_mode(void)
{
    if (!menu_flag) {
        Class *micro = class_find_loaded("Micro");
        if (!micro || micro->state != CLS_INITIALIZED) return;
        // GDTR's canvas uses Micro.b to dispatch input to its menus.
        Field *flag = class_find_field(micro, "b", "Z");
        if (!flag) pal_fatal("Cannot find the game menu state");
        menu_flag = &micro->statics[flag->offset];
    }

    bool menu = in_menu();
    if (menu != was_in_menu) {
        for (unsigned i = 0; i < sizeof pressed_keys / sizeof pressed_keys[0]; i++) {
            set_button_key(i, 0);
        }
        memset(&menu_wheel, 0, sizeof menu_wheel);
        held_on_race_entry = menu ? 0 : wheel_buttons();
        was_in_menu = menu;
    }
}

static void scroll_menu(const struct eapp_frame *frame)
{
    enum { COUNTS_PER_ROW = 2, MIN_ROW_INTERVAL_MS = 110 };
    int delta = frame->wheel.delta;
    if (delta) {
        int direction = delta < 0 ? -1 : 1;
        if (direction != menu_wheel.direction) {
            menu_wheel.direction = direction;
            menu_wheel.remainder = 0;
            menu_wheel.stepped = false;
        }

        int64_t motion = (int64_t)menu_wheel.remainder + delta;
        if (motion <= -COUNTS_PER_ROW || motion >= COUNTS_PER_ROW) {
            // Discard whole rows from a flick so scrolling stops with the finger.
            if (!menu_wheel.stepped ||
                frame->ticks_ms - menu_wheel.last_step_ms >= MIN_ROW_INTERVAL_MS) {
                int key = direction < 0 ? '2' : '8';
                send_key(key, EV_KEY_DOWN);
                send_key(key, EV_KEY_UP);
                menu_wheel.last_step_ms = frame->ticks_ms;
                menu_wheel.stepped = true;
            }
            motion %= COUNTS_PER_ROW;
        }
        menu_wheel.remainder = (int)motion;
    }
    if (!frame->wheel.touched)
        memset(&menu_wheel, 0, sizeof menu_wheel);
}

void game_input(const struct eapp_input_event *event)
{
    unsigned button = event->button;
    if (!menu_flag || button < EAPP_BUTTON_MENU || button > EAPP_BUTTON_PLAY) return;
    if (event->type == EAPP_INPUT_RELEASE) {
        held_on_race_entry &= ~race_buttons[button].wheel_bit;
        set_button_key(button, 0);
        return;
    }
    if (event->type != EAPP_INPUT_PRESS || (held_on_race_entry & race_buttons[button].wheel_bit)) return;

    int key = race_buttons[button].key;
    if (button == EAPP_BUTTON_MENU) key = in_menu() ? -7 : -6;
    if (button == EAPP_BUTTON_CENTER && in_menu()) key = '5';
    set_button_key(button, key);
}

bool game_before_frame(const struct eapp_frame *frame)
{
    if (in_menu()) scroll_menu(frame);
    else if (menu_flag) sync_race_buttons();
    return true;
}

void game_after_frame(void) { sync_menu_mode(); }

void game_reset(void)
{
    menu_flag = NULL;
    memset(pressed_keys, 0, sizeof pressed_keys);
    was_in_menu = false;
    held_on_race_entry = 0;
}
