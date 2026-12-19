/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's UI, part 1: the pages and what each of the seven encoders edits on them (a field), with each field's
 * value, range, label and text. Part of app.c's unity build (docs/UI.md describes the pages). */

enum { PG_PATTERN, PG_STEP, PG_SOUND, PG_FM, PG_MACROS, PG_ENV, PG_TFX, PG_MIX, PG_MFX, PG_SONG, PG_PROJECT, PG_SETTINGS,
       NPAGES };
/* field kinds */
enum { F_NONE, F_SEC, F_SND, F_PITCH, F_MST, F_DLYT, F_PAT, F_STP, F_MAC, F_SNG, F_PRJ, F_SET, F_TRK, F_MUTE, F_SOUND };
enum { PT_PATTERN, PT_TEMPO, PT_SWING, PT_LENGTH, PT_TLEN, PT_TSWING, PT_ACCENT };
enum { SP_STEP, SP_COND, SP_PROB, SP_VEL, SP_MICRO, SP_RAT, SP_RATE };
enum { MC_SLOT, MC_TARGET, MC_DEPTH };
enum { SG_ROW, SG_PATTERN, SG_REPEATS, SG_LENGTH, SG_LOOP, SG_PLAY };
enum { PJ_ACTION, PJ_TARGET, PJ_POS, PJ_CHAR };
enum { SE_CHANNEL, SE_CLOCKIN, SE_CLOCKOUT, SE_NOTESOUT, SE_VELOCITY, SE_QUANTISE, SE_BRIGHT, SE_AUTOSAVE, SE_USBFULL,
       SE_NOTE1 };
/* the PROJECT page's actions: SAVE runs the one chosen */
enum { PA_SAVE, PA_SAVE_AS, PA_LOAD, PA_NEW, PA_KIT, PA_DEMO, PA_REVERT, PA_COPY_PTN, PA_PASTE_PTN, PA_CLEAR_PTN,
       PA_COPY_TRK, PA_PASTE_TRK, PA_CLEAR_TRK, PA_COPY_SND, PA_PASTE_SND, NPA };
static const char *const PA_NAME[NPA] = {
    "SAVE", "SAVE AS", "LOAD", "NEW", "LOAD KIT", "LOAD DEMO", "REVERT", "COPY PATTERN", "PASTE PATTERN",
    "CLEAR PATTERN", "COPY TRACK", "PASTE TRACK", "CLEAR TRACK", "COPY SOUND", "PASTE SOUND",
};

typedef struct {
    uint8_t k, i;                  /* kind (F_*), and which one */
} fld_t;

/* what a page's main area shows that moves without an edit: redrawn when it changes */
#define PF_PLAYHEAD 1u
#define PF_ACTIVE 2u
#define PF_METER 4u

typedef struct {
    const char *name;              /* the screen's title, and what the screen reader says */
    const char *sec_label;         /* what SELECT picks when the page has sections */
    uint8_t nsec;
    const char *const *sec;
    const fld_t (*f)[NE];          /* f[section][encoder] */
    uint8_t flags;
} page_t;

#define FN {F_NONE, 0}
#define FS {F_SEC, 0}
#define SND(p) {F_SND, (uint8_t)(p)}
#define OPF(k, f) {F_SND, (uint8_t)(FZB_P_OP1 + (k) * FZB_OPF_COUNT + (f))}
#define MST(m) {F_MST, (uint8_t)(m)}

static const fld_t PF_PATTERN_F[1][NE] = {{{F_PAT, PT_PATTERN}, {F_PAT, PT_TEMPO}, {F_PAT, PT_SWING}, {F_PAT, PT_LENGTH},
                                           {F_PAT, PT_TLEN}, {F_PAT, PT_TSWING}, {F_PAT, PT_ACCENT}}};
static const fld_t PF_STEP_F[1][NE] = {{{F_STP, SP_STEP}, {F_STP, SP_COND}, {F_STP, SP_PROB}, {F_STP, SP_VEL},
                                        {F_STP, SP_MICRO}, {F_STP, SP_RAT}, {F_STP, SP_RATE}}};
static const fld_t PF_SOUND_F[1][NE] = {{SND(FZB_P_TUNE), SND(FZB_P_ALGO), {F_SOUND, 0}, SND(FZB_P_MACRO1),
                                         SND(FZB_P_MACRO2), SND(FZB_P_MACRO3), SND(FZB_P_MACRO4)}};
#define FMSEC(k) {FS, SND(FZB_P_ALGO), SND(FZB_P_FEEDBACK), OPF(k, FZB_OPF_MODE), {F_PITCH, k}, OPF(k, FZB_OPF_FINE), \
                  OPF(k, FZB_OPF_LEVEL)}
static const fld_t PF_FM_F[4][NE] = {FMSEC(0), FMSEC(1), FMSEC(2), FMSEC(3)};
static const char *const SEC_OP[4] = {"OP1", "OP2", "OP3", "OP4"};
#define MACSEC(m) {FS, {F_MAC, MC_SLOT}, {F_MAC, MC_TARGET}, {F_MAC, MC_DEPTH}, SND(FZB_P_MACRO1 + (m)), FN, FN}
static const fld_t PF_MACROS_F[4][NE] = {MACSEC(0), MACSEC(1), MACSEC(2), MACSEC(3)};
static const char *const SEC_MACRO[4] = {"MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4"};
#define OPENV(k) {FS, OPF(k, FZB_OPF_ATTACK), OPF(k, FZB_OPF_HOLD), OPF(k, FZB_OPF_DECAY), OPF(k, FZB_OPF_LEVEL), \
                  OPF(k, FZB_OPF_VEL), FN}
