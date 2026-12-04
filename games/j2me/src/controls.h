#ifndef REPRISE_J2ME_CONTROLS_H
#define REPRISE_J2ME_CONTROLS_H
#include "port.h"

struct phone_controls {
    int key[EAPP_BUTTON_PLAY + 1];
    int menu_center_key;
    bool destroy_on_exit;
    bool (*horizontal_wheel)(void);
};
extern const struct phone_controls controls;
#endif
