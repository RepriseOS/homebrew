#include "controls.h"

const struct phone_controls controls = {
    .menu_center_key = '*',
    .key = {
        [EAPP_BUTTON_MENU] = -1,
        [EAPP_BUTTON_CENTER] = '5',
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = -2,
    },
};
