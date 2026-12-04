#include "controls.h"

#include "vm/vm.h"

/* In the C3 edition i.ba is the screen dispatched by Canvas.paint.
 * Screen 14 owns the paddle. The other screens use menu navigation. */
static bool playing(void)
{
    static const Slot *screen;
    if (!screen) {
        Class *canvas = class_find_loaded("i");
        if (!canvas || canvas->state != CLS_INITIALIZED) return false;
        Field *field = class_find_field(canvas, "ba", "I");
        if (!field) return false;
        screen = &canvas->statics[field->offset];
    }
    return screen->i == 14;
}

const struct phone_controls controls = {
    .key = {
        [EAPP_BUTTON_MENU] = -7,
        [EAPP_BUTTON_CENTER] = -5,
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = -2,
    },
    .horizontal_wheel = playing,
};
