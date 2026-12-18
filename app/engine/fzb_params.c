/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The parameter tables: each parameter's screen label, range and default, the operator ratios and the delay's tempo
 * divisions. Labels are 8 characters at most; app/words.tsv says how a screen reader speaks them. */
#include "fzb_engine.h"

const fzb_param_info_t fzb_sound_info[FZB_P_COUNT] = {
    {"ALGO", 0, 7, 0},
    {"FEEDBK", 0, 127, 0},
    {"TUNE", 0, 127, 48},
    {"FINE", 0, 127, 64},
    {"PENV AMT", 0, 127, 64},
    {"PENV DEC", 0, 127, 40},
    {"ATTACK", 0, 127, 0},
    {"HOLD", 0, 127, 0},
    {"DECAY", 0, 127, 80},
    {"AMP LVL", 0, 127, 100},
    {"VEL SENS", 0, 127, 64},
    {"NOISE", 0, 127, 0},
    {"COLOUR", 0, 127, 63},
    {"N ATTACK", 0, 127, 0},
    {"N DECAY", 0, 127, 60},
    /* operators */
    {"OP1 MODE", 0, 1, 0},
    {"OP1 RAT", 0, 31, 3},
    {"OP1 FREQ", 0, 127, 64},
    {"OP1 FINE", 0, 127, 64},
    {"OP1 LVL", 0, 127, 127},
    {"OP1 ATK", 0, 127, 0},
    {"OP1 HOLD", 0, 127, 0},
    {"OP1 DEC", 0, 127, 127},
    {"OP1 VEL", 0, 127, 0},
    {"OP2 MODE", 0, 1, 0},
    {"OP2 RAT", 0, 31, 3},
    {"OP2 FREQ", 0, 127, 64},
    {"OP2 FINE", 0, 127, 64},
    {"OP2 LVL", 0, 127, 0},
    {"OP2 ATK", 0, 127, 0},
    {"OP2 HOLD", 0, 127, 0},
    {"OP2 DEC", 0, 127, 127},
    {"OP2 VEL", 0, 127, 0},
    {"OP3 MODE", 0, 1, 0},
    {"OP3 RAT", 0, 31, 3},
    {"OP3 FREQ", 0, 127, 64},
    {"OP3 FINE", 0, 127, 64},
    {"OP3 LVL", 0, 127, 0},
    {"OP3 ATK", 0, 127, 0},
    {"OP3 HOLD", 0, 127, 0},
    {"OP3 DEC", 0, 127, 127},
    {"OP3 VEL", 0, 127, 0},
    {"OP4 MODE", 0, 1, 0},
    {"OP4 RAT", 0, 31, 3},
    {"OP4 FREQ", 0, 127, 64},
    {"OP4 FINE", 0, 127, 64},
    {"OP4 LVL", 0, 127, 0},
    {"OP4 ATK", 0, 127, 0},
    {"OP4 HOLD", 0, 127, 0},
    {"OP4 DEC", 0, 127, 127},
    {"OP4 VEL", 0, 127, 0},
    {"FILTER", 0, 3, 0},
    {"CUTOFF", 0, 127, 127},
    {"RESO", 0, 127, 0},
    {"FENV AMT", 0, 127, 64},
    {"FENV DEC", 0, 127, 60},
    {"DRV TYPE", 0, 3, 0},
    {"DRIVE", 0, 127, 0},
    {"PAN", 0, 127, 64},
    {"LEVEL", 0, 127, 100},
    {"DELAY", 0, 127, 0},
    {"REVERB", 0, 127, 0},
    {"CHOKE", 0, 4, 0},
    {"MACRO 1", 0, 127, 64},
    {"MACRO 2", 0, 127, 64},
    {"MACRO 3", 0, 127, 64},
    {"MACRO 4", 0, 127, 64},
};

const fzb_param_info_t fzb_master_info[FZB_M_COUNT] = {
    {"SYNC", 0, 1, 1},
    {"DIV", 0, 15, 6},
    {"TIME", 0, 127, 64},
    {"FEEDBK", 0, 127, 40},
    {"TONE", 0, 127, 64},
    {"PINGPONG", 0, 1, 0},
    {"DLY LVL", 0, 127, 100},
    {"SIZE", 0, 127, 64},
    {"DAMPING", 0, 127, 50},
    {"PREDELAY", 0, 127, 10},
    {"REV LVL", 0, 127, 100},
    {"AMOUNT", 0, 127, 0},
    {"ATTACK", 0, 127, 40},
    {"RELEASE", 0, 127, 60},
    {"MAKEUP", 0, 127, 0},
    {"RATE", 0, 127, 0},
    {"BITS", 0, 127, 0},
    {"MIX", 0, 127, 0},
};

/* operator ratios: whole numbers for tones, a few inharmonic ones for bells, metals and skins */
const float fzb_ratio_table[32] = {
    0.25f, 0.5f, 0.71f, 1.0f, 1.41f, 1.5f, 1.73f, 2.0f, 2.5f, 2.76f, 3.0f, 3.5f, 4.0f, 4.24f, 5.0f, 5.4f,
    6.0f, 6.5f, 7.0f, 7.5f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f, 16.0f, 18.0f, 24.0f, 32.0f,
};

/* the delay's divisions in beats (a beat = a quarter note) and their labels */
const float fzb_delay_div_beats[16] = {
    0.125f, 0.16666667f, 0.1875f, 0.25f, 0.33333333f, 0.375f, 0.5f, 0.66666667f,
    0.75f, 1.0f, 1.33333333f, 1.5f, 2.0f, 2.66666667f, 3.0f, 4.0f,
};
const char *const fzb_delay_div_label[16] = {
    "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
    "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1",
};

void fzb_sound_init(fzb_sound_t *s)
{
    uint32_t i, j;
    for (i = 0; i < FZB_P_COUNT; i++)
        s->p[i] = fzb_sound_info[i].def;
    for (i = 0; i < FZB_MACROS; i++)
        for (j = 0; j < FZB_MACRO_TARGETS; j++) {
            s->macro[i][j].param = FZB_P_COUNT;
            s->macro[i][j].depth = 0;
        }
}

void fzb_master_init(fzb_master_t *m)
{
    uint32_t i;
    for (i = 0; i < FZB_M_COUNT; i++)
        m->p[i] = fzb_master_info[i].def;
}
