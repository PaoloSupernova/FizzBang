/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's UI, part 3: the buttons, keys and encoders (docs/UI.md, after docs/PHASE0_REPORT.md P2 and P3), the
 * lights, and what the screen reader hears. Part of app.c's unity build. */

#define K_MUTE 20u                 /* C#5 */
#define K_FILL 22u                 /* D#5 */
#define K_KEYS 25u                 /* F#5 */
static const uint8_t TRACK_KEY[FZB_TRACKS] = {1, 3, 5, 8, 10, 13, 15, 17};   /* F#3 .. A#4 */
static const uint8_t STEP_KEY[16] = PLAT_WHITE_KEYS;
#define CONFIRM_MS 4000u
#define SAY_QUIET_MS 350u

static void hit_out(uint32_t t, uint32_t vel);              /* (app.c: a note out for a hit played on the keys) */
static void project_to_engine(void);

/* ------------------------------------------------------------------------------------------------- speech --- */
static void speech(char *d, const char *s, uint32_t max)    /* the screen's text as said: "C#2" -> "C SHARP 2" */
{
    uint32_t n = strlen(d);
    while (*s && n + 7u < max) {
        if (*s == '#' || *s == ':') {                       /* (a step condition's "3:4": 3 of 4) */
            str_set(d + n, *s == '#' ? " SHARP " : " OF ", 8);
            n += strlen(d + n);
            s++;
        } else {
            d[n++] = *s++;
        }
    }
    d[n] = 0;
}

static void ui_say(const char *a, const char *b, int warn)
{
    char t[64];
    str_set(ui.msg[0], a, sizeof ui.msg[0]);
    str_set(ui.msg[1], b ? b : "", sizeof ui.msg[1]);
    ui.msg_until = plat_ms() + (warn ? 2500u : 1300u);
    ui.msg_warn = (uint8_t)warn;
    if (ann_on()) {
        t[0] = 0;
        speech(t, ui.msg[0], sizeof t);
        if (ui.msg[1][0]) {
            speech(t, " ", sizeof t);
            speech(t, ui.msg[1], sizeof t);
        }
        ann_say(t, 0, warn ? ANN_KEEP : ANN_NOW);
    }
}

void app_say(const char *a, const char *b) { ui_say(a, b, 0); }
static void data_message(const char *a, const char *b)
{
    ui_say(a, b, !strcmp(a, "SAVE FAILED") || !strcmp(a, "AUTOSAVE"));
}

static void say_field(fld_t f, int32_t v, int locked)       /* a turn: its label and value, once it settles */
{
    char t[48], l[16], x[20];
    if (!ann_on())
        return;
    fv_label(f, l);
    fv_text(f, v, x);
    t[0] = 0;
    speech(t, l, sizeof t);
    speech(t, " ", sizeof t);
    speech(t, x, sizeof t);
    if (locked)
        speech(t, " LOCK", sizeof t);
    ann_later(t, ANN_NOW, SAY_QUIET_MS, plat_ms());
}

static void say_page(void)
{
    char t[48];
    const page_t *pg = &PAGES[ui.page];
    t[0] = 0;
    speech(t, pg->name, sizeof t);
    if (pg->nsec > 1u) {
        speech(t, " ", sizeof t);
        speech(t, pg->sec[ui.sec[ui.page] % pg->nsec], sizeof t);
    }
    ui_say(pg->name, pg->nsec > 1u ? pg->sec[ui.sec[ui.page] % pg->nsec] : "", 0);
}

static void say_where(void)                                 /* a screen reader asks what is on the screen */
{
    char t[ANN_MAX], l[16], v[20];
    uint32_t e;
    const fld_t *fs = fields();
    str_set(t, APP_NAME ". ", sizeof t);
    speech(t, PAGES[ui.page].name, sizeof t);
    speech(t, " PAGE. TRACK ", sizeof t);
    int_text(ui.track + 1, v);
    speech(t, v, sizeof t);
    speech(t, ". PATTERN ", sizeof t);
    int_text((int32_t)cur_pattern() + 1, v);
    speech(t, v, sizeof t);
    speech(t, seq.playing ? ". PLAYING" : ". STOPPED", sizeof t);
    if (dt.dirty)
        speech(t, ". UNSAVED", sizeof t);
    for (e = 0; e < NE; e++) {
        if (fs[e].k == F_NONE || (fs[e].k == F_PAT && fs[e].i == PT_PATTERN))
            continue;
        fv_label(fs[e], l);
        fv_text(fs[e], fv_get(fs[e]), v);
        speech(t, ". ", sizeof t);
        speech(t, l, sizeof t);
        speech(t, " ", sizeof t);
        speech(t, v, sizeof t);
    }
    ann_say(t, 0, ANN_NOW);
}

