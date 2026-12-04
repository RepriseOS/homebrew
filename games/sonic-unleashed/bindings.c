#include "controls.h"

const struct phone_controls controls = {
    .key = {
        [EAPP_BUTTON_MENU] = -2,
        [EAPP_BUTTON_CENTER] = -1,
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = -5,
    },
};

#ifdef J2ME_DEEP_PROFILE
#include "profile_hooks.h"
#include "vm/vm.h"

/* In the pinned 320x240 game, i.F dispatches the scene. Gameplay (13)
 * supplies i.m and i.n as the tile renderer's camera coordinates. */
static Slot *state, *camera_x_slot, *camera_y_slot;

int game_profile_scene(int *camera_x, int *camera_y)
{
    if (!state) {
        Class *c = class_find_loaded("i");
        if (!c || c->state != CLS_INITIALIZED) return -1;
        Field *scene = class_find_field(c, "F", "I");
        Field *x = class_find_field(c, "m", "I");
        Field *y = class_find_field(c, "n", "I");
        if (!scene || !x || !y) return -1;
        state = c->statics + scene->offset;
        camera_x_slot = c->statics + x->offset;
        camera_y_slot = c->statics + y->offset;
    }
    *camera_x = camera_x_slot->i;
    *camera_y = camera_y_slot->i;
    return state->i;
}

void game_profile_reset(void)
{
    state = camera_x_slot = camera_y_slot = NULL;
}
#endif
