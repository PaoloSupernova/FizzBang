/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's UI, part 2: the screen. Four regions, each drawn again only when what it shows changes (a hash of its
 * state against the last one drawn): the header (0 to 31), the page's main area (32 to 175, in three strips of 48
 * rows through the 240 x 48 canvas), and the two rows of encoder cells (176 to 207: SELECT, ALGO, PRESET; 208 to
 * 239: K1 to K4). Nothing clears the whole screen after the start. Part of app.c's unity build. */

enum { R_HEAD, R_MAIN, R_ENC1, R_ENC2, NREG };
#define MAIN_Y 32
#define MAIN_H 144
#define STRIP 48

/* eight track colours, red round to blue, none pink or magenta (docs/PHASE0_REPORT.md P4; contrast in docs/UI.md) */
static const uint16_t TRACK_RGB[FZB_TRACKS] = {
    RGB(240, 72, 56), RGB(250, 140, 40), RGB(240, 200, 40), RGB(150, 220, 60),
    RGB(60, 200, 110), RGB(40, 200, 190), RGB(60, 160, 250), RGB(110, 120, 255),
};
#define C_WARN RGB(255, 96, 64)
#define C_LOCK RGB(255, 176, 60)

static uint32_t h_add(uint32_t h, const void *p, uint32_t n)    /* FNV-1a */
{
    const uint8_t *b = p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t h_u32(uint32_t h, uint32_t v) { return h_add(h, &v, sizeof v); }

static void text_right(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s), y, f, s, c);
}
static void text_mid(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x - text_w(f, s) / 2, y, f, s, c);
}

static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}

static void hbar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, int32_t hi, uint16_t c)
{
    cv_rect(x, y, w, h, C_LINE);
    cv_rect(x, y, hi ? w * v / hi : 0, h, c);
}

static void bipolar_bar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t v, uint16_t c)   /* v -64..63 */
{
    int32_t mid = x + w / 2, len = v * (w / 2) / 64;
    cv_rect(x, y, w, h, C_LINE);
    cv_rect(len < 0 ? mid + len : mid, y, len < 0 ? -len : len, h, c);
    cv_rect(mid, y - 2, 1, h + 4, C_GRAY);
}

/* --------------------------------------------------------------------------------------------- the header --- */
static uint32_t head_sig(void)
{
    uint32_t h = 2166136261u, now = plat_ms();
    h = h_u32(h, ui.page | (uint32_t)ui.track << 8 | (uint32_t)seq.playing << 16 | (uint32_t)ui.rec << 17 |
                     (uint32_t)dt.dirty << 18 | (uint32_t)data_saving() << 19 | (uint32_t)ui.keys_mode << 20);
    h = h_u32(h, cur_pattern() | (uint32_t)proj.tempo10 << 8);
    if (now < ui.msg_until)
        h = h_add(h, ui.msg, sizeof ui.msg);
    return h;
}

static void draw_head(void)
{
    char t[24];
    int32_t x, msg;
    cv_begin(240, 32, C_BLACK);
    cv_rect(6, 8, 16, 16, TRACK_RGB[ui.track]);             /* the selected track */
    int_text(ui.track + 1, t);
    text_mid(14, 9, &FONT_XS, t, C_BLACK);
    msg = plat_ms() < ui.msg_until;
    if (msg) {                                              /* a message has the head up to the transport; its */
        x = cv_text(30, 8, &FONT_B, ui.msg[0], ui.msg_warn ? C_WARN : C_WHITE);   /* second part only if it fits */
        if (ui.msg[1][0] && x + 6 + text_w(&FONT_B, ui.msg[1]) <= 214 - (ui.rec ? 12 : 0))
            cv_text(x + 6, 8, &FONT_B, ui.msg[1], ui.msg_warn ? C_WARN : C_HI);   /* (the reader says both) */
    } else {
        cv_text(30, 8, &FONT_B, PAGES[ui.page].name, C_WHITE);
    }
    x = 234;                                                /* right: transport, pattern, tempo */
    if (seq.playing) {
        int32_t i;
        for (i = 0; i < 6; i++)                             /* a triangle */
            cv_rect(x - 10 + i, 10 + i, 1, 12 - 2 * i, C_HI);
    } else {
        cv_rect(x - 10, 11, 10, 10, C_GRAY);
    }
    x -= 16;
    if (ui.rec) {
        cv_rect(x - 8, 12, 8, 8, C_WARN);
        x -= 12;
    }
    if (msg)
        goto line;
    fixed_text(proj.tempo10 * 10, t);
    t[strlen(t) - 1u] = 0;
    text_right(x, 3, &FONT_T, t, C_GRAY);
    str_set(t, "P", 4);
    int_text((int32_t)cur_pattern() + 1, t + 1);
    text_right(x, 17, &FONT_T, t, C_HI);
    if (dt.dirty || data_saving())                          /* the unsaved-changes marker */
        cv_rect(x - 40, 12, 6, 6, data_saving() ? C_WHITE : C_LOCK);
    if (ui.keys_mode)
        text_right(x - 46, 10, &FONT_T, "KEYS", C_GRAY);
line:
    cv_rect(0, 31, 240, 1, C_LINE);
    cv_blit(0, 0);
}