static const fld_t PF_ENV_F[8][NE] = {
    {FS, SND(FZB_P_AMP_ATTACK), SND(FZB_P_AMP_HOLD), SND(FZB_P_AMP_DECAY), SND(FZB_P_VOICE_LEVEL), SND(FZB_P_VEL_SENS), FN},
    {FS, SND(FZB_P_PENV_AMT), SND(FZB_P_PENV_DECAY), SND(FZB_P_TUNE), SND(FZB_P_FINE), FN, FN},
    {FS, SND(FZB_P_NOISE_LEVEL), SND(FZB_P_NOISE_COLOUR), SND(FZB_P_NOISE_ATTACK), SND(FZB_P_NOISE_DECAY), FN, FN},
    {FS, SND(FZB_P_FENV_AMT), SND(FZB_P_FENV_DECAY), SND(FZB_P_CUTOFF), SND(FZB_P_RESO), SND(FZB_P_FILTER_TYPE), FN},
    OPENV(0), OPENV(1), OPENV(2), OPENV(3),
};
enum { EV_AMP, EV_PITCH, EV_NOISE, EV_FILTER, EV_OP1 };
static const char *const SEC_ENV[8] = {"AMP", "PITCH", "NOISE", "FILTER", "OP1", "OP2", "OP3", "OP4"};
static const fld_t PF_TFX_F[1][NE] = {{SND(FZB_P_FILTER_TYPE), SND(FZB_P_CUTOFF), SND(FZB_P_RESO), SND(FZB_P_DRIVE_TYPE),
                                       SND(FZB_P_DRIVE), SND(FZB_P_DELAY_SEND), SND(FZB_P_REVERB_SEND)}};
static const fld_t PF_MIX_F[1][NE] = {{{F_TRK, 0}, SND(FZB_P_LEVEL), SND(FZB_P_PAN), SND(FZB_P_DELAY_SEND),
                                       SND(FZB_P_REVERB_SEND), SND(FZB_P_CHOKE), {F_MUTE, 0}}};
static const fld_t PF_MFX_F[4][NE] = {
    {FS, MST(FZB_M_DLY_SYNC), {F_DLYT, 0}, MST(FZB_M_DLY_FEEDBACK), MST(FZB_M_DLY_TONE), MST(FZB_M_DLY_PINGPONG),
     MST(FZB_M_DLY_LEVEL)},
    {FS, MST(FZB_M_REV_SIZE), MST(FZB_M_REV_DAMP), MST(FZB_M_REV_PREDELAY), MST(FZB_M_REV_LEVEL), FN, FN},
    {FS, MST(FZB_M_COMP_AMOUNT), MST(FZB_M_COMP_ATTACK), MST(FZB_M_COMP_RELEASE), MST(FZB_M_COMP_MAKEUP), FN, FN},
    {FS, MST(FZB_M_CRUSH_RATE), MST(FZB_M_CRUSH_BITS), MST(FZB_M_CRUSH_MIX), FN, FN, FN},
};
static const char *const SEC_MFX[4] = {"DELAY", "REVERB", "COMPRESSOR", "BITCRUSH"};
static const fld_t PF_SONG_F[1][NE] = {{{F_SNG, SG_ROW}, {F_SNG, SG_PATTERN}, {F_SNG, SG_REPEATS}, {F_SNG, SG_LENGTH},
                                        {F_SNG, SG_LOOP}, {F_SNG, SG_PLAY}, FN}};
static const fld_t PF_PROJECT_F[1][NE] = {{{F_PRJ, PJ_ACTION}, {F_PRJ, PJ_TARGET}, FN, {F_PRJ, PJ_POS},
                                           {F_PRJ, PJ_CHAR}, FN, FN}};
#define SET(k) {F_SET, (uint8_t)(k)}
static const fld_t PF_SETTINGS_F[5][NE] = {
    {FS, SET(SE_CHANNEL), SET(SE_CLOCKIN), SET(SE_CLOCKOUT), SET(SE_NOTESOUT), FN, FN},
    {FS, SET(SE_VELOCITY), SET(SE_QUANTISE), FN, FN, FN, FN},
    {FS, FN, FN, SET(SE_NOTE1), SET(SE_NOTE1 + 1), SET(SE_NOTE1 + 2), SET(SE_NOTE1 + 3)},
    {FS, FN, FN, SET(SE_NOTE1 + 4), SET(SE_NOTE1 + 5), SET(SE_NOTE1 + 6), SET(SE_NOTE1 + 7)},
    {FS, SET(SE_BRIGHT), SET(SE_AUTOSAVE), SET(SE_USBFULL), FN, FN, FN},
};
static const char *const SEC_SET[5] = {"MIDI", "KEYS", "NOTES 1-4", "NOTES 5-8", "DEVICE"};