/* ---------------------------------------------------------------------------------------------- the pages --- */
static void go(uint32_t page)
{
    if (ui.page != page) {
        ui.page = (uint8_t)page;
        ui.confirm = NPA;
    }
    say_page();
}

/* a button with two or three pages: from elsewhere its first page, then the next in turn */
static void go_cycle(const uint8_t *pages, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (ui.page == pages[i]) {
            go(pages[(i + 1u) % n]);
            return;
        }
    go(pages[0]);
}

static uint32_t track_pages(void)                           /* the selected track's 16-step pages */
{
    return (fzb_pattern_track_len(pat(), ui.track) + 15u) / 16u;
}

/* -------------------------------------------------------------------------------------------- the actions --- */
static void transport_stop(void)
{
    uint32_t f = plat_lock();
    fzb_seq_stop(&seq);
    plat_unlock(f);
}

static int action_needs_confirm(uint32_t a)
{
    switch (a) {
    case PA_SAVE_AS: return ui.target != dt.slot;
    case PA_LOAD:
    case PA_REVERT: return dt.dirty;
    case PA_KIT:
    case PA_DEMO:
    case PA_NEW:
    case PA_PASTE_PTN:
    case PA_CLEAR_PTN:
    case PA_PASTE_TRK:
    case PA_CLEAR_TRK:
    case PA_PASTE_SND: return 1;
    default: return 0;
    }
}

static void run_action(uint32_t a)
{
    char n[8];
    uint32_t f, t;
    int_text(ui.target + 1, n);
    switch (a) {
    case PA_SAVE:
        if (data_save() == 0)
            ui_say("SAVING", "", 0);
        break;
    case PA_SAVE_AS:
        if (data_save_as(ui.target) == 0)
            ui_say("SAVING", "", 0);
        break;
    case PA_KIT:                                            /* the kit's sounds and master: the patterns stay */
        f = plat_lock();
        fzb_kit_load(ui.target, &proj);
        plat_unlock(f);
        for (t = 0; t < FZB_TRACKS; t++)
            ui.lib[t] = (uint8_t)(1u + ui.target * FZB_TRACKS + t);
        project_to_engine();
        data_touch();
        ui_say("KIT LOADED", fzb_kit(ui.target)->name, 0);
        break;
    case PA_DEMO:                                           /* a whole demo in the open slot, unsaved */
        transport_stop();
        data_demo(ui.target);
        for (t = 0; t < FZB_TRACKS; t++)
            ui.lib[t] = (uint8_t)(1u + ui.target * FZB_TRACKS + t);
        project_to_engine();
        select_pattern(0);
        ui_say("DEMO LOADED", fzb_kit(ui.target)->name, 0);
        break;
    case PA_LOAD:
    case PA_NEW:
    case PA_REVERT:
        transport_stop();
        if (a == PA_LOAD && data_open_slot(ui.target, 1) == 0) {
            for (t = 0; t < FZB_TRACKS; t++)
                ui.lib[t] = NONE8;
            if (!dt.dirty)
                ui_say("LOADED", "", 0);
        } else if (a == PA_NEW) {
            data_new();
            for (t = 0; t < FZB_TRACKS; t++)
                ui.lib[t] = (uint8_t)(1u + t);              /* (the Init kit's sounds) */
            ui_say("NEW PROJECT", "", 0);
        } else if (a == PA_REVERT && data_revert() == 0) {
            ui_say("REVERTED", "", 0);
        }
        project_to_engine();
        select_pattern(0);
        break;
    case PA_COPY_PTN:
    case PA_COPY_TRK:
        clip.pat = *pat();
        clip.track = ui.track;
        clip.kind = a == PA_COPY_PTN ? CLIP_PATTERN : CLIP_TRACK;
        ui_say(a == PA_COPY_PTN ? "PATTERN COPIED" : "TRACK COPIED", "", 0);
        break;
    case PA_COPY_SND:
        clip.snd = *snd();
        memcpy(clip.snd_name, proj.sound_name[ui.track], FZB_SOUND_NAME_LEN);
        clip.kind = CLIP_SOUND;
        ui_say("SOUND COPIED", "", 0);
        break;
    case PA_PASTE_PTN:
    case PA_PASTE_TRK:
    case PA_PASTE_SND:
        if (clip.kind != (a == PA_PASTE_PTN ? CLIP_PATTERN : a == PA_PASTE_TRK ? CLIP_TRACK : CLIP_SOUND)) {
            ui_say("NOTHING TO PASTE", "", 1);
            break;
        }
        f = plat_lock();
        if (a == PA_PASTE_PTN)
            *pat() = clip.pat;
        else if (a == PA_PASTE_TRK)
            fzb_pattern_copy_track(pat(), ui.track, &clip.pat, clip.track);
        plat_unlock(f);
        if (a == PA_PASTE_SND) {
            *snd() = clip.snd;
            memcpy(proj.sound_name[ui.track], clip.snd_name, FZB_SOUND_NAME_LEN);
            sound_to_engine(ui.track);
        }
        data_touch();
        ui_say("PASTED", "", 0);
        break;
    case PA_CLEAR_PTN:
    case PA_CLEAR_TRK:
        f = plat_lock();
        if (a == PA_CLEAR_PTN)
            fzb_pattern_init(pat());
        else
            fzb_pattern_clear_track(pat(), ui.track);
        plat_unlock(f);
        data_touch();
        ui_say("CLEARED", "", 0);
        break;
    default:
        break;
    }
}

