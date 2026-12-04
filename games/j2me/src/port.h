#ifndef REPRISE_J2ME_PORT_H
#define REPRISE_J2ME_PORT_H
#include <stdbool.h>
#include "eapp.h"
#include "eapp_libc.h"

uint32_t game_present_count(void);
uint32_t wheel_buttons(void);
void send_key(int key, int type);
void game_input(const struct eapp_input_event *event);
bool game_before_frame(const struct eapp_frame *frame);
void game_after_frame(void);
void game_reset(void);
void game_register_natives(void);
#endif