/* ------------------------------------------------------------------------------------------ encoder cells --- */
static int held_step_abs(void) { return ui.held < 0 ? -1 : ui.spage * 16 + ui.held; }

/* a cell's value: the field's, or with a step held, the step lock's (*locked 1 when the step has one) */
static int32_t cell_value(fld_t f, int *locked, int *lockable)
{
    int p = fv_param(f);
    *locked = 0;
    *lockable = p >= 0 && held_step_abs() >= 0;
    if (*lockable)
        return lock_get(p, (uint32_t)held_step_abs(), locked);
    return fv_get(f);
}

static uint32_t enc_sig(uint32_t row)
{
    uint32_t h = 2166136261u, e, e0 = row ? EN_K1 : EN_SELECT, e1 = row ? NE : EN_K1;
    const fld_t *fs = fields();
    h = h_u32(h, ui.page | (uint32_t)ui.sec[ui.page] << 8 | (uint32_t)ui.track << 16 | (uint32_t)(ui.held + 1) << 24);
    for (e = e0; e < e1; e++) {
        int locked, lockable;
        int32_t v = cell_value(fs[e], &locked, &lockable);
        h = h_u32(h, (uint32_t)v ^ (uint32_t)locked << 30 ^ (uint32_t)lockable << 31);
        if (fs[e].k == F_PITCH || fs[e].k == F_DLYT || fs[e].k == F_SOUND || fs[e].k == F_PAT)
            h = h_u32(h, (uint32_t)fv_get(fs[e]) ^ proj.master.p[FZB_M_DLY_SYNC] ^ seq.new_chain_len << 8 ^
                             snd()->p[FZB_P_OP1 + (fs[e].i & 3u) * FZB_OPF_COUNT] << 12);
    }
    return h;
}

static void draw_enc(uint32_t row)
{
    uint32_t e, e0 = row ? EN_K1 : EN_SELECT, e1 = row ? NE : EN_K1, n = e1 - e0;
    int32_t w = 240 / (int32_t)n;
    const fld_t *fs = fields();
    cv_begin(240, 32, C_BLACK);
    for (e = e0; e < e1; e++) {
        char l[16], v[20];
        int locked, lockable;
        int32_t x = (int32_t)(e - e0) * w, val;
        fld_t f = fs[e];
        if (e > e0)
            cv_rect(x, 3, 1, 26, C_LINE);
        if (f.k == F_NONE)
            continue;
        val = cell_value(f, &locked, &lockable);
        fv_label(f, l);
        fv_text(f, val, v);
        if (lockable)
            cv_rect(x + 1, 0, w - 1, 32, locked ? RGB(60, 44, 18) : C_LINE);
        while (text_w(&FONT_XS, v) > w - 8 && strlen(v) > 1u)
            v[strlen(v) - 1u] = 0;
        cv_text(x + 5, 2, &FONT_T, l, C_GRAY);
        cv_text(x + 5, 15, &FONT_XS, v, locked ? C_LOCK : C_WHITE);
    }
    if (!row)
        cv_rect(0, 0, 240, 1, C_LINE);
    cv_blit(0, row ? 208u : 176u);
}

/* ----------------------------------------------------------------------------------------- the main area --- */
static uint32_t playhead(uint32_t t)                        /* the playhead's step on track t, 0xFF stopped */
{
    return seq.playing ? fzb_seq_step_of(&seq, &proj, t) : 0xFFu;
}

