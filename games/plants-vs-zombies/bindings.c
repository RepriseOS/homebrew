#include "controls.h"

const struct phone_controls controls = {
    .destroy_on_exit = true,
    .key = {
        [EAPP_BUTTON_MENU] = -7,
        [EAPP_BUTTON_CENTER] = '5',
        [EAPP_BUTTON_NEXT] = '6',
        [EAPP_BUTTON_PREVIOUS] = '4',
        [EAPP_BUTTON_PLAY] = '0',
    },
};
