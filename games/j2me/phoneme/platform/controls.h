#ifndef REPRISE_J2ME_CONTROLS_H
#define REPRISE_J2ME_CONTROLS_H
#include <stdbool.h>
#include "eapp.h"
#include "eapp_libc.h"

enum { EV_KEY_DOWN = 1, EV_KEY_UP };

struct phone_controls {
    int key[EAPP_BUTTON_PLAY + 1];
    int menu_center_key;
    int wheel_up_key, wheel_down_key;
    unsigned fixed_wheel_threshold;
    unsigned frame_period_ms;
    void (*wheel_steps)(int steps);
};
extern const struct phone_controls *controls;
bool load_bindings(void);
uint32_t game_present_count(void);
uint32_t wheel_buttons(void);
void send_key(int key, int type);
void game_input(const struct eapp_input_event *event);
bool game_before_frame(const struct eapp_frame *frame);
#endif