static void save_button(void)
{
    uint32_t now = plat_ms();
    if (ui.page != PG_PROJECT) {
        if (data_save() == 0)
            ui_say("SAVING", "", 0);
        return;
    }
    if (action_needs_confirm(ui.action) && !(ui.confirm == ui.action && now - ui.confirm_at < CONFIRM_MS)) {
        ui.confirm = ui.action;
        ui.confirm_at = now;
        ui_say(PA_NAME[ui.action], "PRESS SAVE AGAIN", 1);
        return;
    }
    ui.confirm = NPA;
    run_action(ui.action);
}

static void play_button(int from_top)
{
    uint32_t f = plat_lock();
    if (seq.playing && !from_top)
        fzb_seq_stop(&seq);
    else
        fzb_seq_play(&seq, &proj, ui.play_song);
    plat_unlock(f);
}

/* ------------------------------------------------------------------------------------------------ the keys --- */
static uint32_t key_vel(uint32_t k)                         /* the key's velocity through the VELOCITY setting */
{
    uint32_t v = touch_vel(k);
    if (!v)
        v = 100;
    switch (set.velocity) {
    case VEL_SOFT: v = 40u + v * 87u / 127u; break;         /* gentle presses play louder */
    case VEL_HARD: v = v * v / 127u; break;                 /* louder takes a firmer press */
    case VEL_FIXED: v = 100; break;
    default: break;
    }
    return v < 1u ? 1u : v > 127u ? 127u : v;
}

static void track_key(uint32_t t, uint32_t k, uint32_t keys, uint32_t btn)
{
    char n[4];
    uint32_t f;
    int_text((int32_t)t + 1, n);
    if (keys >> K_MUTE & 1u) {                              /* MUTE held: mute or unmute */
        proj.mutes ^= (uint8_t)(1u << t);
        data_touch();
        ui_say(proj.mutes >> t & 1u ? "MUTED" : "UNMUTED", n, 0);
        return;
    }
    if (btn >> B_SEL & 1u) {                                /* SEL: solo (for this session, not saved) */
        f = plat_lock();
        seq.solos ^= (uint8_t)(1u << t);
        plat_unlock(f);
        ui_say(seq.solos >> t & 1u ? "SOLO" : "SOLO OFF", n, 0);
        return;
    }
    if (ui.track != t) {
        ui.track = (uint8_t)t;
        if (ui.step >= fzb_pattern_track_len(pat(), t))
            ui.step = 0;
        if (ui.spage >= track_pages())
            ui.spage = 0;
        if (!ui.keys_mode)
            ui_say("TRACK", n, 0);
    }
    if (ui.keys_mode) {                                     /* KEYS: play it, and with REC while playing, record */
        uint32_t v = key_vel(k);
        f = plat_lock();
        fzb_trigger(&eng, (int)t, (float)v / 127.0f, 0, 0, 0);
        if (ui.rec && seq.playing)
            (void)fzb_seq_record(&seq, &proj, t, v, set.quantise);
        plat_unlock(f);
        hits++;
        if (ui.rec && seq.playing)
            data_touch();
        hit_out(t, v);
    }
}

