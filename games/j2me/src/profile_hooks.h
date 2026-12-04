#ifndef J2ME_PROFILE_HOOKS_H
#define J2ME_PROFILE_HOOKS_H

#ifdef J2ME_DEEP_PROFILE
#include <stdbool.h>
#include <stdint.h>

enum profile_area {
    PROFILE_OUTSIDE, PROFILE_RUNTIME, PROFILE_JAVA, PROFILE_NATIVE, PROFILE_DRAW,
    PROFILE_SCREEN, PROFILE_READ, PROFILE_INFLATE, PROFILE_DECODE, PROFILE_GC,
    PROFILE_SLEEP, PROFILE_AUDIO, PROFILE_UNPROFILED, PROFILE_AREAS
};

enum profile_count { PROFILE_BLITS, PROFILE_PIXELS, PROFILE_READS, PROFILE_BYTES,
                     PROFILE_INFLATES, PROFILE_COLLECTIONS, PROFILE_COUNTS };

struct Thread;
extern bool profile_detail;
void profile_resume(void);
void profile_pause(void);
void profile_end_callback(int *unused);
int profile_enter(enum profile_area area);
void profile_leave(int *previous);
void profile_count(enum profile_count count, unsigned amount);
void profile_sample(struct Thread *thread);
void profile_present(void);
void profile_save(void);
int game_profile_scene(int *camera_x, int *camera_y);
void game_profile_reset(void);

#define PROFILE_CALLBACK() int profile_callback __attribute__((cleanup(profile_end_callback))) = 0
#define PROFILE_SCOPE(area) int profile_previous __attribute__((cleanup(profile_leave))) = \
    profile_detail ? profile_enter(area) : -1
#define PROFILE_COUNT(kind, n) do { if (profile_detail) profile_count(kind, n); } while (0)
#define PROFILE_CHECK(t, budget) ((void)(((budget) & 63) == 0 && profile_detail && (profile_sample(t), 1)))
#else
#define PROFILE_CALLBACK() ((void)0)
#define PROFILE_SCOPE(area) ((void)0)
#define PROFILE_COUNT(kind, n) ((void)0)
#define PROFILE_CHECK(t, budget) ((void)0)
#define profile_resume() ((void)0)
#define profile_pause() ((void)0)
#define profile_present() ((void)0)
#define profile_save() ((void)0)
#endif
#endif
