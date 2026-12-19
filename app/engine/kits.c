/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The factory kits (fzb_kits.h) */
#include <string.h>
#include "fzb_kits.h"
#include "fzb_kits_data.h"

#define NKITS ((uint32_t)(sizeof KITS / sizeof KITS[0]))

uint32_t fzb_kit_count(void) { return NKITS; }

const fzb_kit_t *fzb_kit(uint32_t k) { return k < NKITS ? &KITS[k] : 0; }

void fzb_kit_sound(uint32_t k, uint32_t t, fzb_sound_t *s, char name[FZB_SOUND_NAME_LEN])
{
    const fzb_kit_sound_t *ks = &KITS[k < NKITS ? k : 0u].sound[t % FZB_TRACKS];
    memcpy(s->p, ks->p, sizeof s->p);
    memcpy(s->macro, ks->macro, sizeof s->macro);
    if (name) {
        memcpy(name, ks->name, FZB_SOUND_NAME_LEN);
        name[FZB_SOUND_NAME_LEN - 1u] = 0;
    }
}

void fzb_kit_load(uint32_t k, fzb_project_t *p)
{
    uint32_t t;
    const fzb_kit_t *kit = &KITS[k < NKITS ? k : 0u];
    for (t = 0; t < FZB_TRACKS; t++)
        fzb_kit_sound(k, t, &p->kit[t], p->sound_name[t]);
    memcpy(p->master.p, kit->master, sizeof p->master.p);
}

void fzb_kit_demo(uint32_t k, fzb_project_t *p)
{
    const fzb_kit_t *kit = &KITS[k < NKITS ? k : 0u];
    uint32_t i, j;
    fzb_project_init(p);
    fzb_kit_load(k, p);
    memset(p->name, 0, sizeof p->name);
    strncpy(p->name, kit->name, FZB_NAME_LEN - 1u);
    p->tempo10 = kit->tempo10;
    p->swing = kit->swing;
    p->accent = kit->accent;
    p->mutes = kit->mutes;
    p->seed = kit->seed;
    p->song_loop = kit->loop;
    p->song_len = kit->song_len;
    for (i = 0; i < kit->song_len && i < FZB_SONG_ROWS; i++)
        p->song[i] = kit->song[i];
    for (i = 0; i < kit->npatterns; i++) {
        const fzb_kit_pattern_t *kp = &kit->pattern[i];
        fzb_pattern_t *pat = &p->pattern[kp->index % FZB_PATTERNS];
        fzb_pattern_init(pat);
        pat->length = kp->length;
        memcpy(pat->track_len, kp->track_len, sizeof pat->track_len);
        memcpy(pat->track_swing, kp->track_swing, sizeof pat->track_swing);
        for (j = 0; j < kp->nsteps; j++) {
            const fzb_kit_step_t *s = &kit->steps[kp->first_step + j];
            pat->step[s->track % FZB_TRACKS][s->step % FZB_STEPS] = s->value;
        }
        for (j = 0; j < kp->nlocks && j < FZB_PATTERN_LOCKS; j++)
            pat->lock[j] = kit->locks[kp->first_lock + j];
        pat->nlocks = (uint16_t)j;
    }
    fzb_project_sanitise(p);
}
