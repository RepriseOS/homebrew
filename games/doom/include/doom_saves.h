/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOOM_SAVES_H
#define DOOM_SAVES_H
#include <stdio.h>
#include <stddef.h>

void doom_select_wad(const char *path);
FILE *doom_read_slot(const char *name);
void doom_close_slot(FILE *file);
int doom_write_slot(const char *name, const char *bytes, size_t size);
void doom_save_settings(void);
#endif
