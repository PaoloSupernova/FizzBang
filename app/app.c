/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang on fm1-base: the engine and the sequencer playing the open project, MIDI in and out, and the app's pages
 * (docs/UI.md). Part of fm1-base's unity build, after the platform: gfx.c, announce.c and lib/touch.h are in scope.
 * The app's own unity build, in order:
 *   data.c     the project slots, the settings, SAVE and autosave
 *   fields.c   the pages and what each encoder edits on them
 *   draw.c     the screen
 *   ui.c       the buttons, keys and encoders, the lights, the screen reader
 *   files.c    the projects as .fzb files for a computer (fm1-base's companion services) */
#include "fastmath.h"
#include "engine/fzb_engine.h"
#include "engine/fzb_seq.h"

#define FM1_RATE (24000000.0f / 544.0f)
#define TICKS_PER_FRAME 544u                 /* plat_ticks24 (24 MHz) a frame: the FM-1's rate exactly */
#define LINE_BYTES 216600u                   /* fzb_engine_mem_bytes at the FM-1's rate: 216,582 */

static fzb_engine_t eng;
static fzb_seq_t seq;
static int16_t lines[LINE_BYTES / 2u] PLAT_POOL;
static float fbuf[2u * APP_BLOCK];
static uint8_t eng_ok;
static float gain_now;
static volatile uint32_t hits;

static void new_project_kit(fzb_project_t *p);
static void data_message(const char *a, const char *b);
#include "data.c"
#include "fields.c"
#include "draw.c"
#include "ui.c"
#include "files.c"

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
        s->p[FZB_P_OP1 + FZB_OPF_COUNT + FZB_OPF_LEVEL] = 60;
        s->p[FZB_P_OP1 + FZB_OPF_COUNT + FZB_OPF_COARSE] = (uint8_t)(7 + t);
        s->p[FZB_P_OP1 + FZB_OPF_COUNT + FZB_OPF_DECAY] = 50;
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

static void apply_settings(void)             /* the settings that act at once */
{
    uint32_t f = plat_lock();
    if ((set.clock_in != CLK_INT) != (seq.clock == FZB_CLOCK_EXTERNAL))
        fzb_seq_set_clock(&seq, set.clock_in != CLK_INT ? FZB_CLOCK_EXTERNAL : FZB_CLOCK_INTERNAL);
    plat_unlock(f);
    plat_backlight(set.bright * 4u);
    plat_usb_audio_full(set.usb_full);   /* (docs/PHASE0_REPORT.md P10: golden-test recordings at full level) */
}

void app_init(void)
{
    uint32_t t;
    eng_ok = fzb_engine_mem_bytes(FM1_RATE) <= LINE_BYTES &&
             fzb_engine_init(&eng, FM1_RATE, lines, LINE_BYTES) == 0;
    fzb_seq_init(&seq, FM1_RATE);
    memset(&ui, 0, sizeof ui);
    ui.held = -1;
    ui.confirm = NPA;
    for (t = 0; t < FZB_TRACKS; t++)
        ui.lib[t] = NONE8;
    data_boot();
    if (eng_ok)
        project_to_engine();
    apply_settings();
}

/* -------------------------------------------------------------------------------------------------- MIDI --- */
/* What leaves on time: the render queues clock, transport and the sequencer's notes with the moment each is due (one
 * block after the render, as its sound leaves), and the 10 kHz tick sends each then, within 0.1 ms of its sound
 * rather than at the block's edge. Clock and transport go through plat_midi_rt, ahead of the queue */
#define MIDI_Q 64u
static struct {
    uint32_t due[MIDI_Q], pkt[MIDI_Q];
    volatile uint32_t head, tail;              /* the render writes head, the tick tail */
    uint32_t off_due[FZB_TRACKS];             /* each track's note-off */
    volatile uint8_t off_on;
    uint32_t dropped;
} mq;

static void mq_put(uint32_t due, uint32_t pkt)   /* the render */
{
    uint32_t h = mq.head;
    if (h - mq.tail >= MIDI_Q) {
        mq.dropped++;
        return;
    }
    mq.due[h % MIDI_Q] = due;
    mq.pkt[h % MIDI_Q] = pkt;
    mq.head = h + 1u;
}

static int mq_is_due(uint32_t due, uint32_t now)
{
#ifdef PLAT_HOST
    (void)due, (void)now;
    return 1;                                  /* (the simulator's clock is not the audio's: send at once) */
#else
    return (int32_t)(now - due) >= 0;
#endif
}

void app_tick_fast(void)                       /* 10 kHz, in the timer interrupt, also inside the render */
{
    uint32_t now = plat_ticks24(), t;
    while (mq.tail != mq.head && mq_is_due(mq.due[mq.tail % MIDI_Q], now)) {
        uint32_t pkt = mq.pkt[mq.tail % MIDI_Q];
        if ((pkt & 0x0Fu) == 0x0Fu)
            (void)plat_midi_rt(pkt);           /* clock, start, stop, continue */
        else
            plat_midi_send(pkt, TO_USB);
        mq.tail++;
    }
    if (mq.off_on)
        for (t = 0; t < FZB_TRACKS; t++)
            if ((mq.off_on >> t & 1u) && mq_is_due(mq.off_due[t], now)) {
                plat_midi_send(0x08u | (0x80u | (set.midi_ch - 1u)) << 8 | (uint32_t)set.note[t] << 16, TO_USB);
                mq.off_on = (uint8_t)(mq.off_on & ~(1u << t));
            }
}

static void hit_out(uint32_t t, uint32_t vel)  /* main loop: a hit played on the keys, out as a note */
{
    if (!set.notes_out)
        return;
    plat_midi_send(0x09u | (0x90u | (set.midi_ch - 1u)) << 8 | (uint32_t)set.note[t] << 16 | vel << 24, TO_USB);
    plat_midi_send(0x08u | (0x80u | (set.midi_ch - 1u)) << 8 | (uint32_t)set.note[t] << 16, TO_USB);
}

static void midi_in(void)                     /* the render: notes on the channel play their tracks; the clock */
{
    uint32_t pkt;
    int port, t;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu) {
            if ((set.clock_in == CLK_USB && port == PORT_USB) || (set.clock_in == CLK_TRS && port == PORT_TRS))
                fzb_seq_clock_in(&seq, (uint8_t)st, 0);
            continue;
        }
        if (st != (0x90u | (set.midi_ch - 1u)) || !d2)
            continue;
        for (t = 0; t < FZB_TRACKS; t++)
            if (set.note[t] == d1) {
                fzb_trigger(&eng, t, (float)d2 / 127.0f, 0, 0, 0);
                hits++;
            }
    }
}

