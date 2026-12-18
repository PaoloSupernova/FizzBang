/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The project's data model: steps, step conditions, patterns with their step locks, the song, defaults and the
 * checks that put a loaded project back into range. */
#include "fzb_project.h"

const uint8_t fzb_ratchet_ticks[FZB_RATCHET_RATES] = {12, 8, 6, 4, 3};
const char *const fzb_ratchet_label[FZB_RATCHET_RATES] = {"1/2", "1/3", "1/4", "1/6", "1/8"};

/* ---------------------------------------------------------------------------------------------------- steps --- */
fzb_step_t fzb_step_set_micro(fzb_step_t s, int32_t m)
{
    if (m < -FZB_MICRO_MAX)
        m = -FZB_MICRO_MAX;
    if (m > FZB_MICRO_MAX)
        m = FZB_MICRO_MAX;
    return (s & ~(0x1Fu << 9)) | ((uint32_t)(m + 11) << 9);
}

fzb_step_t fzb_step_set_ratchets(fzb_step_t s, uint32_t count, uint32_t rate)
{
    if (count < 1u)
        count = 1u;
    if (count > 4u)
        count = 4u;
    if (rate >= FZB_RATCHET_RATES)
        rate = FZB_RATCHET_RATES - 1u;
    return (s & ~(0x1Fu << 14)) | ((count - 1u) << 14) | (rate << 16);
}

fzb_step_t fzb_step_set_cond(fzb_step_t s, uint32_t c)
{
    if (c >= FZB_CONDS)
        c = 0;
    return (s & ~(0x3Fu << 26)) | (c << 26);
}

fzb_step_t fzb_step_clean(fzb_step_t s)
{
    fzb_step_t c = s & 0x1FFu;                  /* on, accent, velocity: any value is in range */
    c = fzb_step_set_micro(c, fzb_step_micro(s));
    c = fzb_step_set_ratchets(c, fzb_step_ratchets(s), fzb_step_rate(s));
    c = fzb_step_set_prob(c, fzb_step_prob(s));
    c = fzb_step_set_cond(c, fzb_step_cond(s));
    return c;
}

/* ----------------------------------------------------------------------------------------------- conditions --- */
void fzb_cond_ab(uint32_t cond, uint32_t *a, uint32_t *b)
{
    uint32_t i = cond - FZB_COND_AB, bb = 2;
    while (i >= bb && bb < 8u) {
        i -= bb;
        bb++;
    }
    *a = i + 1u;
    *b = bb;
}

uint32_t fzb_cond_of_ab(uint32_t a, uint32_t b)
{
    uint32_t c = FZB_COND_AB, bb;
    if (b < 2u || b > 8u || a < 1u || a > b)
        return 0;
    for (bb = 2; bb < b; bb++)
        c += bb;
    return c + a - 1u;
}

void fzb_cond_label(uint32_t cond, char out[10])
{
    static const char *const NAMES[FZB_COND_AB] = {"NONE", "FILL", "NOT FILL", "1ST", "NOT 1ST"};
    uint32_t i = 0, a, b;
    const char *s;
    if (cond < FZB_COND_AB) {
        for (s = NAMES[cond]; *s; s++)
            out[i++] = *s;
    } else {
        fzb_cond_ab(cond < FZB_CONDS ? cond : FZB_COND_AB, &a, &b);
        out[i++] = (char)('0' + a);
        out[i++] = ':';
        out[i++] = (char)('0' + b);
    }
    out[i] = 0;
}

int fzb_cond_plays(uint32_t cond, uint32_t loop, int fill)
{
    uint32_t a, b;
    switch (cond) {
    case FZB_COND_NONE:
        return 1;
    case FZB_COND_FILL:
        return fill;
    case FZB_COND_NOT_FILL:
        return !fill;
    case FZB_COND_FIRST:
        return loop == 1u;
    case FZB_COND_NOT_FIRST:
        return loop != 1u;
    default:
        if (cond >= FZB_CONDS || loop == 0u)
            return 0;
        fzb_cond_ab(cond, &a, &b);
        return (loop - 1u) % b == a - 1u;
    }
}

