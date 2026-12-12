#include <gxj_screen_buffer.h>
#include <stdlib.h>
#include <string.h>
extern void ipod_present(const unsigned short *, int, int, int, int, int, int);
gxj_screen_buffer gxj_system_screen_buffer;

void initScreenBuffer(int w, int h) { if (gxj_init_screen_buffer(w,h) != ALL_OK) exit(1); }
void resizeScreenBuffer(int w, int h) { if (gxj_resize_screen_buffer(w,h) != ALL_OK) exit(1); }
void finalizeFrameBuffer(void) { gxj_free_screen_buffer(); }
void reverseScreenOrientation(void) { gxj_rotate_screen_buffer(KNI_FALSE); }
void clearScreen(void) { gxj_reset_screen_buffer(); }
void connectFrameBuffer(void) {}
int getKeyboardFd(void) { return -1; }
int getMouseFd(void) { return -1; }
int getScreenX(int rotated) { (void)rotated; return 0; }
int getScreenY(int rotated) { (void)rotated; return 0; }
void refreshScreenNormal(int x1,int y1,int x2,int y2) {
    ipod_present(gxj_system_screen_buffer.pixelData, gxj_system_screen_buffer.width, gxj_system_screen_buffer.height,
                 x1, y1, x2, y2);
}
void refreshScreenRotated(int x1,int y1,int x2,int y2) { refreshScreenNormal(x1,y1,x2,y2); }