static void midi_out(uint32_t t0)             /* the render: this block's events, each due as its frame sounds */
{
    static const uint8_t RT[] = {0xF8u, 0xFAu, 0xFCu, 0xFBu};   /* FZB_OUT_CLOCK, START, STOP, CONTINUE */
    uint32_t i, base = t0 + APP_BLOCK * TICKS_PER_FRAME;
    for (i = 0; i < seq.nout; i++) {
        const fzb_seq_out_t *o = &seq.out[i];
        uint32_t due = base + o->offset * TICKS_PER_FRAME, tr = o->track % FZB_TRACKS;
        if (o->type == FZB_OUT_HIT) {
            hits++;
            if (!set.notes_out)
                continue;
            mq_put(due, 0x09u | (0x90u | (set.midi_ch - 1u)) << 8 | (uint32_t)set.note[tr] << 16 |
                            (uint32_t)(o->vel ? o->vel : 1u) << 24);
            mq.off_due[tr] = due + 441u * TICKS_PER_FRAME;   /* its note-off 10 ms later */
            mq.off_on = (uint8_t)(mq.off_on | 1u << tr);
        } else if (o->type >= FZB_OUT_CLOCK && o->type <= FZB_OUT_CONTINUE && set.clock_out) {
            mq_put(due, 0x0Fu | (uint32_t)RT[o->type - FZB_OUT_CLOCK] << 8);
        }
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i, t0 = plat_ticks24();
    float g = (float)master_q12 * (1.0f / 4096.0f) * 8388607.0f;
    if (!eng_ok || n > APP_BLOCK) {
        for (i = 0; i < 2u * n; i++)
            lr[i] = 0;
        return;
    }
    midi_in();
    fzb_seq_render(&seq, &proj, &eng, n);
    midi_out(t0);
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

/* ------------------------------------------------------------------------------- backup and restore (USB) --- */
int app_backup_playing(void) { return seq.playing; }

void app_backup_flush(void)                   /* a backup starts: a save under way finishes first; unsaved work stays */
{                                             /* unsaved (a backup holds the slots' last saves, as the files do) */
    while (dt.job == JOB_SAVE || dt.job == JOB_IMPORT)
        data_tick(1);
}

void app_backup_hold(int on) { dt.hold = (uint8_t)(on != 0); }

void app_backup_restored(void)                /* everything from the flash again; the scratch's old copy dropped */
{
    uint32_t t, f = plat_lock();
    fzb_seq_stop(&seq);
    plat_unlock(f);
    dt.hold = 0;
    dt.job = JOB_NONE;
    files_abandon();
    settings_load();
    slot_load(set.slot);
    data_clean();
    for (t = 0; t < FZB_SLOTS; t++)
        files_changed(t);
    for (t = 0; t < FZB_TRACKS; t++)
        ui.lib[t] = NONE8;
    project_to_engine();
    apply_settings();
    ui_say("RESTORED", "", 0);
}

/* -------------------------------------------------------------------------------------------- the frame --- */
void app_input_only(void) { input(); }

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw(1);
    ui.lights_sig_ok = 0;
}

void app_frame(void)
{
    input();
    data_tick(seq.playing);
    if (ann_on() && ann_where())
        say_where();
    ann_tick(plat_ms());
    draw(0);
    lights();
}

#ifdef PLAT_HOST
/* the simulator's own: the scripts in app/tests */
static void host_groove(uint32_t v)           /* a test pattern into the pattern playing (14 steps on for odd v, 22 for even) */
{
    fzb_pattern_t *p = pat();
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

static int host_file_ok = -1, host_file_put = -1;
static void host_file(int put, uint32_t s, const char *path)
{
    static uint8_t want[FZB_FILE_MAX + 16u], got[FZB_FILE_MAX + 16u];
    FILE *f = fopen(path, "rb");
    uint32_t n = f ? (uint32_t)fread(want, 1, sizeof want, f) : 0u, off;
    plat_file_info_t fi;
    if (f)
        fclose(f);
    if (put) {
        int r = n ? app_file_begin(s, n) : -1;
        for (off = 0; !r && off < n; off += 512u)
            r = app_file_write(s, off, want + off, n - off < 512u ? n - off : 512u);
        host_file_put = r ? -1 : app_file_commit(s, n, fzb_crc32(0, want, n));
        return;
    }
    host_file_ok = app_file(s, &fi) == 0 && fi.size == n && (!n || (app_file_read(s, 0, got, n) == 0 && !memcmp(got, want, n)));
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "fzb_groove")) {         /* fzb_groove N: the test pattern N, an edit */
        host_groove((uint32_t)atoi(a));
    } else if (!strcmp(cmd, "fzb_open")) {    /* fzb_open S: slot S (0 to 2), as PROJECT's LOAD with nothing unsaved */
        (void)data_open_slot((uint32_t)atoi(a), 0);
        project_to_engine();
    } else if (!strcmp(cmd, "fzb_cut")) {     /* fzb_cut N: the power fails after the next save's Nth store object */
        data_cut = atoi(a);
    } else if (!strcmp(cmd, "fzb_export")) {  /* fzb_export FILE: the open project as fzb_save_fzb writes it */
        static uint8_t out[FZB_FILE_MAX];
        int32_t n = fzb_save_fzb(&proj, out, sizeof out);
        FILE *f = n > 0 ? fopen(a, "wb") : 0;
        if (f) {
            fwrite(out, 1, (size_t)n, f);
            fclose(f);
        }
    } else if (!strcmp(cmd, "fzb_put") || !strcmp(cmd, "fzb_same")) {
        host_file(cmd[4] == 'p', (uint32_t)atoi(a), b);   /* fzb_put S FILE: FILE sent as project<S+1>.fzb, in */
                                                          /* 512-byte pieces as a computer sends it; fzb_same S FILE: */
                                                          /* the file read back equals FILE (expect file_ok 1) */
    } else {
        return 0;
    }
    return 1;
}