static void step_key_down(uint32_t i, uint32_t btn)
{
    uint32_t s = ui.spage * 16u + i, len = fzb_pattern_track_len(pat(), ui.track);
    fzb_step_t w;
    char n[4];
    if (btn >> B_SEQ & 1u) {                                /* SEQ held: patterns in the order played */
        if (ui.seq_n < FZB_PATTERNS)
            ui.seq_chain[ui.seq_n++] = (uint8_t)i;
        ui.seq_used = 1;
        return;
    }
    if (ui.page == PG_SONG) {                               /* the row's pattern */
        fv_set((fld_t){F_SNG, SG_PATTERN}, (int32_t)i);
        int_text((int32_t)i + 1, n);
        ui_say("PATTERN", n, 0);
        return;
    }
    if (s >= len)
        return;
    int_text((int32_t)s + 1, n);
    ui.step = (uint8_t)s;
    w = pat()->step[ui.track][s];
    if (btn >> B_SEL & 1u) {                                /* SEL: accent */
        pat()->step[ui.track][s] = fzb_step_set_accent(w, !fzb_step_accent(w));
        data_touch();
        ui_say(fzb_step_accent(w) ? "ACCENT OFF" : "ACCENT", n, 0);
        return;
    }
    if (ui.page == PG_STEP) {                               /* STEP: this one in focus */
        ui_say("STEP", n, 0);
        return;
    }
    ui.held = (int8_t)i;
    ui.held_edit = 0;
    ui.held_turned_on = !fzb_step_on(w);
    if (ui.held_turned_on) {                                /* an empty step: on at once (a hold then locks it) */
        pat()->step[ui.track][s] = fzb_step_set_on(w, 1);
        data_touch();
        ui_say("STEP", n, 0);
    }
}

static void step_key_up(uint32_t i)
{
    uint32_t s = ui.spage * 16u + i;
    char n[4];
    if (ui.held != (int8_t)i)
        return;
    ui.held = -1;
    if (!ui.held_turned_on && !ui.held_edit && s < FZB_STEPS) {   /* a tap on a step that was on: off */
        pat()->step[ui.track][s] = fzb_step_set_on(pat()->step[ui.track][s], 0);
        data_touch();
        int_text((int32_t)s + 1, n);
        ui_say("STEP OFF", n, 0);
    }
}

/* ------------------------------------------------------------------------------------------- the encoders --- */
static int32_t enc_step(uint32_t e, int32_t d, fld_t f)    /* detents into a change: faster turns go further */
{
    static const uint8_t ACC[5] = {1, 1, 2, 4, 6};
    int32_t lo, hi;
    uint32_t now = plat_ms();
    ui.enc_acc[e] = (uint8_t)(now - ui.enc_t[e] < 45u ? (ui.enc_acc[e] < 4u ? ui.enc_acc[e] + 1u : 4u) : 0u);
    ui.enc_t[e] = now;
    fv_range(f, &lo, &hi);
    if (f.k == F_PAT && f.i == PT_TEMPO)                    /* tempo: 1 BPM a detent, 0.1 with SEL held */
        return d * ((plat_buttons() >> B_SEL & 1u) ? 1 : 10 * ACC[ui.enc_acc[e]]);
    return hi - lo > 40 ? d * ACC[ui.enc_acc[e]] : d;
}