/* ------------------------------------------------------------------------------------------------- patterns --- */
void fzb_pattern_init(fzb_pattern_t *p)
{
    uint32_t t, s;
    p->length = 16;
    for (t = 0; t < FZB_TRACKS; t++) {
        p->track_len[t] = 0;
        p->track_swing[t] = 0;
        for (s = 0; s < FZB_STEPS; s++)
            p->step[t][s] = FZB_STEP_DEFAULT;
    }
    p->nlocks = 0;
    for (s = 0; s < FZB_PATTERN_LOCKS; s++) {
        p->lock[s].track = p->lock[s].step = p->lock[s].param = p->lock[s].value = 0;
    }
}

uint32_t fzb_pattern_track_len(const fzb_pattern_t *p, uint32_t t)
{
    uint32_t n = p->track_len[t] ? p->track_len[t] : p->length;
    return n < 1u ? 1u : n > FZB_STEPS ? FZB_STEPS : n;
}

static uint32_t lock_key(uint32_t t, uint32_t s, uint32_t param) { return t << 14 | s << 7 | param; }

/* the first lock at or after the key: locks are sorted by key */
static uint32_t lock_find(const fzb_pattern_t *p, uint32_t key)
{
    uint32_t lo = 0, hi = p->nlocks;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2u;
        const fzb_plock_t *l = &p->lock[mid];
        if (lock_key(l->track, l->step, l->param) < key)
            lo = mid + 1u;
        else
            hi = mid;
    }
    return lo;
}

uint32_t fzb_pattern_step_locks(const fzb_pattern_t *p, uint32_t t, uint32_t s, fzb_lock_t *out, uint32_t max)
{
    uint32_t i = lock_find(p, lock_key(t, s, 0)), n = 0;
    while (i < p->nlocks && p->lock[i].track == t && p->lock[i].step == s && n < max) {
        out[n].param = p->lock[i].param;
        out[n].value = p->lock[i].value;
        n++;
        i++;
    }
    return n;
}

uint32_t fzb_pattern_step_lock_count(const fzb_pattern_t *p, uint32_t t, uint32_t s)
{
    uint32_t i = lock_find(p, lock_key(t, s, 0)), n = 0;
    while (i < p->nlocks && p->lock[i].track == t && p->lock[i].step == s) {
        n++;
        i++;
    }
    return n;
}

int fzb_pattern_set_lock(fzb_pattern_t *p, uint32_t t, uint32_t s, uint32_t param, uint32_t value)
{
    uint32_t key = lock_key(t, s, param), i = lock_find(p, key), j;
    if (t >= FZB_TRACKS || s >= FZB_STEPS || param >= FZB_P_COUNT)
        return -1;
    if (value < fzb_sound_info[param].lo)
        value = fzb_sound_info[param].lo;
    if (value > fzb_sound_info[param].hi)
        value = fzb_sound_info[param].hi;
    if (i < p->nlocks && lock_key(p->lock[i].track, p->lock[i].step, p->lock[i].param) == key) {
        p->lock[i].value = (uint8_t)value;      /* the same parameter on the same step: replaced */
        return 0;
    }
    if (p->nlocks >= FZB_PATTERN_LOCKS || fzb_pattern_step_lock_count(p, t, s) >= FZB_STEP_LOCKS)
        return -1;
    for (j = p->nlocks; j > i; j--)
        p->lock[j] = p->lock[j - 1u];
    p->lock[i].track = (uint8_t)t;
    p->lock[i].step = (uint8_t)s;
    p->lock[i].param = (uint8_t)param;
    p->lock[i].value = (uint8_t)value;
    p->nlocks++;
    return 0;
}

static void lock_remove(fzb_pattern_t *p, uint32_t i)
{
    uint32_t j;
    for (j = i; j + 1u < p->nlocks; j++)
        p->lock[j] = p->lock[j + 1u];
    p->nlocks--;
}

void fzb_pattern_clear_lock(fzb_pattern_t *p, uint32_t t, uint32_t s, uint32_t param)
{
    uint32_t key = lock_key(t, s, param), i = lock_find(p, key);
    if (i < p->nlocks && lock_key(p->lock[i].track, p->lock[i].step, p->lock[i].param) == key)
        lock_remove(p, i);
}