void app_host_reboot(void)                    /* what RAM forgets at a restart */
{
    memset(&proj, 0xA5, sizeof proj);
    memset(&dt, 0, sizeof dt);
    memset(&seq, 0, sizeof seq);
    memset(&ui, 0, sizeof ui);
    memset(&mq, 0, sizeof mq);
    memset(&clip, 0, sizeof clip);
    memset(&fl, 0, sizeof fl);
    data_cut = -1;
}

int app_expect(const char *what, int *got)
{
    static const char *const PAGE_NAME[NPAGES] = {"pattern", "step", "sound", "fm", "macros", "env", "tfx", "mix",
                                                  "mfx", "song", "project", "settings"};
    uint32_t t, i, on = 0;
    if (!strncmp(what, "active", 6))          /* activeN: track N (0..7) sounding */
        *got = fzb_track_active(&eng, atoi(what + 6) % FZB_TRACKS);
    else if (!strncmp(what, "param", 5))      /* paramN: the selected track's sound parameter N */
        *got = snd()->p[atoi(what + 5) % FZB_P_COUNT];
    else if (!strncmp(what, "mparam", 6))     /* mparamN: the master's parameter N */
        *got = proj.master.p[atoi(what + 6) % FZB_M_COUNT];
    else if (!strncmp(what, "is_", 3)) {      /* is_PAGE: 1 when that page shows */
        *got = 0;
        for (i = 0; i < NPAGES; i++)
            if (!strcmp(what + 3, PAGE_NAME[i]))
                *got = ui.page == i;
    } else if (!strcmp(what, "hits"))
        *got = (int)hits;
    else if (!strcmp(what, "playing"))
        *got = seq.playing;
    else if (!strcmp(what, "pattern"))
        *got = (int)cur_pattern();
    else if (!strcmp(what, "track"))
        *got = ui.track;
    else if (!strcmp(what, "section"))
        *got = ui.sec[ui.page];
    else if (!strcmp(what, "spage"))
        *got = ui.spage;
    else if (!strcmp(what, "focus"))          /* the step in focus */
        *got = ui.step;
    else if (!strcmp(what, "tempo"))
        *got = proj.tempo10;
    else if (!strcmp(what, "keys_mode"))
        *got = ui.keys_mode;
    else if (!strcmp(what, "rec"))
        *got = ui.rec;
    else if (!strcmp(what, "fill"))
        *got = seq.fill;
    else if (!strcmp(what, "mutes"))
        *got = proj.mutes;
    else if (!strcmp(what, "solos"))
        *got = seq.solos;
    else if (!strcmp(what, "locks"))
        *got = (int)pat()->nlocks;
    else if (!strcmp(what, "clip"))
        *got = clip.kind;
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
    else if (!strcmp(what, "set_channel"))
        *got = set.midi_ch;
    else if (!strcmp(what, "set_clock"))
        *got = set.clock_in;
    else if (!strcmp(what, "set_dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "received"))       /* project files a computer sent, taken whole */
        *got = (int)fl.received;
    else if (!strcmp(what, "file_ok"))        /* the last fzb_same: 1 the same, 0 not */
        *got = host_file_ok;
    else if (!strcmp(what, "file_put"))       /* the last fzb_put: 0 taken, -1 refused */
        *got = host_file_put;
    else if (!strcmp(what, "importing"))      /* 1 while a project file goes into a slot not open */
        *got = dt.job == JOB_IMPORT;
    else if (!strcmp(what, "song_len"))
        *got = proj.song_len;
    else if (!strcmp(what, "lit_steps")) {    /* the bright step keys, bit i = step key i */
        *got = 0;
        for (i = 0; i < 16u; i++)
            *got |= (int)((ui.lit_keys >> STEP_KEY[i] & 1u) << i);
    } else if (!strcmp(what, "lit_tracks")) { /* the bright track keys, bit t = track t */
        *got = 0;
        for (i = 0; i < FZB_TRACKS; i++)
            *got |= (int)((ui.lit_keys >> TRACK_KEY[i] & 1u) << i);
    } else if (!strncmp(what, "lit_", 4)) {   /* lit_BUTTON: 1 when that button is bright */
        static const char *const BN[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                           "PLAY", "REC", "OCT-", "OCT+"};
        *got = -1;
        for (i = 0; i < NB; i++)
            if (!strcmp(what + 4, BN[i]))
                *got = (int)((ui.lit_buttons >> (i == B_PLAY ? NB : i)) & 1u);
    } else if (!strcmp(what, "name0"))        /* the project name's first letter */
        *got = proj.name[0];
    else if (!strcmp(what, "steps_on")) {     /* the pattern playing: its steps that are on */
        for (t = 0; t < FZB_TRACKS; t++)
            for (i = 0; i < FZB_STEPS; i++)
                on += (uint32_t)fzb_step_on(pat()->step[t][i]);
        *got = (int)on;
    } else if (!strcmp(what, "step_bits")) {  /* the step in focus: on (1) and accent (2) */
        *got = (int)(step_word() & 3u);
    } else if (!strcmp(what, "lock_tune")) {  /* the step lock on track 4's first step: its value, -1 none */
        fzb_lock_t l[FZB_STEP_LOCKS];
        uint32_t n = fzb_pattern_step_locks(pat(), 3, 0, l, FZB_STEP_LOCKS), k;
        *got = -1;
        for (k = 0; k < n; k++)
            if (l[k].param == FZB_P_TUNE)
                *got = (int)l[k].value;
    } else {
        return 0;
    }
    return 1;
}
#endif