static uint32_t main_sig(void)
{
    uint32_t h = 2166136261u, t, fl = PAGES[ui.page].flags;
    h = h_u32(h, ui.page | (uint32_t)ui.sec[ui.page] << 8 | (uint32_t)ui.track << 16 | (uint32_t)ui.spage << 24);
    h = h_u32(h, ui.step | (uint32_t)ui.mac_slot << 8 | (uint32_t)ui.song_row << 16 | (uint32_t)ui.action << 24);
    h = h_u32(h, ui.target | (uint32_t)ui.name_pos << 8 | (uint32_t)ui.confirm << 16 | (uint32_t)clip.kind << 24);
    h = h_u32(h, proj.mutes | (uint32_t)seq.solos << 8 | (uint32_t)cur_pattern() << 16 | (uint32_t)dt.slot << 24);
    switch (ui.page) {
    case PG_PATTERN:
    case PG_STEP:
        h = h_add(h, pat(), sizeof(fzb_pattern_t));
        break;
    case PG_SONG:
        h = h_add(h, proj.song, sizeof proj.song);
        h = h_u32(h, proj.song_len | (uint32_t)proj.song_loop << 8 | (uint32_t)seq.song_mode << 9 |
                         (uint32_t)seq.song_row << 16);
        break;
    case PG_PROJECT:
        h = h_add(h, proj.name, sizeof proj.name);
        h = h_u32(h, dt.dirty | (uint32_t)dt.stamp << 1);
        break;
    case PG_SETTINGS:
        h = h_add(h, &set, sizeof set);
        break;
    case PG_MFX:
        h = h_add(h, &proj.master, sizeof proj.master);
        break;
    case PG_MIX:
        for (t = 0; t < FZB_TRACKS; t++)
            h = h_u32(h, proj.kit[t].p[FZB_P_LEVEL] | (uint32_t)proj.kit[t].p[FZB_P_PAN] << 8);
        break;
    default:
        h = h_add(h, snd(), sizeof(fzb_sound_t));
        h = h_add(h, proj.sound_name[ui.track], FZB_SOUND_NAME_LEN);
        break;
    }
    if (fl & PF_PLAYHEAD)
        for (t = 0; t < FZB_TRACKS; t++)
            h = h_u32(h, playhead(t));
    if (fl & PF_ACTIVE)
        for (t = 0; t < FZB_TRACKS; t++)
            h = h_u32(h, (uint32_t)fzb_track_active(&eng, (int)t) << t);
    if (fl & PF_METER)
        h = h_u32(h, (uint32_t)(fzb_comp_gr_db(&eng) * 2.0f));
    return h;
}

static void cell_step(int32_t x, int32_t y, int32_t w, int32_t h, fzb_step_t s, uint16_t c, int locks, int head)
{
    if (fzb_step_on(s)) {
        if (fzb_step_prob(s) < 100u || fzb_step_cond(s))
            cv_rect(x, y + h / 2, w, h - h / 2, c), frame(x, y, w, h, c);   /* half filled: may not play */
        else
            cv_rect(x, y, w, h, c);
        if (fzb_step_accent(s))
            cv_rect(x + 2, y + 2, w - 4, 2, C_WHITE);
        if (locks)
            cv_rect(x + w - 4, y + h - 4, 3, 3, C_BLACK);
    } else {
        cv_rect(x, y, w, h, C_LINE);
        if (locks)
            cv_rect(x + w - 4, y + h - 4, 3, 3, C_GRAY);
    }
    if (head)
        frame(x - 1, y - 1, w + 2, h + 2, C_WHITE);
}

static void main_pattern(void)
{
    char t[24];
    uint32_t tr, i;
    fzb_pattern_t *p = pat();
    str_set(t, "STEPS ", 24);
    int_text(ui.spage * 16 + 1, t + 6);
    str_set(t + strlen(t), "-", 2);
    int_text(ui.spage * 16 + 16, t + strlen(t));
    cv_text(4, 2, &FONT_T, t, C_GRAY);
    str_set(t, "LOCKS ", 24);
    int_text((int32_t)p->nlocks, t + 6);
    str_set(t + strlen(t), "/256", 5);
    text_right(236, 2, &FONT_T, t, p->nlocks >= FZB_PATTERN_LOCKS ? C_WARN : C_GRAY);
    for (tr = 0; tr < FZB_TRACKS; tr++) {
        int32_t y = 17 + (int32_t)tr * 16;
        uint32_t len = fzb_pattern_track_len(p, tr), ph = playhead(tr);
        int muted = proj.mutes >> tr & 1u, soloed = seq.solos >> tr & 1u;
        uint16_t c = muted ? C_DIM : TRACK_RGB[tr];
        if (tr == ui.track)
            cv_rect(0, y - 1, 3, 14, C_WHITE);
        if (soloed)
            cv_rect(5, y - 1, 16, 14, C_DIM);
        int_text((int32_t)tr + 1, t);
        cv_text(8, y - 1, &FONT_XS, t, muted ? C_GRAY : c);   /* (text stays readable: grey, not dim) */
        for (i = 0; i < 16u; i++) {
            uint32_t s = ui.spage * 16u + i;
            if (s >= len)
                break;
            cell_step(25 + (int32_t)i * 13, y, 11, 12, p->step[tr][s], c,
                      fzb_pattern_step_lock_count(p, tr, s) > 0, ph == s);
        }
    }
}