static void encoders(void)
{
    uint32_t e;
    for (e = 0; e < NE; e++) {
        int32_t d = plat_enc((int)e), v;
        fld_t f = fields()[e];
        int p, locked;
        if (!d || f.k == F_NONE)
            continue;
        d = enc_step(e, d, f);
        p = fv_param(f);
        if (ui.held >= 0 && p >= 0) {                       /* a step held: its lock */
            v = lock_get(p, (uint32_t)held_step_abs(), &locked) + d;
            if (lock_set(p, (uint32_t)held_step_abs(), v)) {
                ui_say("LOCKS FULL", "256 A PATTERN", 1);
            } else {
                ui.held_edit = 1;
                say_field(f, lock_get(p, (uint32_t)held_step_abs(), &locked), 1);
            }
            continue;
        }
        if (f.k == F_SOUND)                                  /* PRESET: the library, an entry a detent (faster */
            v = ui.lib[ui.track] == NONE8 ? 0 : (int32_t)ui.lib[ui.track] + d;   /* turns skip; fv_set clamps) */
        else
            v = fv_get(f) + d;
        if (f.k == F_SEC) {
            int32_t lo, hi;
            fv_range(f, &lo, &hi);
            v = v < lo ? lo : v > hi ? hi : v;
            ui.sec[ui.page] = (uint8_t)v;
            say_page();
            continue;
        }
        fv_set(f, v);
        if (f.k == F_PRJ && f.i == PJ_ACTION)
            ui.confirm = NPA;
        say_field(f, fv_get(f), 0);
    }
}

/* ------------------------------------------------------------------------------------------------- input --- */
static void input(void)
{
    static const uint8_t EDIT_PAGES[3] = {PG_SOUND, PG_FM, PG_MACROS};
    static const uint8_t FX_PAGES[2] = {PG_TFX, PG_MFX};
    static const uint8_t GLO_PAGES[2] = {PG_MIX, PG_SETTINGS};
    uint32_t keys, btn = plat_buttons(), down = btn & ~ui.buttons, up = ui.buttons & ~btn, i, kd, ku;
    touch_poll();
    keys = touch_keys();
    kd = keys & ~ui.keys;
    ku = ui.keys & ~keys;
    /* buttons */
    if (down >> B_HOME & 1u) go(PG_PATTERN);
    if (down >> B_EDIT & 1u) go_cycle(EDIT_PAGES, 3);
    if (down >> B_ENV & 1u) go(PG_ENV);
    if (down >> B_LFO & 1u) go(PG_STEP);
    if (down >> B_FX & 1u) go_cycle(FX_PAGES, 2);
    if (down >> B_GLO & 1u) go_cycle(GLO_PAGES, 2);
    if (down >> B_ARP & 1u) go(PG_PROJECT);
    if (down >> B_SEQ & 1u) {
        ui.seq_n = 0;
        ui.seq_used = 0;
    }
    if (up >> B_SEQ & 1u) {
        if (ui.seq_used && ui.seq_n) {                      /* the patterns tapped: one, or a chain */
            uint32_t f = plat_lock();
            fzb_seq_queue(&seq, ui.seq_chain, ui.seq_n);
            plat_unlock(f);
            ui_say(ui.seq_n > 1u ? "CHAIN" : "PATTERN", "", 0);
        } else if (!ui.seq_used) {
            go(PG_SONG);
        }
    }
    if (down >> B_SAVE & 1u)
        save_button();
    if (down >> B_PLAY & 1u)
        play_button((int)(btn >> B_SEL & 1u));
    if (down >> B_REC & 1u) {
        ui.rec = !ui.rec;
        if (ui.rec)
            ui.keys_mode = 1;
        ui_say(ui.rec ? "RECORD ARMED" : "RECORD OFF", "", 0);
    }
    if ((down >> B_SEL & 1u) && ui.held >= 0) {             /* a step held, then SEL: its locks cleared */
        uint32_t f = plat_lock();
        fzb_pattern_clear_step_locks(pat(), ui.track, (uint32_t)held_step_abs());
        plat_unlock(f);
        ui.held_edit = 1;
        data_touch();
        ui_say("LOCKS CLEARED", "", 0);
    }
    if ((down >> B_OCTDN & 1u) && ui.spage > 0u) {
        ui.spage--;
        ui.held = -1;
    }
    if ((down >> B_OCTUP & 1u) && ui.spage + 1u < track_pages()) {
        ui.spage++;
        ui.held = -1;
    }
    if ((down >> B_OCTDN | down >> B_OCTUP) & 1u) {
        char t[16];
        int_text(ui.spage * 16 + 1, t);
        str_set(t + strlen(t), " TO ", 5);
        int_text(ui.spage * 16 + 16, t + strlen(t));
        ui_say("STEPS", t, 0);
    }
    /* keys */
    for (i = 0; i < FZB_TRACKS; i++)
        if (kd >> TRACK_KEY[i] & 1u)
            track_key(i, TRACK_KEY[i], keys, btn);
    for (i = 0; i < 16u; i++) {
        if (kd >> STEP_KEY[i] & 1u)
            step_key_down(i, btn);
        if (ku >> STEP_KEY[i] & 1u)
            step_key_up(i);
    }
    if (kd >> K_KEYS & 1u) {
        ui.keys_mode = !ui.keys_mode;
        if (!ui.keys_mode)
            ui.rec = 0;
        ui_say(ui.keys_mode ? "KEYS ON" : "KEYS OFF", "", 0);
    }
    if ((kd | ku) >> K_FILL & 1u) {
        uint32_t f = plat_lock();
        seq.fill = (uint8_t)(keys >> K_FILL & 1u);
        plat_unlock(f);
        if (seq.fill)
            ui_say("FILL", "", 0);
    }
    if (ui.confirm != NPA && plat_ms() - ui.confirm_at >= CONFIRM_MS)
        ui.confirm = NPA;
    ui.keys = keys;
    ui.buttons = btn;
    encoders();
}

