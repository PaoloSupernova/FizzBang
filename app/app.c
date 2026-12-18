/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang on fm1-base, Phase 2 shell: the engine and the sequencer playing the open project, which loads from its
 * slot at the start and saves there (data.c). The eight track keys (F#3 G#3 A#3 C#4 D#4 F#4 G#4 A#4) and USB or TRS
 * MIDI on channel 10 play the tracks with velocity; PLAY starts and stops the pattern; SAVE saves the project; MASTER
 * is the volume. MIDI out (USB): the sequencer's hits on channel 10, clock and transport. The screen shows the project,
 * the playhead, each track's activity and the audio load. The pages and the rest of the controls come in Phase 3.
 * Part of fm1-base's unity build, after the platform: gfx.c, announce.c and lib/touch.h are in scope. */
#include "fastmath.h"
#include "engine/fzb_engine.h"
#include "engine/fzb_seq.h"

#define FM1_RATE (24000000.0f / 544.0f)
#define LINE_BYTES 216600u                   /* fzb_engine_mem_bytes at the FM-1's rate: 216,582 */

static fzb_engine_t eng;
static fzb_seq_t seq;
static int16_t lines[LINE_BYTES / 2u] PLAT_POOL;
static float fbuf[2u * APP_BLOCK];
static uint8_t eng_ok;
static float gain_now;
static volatile uint32_t hits;
static uint8_t notes_off;                    /* tracks whose MIDI note-off goes out at the next block */

/* the default note map (docs/PHASE0_REPORT.md P8): channel 10, General MIDI percussion notes */
static const uint8_t NOTE_OF[FZB_TRACKS] = {36, 38, 39, 42, 46, 45, 50, 37};
static const uint8_t TRACK_KEY[FZB_TRACKS] = {1, 3, 5, 8, 10, 13, 15, 17};   /* F#3 .. A#4 */

static void new_project_kit(fzb_project_t *p);
static void data_message(const char *a, const char *b);
#include "data.c"

/* eight plain test voices for a slot never saved: the Init kit and the factory kits come in Phase 5 */
static void new_project_kit(fzb_project_t *p)
{
    int t;
    for (t = 0; t < FZB_TRACKS; t++) {
        fzb_sound_t *s = &p->kit[t];
        fzb_sound_init(s);
        s->p[FZB_P_TUNE] = (uint8_t)(33 + 5 * t);
        s->p[FZB_P_PENV_AMT] = (uint8_t)(t < 2 ? 90 : 70);
        s->p[FZB_P_AMP_DECAY] = (uint8_t)(t < 2 ? 85 : 60);
        s->p[FZB_P_OP(1, FZB_OPF_LEVEL)] = 60;
        s->p[FZB_P_OP(1, FZB_OPF_COARSE)] = (uint8_t)(7 + t);
        s->p[FZB_P_OP(1, FZB_OPF_DECAY)] = 50;
        s->p[FZB_P_ALGO] = 0;
        if (t >= 2) {
            s->p[FZB_P_NOISE_LEVEL] = (uint8_t)(t >= 3 && t <= 4 ? 100 : 50);
            s->p[FZB_P_NOISE_COLOUR] = 100;
            s->p[FZB_P_NOISE_DECAY] = (uint8_t)(t == 4 ? 80 : 45);
        }
        if (t == 3 || t == 4)
            s->p[FZB_P_CHOKE] = 1;
    }
}

static void project_to_engine(void)          /* the open project's kit, master and tempo into the engine */
{
    uint32_t f = plat_lock();
    fzb_project_to_engine(&proj, &eng);
    plat_unlock(f);
}

void app_init(void)
{
    eng_ok = fzb_engine_mem_bytes(FM1_RATE) <= LINE_BYTES &&
             fzb_engine_init(&eng, FM1_RATE, lines, LINE_BYTES) == 0;
    fzb_seq_init(&seq, FM1_RATE);
    data_boot();
    if (eng_ok)
        project_to_engine();
}

static void hit(int t, float vel)             /* main loop: the engine's queue is shared with the render */
{
    uint32_t f = plat_lock();
    fzb_trigger(&eng, t, vel, 0, 0, 0);
    plat_unlock(f);
    hits++;
}

static void midi_in(void)                     /* the render: notes on channel 10 play their tracks; clock to the sequencer */
{
    uint32_t pkt;
    int port, t;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu) {
            fzb_seq_clock_in(&seq, (uint8_t)st, 0);   /* (at the block's start: stamps come with the clock setting, Phase 3) */
            continue;
        }
        if (st != 0x99u || !d2)
            continue;
        for (t = 0; t < FZB_TRACKS; t++)
            if (NOTE_OF[t] == d1) {
                fzb_trigger(&eng, t, (float)d2 / 127.0f, 0, 0, 0);
                hits++;
            }
    }
}