static void main_step(void)
{
    char t[32];
    uint32_t i, s = ui.step, n, len = fzb_pattern_track_len(pat(), ui.track);
    fzb_lock_t l[FZB_STEP_LOCKS];
    fzb_step_t w = step_word();
    str_set(t, "STEP ", 32);
    int_text((int32_t)s + 1, t + 5);
    cv_text(6, 2, &FONT_B, t, TRACK_RGB[ui.track]);
    cv_text(90, 2, &FONT_B, fzb_step_on(w) ? "ON" : "OFF", fzb_step_on(w) ? C_WHITE : C_GRAY);
    if (fzb_step_accent(w))
        cv_text(132, 2, &FONT_B, "ACCENT", C_HI);
    for (i = 0; i < 16u; i++) {                              /* its 16-step page */
        uint32_t k = s / 16u * 16u + i;
        if (k < len)
            cell_step(8 + (int32_t)i * 14, 24, 12, 10, pat()->step[ui.track][k], TRACK_RGB[ui.track],
                      fzb_pattern_step_lock_count(pat(), ui.track, k) > 0, k == s);
    }
    n = fzb_pattern_step_locks(pat(), ui.track, s, l, FZB_STEP_LOCKS);
    str_set(t, "STEP LOCKS ", 32);
    int_text((int32_t)n, t + strlen(t));
    str_set(t + strlen(t), "  PATTERN ", 11);
    int_text((int32_t)pat()->nlocks, t + strlen(t));
    str_set(t + strlen(t), "/256", 5);
    cv_text(6, 42, &FONT_T, t, C_GRAY);
    for (i = 0; i < n && i < 12u; i++) {                     /* each lock: parameter and value */
        int32_t x = i % 2u ? 122 : 6, y = 58 + (int32_t)(i / 2u) * 14;
        char v[16];
        snd_text(l[i].param, l[i].value, v);
        cv_text(x, y, &FONT_XS, fzb_sound_info[l[i].param].label, C_GRAY);
        text_right(x + 110, y, &FONT_XS, v, C_LOCK);
    }
    if (n > 12u) {
        str_set(t, "AND ", 32);
        int_text((int32_t)n - 12, t + 4);
        str_set(t + strlen(t), " MORE", 6);
        cv_text(6, 132, &FONT_T, t, C_GRAY);
    }
    if (!n)
        cv_text(6, 62, &FONT_XS, "HOLD A STEP KEY AND TURN AN ENCODER", C_GRAY);
}

static void main_sound(void)
{
    char t[24];
    uint32_t m, k;
    const fzb_sound_t *s = snd();
    cv_text(6, 2, &FONT_M, proj.sound_name[ui.track][0] ? proj.sound_name[ui.track] : "-", TRACK_RGB[ui.track]);
    str_set(t, "ALGO ", 24);
    str_set(t + 5, fzb_algo_label[s->p[FZB_P_ALGO] % FZB_ALGOS], 16);
    cv_text(6, 32, &FONT_XS, t, C_GRAY);
    for (m = 0; m < FZB_MACROS; m++) {
        int32_t y = 56 + (int32_t)m * 22;
        uint32_t used = 0;
        for (k = 0; k < FZB_MACRO_TARGETS; k++)
            used += s->macro[m][k].param < FZB_P_COUNT;
        str_set(t, "MACRO ", 24);
        int_text((int32_t)m + 1, t + 6);
        cv_text(6, y, &FONT_XS, t, C_GRAY);
        bipolar_bar(70, y + 4, 110, 6, (int32_t)s->p[FZB_P_MACRO1 + m] - 64, TRACK_RGB[ui.track]);
        int_text((int32_t)used, t);
        str_set(t + strlen(t), used == 1u ? " TARGET" : " TARGETS", 9);
        text_right(236, y, &FONT_T, t, used ? C_WHITE : C_GRAY);
    }
}