static const page_t PAGES[NPAGES] = {
    {"PATTERN", "", 1, 0, PF_PATTERN_F, PF_PLAYHEAD},
    {"STEP", "", 1, 0, PF_STEP_F, PF_PLAYHEAD},
    {"SOUND", "", 1, 0, PF_SOUND_F, 0},
    {"FM", "OPERATOR", 4, SEC_OP, PF_FM_F, 0},
    {"MACROS", "MACRO", 4, SEC_MACRO, PF_MACROS_F, 0},
    {"ENVELOPES", "ENVELOPE", 8, SEC_ENV, PF_ENV_F, 0},
    {"TRACK FX", "", 1, 0, PF_TFX_F, 0},
    {"MIX", "", 1, 0, PF_MIX_F, PF_ACTIVE},
    {"MASTER FX", "EFFECT", 4, SEC_MFX, PF_MFX_F, PF_METER},
    {"SONG", "", 1, 0, PF_SONG_F, PF_PLAYHEAD},
    {"PROJECT", "", 1, 0, PF_PROJECT_F, 0},
    {"SETTINGS", "GROUP", 5, SEC_SET, PF_SETTINGS_F, 0},
};

/* the sound library that PRESET browses: the plain INIT sound, then each kit's eight, the Init kit's first */
#define NLIB (1u + fzb_kit_count() * FZB_TRACKS)
static void lib_sound(uint32_t i, fzb_sound_t *s, char name[FZB_SOUND_NAME_LEN])
{
    if (i == 0u) {
        fzb_sound_init(s);
        memset(name, 0, FZB_SOUND_NAME_LEN);
        memcpy(name, "INIT", 4);
    } else {
        fzb_kit_sound((i - 1u) / FZB_TRACKS, (i - 1u) % FZB_TRACKS, s, name);
    }
}

/* the clipboard: a pattern (or the pattern a track came from), or a sound */
enum { CLIP_NONE, CLIP_PATTERN, CLIP_TRACK, CLIP_SOUND };
static struct {
    fzb_pattern_t pat;
    fzb_sound_t snd;
    char snd_name[FZB_SOUND_NAME_LEN];
    uint8_t kind, track;
} clip PLAT_POOL;

/* the UI's state */
#define NONE8 0xFFu
static struct {
    uint8_t page, sec[NPAGES], back[NPAGES];   /* back: the page a button showed last (EDIT, FX, GLO cycle) */
    uint8_t track, spage, step;    /* selected track, 16-step page (0 to 3), the step in focus (0 to 63) */
    uint8_t keys_mode, rec, play_song, mac_slot, song_row, action, target, name_pos;
    uint8_t lib[FZB_TRACKS];       /* the library entry each track loaded last (NONE8: none) */
    int8_t held;                   /* the step key held (0 to 15), -1 none */
    uint8_t held_edit;             /* a lock was set while it was held */
    uint8_t held_turned_on;        /* pressing it turned the step on */
    uint8_t seq_n, seq_chain[FZB_PATTERNS], seq_used;
    uint8_t confirm;               /* the action waiting for a second SAVE (NPA: none) */
    uint32_t confirm_at;
    uint32_t keys, buttons;
    uint32_t enc_t[NE];
    uint8_t enc_acc[NE];
    char msg[2][24];
    uint32_t msg_until;
    uint8_t msg_warn;
    uint32_t sig[4];               /* the screen's regions as last drawn */
    uint8_t lights_sig_ok;
    uint32_t lights_sig, lit_keys, lit_buttons;   /* the bright ones, as last set */
} ui;

/* the target the chosen action takes: a slot (SAVE AS, LOAD), a kit (LOAD KIT, the Init kit first) or a demo (each
 * factory kit has one) */
static int32_t target_lo(void) { return ui.action == PA_DEMO ? 1 : 0; }
static int32_t target_hi(void)
{
    return ui.action == PA_KIT || ui.action == PA_DEMO ? (int32_t)fzb_kit_count() - 1 : (int32_t)FZB_SLOTS - 1;
}

static uint32_t cur_pattern(void) { return seq.cur % FZB_PATTERNS; }
static fzb_pattern_t *pat(void) { return &proj.pattern[cur_pattern()]; }
static fzb_sound_t *snd(void) { return &proj.kit[ui.track % FZB_TRACKS]; }
static const fld_t *fields(void) { return PAGES[ui.page].f[ui.sec[ui.page] % PAGES[ui.page].nsec]; }

static void sound_to_engine(uint32_t t)
{
    uint32_t f = plat_lock();
    eng.sound[t] = proj.kit[t];
    fzb_sound_changed(&eng, (int)t);
    plat_unlock(f);
}

static void master_to_engine(void)
{
    uint32_t f = plat_lock();
    eng.master = proj.master;
    fzb_set_tempo(&eng, (float)proj.tempo10 * 0.1f);       /* (and the master's generation) */
    plat_unlock(f);
}

/* the sound parameter a field edits (for step locks), or -1 */
static int fv_param(fld_t f)
{
    if (f.k == F_SND)
        return f.i;
    if (f.k == F_PITCH) {
        uint32_t base = FZB_P_OP1 + (uint32_t)f.i * FZB_OPF_COUNT;
        return (int)(base + (snd()->p[base + FZB_OPF_MODE] ? FZB_OPF_FREQ : FZB_OPF_COARSE));
    }
    return -1;
}

