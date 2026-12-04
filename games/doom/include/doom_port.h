/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef DOOM_PORT_H
#define DOOM_PORT_H

#include <stdbool.h>
#include "eapp.h"

void doom_begin_level_cache(void);
void doom_keep_preloaded(void *pointer);
void *doom_cache_alloc(unsigned size, void **owner, bool preload);
void doom_mark_switches(char *present);
void doom_mark_combat_sprites(char *present);
void doom_mark_animation_frames(char *present, int count, int textures);
void doom_present(const uint8_t *pixels, const uint16_t *palette);
void doom_console_write(const char *text, size_t size);
void doom_console_draw(const struct eapp_framebuffer *fb);
_Noreturn void doom_exit(int status);

#endif