static void main_fm(void)
{
    static const uint8_t LINK[6][2] = {{3, 2}, {2, 1}, {3, 1}, {1, 0}, {2, 0}, {3, 0}};   /* fzb_algo_mod: src, dst */
    char t[24];
    const fzb_sound_t *s = snd();
    uint32_t a = s->p[FZB_P_ALGO] % FZB_ALGOS, k, j, lane = 0, op = ui.page == PG_FM ? ui.sec[PG_FM] % 4u : 9u;
    str_set(t, "ALGO ", 24);
    int_text((int32_t)a + 1, t + 5);
    str_set(t + strlen(t), " ", 2);
    str_set(t + strlen(t), fzb_algo_label[a], 16);
    cv_text(6, 2, &FONT_XS, t, C_GRAY);
    for (j = 0; j < 6u; j++) {                               /* the modulation links, each on its own lane */
        int32_t x0, x1, y;
        if (!fzb_algo_mod[a][j])
            continue;
        x0 = 30 + LINK[j][0] * 58;
        x1 = 30 + LINK[j][1] * 58;
        y = 66 - (int32_t)lane++ * 8;
        cv_rect(x0, y, 1, 80 - y, C_GRAY);
        cv_rect(x1 < x0 ? x1 : x0, y, (x1 < x0 ? x0 - x1 : x1 - x0) + 1, 1, C_GRAY);
        cv_rect(x1 + 4, y, 1, 80 - y, C_GRAY);
        cv_rect(x1 + 2, 76, 5, 2, C_GRAY);                    /* the arrow's head */
    }
    for (k = 0; k < FZB_OPS; k++) {
        int32_t x = 12 + (int32_t)k * 58, lvl = s->p[FZB_P_OP1 + k * FZB_OPF_COUNT + FZB_OPF_LEVEL];
        uint16_t c = k == op ? C_WHITE : C_GRAY;
        char v[16];
        frame(x, 80, 42, 34, c);
        int_text((int32_t)k + 1, t);
        cv_text(x + 4, 82, &FONT_B, t, c);
        cv_rect(x + 4, 108, 34 * lvl / 127, 3, TRACK_RGB[ui.track]);
        snd_text((int)(FZB_P_OP1 + k * FZB_OPF_COUNT + (s->p[FZB_P_OP1 + k * FZB_OPF_COUNT] ? FZB_OPF_FREQ : FZB_OPF_COARSE)),
                 s->p[FZB_P_OP1 + k * FZB_OPF_COUNT + (s->p[FZB_P_OP1 + k * FZB_OPF_COUNT] ? FZB_OPF_FREQ : FZB_OPF_COARSE)],
                 v);
        text_right(x + 40, 92, &FONT_XS, v, C_GRAY);
        if (fzb_algo_car[a][k]) {                            /* a carrier: to the output */
            cv_rect(x + 21, 114, 1, 14, C_HI);
        }
        if (k == 3u && s->p[FZB_P_FEEDBACK])
            cv_text(x + 20, 82, &FONT_T, "FB", C_HI);
    }
    cv_rect(20, 128, 200, 2, C_HI);
    cv_text(6, 132, &FONT_T, "OUT", C_GRAY);
}

static void main_macros(void)
{
    char t[24], v[16];
    uint32_t m = ui.sec[PG_MACROS] % FZB_MACROS, k;
    const fzb_sound_t *s = snd();
    str_set(t, "MACRO ", 24);
    int_text((int32_t)m + 1, t + 6);
    cv_text(6, 2, &FONT_B, t, TRACK_RGB[ui.track]);
    bipolar_bar(100, 8, 130, 6, (int32_t)s->p[FZB_P_MACRO1 + m] - 64, TRACK_RGB[ui.track]);
    for (k = 0; k < FZB_MACRO_TARGETS; k++) {
        int32_t y = 30 + (int32_t)k * 26;
        const fzb_macro_target_t *g = &s->macro[m][k];
        uint16_t c = k == ui.mac_slot ? C_WHITE : C_GRAY;
        if (k == ui.mac_slot)
            cv_rect(0, y - 2, 240, 22, C_LINE);
        str_set(t, "SLOT ", 24);
        int_text((int32_t)k + 1, t + 5);
        cv_text(6, y, &FONT_XS, t, c);
        cv_text(70, y, &FONT_XS, g->param < FZB_P_MACRO1 ? fzb_sound_info[g->param].label : "NONE", c);
        if (g->param < FZB_P_MACRO1) {
            signed_text(g->depth, v);
            text_right(232, y, &FONT_XS, v, C_HI);
        }
    }
}

static void env_curve(int32_t a, int32_t hold, int32_t d, int32_t amt, uint16_t c)   /* 0..127 each; amt 0..127 */
{
    int32_t x0 = 8, yb = 120, top = yb - 96 * amt / 127, xa = x0 + 60 * a / 127, xh = xa + 40 * hold / 127, i;
    int32_t xd = xh + 8 + 150 * d / 127, py = yb;
    cv_rect(x0, yb, 224, 1, C_LINE);
    cv_line(x0, yb, xa, top, c);
    cv_line(xa, top, xh, top, c);
    for (i = xh; i < xd; i += 2) {                           /* an exponential fall */
        float u = (float)(i - xh) / (float)(xd - xh);
        int32_t y = yb - (int32_t)((float)(yb - top) * fm_exp2f(-6.0f * u));
        if (i > xh)
            cv_line(i - 2, py, i, y, c);
        py = y;
    }
}

