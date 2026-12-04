/* SPDX-License-Identifier: GPL-3.0-only */

#include "doom_port.h"
#include "doomstat.h"
#include "d_items.h"
#include "info.h"

extern int numswitches, switchlist[];

void doom_mark_switches(char *present)
{
    for (int i = 0; i < numswitches * 2; i += 2) {
        int first = switchlist[i], second = switchlist[i + 1];
        if (present[first] || present[second])
            present[first] = present[second] = 1;
    }
}

void doom_mark_combat_sprites(char *present)
{
    const player_t *player = &players[consoleplayer];
    const bool available[NUMWEAPONS] = {
        [wp_shotgun] = present[SPR_SHOT] || present[SPR_SPOS],
        [wp_chaingun] = present[SPR_MGUN] || present[SPR_CPOS],
        [wp_chainsaw] = present[SPR_CSAW],
        [wp_missile] = present[SPR_LAUN],
        [wp_plasma] = present[SPR_PLAS],
        [wp_bfg] = present[SPR_BFUG],
        [wp_supershotgun] = present[SPR_SGN2],
    };

    /* P_LineAttack spawns these effects after a hit on an actor or a wall. */
    present[states[mobjinfo[MT_BLOOD].spawnstate].sprite] = 1;
    present[states[mobjinfo[MT_PUFF].spawnstate].sprite] = 1;

    for (int i = 0; i < NUMWEAPONS; ++i) {
        if (!available[i] && !player->weaponowned[i])
            continue;
        const weaponinfo_t *weapon = &weaponinfo[i];
        present[states[weapon->readystate].sprite] = 1;
        present[states[weapon->atkstate].sprite] = 1;
        if (weapon->flashstate != S_NULL)
            present[states[weapon->flashstate].sprite] = 1;
    }
}