static uint32_t step_word(void) { return pat()->step[ui.track][ui.step % FZB_STEPS]; }
static void step_put(fzb_step_t s)
{
    pat()->step[ui.track][ui.step % FZB_STEPS] = s;
    data_touch();
}

static int32_t fv_get(fld_t f)
{
    fzb_step_t s;
    int p = fv_param(f);
    if (p >= 0)
        return snd()->p[p];
    switch (f.k) {
    case F_SEC:
        return ui.sec[ui.page];
    case F_MST:
        return proj.master.p[f.i];
    case F_DLYT:
        return proj.master.p[proj.master.p[FZB_M_DLY_SYNC] ? FZB_M_DLY_DIV : FZB_M_DLY_TIME];
    case F_PAT:
        switch (f.i) {
        case PT_PATTERN: return (int32_t)cur_pattern();
        case PT_TEMPO: return proj.tempo10;
        case PT_SWING: return proj.swing;
        case PT_LENGTH: return pat()->length;
        case PT_TLEN: return pat()->track_len[ui.track];
        case PT_TSWING: return pat()->track_swing[ui.track] ? pat()->track_swing[ui.track] : 49;
        default: return proj.accent;
        }
    case F_STP:
        s = step_word();
        switch (f.i) {
        case SP_STEP: return ui.step;
        case SP_COND: return (int32_t)fzb_step_cond(s);
        case SP_PROB: return (int32_t)fzb_step_prob(s);
        case SP_VEL: return (int32_t)fzb_step_vel(s);
        case SP_MICRO: return fzb_step_micro(s);
        case SP_RAT: return (int32_t)fzb_step_ratchets(s);
        default: return (int32_t)fzb_step_rate(s);
        }
    case F_MAC: {
        const fzb_macro_target_t *m = &snd()->macro[ui.sec[ui.page] % FZB_MACROS][ui.mac_slot % FZB_MACRO_TARGETS];
        if (f.i == MC_SLOT)
            return ui.mac_slot;
        if (f.i == MC_TARGET)
            return m->param < FZB_P_MACRO1 ? m->param : -1;
        return m->depth;
    }
    case F_SNG:
        switch (f.i) {
        case SG_ROW: return ui.song_row;
        case SG_PATTERN: return proj.song[ui.song_row % FZB_SONG_ROWS].pattern;
        case SG_REPEATS: return proj.song[ui.song_row % FZB_SONG_ROWS].repeats;
        case SG_LENGTH: return proj.song_len;
        case SG_LOOP: return proj.song_loop;
        default: return ui.play_song;
        }
    case F_PRJ:
        switch (f.i) {
        case PJ_ACTION: return ui.action;
        case PJ_TARGET: return ui.target;
        case PJ_POS: return ui.name_pos;
        default: {
            static const char CS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
            char c = proj.name[ui.name_pos % (FZB_NAME_LEN - 1u)];
            const char *q = c ? strchr(CS, c) : 0;
            return q ? (int32_t)(q - CS) : 0;
        }
        }
    case F_SET:
        switch (f.i) {
        case SE_CHANNEL: return set.midi_ch;
        case SE_CLOCKIN: return set.clock_in;
        case SE_CLOCKOUT: return set.clock_out;
        case SE_NOTESOUT: return set.notes_out;
        case SE_VELOCITY: return set.velocity;
        case SE_QUANTISE: return set.quantise;
        case SE_BRIGHT: return set.bright;
        case SE_AUTOSAVE: return set.autosave;
        case SE_USBFULL: return set.usb_full;
        default: return set.note[(f.i - SE_NOTE1) % FZB_TRACKS];
        }
    case F_TRK:
        return ui.track;
    case F_MUTE:
        return proj.mutes >> ui.track & 1u;
    case F_SOUND:
        return ui.lib[ui.track] == NONE8 ? -1 : ui.lib[ui.track];
    default:
        return 0;
    }
}