static void main_env(void)
{
    const fzb_sound_t *s = snd();
    uint32_t sec = ui.sec[PG_ENV] % 8u;
    uint16_t c = TRACK_RGB[ui.track];
    cv_text(6, 2, &FONT_B, SEC_ENV[sec], c);
    switch (sec) {
    case EV_AMP:
        env_curve(s->p[FZB_P_AMP_ATTACK], s->p[FZB_P_AMP_HOLD], s->p[FZB_P_AMP_DECAY], s->p[FZB_P_VOICE_LEVEL], c);
        break;
    case EV_PITCH: {
        int32_t amt = (int32_t)s->p[FZB_P_PENV_AMT] - 64;
        env_curve(0, 0, s->p[FZB_P_PENV_DECAY], (amt < 0 ? -amt : amt) * 2, c);
        cv_text(150, 4, &FONT_XS, amt < 0 ? "DOWNWARD" : "UPWARD", C_GRAY);
        break;
    }
    case EV_NOISE:
        env_curve(s->p[FZB_P_NOISE_ATTACK], 0, s->p[FZB_P_NOISE_DECAY], s->p[FZB_P_NOISE_LEVEL], c);
        break;
    case EV_FILTER: {
        int32_t amt = (int32_t)s->p[FZB_P_FENV_AMT] - 64;
        env_curve(0, 0, s->p[FZB_P_FENV_DECAY], (amt < 0 ? -amt : amt) * 2, c);
        break;
    }
    default: {
        uint32_t b = FZB_P_OP1 + (sec - EV_OP1) * FZB_OPF_COUNT;
        env_curve(s->p[b + FZB_OPF_ATTACK], s->p[b + FZB_OPF_HOLD], s->p[b + FZB_OPF_DECAY], s->p[b + FZB_OPF_LEVEL], c);
        break;
    }
    }
}

static void main_tfx(void)
{
    char t[24];
    const fzb_sound_t *s = snd();
    uint32_t type = s->p[FZB_P_FILTER_TYPE] & 3u, i;
    int32_t cx = 10 + 200 * s->p[FZB_P_CUTOFF] / 127, res = s->p[FZB_P_RESO] / 6, py = 0;
    uint16_t c = TRACK_RGB[ui.track];
    cv_text(6, 2, &FONT_XS, "FILTER", C_GRAY);
    cv_rect(10, 76, 220, 1, C_LINE);
    for (i = 10; i < 230u; i += 2) {                         /* the response, sketched */
        int32_t x = (int32_t)i, d = x - cx, y = 40;
        if (type == 1u && d > 0)
            y += d * 2;
        else if (type == 2u && d < 0)
            y -= d * 2;
        else if (type == 3u)
            y += (d < 0 ? -d : d) * 2;
        if (type && d > -12 && d < 12)
            y -= res * (12 - (d < 0 ? -d : d)) / 12;
        y = y > 76 ? 76 : y;
        if (i > 10u)
            cv_line(x - 2, py, x, y, type ? c : C_GRAY);
        py = y;
    }
    str_set(t, "DRIVE ", 24);
    snd_text(FZB_P_DRIVE_TYPE, s->p[FZB_P_DRIVE_TYPE], t + 6);
    cv_text(6, 86, &FONT_XS, t, C_GRAY);
    hbar(110, 92, 120, 6, s->p[FZB_P_DRIVE], 127, c);
    cv_text(6, 106, &FONT_XS, "DELAY", C_GRAY);
    hbar(110, 112, 120, 6, s->p[FZB_P_DELAY_SEND], 127, c);
    cv_text(6, 124, &FONT_XS, "REVERB", C_GRAY);
    hbar(110, 130, 120, 6, s->p[FZB_P_REVERB_SEND], 127, c);
}

static void main_mix(void)
{
    uint32_t t;
    for (t = 0; t < FZB_TRACKS; t++) {
        int32_t x = 6 + (int32_t)t * 29, lvl = proj.kit[t].p[FZB_P_LEVEL], pan = proj.kit[t].p[FZB_P_PAN];
        int muted = proj.mutes >> t & 1u;
        uint16_t c = muted ? C_DIM : TRACK_RGB[t];
        char n[4];
        if (t == ui.track)
            frame(x - 2, 0, 27, 144, C_GRAY);
        cv_rect(x + 8, 10, 8, 4, fzb_track_active(&eng, (int)t) ? c : C_LINE);
        cv_rect(x + 9, 20, 6, 90, C_LINE);
        cv_rect(x + 9, 20 + 90 - 90 * lvl / 127, 6, 90 * lvl / 127, c);
        cv_rect(x + 2, 116, 20, 3, C_LINE);
        cv_rect(x + 2 + 18 * pan / 127, 114, 3, 7, C_WHITE);
        int_text((int32_t)t + 1, n);
        cv_text(x + 8, 124, &FONT_XS, muted ? "M" : (seq.solos >> t & 1u) ? "S" : n, muted ? C_GRAY : C_WHITE);
    }
}