void fzb_pattern_clear_step_locks(fzb_pattern_t *p, uint32_t t, uint32_t s)
{
    uint32_t i = lock_find(p, lock_key(t, s, 0));
    while (i < p->nlocks && p->lock[i].track == t && p->lock[i].step == s)
        lock_remove(p, i);
}

void fzb_pattern_clear_track(fzb_pattern_t *p, uint32_t t)
{
    uint32_t s;
    for (s = 0; s < FZB_STEPS; s++) {
        p->step[t][s] = FZB_STEP_DEFAULT;
        fzb_pattern_clear_step_locks(p, t, s);
    }
}

void fzb_pattern_copy_track(fzb_pattern_t *dst, uint32_t dt, const fzb_pattern_t *src, uint32_t st)
{
    uint32_t s, i;
    fzb_lock_t l[FZB_STEP_LOCKS];
    fzb_pattern_clear_track(dst, dt);
    for (s = 0; s < FZB_STEPS; s++) {
        uint32_t n = fzb_pattern_step_locks(src, st, s, l, FZB_STEP_LOCKS);
        dst->step[dt][s] = src->step[st][s];
        for (i = 0; i < n; i++)
            (void)fzb_pattern_set_lock(dst, dt, s, l[i].param, l[i].value);   /* stops quietly at the cap */
    }
    dst->track_len[dt] = src->track_len[st];
    dst->track_swing[dt] = src->track_swing[st];
}

/* -------------------------------------------------------------------------------------------------- project --- */
int fzb_name_char_ok(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-';
}

static void set_name(char *d, uint32_t n, const char *s)
{
    uint32_t i;
    for (i = 0; i + 1u < n && s[i]; i++)
        d[i] = s[i];
    for (; i < n; i++)
        d[i] = 0;
}

void fzb_project_init(fzb_project_t *p)
{
    uint32_t i;
    fzb_project_init_globals(p);
    for (i = 0; i < FZB_PATTERNS; i++)
        fzb_pattern_init(&p->pattern[i]);
}

void fzb_project_init_globals(fzb_project_t *p)
{
    uint32_t t, i;
    set_name(p->name, FZB_NAME_LEN, "UNTITLED");
    p->tempo10 = 1200;
    p->swing = 50;
    p->accent = 27;
    p->mutes = 0;
    p->song_len = 0;
    p->song_loop = 1;
    p->seed = 1;
    fzb_master_init(&p->master);
    for (t = 0; t < FZB_TRACKS; t++) {
        char nm[8] = "TRACK 1";
        nm[6] = (char)('1' + t);
        fzb_sound_init(&p->kit[t]);
        set_name(p->sound_name[t], FZB_SOUND_NAME_LEN, nm);
    }
    for (i = 0; i < FZB_SONG_ROWS; i++) {
        p->song[i].pattern = 0;
        p->song[i].repeats = 1;
    }
}

static uint8_t clamp_u8(uint32_t v, uint32_t lo, uint32_t hi) { return (uint8_t)(v < lo ? lo : v > hi ? hi : v); }

static void clean_name(char *s, uint32_t n, const char *fallback)
{
    uint32_t i, end = 0;
    for (i = 0; i + 1u < n && s[i]; i++)
        if (!fzb_name_char_ok(s[i]))
            s[i] = '-';
    end = i;
    for (; i < n; i++)
        s[i] = 0;
    if (end == 0u)
        set_name(s, n, fallback);
}