static void fv_range(fld_t f, int32_t *lo, int32_t *hi)
{
    int p = fv_param(f);
    *lo = 0;
    *hi = 0;
    if (p >= 0) {
        *lo = fzb_sound_info[p].lo;
        *hi = fzb_sound_info[p].hi;
        return;
    }
    switch (f.k) {
    case F_SEC: *hi = PAGES[ui.page].nsec - 1; break;
    case F_MST: *lo = fzb_master_info[f.i].lo; *hi = fzb_master_info[f.i].hi; break;
    case F_DLYT: *hi = proj.master.p[FZB_M_DLY_SYNC] ? 15 : 127; break;
    case F_PAT: {
        static const int16_t LO[] = {0, 300, 50, 1, 0, 49, 0}, HI[] = {15, 3000, 75, 64, 64, 75, 127};
        *lo = LO[f.i];
        *hi = HI[f.i];
        break;
    }
    case F_STP: {
        static const int8_t LO[] = {0, 0, 0, 1, -11, 1, 0}, HI[] = {63, FZB_CONDS - 1, 100, 127, 11, 4, 4};
        *lo = LO[f.i];
        *hi = f.i == SP_STEP ? (int32_t)fzb_pattern_track_len(pat(), ui.track) - 1 : HI[f.i];
        break;
    }
    case F_MAC:
        if (f.i == MC_SLOT)
            *hi = FZB_MACRO_TARGETS - 1;
        else if (f.i == MC_TARGET)
            *lo = -1, *hi = FZB_P_MACRO1 - 1;
        else
            *lo = -64, *hi = 63;
        break;
    case F_SNG: {
        static const int8_t LO[] = {0, 0, 1, 0, 0, 0}, HI[] = {FZB_SONG_ROWS - 1, 15, 16, FZB_SONG_ROWS, 1, 1};
        *lo = LO[f.i];
        *hi = HI[f.i];
        break;
    }
    case F_PRJ: {
        static const int8_t HI[] = {NPA - 1, FZB_SLOTS - 1, FZB_NAME_LEN - 2, 37};
        *hi = HI[f.i];
        if (f.i == PJ_TARGET)
            *lo = target_lo(), *hi = target_hi();
        break;
    }
    case F_SET: {
        static const int8_t LO[] = {1, 0, 0, 0, 0, 0, 1, 0, 0}, HI[] = {16, CLK_N - 1, 1, 1, VEL_N - 1, 1, 4, 1, 1};
        if (f.i >= SE_NOTE1)
            *hi = 127;
        else
            *lo = LO[f.i], *hi = HI[f.i];
        break;
    }
    case F_TRK: *hi = FZB_TRACKS - 1; break;
    case F_MUTE: *hi = 1; break;
    case F_SOUND: *lo = 0; *hi = (int32_t)NLIB - 1; break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------- labels --- */
static void str_set(char *d, const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; i + 1u < max && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    uint32_t u = (uint32_t)(v < 0 ? -v : v), n = 0;
    if (v < 0)
        *b++ = '-';
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11u);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void signed_text(int32_t v, char *b)                 /* +5, -12, 0 */
{
    if (v > 0)
        *b++ = '+';
    int_text(v, b);
}

static void fixed_text(int32_t v100, char *b)               /* 141 -> "1.41" */
{
    char t[12];
    int_text(v100 / 100, b);
    b += strlen(b);
    *b++ = '.';
    int_text(100 + v100 % 100, t);
    b[0] = t[1];
    b[1] = t[2];
    b[2] = 0;
}

static void note_text(int32_t n, char *b)                   /* MIDI note: 60 = C4 */
{
    static const char *const NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    str_set(b, NAME[n % 12], 4);
    int_text(n / 12 - 1, b + strlen(b));
}

static void fv_label(fld_t f, char *b)
{
    static const char *const PAT[] = {"PATTERN", "TEMPO", "SWING", "LENGTH", "TRK LEN", "TRK SWING", "ACCENT"};
    static const char *const STP[] = {"STEP", "CONDITION", "CHANCE", "VELOCITY", "TIMING", "RATCHETS", "RATE"};
    static const char *const MAC[] = {"SLOT", "TARGET", "DEPTH"};
    static const char *const SNG[] = {"ROW", "PATTERN", "REPEATS", "LENGTH", "LOOP", "PLAY"};
    static const char *const PRJ[] = {"ACTION", "SLOT", "POSITION", "LETTER"};
    static const char *const SETL[] = {"CHANNEL", "CLOCK IN", "CLOCK OUT", "NOTES OUT", "VELOCITY", "QUANTISE",
                                       "BRIGHTNESS", "AUTOSAVE", "USB AUDIO"};
    int p = fv_param(f);
    b[0] = 0;
    if (f.k == F_PITCH) {
        str_set(b, snd()->p[FZB_P_OP1 + f.i * FZB_OPF_COUNT + FZB_OPF_MODE] ? "FREQ" : "RATIO", 12);
        return;
    }
    if (p >= 0) {
        const char *l = fzb_sound_info[p].label;
        if (p >= FZB_P_OP1 && p < FZB_P_FILTER_TYPE)
            l += 4;                                         /* "OP1 LVL" -> "LVL": the section names the operator */
        str_set(b, l, 12);
        return;
    }
    switch (f.k) {
    case F_SEC: str_set(b, PAGES[ui.page].sec_label, 12); break;
    case F_MST: str_set(b, fzb_master_info[f.i].label, 12); break;
    case F_DLYT: str_set(b, proj.master.p[FZB_M_DLY_SYNC] ? "DIV" : "TIME", 12); break;
    case F_PAT: str_set(b, PAT[f.i], 12); break;
    case F_STP: str_set(b, STP[f.i], 12); break;
    case F_MAC: str_set(b, MAC[f.i], 12); break;
    case F_SNG: str_set(b, SNG[f.i], 12); break;
    case F_PRJ:
        str_set(b, f.i == PJ_TARGET && ui.action == PA_KIT ? "KIT" : f.i == PJ_TARGET && ui.action == PA_DEMO ? "DEMO"
                   : PRJ[f.i & 3], 12);
        break;
    case F_SET:
        if (f.i >= SE_NOTE1) {
            str_set(b, "TRACK ", 12);
            int_text(f.i - SE_NOTE1 + 1, b + 6);
        } else {
            str_set(b, SETL[f.i], 12);
        }
        break;
    case F_TRK: str_set(b, "TRACK", 12); break;
    case F_MUTE: str_set(b, "MUTE", 12); break;
    case F_SOUND: str_set(b, "SOUND", 12); break;
    default: break;
    }
}

static void snd_text(int p, int32_t v, char *b)
{
    static const char *const FILT[4] = {"OFF", "LP", "HP", "BP"};
    static const char *const DRV[4] = {"SOFT", "HARD", "FOLD", "DECIMATE"};
    int op_field = p >= FZB_P_OP1 && p < FZB_P_FILTER_TYPE ? (p - FZB_P_OP1) % FZB_OPF_COUNT : -1;
    if (p == FZB_P_ALGO)
        str_set(b, fzb_algo_label[v % FZB_ALGOS], 12);
    else if (p == FZB_P_TUNE)
        note_text(v, b);
    else if (p == FZB_P_FILTER_TYPE)
        str_set(b, FILT[v & 3], 12);
    else if (p == FZB_P_DRIVE_TYPE)
        str_set(b, DRV[v & 3], 12);
    else if (p == FZB_P_PAN) {
        if (v == 64)
            str_set(b, "CENTRE", 12);
        else {
            str_set(b, v < 64 ? "LEFT " : "RIGHT ", 12);
            int_text(v < 64 ? 64 - v : v - 64, b + strlen(b));
        }
    } else if (p == FZB_P_CHOKE) {
        if (v)
            int_text(v, b);
        else
            str_set(b, "OFF", 12);
    } else if (p == FZB_P_NOISE_COLOUR) {
        str_set(b, v < 64 ? "LP " : "HP ", 12);
        int_text(v < 64 ? v : v - 64, b + 3);
    } else if (p == FZB_P_FINE || p == FZB_P_PENV_AMT || p == FZB_P_FENV_AMT || p >= FZB_P_MACRO1 ||
               op_field == FZB_OPF_FINE) {
        signed_text(v - 64, b);
    } else if (op_field == FZB_OPF_MODE) {
        str_set(b, v ? "FIXED" : "RATIO", 12);
    } else if (op_field == FZB_OPF_COARSE) {
        fixed_text((int32_t)(fzb_ratio_table[v & 31] * 100.0f + 0.5f), b);
    } else if (op_field == FZB_OPF_FREQ) {
        float hz = 20.0f * fm_exp2f((float)v / 127.0f * 9.64385619f);   /* (voice_fm4.c's) */
        if (hz < 1000.0f) {
            int_text((int32_t)(hz + 0.5f), b);
            str_set(b + strlen(b), " Hz", 4);
        } else {
            fixed_text((int32_t)(hz / 10.0f + 0.5f), b);
            b[strlen(b) - 1u] = 0;                          /* one decimal: "1.2" */
            str_set(b + strlen(b), " kHz", 5);
        }
    } else {
        int_text(v, b);
    }
}

static void fv_text(fld_t f, int32_t v, char *b)
{
    static const char *const OFFON[2] = {"OFF", "ON"};
    int p = fv_param(f);
    b[0] = 0;
    if (p >= 0) {
        snd_text(p, v, b);
        return;
    }
    switch (f.k) {
    case F_SEC: str_set(b, PAGES[ui.page].sec[v % PAGES[ui.page].nsec], 12); break;
    case F_MST:
        if (f.i == FZB_M_DLY_SYNC)
            str_set(b, v ? "SYNC" : "FREE", 12);
        else if (f.i == FZB_M_DLY_PINGPONG)
            str_set(b, OFFON[v & 1], 12);
        else if (f.i == FZB_M_DLY_TONE)
            signed_text(v - 64, b);
        else
            int_text(v, b);
        break;
    case F_DLYT:
        if (proj.master.p[FZB_M_DLY_SYNC])
            str_set(b, fzb_delay_div_label[v & 15], 12);
        else
            int_text(v, b);
        break;
    case F_PAT:
        if (f.i == PT_PATTERN) {
            int_text(v + 1, b);
            if (seq.playing && seq.new_chain_len) {         /* the next one queued */
                str_set(b + strlen(b), " > ", 4);
                int_text(seq.new_chain[0] + 1, b + strlen(b));
            }
        } else if (f.i == PT_TEMPO) {
            fixed_text(v * 10, b);
            b[strlen(b) - 1u] = 0;                          /* 1205 -> "120.5" */
        } else if (f.i == PT_SWING) {
            int_text(v, b);
            str_set(b + strlen(b), " %", 3);
        } else if (f.i == PT_TLEN && !v) {
            str_set(b, "PATTERN", 12);
        } else if (f.i == PT_TSWING && v < 50) {
            str_set(b, "PROJECT", 12);
        } else {
            int_text(v, b);
        }
        break;
    case F_STP:
        if (f.i == SP_STEP)
            int_text(v + 1, b);
        else if (f.i == SP_COND) {
            char t[10];
            fzb_cond_label((uint32_t)v, t);
            str_set(b, (uint32_t)v == FZB_COND_FIRST ? "FIRST" : (uint32_t)v == FZB_COND_NOT_FIRST ? "NOT FIRST" : t, 12);
        } else if (f.i == SP_PROB) {
            int_text(v, b);
            str_set(b + strlen(b), " %", 3);
        } else if (f.i == SP_MICRO)
            signed_text(v, b);
        else if (f.i == SP_RATE)
            str_set(b, fzb_ratchet_label[v % FZB_RATCHET_RATES], 12);
        else
            int_text(v, b);
        break;
    case F_MAC:
        if (f.i == MC_SLOT)
            int_text(v + 1, b);
        else if (f.i == MC_TARGET)
            str_set(b, v < 0 ? "NONE" : fzb_sound_info[v].label, 12);
        else
            signed_text(v, b);
        break;
    case F_SNG:
        if (f.i == SG_ROW || f.i == SG_PATTERN)
            int_text(v + 1, b);
        else if (f.i == SG_LOOP)
            str_set(b, OFFON[v & 1], 12);
        else if (f.i == SG_PLAY)
            str_set(b, v ? "SONG" : "PATTERN", 12);
        else
            int_text(v, b);
        break;
    case F_PRJ:
        if (f.i == PJ_ACTION)
            str_set(b, PA_NAME[v % NPA], 16);
        else if (f.i == PJ_TARGET && (ui.action == PA_KIT || ui.action == PA_DEMO))
            str_set(b, fzb_kit((uint32_t)v) ? fzb_kit((uint32_t)v)->name : "", 16);
        else if (f.i == PJ_TARGET) {
            str_set(b, "SLOT ", 12);
            int_text(v + 1, b + 5);
        } else if (f.i == PJ_POS)
            int_text(v + 1, b);
        else {
            static const char CS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
            if (v == 0)
                str_set(b, "SPACE", 12);
            else if (v == 37)
                str_set(b, "HYPHEN", 12);
            else
                b[0] = CS[v], b[1] = 0;
        }
        break;
    case F_SET:
        if (f.i == SE_CLOCKIN) {
            static const char *const CLK[CLK_N] = {"INTERNAL", "USB", "MIDI IN"};
            str_set(b, CLK[v % CLK_N], 12);
        } else if (f.i == SE_VELOCITY) {
            static const char *const VEL[VEL_N] = {"SOFT", "NORMAL", "HARD", "FIXED"};
            str_set(b, VEL[v % VEL_N], 12);
        } else if (f.i == SE_BRIGHT) {
            int_text(v * 25, b);
            str_set(b + strlen(b), " %", 3);
        } else if (f.i >= SE_NOTE1) {
            int_text(v, b);
        } else if (f.i == SE_USBFULL) {
            str_set(b, v ? "FULL" : "AT MASTER", 12);
        } else if (f.i != SE_CHANNEL) {
            str_set(b, OFFON[v & 1], 12);
        } else {
            int_text(v, b);
        }
        break;
    case F_TRK: int_text(v + 1, b); break;
    case F_MUTE: str_set(b, OFFON[v & 1], 12); break;
    case F_SOUND: str_set(b, proj.sound_name[ui.track], FZB_SOUND_NAME_LEN); break;
    default: break;
    }
}

/* ---------------------------------------------------------------------------------------------- the edits --- */
static void ui_say(const char *a, const char *b, int warn);
static void apply_settings(void);

static void select_pattern(uint32_t n)                      /* stopped: now; playing: at the end of this one */
{
    uint32_t f = plat_lock();
    fzb_seq_select(&seq, &proj, n % FZB_PATTERNS);
    plat_unlock(f);
}

static void fv_set(fld_t f, int32_t v)
{
    int32_t lo, hi;
    int p = fv_param(f);
    fv_range(f, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (p >= 0) {
        snd()->p[p] = (uint8_t)v;
        sound_to_engine(ui.track);
        data_touch();
        return;
    }
    switch (f.k) {
    case F_SEC:
        ui.sec[ui.page] = (uint8_t)v;
        break;
    case F_MST:
        proj.master.p[f.i] = (uint8_t)v;
        master_to_engine();
        data_touch();
        break;
    case F_DLYT:
        proj.master.p[proj.master.p[FZB_M_DLY_SYNC] ? FZB_M_DLY_DIV : FZB_M_DLY_TIME] = (uint8_t)v;
        master_to_engine();
        data_touch();
        break;
    case F_PAT:
        switch (f.i) {
        case PT_PATTERN:
            select_pattern((uint32_t)v);
            return;
        case PT_TEMPO: proj.tempo10 = (uint16_t)v; master_to_engine(); break;
        case PT_SWING: proj.swing = (uint8_t)v; break;
        case PT_LENGTH: pat()->length = (uint8_t)v; break;
        case PT_TLEN: pat()->track_len[ui.track] = (uint8_t)v; break;
        case PT_TSWING: pat()->track_swing[ui.track] = (uint8_t)(v < 50 ? 0 : v); break;
        default: proj.accent = (uint8_t)v; break;
        }
        if (ui.step >= fzb_pattern_track_len(pat(), ui.track))
            ui.step = (uint8_t)(fzb_pattern_track_len(pat(), ui.track) - 1u);
        data_touch();
        break;
    case F_STP: {
        fzb_step_t s = step_word();
        switch (f.i) {
        case SP_STEP: ui.step = (uint8_t)v; return;
        case SP_COND: s = fzb_step_set_cond(s, (uint32_t)v); break;
        case SP_PROB: s = fzb_step_set_prob(s, (uint32_t)v); break;
        case SP_VEL: s = fzb_step_set_vel(s, (uint32_t)v); break;
        case SP_MICRO: s = fzb_step_set_micro(s, v); break;
        case SP_RAT: s = fzb_step_set_ratchets(s, (uint32_t)v, fzb_step_rate(s)); break;
        default: s = fzb_step_set_ratchets(s, fzb_step_ratchets(s), (uint32_t)v); break;
        }
        step_put(s);
        break;
    }
    case F_MAC: {
        fzb_macro_target_t *m = &snd()->macro[ui.sec[ui.page] % FZB_MACROS][ui.mac_slot % FZB_MACRO_TARGETS];
        if (f.i == MC_SLOT) {
            ui.mac_slot = (uint8_t)v;
            return;
        }
        if (f.i == MC_TARGET)
            m->param = (uint8_t)(v < 0 ? FZB_P_COUNT : v);
        else
            m->depth = (int8_t)v;
        sound_to_engine(ui.track);
        data_touch();
        break;
    }
    case F_SNG:
        switch (f.i) {
        case SG_ROW: ui.song_row = (uint8_t)v; return;
        case SG_PATTERN: proj.song[ui.song_row].pattern = (uint8_t)v; break;
        case SG_REPEATS: proj.song[ui.song_row].repeats = (uint8_t)v; break;
        case SG_LENGTH: proj.song_len = (uint8_t)v; break;
        case SG_LOOP: proj.song_loop = (uint8_t)v; break;
        default: ui.play_song = (uint8_t)v; return;
        }
        if (f.i == SG_PATTERN && ui.song_row >= proj.song_len)
            proj.song_len = (uint8_t)(ui.song_row + 1u);   /* (a row filled in past the end joins the song) */
        data_touch();
        break;
    case F_PRJ:
        if (f.i == PJ_ACTION) {
            ui.action = (uint8_t)v;
            if (ui.target < target_lo() || ui.target > target_hi())   /* (into the new action's range) */
                ui.target = (uint8_t)target_lo();
        } else if (f.i == PJ_TARGET)
            ui.target = (uint8_t)v;
        else if (f.i == PJ_POS)
            ui.name_pos = (uint8_t)v;
        else {
            static const char CS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
            uint32_t i, pos = ui.name_pos % (FZB_NAME_LEN - 1u);
            for (i = 0; i < pos; i++)                       /* (a gap before it becomes spaces) */
                if (!proj.name[i])
                    proj.name[i] = ' ';
            proj.name[pos] = CS[v];
            for (i = FZB_NAME_LEN - 1u; i-- > 0;)          /* trailing spaces dropped */
                if (proj.name[i] == ' ' || !proj.name[i])
                    proj.name[i] = 0;
                else
                    break;
            data_touch();
        }
        break;
    case F_SET:
        switch (f.i) {
        case SE_CHANNEL: set.midi_ch = (uint8_t)v; break;
        case SE_CLOCKIN: set.clock_in = (uint8_t)v; break;
        case SE_CLOCKOUT: set.clock_out = (uint8_t)v; break;
        case SE_NOTESOUT: set.notes_out = (uint8_t)v; break;
        case SE_VELOCITY: set.velocity = (uint8_t)v; break;
        case SE_QUANTISE: set.quantise = (uint8_t)v; break;
        case SE_BRIGHT: set.bright = (uint8_t)v; break;
        case SE_AUTOSAVE: set.autosave = (uint8_t)v; break;
        case SE_USBFULL: set.usb_full = (uint8_t)v; break;
        default: set.note[(f.i - SE_NOTE1) % FZB_TRACKS] = (uint8_t)v; break;
        }
        settings_touch();
        apply_settings();
        break;
    case F_TRK:
        ui.track = (uint8_t)v;
        break;
    case F_MUTE:
        proj.mutes = (uint8_t)((proj.mutes & ~(1u << ui.track)) | (uint32_t)v << ui.track);
        data_touch();
        break;
    case F_SOUND: {
        uint32_t i = (uint32_t)v % NLIB;
        lib_sound(i, snd(), proj.sound_name[ui.track]);
        ui.lib[ui.track] = (uint8_t)i;
        sound_to_engine(ui.track);
        data_touch();
        break;
    }
    default:
        break;
    }
}

/* a step lock's value for a field's parameter on the held step: the lock, or the sound's own value; *locked 1 if
 * a lock is set */
static int32_t lock_get(int p, uint32_t step, int *locked)
{
    fzb_lock_t l[FZB_STEP_LOCKS];
    uint32_t n = fzb_pattern_step_locks(pat(), ui.track, step, l, FZB_STEP_LOCKS), k;
    for (k = 0; k < n; k++)
        if (l[k].param == (uint32_t)p) {
            *locked = 1;
            return l[k].value;
        }
    *locked = 0;
    return snd()->p[p];
}

static int lock_set(int p, uint32_t step, int32_t v)
{
    uint32_t f;
    int r;
    v = v < fzb_sound_info[p].lo ? fzb_sound_info[p].lo : v > fzb_sound_info[p].hi ? fzb_sound_info[p].hi : v;
    f = plat_lock();
    r = fzb_pattern_set_lock(pat(), ui.track, step, (uint32_t)p, (uint32_t)v);
    plat_unlock(f);
    if (r == 0)
        data_touch();
    return r;
}