static void main_mfx(void)
{
    static const char *const NAME[4] = {"DELAY", "REVERB", "COMP", "CRUSH"};
    static const uint8_t SHOW[4][3] = {{FZB_M_DLY_FEEDBACK, FZB_M_DLY_LEVEL, 0xFF},
                                       {FZB_M_REV_SIZE, FZB_M_REV_LEVEL, 0xFF},
                                       {FZB_M_COMP_AMOUNT, FZB_M_COMP_MAKEUP, 0xFF},
                                       {FZB_M_CRUSH_BITS, FZB_M_CRUSH_MIX, 0xFF}};
    char t[24];
    uint32_t k, j, sec = ui.sec[PG_MFX] % 4u;
    float gr = fzb_comp_gr_db(&eng);
    for (k = 0; k < 4u; k++) {
        int32_t y = 4 + (int32_t)k * 26;
        uint16_t c = k == sec ? C_WHITE : C_GRAY;
        if (k == sec)
            cv_rect(0, y - 3, 240, 24, C_LINE);
        cv_text(6, y, &FONT_XS, NAME[k], c);
        for (j = 0; j < 2u; j++) {
            uint32_t m = SHOW[k][j];
            cv_text(70 + (int32_t)j * 84, y, &FONT_T, fzb_master_info[m].label, C_GRAY);
            int_text(proj.master.p[m], t);
            text_right(146 + (int32_t)j * 84, y, &FONT_XS, t, c);
        }
    }
    cv_text(6, 112, &FONT_T, "GAIN REDUCTION", C_GRAY);
    hbar(6, 126, 228, 8, (int32_t)(gr * 10.0f), 200, C_LOCK);
    fixed_text((int32_t)(gr * 100.0f), t);
    t[strlen(t) - 1u] = 0;
    str_set(t + strlen(t), " dB", 4);
    text_right(234, 110, &FONT_XS, t, C_HI);
}

static void main_song(void)
{
    char t[32];
    int32_t r, first = ui.song_row > 3u ? (int32_t)ui.song_row - 3 : 0;
    str_set(t, "LENGTH ", 32);
    int_text(proj.song_len, t + 7);
    str_set(t + strlen(t), proj.song_loop ? "  LOOP ON" : "  LOOP OFF", 12);
    cv_text(6, 2, &FONT_T, t, C_GRAY);
    cv_text(170, 2, &FONT_T, ui.play_song ? "PLAY SONG" : "PLAY PATTERN", C_HI);
    for (r = first; r < first + 7 && r < (int32_t)FZB_SONG_ROWS; r++) {
        int32_t y = 18 + (r - first) * 18;
        int in = r < proj.song_len;
        uint16_t c = r == ui.song_row ? C_WHITE : in ? C_AMB : C_GRAY;   /* rows in the song brighter */
        if (r == ui.song_row)
            cv_rect(0, y - 2, 240, 17, C_LINE);
        if (seq.playing && seq.song_mode && r == seq.song_row)
            cv_rect(2, y + 2, 6, 8, C_HI);
        int_text(r + 1, t);
        cv_text(12, y, &FONT_XS, t, c);
        str_set(t, "PATTERN ", 32);
        int_text(proj.song[r].pattern + 1, t + 8);
        cv_text(50, y, &FONT_XS, t, c);
        str_set(t, "x", 32);
        int_text(proj.song[r].repeats, t + 1);
        cv_text(170, y, &FONT_XS, t, c);
    }
}