void fzb_pattern_sanitise(fzb_pattern_t *p)
{
    uint32_t t, s, i, w = 0;
    p->length = clamp_u8(p->length, 1, FZB_STEPS);
    for (t = 0; t < FZB_TRACKS; t++) {
        if (p->track_len[t] > FZB_STEPS)
            p->track_len[t] = 0;
        if (p->track_swing[t] && (p->track_swing[t] < 50u || p->track_swing[t] > 75u))
            p->track_swing[t] = 0;
        for (s = 0; s < FZB_STEPS; s++)
            p->step[t][s] = fzb_step_clean(p->step[t][s]);
    }
    if (p->nlocks > FZB_PATTERN_LOCKS)
        p->nlocks = FZB_PATTERN_LOCKS;
    /* locks: in range, sorted, no repeats, at most FZB_STEP_LOCKS a step. An insertion sort: at most 256 */
    for (i = 0; i < p->nlocks; i++) {
        fzb_plock_t l = p->lock[i];
        uint32_t j;
        if (l.track >= FZB_TRACKS || l.step >= FZB_STEPS || l.param >= FZB_P_COUNT)
            continue;
        l.value = clamp_u8(l.value, fzb_sound_info[l.param].lo, fzb_sound_info[l.param].hi);
        for (j = w; j > 0u && lock_key(p->lock[j - 1u].track, p->lock[j - 1u].step, p->lock[j - 1u].param) >
                                  lock_key(l.track, l.step, l.param); j--)
            p->lock[j] = p->lock[j - 1u];
        if (j > 0u && lock_key(p->lock[j - 1u].track, p->lock[j - 1u].step, p->lock[j - 1u].param) ==
                          lock_key(l.track, l.step, l.param)) {
            uint32_t k;                         /* a repeat: the first stays; close the gap opened */
            for (k = j; k < w; k++)
                p->lock[k] = p->lock[k + 1u];
            continue;
        }
        p->lock[j] = l;
        w++;
    }
    p->nlocks = (uint16_t)w;
    for (i = 0; i < p->nlocks;) {               /* the per-step cap */
        uint32_t run = 1;
        while (i + run < p->nlocks && p->lock[i + run].track == p->lock[i].track && p->lock[i + run].step == p->lock[i].step)
            run++;
        while (run > FZB_STEP_LOCKS) {
            lock_remove(p, i + FZB_STEP_LOCKS);
            run--;
        }
        i += run;
    }
}

void fzb_project_sanitise(fzb_project_t *p)
{
    uint32_t t, i, j;
    clean_name(p->name, FZB_NAME_LEN, "UNTITLED");
    if (p->tempo10 < 300u || p->tempo10 > 3000u)
        p->tempo10 = p->tempo10 < 300u ? 300u : 3000u;
    p->swing = clamp_u8(p->swing, 50, 75);
    p->accent = clamp_u8(p->accent, 0, 127);
    p->song_len = clamp_u8(p->song_len, 0, FZB_SONG_ROWS);
    p->song_loop = p->song_loop ? 1u : 0u;
    for (i = 0; i < FZB_M_COUNT; i++)
        p->master.p[i] = clamp_u8(p->master.p[i], fzb_master_info[i].lo, fzb_master_info[i].hi);
    for (t = 0; t < FZB_TRACKS; t++) {
        fzb_sound_t *s = &p->kit[t];
        char nm[8] = "TRACK 1";
        nm[6] = (char)('1' + t);
        for (i = 0; i < FZB_P_COUNT; i++)
            s->p[i] = clamp_u8(s->p[i], fzb_sound_info[i].lo, fzb_sound_info[i].hi);
        for (i = 0; i < FZB_MACROS; i++)
            for (j = 0; j < FZB_MACRO_TARGETS; j++) {
                if (s->macro[i][j].param >= FZB_P_MACRO1 || s->macro[i][j].depth < -64 || s->macro[i][j].depth > 63) {
                    s->macro[i][j].param = FZB_P_COUNT;
                    s->macro[i][j].depth = 0;
                }
            }
        clean_name(p->sound_name[t], FZB_SOUND_NAME_LEN, nm);
    }
    for (i = 0; i < FZB_SONG_ROWS; i++) {
        p->song[i].pattern = (uint8_t)(p->song[i].pattern % FZB_PATTERNS);
        p->song[i].repeats = clamp_u8(p->song[i].repeats, 1, 16);
    }
    for (i = 0; i < FZB_PATTERNS; i++)
        fzb_pattern_sanitise(&p->pattern[i]);
}

void fzb_project_to_engine(const fzb_project_t *p, fzb_engine_t *e)
{
    uint32_t t;
    for (t = 0; t < FZB_TRACKS; t++) {
        e->sound[t] = p->kit[t];
        fzb_sound_changed(e, (int)t);
    }
    e->master = p->master;
    fzb_set_tempo(e, (float)p->tempo10 * 0.1f);   /* (bumps the master's generation too) */
}