static void midi_out(void)                    /* the render: the sequencer's events of this block, to USB */
{
    static const uint8_t RT[] = {0xF8u, 0xFAu, 0xFCu, 0xFBu};   /* FZB_OUT_CLOCK, START, STOP, CONTINUE */
    uint32_t i, t;
    for (t = 0; t < FZB_TRACKS; t++)
        if (notes_off >> t & 1u)
            plat_midi_send(0x08u | 0x89u << 8 | (uint32_t)NOTE_OF[t] << 16, TO_USB);
    notes_off = 0;
    for (i = 0; i < seq.nout; i++) {
        const fzb_seq_out_t *o = &seq.out[i];
        if (o->type == FZB_OUT_HIT) {
            plat_midi_send(0x09u | 0x99u << 8 | (uint32_t)NOTE_OF[o->track % FZB_TRACKS] << 16 |
                           (uint32_t)(o->vel ? o->vel : 1u) << 24, TO_USB);
            notes_off |= (uint8_t)(1u << (o->track % FZB_TRACKS));
            hits++;
        } else if (o->type >= FZB_OUT_CLOCK && o->type <= FZB_OUT_CONTINUE) {
            plat_midi_send(0x0Fu | (uint32_t)RT[o->type - FZB_OUT_CLOCK] << 8, TO_USB);
        }
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float g = (float)master_q12 * (1.0f / 4096.0f) * 8388607.0f;
    if (!eng_ok || n > APP_BLOCK) {
        for (i = 0; i < 2u * n; i++)
            lr[i] = 0;
        return;
    }
    midi_in();
    fzb_seq_render(&seq, &proj, &eng, n);
    midi_out();
    fzb_render(&eng, fbuf, n);
    for (i = 0; i < n; i++) {
        gain_now += (g - gain_now) * 0.004f;  /* MASTER glides: no step at a block's edge */
        lr[2u * i] = (int32_t)(fbuf[2u * i] * gain_now);
        lr[2u * i + 1u] = (int32_t)(fbuf[2u * i + 1u] * gain_now);
    }
}

void app_panic(void)
{
    uint32_t f = plat_lock();
    fzb_seq_stop(&seq);
    if (eng_ok)
        fzb_engine_init(&eng, FM1_RATE, lines, LINE_BYTES);   /* silence: every voice and line cleared */
    plat_unlock(f);
    if (eng_ok)
        project_to_engine();
}

static void play_toggle(void)
{
    uint32_t f = plat_lock();
    if (seq.playing)
        fzb_seq_stop(&seq);
    else
        fzb_seq_play(&seq, &proj, 0);
    plat_unlock(f);
}

static void open_slot(uint32_t s)             /* the sequencer stopped first: the open project changes under it */
{
    uint32_t f = plat_lock();
    fzb_seq_stop(&seq);
    plat_unlock(f);
    data_open(s);
    project_to_engine();
}

/* ------------------------------------------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until, keys, buttons;
    uint8_t active, redraw, playing, step, dirty, saving;
    uint32_t cpu;
} ui;

/* eight track colours, red round to blue, none pink (docs/PHASE0_REPORT.md P4) */
static const uint16_t TRACK_RGB[FZB_TRACKS] = {
    RGB(240, 72, 56), RGB(250, 140, 40), RGB(240, 200, 40), RGB(150, 220, 60),
    RGB(60, 200, 110), RGB(40, 200, 190), RGB(60, 160, 250), RGB(110, 120, 255),
};

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void num_text(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do
        t[n++] = (char)('0' + v % 10u);
    while ((v /= 10u) && n < 11);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void data_message(const char *a, const char *b) { app_say(a, b); }

static void project_line(char *t)             /* "PROJECT 1", and "UNSAVED" while it has changes */
{
    char n[4];
    t[0] = 0;
    text_cat(t, "PROJECT ");
    num_text(dt.slot + 1u, n);
    text_cat(t, n);
}

static void speak(void)                       /* a screen reader that starts listening hears the screen */
{
    if (ann_on() && ann_where()) {
        char t[64] = APP_NAME ". ";
        char p[16];
        project_line(p);
        text_cat(t, p);
        text_cat(t, dt.dirty ? ". UNSAVED. " : ". ");
        text_cat(t, seq.playing ? "PLAYING" : "STOPPED");
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void input(void)
{
    uint32_t keys, t, btn = plat_buttons(), down = btn & ~ui.buttons, lit = 0;
    touch_poll();
    keys = touch_keys();
    for (t = 0; t < FZB_TRACKS; t++) {
        uint32_t bit = 1u << TRACK_KEY[t];
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(TRACK_KEY[t]);
            hit((int)t, (float)(v ? v : 100u) / 127.0f);
            plat_midi_send(0x09u | 0x99u << 8 | (uint32_t)NOTE_OF[t] << 16 | (v ? v : 100u) << 24, TO_USB);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            plat_midi_send(0x08u | 0x89u << 8 | (uint32_t)NOTE_OF[t] << 16, TO_USB);
        }
    }
    if (down >> B_PLAY & 1u)
        play_toggle();
    if ((down >> B_SAVE & 1u) && data_save() == 0)
        app_say("SAVING", "");
    ui.keys = keys;
    ui.buttons = btn;
    if (seq.playing)
        lit |= 1u << B_PLAY;
    if (dt.dirty || data_saving())
        lit |= 1u << B_SAVE;                  /* the unsaved-changes marker */
    plat_glow(1);
    plat_leds(lit, keys);
}

void app_input_only(void) { input(); }

static void draw(void)
{
    char t[24];
    uint32_t i, now = plat_ms();
    cv_begin(240, 32, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else {
        cv_text(10, 6, &FONT_B, APP_NAME, C_WHITE);
    }
    cv_blit(0, 0);
    cv_begin(240, 24, C_BLACK);
    project_line(t);
    i = (uint32_t)cv_text(10, 4, &FONT_XS, t, C_WHITE);
    if (ui.dirty)
        cv_text((int32_t)i + 10, 4, &FONT_XS, "UNSAVED", C_HI);
    cv_blit(0, 40);
    cv_begin(240, 48, C_BLACK);
    cv_text(10, 4, &FONT_XS, ui.playing ? "PLAYING" : "STOPPED", C_GRAY);
    for (i = 0; i < FZB_TRACKS; i++) {
        int32_t x = 10 + (int32_t)i * 28;
        cv_rect(x, 20, 24, 20, (ui.active >> i & 1u) ? TRACK_RGB[i] : C_LINE);
    }
    cv_blit(0, 72);
    cv_begin(240, 24, C_BLACK);
    for (i = 0; i < 16u; i++)                 /* the playhead over pattern 1's first 16 steps */
        cv_rect(10 + (int32_t)i * 14, 8, 12, 8, ui.playing && ui.step == i ? C_HI : C_LINE);
    cv_blit(0, 128);
    cv_begin(240, 24, C_BLACK);
    cv_text(10, 4, &FONT_XS, "CPU", C_GRAY);
    num_text(ui.cpu, t);
    text_cat(t, "%");
    cv_text(44, 4, &FONT_XS, t, C_HI);
    cv_blit(0, 160);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t t, act = 0, cpu = plat_cpu_pct(), step;
    uint8_t playing;
    input();
    data_tick(seq.playing);
    if (data_saving() != ui.saving) {
        ui.saving = (uint8_t)data_saving();
        ui.redraw = 1;
    }
    speak();
    for (t = 0; t < FZB_TRACKS; t++)
        act |= (uint32_t)fzb_track_active(&eng, (int)t) << t;
    playing = seq.playing;
    step = fzb_seq_step_of(&seq, &proj, 0) % 16u;
    if (act != ui.active || cpu != ui.cpu || playing != ui.playing || step != ui.step || dt.dirty != ui.dirty ||
        (ui.msg_until && plat_ms() >= ui.msg_until)) {
        ui.active = (uint8_t)act;
        ui.cpu = cpu;
        ui.playing = playing;
        ui.step = (uint8_t)step;
        ui.dirty = dt.dirty;
        if (plat_ms() >= ui.msg_until)
            ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.redraw) {
        ui.redraw = 0;
        draw();
    }
}

#ifdef PLAT_HOST
/* the simulator's own: app/tests/data.txt */
static void host_groove(uint32_t v)           /* a test pattern into pattern 1 (14 steps on for odd v, 22 for even) */
{
    fzb_pattern_t *p = &proj.pattern[0];
    uint32_t i, f = plat_lock();
    fzb_pattern_init(p);
    for (i = 0; i < 16u; i++) {
        if (i % 4u == 0u)
            p->step[0][i] = fzb_step_set_on(FZB_STEP_DEFAULT, 1);
        if (i == 4u || i == 12u)
            p->step[1][i] = fzb_step_set_on(FZB_STEP_DEFAULT, 1);
        if (v % 2u == 0u || i % 2u == 0u)
            p->step[3][i] = fzb_step_set_vel(fzb_step_set_on(FZB_STEP_DEFAULT, 1), 60u + i);
    }
    (void)fzb_pattern_set_lock(p, 3, 0, FZB_P_TUNE, 40u + v % 50u);
    plat_unlock(f);
    data_touch();
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "fzb_groove"))           /* fzb_groove N: the test pattern N, an edit */
        host_groove((uint32_t)atoi(a));
    else if (!strcmp(cmd, "fzb_open"))        /* fzb_open S: slot S (0 to 2) */
        open_slot((uint32_t)atoi(a));
    else if (!strcmp(cmd, "fzb_cut"))         /* fzb_cut N: the power fails after the next save's Nth store object */
        data_cut = atoi(a);
    else
        return 0;
    return 1;
}

void app_host_reboot(void)                    /* what RAM forgets at a restart */
{
    memset(&proj, 0xA5, sizeof proj);
    memset(&dt, 0, sizeof dt);
    memset(&seq, 0, sizeof seq);
    memset(&ui, 0, sizeof ui);
    data_cut = -1;
}

int app_expect(const char *what, int *got)
{
    uint32_t t, i, on = 0;
    if (!strncmp(what, "active", 6))          /* activeN: track N (0..7) sounding */
        *got = fzb_track_active(&eng, atoi(what + 6) % FZB_TRACKS);
    else if (!strcmp(what, "hits"))
        *got = (int)hits;
    else if (!strcmp(what, "playing"))
        *got = seq.playing;
    else if (!strcmp(what, "slot"))
        *got = dt.slot;
    else if (!strcmp(what, "dirty"))
        *got = dt.dirty;
    else if (!strcmp(what, "stamp"))
        *got = (int)dt.stamp;
    else if (!strcmp(what, "saves"))
        *got = (int)dt.saves;
    else if (!strcmp(what, "autosaves"))
        *got = (int)dt.autosaves;
    else if (!strcmp(what, "finished"))
        *got = (int)dt.finished;
    else if (!strcmp(what, "restored"))
        *got = (int)dt.restored;
    else if (!strcmp(what, "busy"))
        *got = data_busy();
    else if (!strcmp(what, "save_fails"))
        *got = (int)dt.store_fails;
    else if (!strcmp(what, "steps_on")) {     /* pattern 1's steps that are on */
        for (t = 0; t < FZB_TRACKS; t++)
            for (i = 0; i < FZB_STEPS; i++)
                on += fzb_step_on(proj.pattern[0].step[t][i]);
        *got = (int)on;
    } else if (!strcmp(what, "lock_tune")) {  /* the step lock on track 4's first step: its value, -1 none */
        fzb_lock_t l[FZB_STEP_LOCKS];
        uint32_t n = fzb_pattern_step_locks(&proj.pattern[0], 3, 0, l, FZB_STEP_LOCKS), k;
        *got = -1;
        for (k = 0; k < n; k++)
            if (l[k].param == FZB_P_TUNE)
                *got = (int)l[k].value;
    } else
        return 0;
    return 1;
}
#endif