/* ----------------------------------------------------------------------------------------------- the lights --- */
static void lights(void)
{
    static const uint8_t PAGE_BTN[NPAGES] = {B_HOME, B_LFO, B_EDIT, B_EDIT, B_EDIT, B_ENV, B_FX, B_GLO, B_FX, B_SEQ,
                                             B_ARP, B_GLO};
    uint32_t bb = 0, bk = 0, mk = 0, dk = 0, db, i, t, h = 2166136261u, btn = ui.buttons;
    fzb_pattern_t *p = pat();
    int patterns = (btn >> B_SEQ & 1u) || ui.page == PG_SONG;
    bb |= 1u << PAGE_BTN[ui.page];
    if (seq.playing)
        bb |= LED_PLAY_GREEN;
    if (ui.rec)
        bb |= 1u << B_REC;
    if (dt.dirty || data_saving())
        bb |= 1u << B_SAVE;                                 /* the unsaved-changes marker */
    if (btn >> B_SEL & 1u)
        bb |= 1u << B_SEL;
    if (ui.spage > 0u)
        bb |= 1u << B_OCTDN;
    if (ui.spage + 1u < track_pages())
        bb |= 1u << B_OCTUP;
    db = ((1u << NB) - 1u) & ~bb;
    for (t = 0; t < FZB_TRACKS; t++) {                      /* tracks: the selected one; MUTE held, the unmuted */
        uint32_t bit = 1u << TRACK_KEY[t], muted = proj.mutes >> t & 1u;
        if (ui.keys >> K_MUTE & 1u)
            bk |= muted ? 0u : bit;
        else if (t == ui.track)
            bk |= bit;
        else if (!muted)
            dk |= bit;
    }
    for (i = 0; i < 16u; i++) {                             /* steps, or patterns */
        uint32_t bit = 1u << STEP_KEY[i];
        if (patterns) {                                     /* playing bright, queued half, the rest dim */
            if (i == cur_pattern())
                bk |= bit;
            else if (seq.playing && seq.new_chain_len && seq.new_chain[0] == i)
                mk |= bit;
            else
                dk |= bit;
        } else {
            uint32_t s = ui.spage * 16u + i, ph = seq.playing ? fzb_seq_step_of(&seq, &proj, ui.track) : 0xFFu;
            if (s >= fzb_pattern_track_len(p, ui.track))
                continue;
            if (fzb_step_on(p->step[ui.track][s])) {
                if (s == ph)
                    mk |= bit;                              /* the playhead dims a lit step */
                else
                    bk |= bit;
            } else if (s == ph)
                bk |= bit;                                  /* and lights an empty one */
            else
                dk |= bit;
        }
    }
    bk |= ((ui.keys >> K_MUTE & 1u) << K_MUTE) | ((uint32_t)seq.fill << K_FILL) | ((uint32_t)ui.keys_mode << K_KEYS);
    dk |= ((1u << K_MUTE) | (1u << K_FILL) | (1u << K_KEYS)) & ~bk;
    h = h_u32(h_u32(h_u32(h_u32(h, bb), bk), mk), dk);
    if (ui.lights_sig_ok && h == ui.lights_sig)
        return;
    ui.lights_sig = h;
    ui.lights_sig_ok = 1;
    ui.lit_keys = bk;
    ui.lit_buttons = bb;
    plat_lights(bb, bk, db, dk, 1);
    plat_lights_mid(0, mk);
}
