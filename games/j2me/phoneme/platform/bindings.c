#include "controls.h"

/* Deliver the turn before the next physical button on the MIDP event thread. */
static void send_wheel_steps(int steps)
{
    if (steps > 54) steps = 54;
    if (steps < -54) steps = -54;
    int key = -1000 + steps;
    send_key(key, EV_KEY_DOWN);
    send_key(key, EV_KEY_UP);
}

static const struct phone_controls sonic = {
    .frame_period_ms = 62,
    .menu_center_key = -6,
    .wheel_up_key = -221, .wheel_down_key = -222, .wheel_steps = send_wheel_steps,
    .key = {
        [EAPP_BUTTON_MENU] = -2,
        [EAPP_BUTTON_CENTER] = -1,
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = -5,
    },
};

static const struct phone_controls directional = {
    .menu_center_key = -6,
    .key = {
        [EAPP_BUTTON_MENU] = -1,
        [EAPP_BUTTON_PLAY] = -2,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_CENTER] = -5,
    },
};

static const struct phone_controls bounce = {
    .key = {
        [EAPP_BUTTON_MENU] = -7,
        [EAPP_BUTTON_CENTER] = -5,
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = -2,
    },
};

static const struct phone_controls diamond = {
    .wheel_up_key = -211, .wheel_down_key = -212,
    .menu_center_key = '*',
    .key = {
        [EAPP_BUTTON_MENU] = -1,
        [EAPP_BUTTON_CENTER] = '5',
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = -2,
    },
};

static const struct phone_controls worms = {
    .wheel_up_key = -211, .wheel_down_key = -212,
    .key = {
        [EAPP_BUTTON_MENU] = -6,
        [EAPP_BUTTON_CENTER] = -5,
        [EAPP_BUTTON_NEXT] = -4,
        [EAPP_BUTTON_PREVIOUS] = -3,
        [EAPP_BUTTON_PLAY] = '9',
    },
};

static const struct phone_controls plants = {
    .wheel_steps = send_wheel_steps,
    .fixed_wheel_threshold = 6,
    .key = {
        [EAPP_BUTTON_MENU] = -7,
        [EAPP_BUTTON_CENTER] = '5',
        [EAPP_BUTTON_NEXT] = '6',
        [EAPP_BUTTON_PREVIOUS] = '4',
        [EAPP_BUTTON_PLAY] = '0',
    },
};

static const struct phone_controls block = {
    .wheel_up_key = -201, .wheel_down_key = -202,
    .key = {[EAPP_BUTTON_MENU] = -7, [EAPP_BUTTON_CENTER] = -5,
            [EAPP_BUTTON_NEXT] = -4, [EAPP_BUTTON_PREVIOUS] = -3, [EAPP_BUTTON_PLAY] = -2}
};

static const struct phone_controls gravity = {.key = {
    [EAPP_BUTTON_MENU] = -205, [EAPP_BUTTON_CENTER] = -203,
    [EAPP_BUTTON_NEXT] = '6', [EAPP_BUTTON_PREVIOUS] = '4', [EAPP_BUTTON_PLAY] = '8'
}};

const struct phone_controls *controls = &bounce;

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

bool load_bindings(void)
{
    char midlet[128] = {0};
    if (eapp_file_read_all("midlet.txt", midlet, sizeof(midlet)-1) <= 0) return false;
    if (same(midlet, "GloftSOUN")) controls = &sonic;
    else if (same(midlet, "GloftDIRU")) controls = &diamond;
    else if (same(midlet, "Worms2007.Worms2007")) controls = &worms;
    else if (same(midlet, "Game")) controls = &plants;
    else if (same(midlet, "GloftBLB2")) controls = &block;
    else if (same(midlet, "Micro")) controls = &gravity;
    else if (same(midlet, "House") || same(midlet, "DCTriangle") ||
             same(midlet, "DCTuxedo") || same(midlet, "GOWMIDlet") ||
             same(midlet, "GloftGANG")) controls = &directional;
    return controls == &sonic || controls == &plants;
}
