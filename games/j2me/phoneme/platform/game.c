#include "api.h"
#include "resources.h"
#include <stdlib.h>
#include <string.h>

extern int runMidlet(int, char **);
extern void platform_init(void), platform_shutdown(void);
extern int ipod_configure_heap(const char *setting);
extern void ipod_report(int);
extern void ipod_print(const char *, unsigned);
extern void run_entry(void (*entry)(void));
static const struct phone_host *host;
static int image_block_min_bytes;
int ipod_image_block_min_bytes(void) { return image_block_min_bytes; }
static int screen_size[2] = {320, 240};
int ipod_screen_dimension(int axis) { return screen_size[axis]; }

void ipod_present(const unsigned short *pixels, int width, int height,
                  int x1, int y1, int x2, int y2)
{
    host->present(pixels, width, height, x1, y1, x2, y2);
}
void ipod_idle(long long ms) { host->idle(ms); }
int ipod_next_key(int *key, int *action) { return host->key(key, action); }

static void run(void)
{
    char midlet[128], heap[12];
    int length = eapp_file_read_all("midlet.txt", midlet, sizeof(midlet) - 1);
    if (length <= 0 || (size_t)length >= sizeof(midlet)) { ipod_report(-1); return; }
    midlet[length] = 0;
    length = eapp_file_read_all("heap.txt", heap, sizeof(heap) - 1);
    if (length <= 0 || (size_t)length >= sizeof(heap)) { ipod_report(-1); return; }
    heap[length] = 0;

    if (midlet[0] == 'c' && !strcmp(midlet, "com.nokia.mid.appl.boun.Bounce"))
        screen_size[0] = screen_size[1] = 128;
    else if (!strcmp(midlet, "House")) {
        screen_size[0] = 208;
        screen_size[1] = 160;
    }
    if (!strcmp(midlet, "GloftSOUN") || !strcmp(midlet, "Game") || !strcmp(midlet, "GOWMIDlet"))
        image_block_min_bytes = 128;
    else image_block_min_bytes = 0;
    char *args[] = {"runMidlet", "-classpathext", "game.jar", "internal", midlet};
    platform_init();
    setenv("MIDP_HOME", ".", 1);
    if (!phone_resources_load()) {
        ipod_print("Cannot load resources.pak", sizeof("Cannot load resources.pak") - 1);
        ipod_report(-1);
        return;
    }
    if (!ipod_configure_heap(heap)) { ipod_report(-1); return; }
#ifdef PHONE_MEDIA
    setenv("PHONEME_SOUNDBANK", "lib/soundbank.sf2", 1);
#endif
    int status = runMidlet(sizeof args / sizeof args[0], args);
    /* MIDP_SHUTDOWN_STATUS is the orderly shutdown return from runMidlet. */
    ipod_report(status == 1 ? 0 : status);
}

static void start(const struct phone_host *services)
{
    host = services;
    run_entry(run);
}
EAPP_MODULE(struct phone_game) = {start, platform_shutdown};
