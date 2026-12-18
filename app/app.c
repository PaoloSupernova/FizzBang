/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang, Phase 1 shell: the engine on fm1-base. The eight track keys (F#3 G#3 A#3 C#4 D#4 F#4 G#4 A#4) and USB or
 * TRS MIDI on channel 10 play the eight tracks with velocity; MASTER is the volume. The screen shows each track's
 * activity and the audio load. The real app (pages, sequencer, storage) replaces this in Phases 2 and 3.
 * Part of fm1-base's unity build, after the platform: gfx.c, announce.c and lib/touch.h are in scope. */
#include "fastmath.h"
#include "engine/fzb_engine.h"

#define FM1_RATE (24000000.0f / 544.0f)
#define LINE_BYTES 216600u                   /* fzb_engine_mem_bytes at the FM-1's rate: 216,582 */

static fzb_engine_t eng;
static int16_t lines[LINE_BYTES / 2u] PLAT_POOL;
static float fbuf[2u * APP_BLOCK];
static uint8_t eng_ok;
static float gain_now;
static volatile uint32_t hits;

/* the default note map (docs/PHASE0_REPORT.md P8): channel 10, General MIDI percussion notes */
static const uint8_t NOTE_OF[FZB_TRACKS] = {36, 38, 39, 42, 46, 45, 50, 37};
static const uint8_t TRACK_KEY[FZB_TRACKS] = {1, 3, 5, 8, 10, 13, 15, 17};   /* F#3 .. A#4 */

static void shell_kit(void)                   /* eight plain test voices: the factory kits come in Phase 5 */
{
    int t;
    for (t = 0; t < FZB_TRACKS; t++) {
        fzb_sound_t *s = &eng.sound[t];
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
        fzb_sound_changed(&eng, t);
    }
}

void app_init(void)
{
    eng_ok = fzb_engine_mem_bytes(FM1_RATE) <= LINE_BYTES &&
             fzb_engine_init(&eng, FM1_RATE, lines, LINE_BYTES) == 0;
    if (eng_ok)
        shell_kit();
}

static void hit(int t, float vel)             /* main loop or MIDI in the render: the engine's queue is shared */
{
    uint32_t f = plat_lock();
    fzb_trigger(&eng, t, vel, 0, 0, 0);
    plat_unlock(f);
    hits++;
}

static void midi_in(void)                     /* the render: notes on channel 10 play their tracks */
{
    uint32_t pkt;
    int port, t;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if (st != 0x99u || !d2)
            continue;
        for (t = 0; t < FZB_TRACKS; t++)
            if (NOTE_OF[t] == d1) {
                fzb_trigger(&eng, t, (float)d2 / 127.0f, 0, 0, 0);
                hits++;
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
    if (eng_ok)
        fzb_engine_init(&eng, FM1_RATE, lines, LINE_BYTES);   /* silence: every voice and line cleared */
    plat_unlock(f);
    if (eng_ok)
        shell_kit();
}

/* ------------------------------------------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until, keys;
    uint8_t active, redraw;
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

static void speak(void)                       /* a screen reader that starts listening hears the screen */
{
    if (ann_on() && ann_where())
        ann_say(APP_NAME ". ENGINE TEST", 0, ANN_NOW);
    ann_tick(plat_ms());
}

static void input(void)
{
    uint32_t keys, t;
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
    ui.keys = keys;
    plat_glow(1);
    plat_leds(0, keys);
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
    cv_begin(240, 48, C_BLACK);
    cv_text(10, 4, &FONT_XS, "ENGINE TEST", C_GRAY);
    for (i = 0; i < FZB_TRACKS; i++) {
        int32_t x = 10 + (int32_t)i * 28;
        cv_rect(x, 20, 24, 20, (ui.active >> i & 1u) ? TRACK_RGB[i] : C_LINE);
    }
    cv_blit(0, 40);
    cv_begin(240, 24, C_BLACK);
    cv_text(10, 4, &FONT_XS, "CPU", C_GRAY);
    num_text(ui.cpu, t);
    text_cat(t, "%");
    cv_text(44, 4, &FONT_XS, t, C_HI);
    cv_blit(0, 96);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t t, act = 0, cpu = plat_cpu_pct();
    input();
    speak();
    for (t = 0; t < FZB_TRACKS; t++)
        act |= (uint32_t)fzb_track_active(&eng, (int)t) << t;
    if (act != ui.active || cpu != ui.cpu || (ui.msg_until && plat_ms() >= ui.msg_until)) {
        ui.active = (uint8_t)act;
        ui.cpu = cpu;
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
int app_expect(const char *what, int *got)
{
    if (!strncmp(what, "active", 6))          /* activeN: track N (0..7) sounding */
        *got = fzb_track_active(&eng, atoi(what + 6) % FZB_TRACKS);
    else if (!strcmp(what, "hits"))
        *got = (int)hits;
    else
        return 0;
    return 1;
}
#endif