static void main_project(void)
{
    char t[32];
    int32_t a, x, first = ui.action > 1u ? (int32_t)ui.action - 1 : 0;
    static const char *const CLIP[4] = {"EMPTY", "PATTERN", "TRACK", "SOUND"};
    cv_text(6, 2, &FONT_M, proj.name[0] ? proj.name : "UNTITLED", C_WHITE);
    x = 6;                                                   /* the name's letter under change */
    {
        char pre[FZB_NAME_LEN];
        uint32_t i;
        for (i = 0; i < ui.name_pos && i < FZB_NAME_LEN - 1u; i++)
            pre[i] = proj.name[i] ? proj.name[i] : ' ';
        pre[i] = 0;
        x += text_w(&FONT_M, pre);
        cv_rect(x, 28, 12, 2, C_HI);
    }
    str_set(t, "SLOT ", 32);
    int_text(dt.slot + 1, t + 5);
    str_set(t + strlen(t), dt.dirty ? "  UNSAVED" : "  SAVED", 10);
    cv_text(6, 34, &FONT_T, t, dt.dirty ? C_LOCK : C_GRAY);
    str_set(t, "CLIPBOARD ", 32);
    str_set(t + 10, CLIP[clip.kind & 3u], 10);
    text_right(236, 34, &FONT_T, t, C_GRAY);
    for (a = first; a < first + 4 && a < NPA; a++) {
        int32_t y = 54 + (a - first) * 18;
        uint16_t c = a == ui.action ? C_WHITE : C_GRAY;
        if (a == ui.action)
            cv_rect(0, y - 2, 240, 16, C_LINE);
        cv_text(12, y, &FONT_XS, PA_NAME[a], c);
        if (a == ui.action && (a == PA_SAVE_AS || a == PA_LOAD)) {
            str_set(t, "SLOT ", 32);
            int_text(ui.target + 1, t + 5);
            text_right(232, y, &FONT_XS, t, C_HI);
        } else if (a == ui.action && (a == PA_KIT || a == PA_DEMO) && fzb_kit(ui.target)) {
            text_right(232, y, &FONT_XS, fzb_kit(ui.target)->name, C_HI);
        }
    }
    cv_text(6, 128, &FONT_T, ui.confirm != NPA ? "PRESS SAVE AGAIN TO CONFIRM" : "PRESS SAVE TO DO IT",
            ui.confirm != NPA ? C_WARN : C_GRAY);
}

static void main_settings(void)                             /* the groups on the left, the chosen one's settings */
{
    uint32_t g, e, sec = ui.sec[PG_SETTINGS] % 5u;
    const fld_t *fs = PF_SETTINGS_F[sec];
    int32_t y = 8;
    for (g = 0; g < 5u; g++) {
        int32_t gy = 6 + (int32_t)g * 26;
        if (g == sec)
            cv_rect(0, gy - 4, 84, 22, C_LINE);
        cv_text(6, gy, &FONT_XS, SEC_SET[g], g == sec ? C_WHITE : C_GRAY);
    }
    cv_rect(88, 0, 1, 140, C_LINE);
    for (e = EN_ALGO; e < NE; e++) {
        char l[16], v[16];
        if (fs[e].k == F_NONE)
            continue;
        fv_label(fs[e], l);
        fv_text(fs[e], fv_get(fs[e]), v);
        cv_text(96, y, &FONT_XS, l, C_GRAY);
        text_right(234, y, &FONT_XS, v, C_WHITE);
        y += 24;
    }
}

static void draw_main_into(void)
{
    switch (ui.page) {
    case PG_PATTERN: main_pattern(); break;
    case PG_STEP: main_step(); break;
    case PG_SOUND: main_sound(); break;
    case PG_FM: main_fm(); break;
    case PG_MACROS: main_macros(); break;
    case PG_ENV: main_env(); break;
    case PG_TFX: main_tfx(); break;
    case PG_MIX: main_mix(); break;
    case PG_MFX: main_mfx(); break;
    case PG_SONG: main_song(); break;
    case PG_PROJECT: main_project(); break;
    default: main_settings(); break;
    }
}

static void draw_main(void)                                 /* three strips of 48 rows through one canvas */
{
    int32_t s;
    for (s = 0; s < MAIN_H / STRIP; s++) {
        cv_begin(240, STRIP, C_BLACK);
        cv_oy = -s * STRIP;                                  /* (the page draws in main-area rows 0 to 143) */
        cv_y0 = 0;
        cv_y1 = STRIP;
        draw_main_into();
        cv_oy = 0;
        cv_blit(0, (uint32_t)(MAIN_Y + s * STRIP));
    }
}

static void draw(int all)
{
    uint32_t sig[NREG], r;
    sig[R_HEAD] = head_sig();
    sig[R_MAIN] = main_sig();
    sig[R_ENC1] = enc_sig(0);
    sig[R_ENC2] = enc_sig(1);
    for (r = 0; r < NREG; r++) {
        if (!all && sig[r] == ui.sig[r])
            continue;
        ui.sig[r] = sig[r];
        if (r == R_HEAD)
            draw_head();
        else if (r == R_MAIN)
            draw_main();
        else
            draw_enc(r - R_ENC1);
    }
}
