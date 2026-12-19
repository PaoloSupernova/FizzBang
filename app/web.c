/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The browser emulator's own exports (app.h APP_WEB; fm1-base's web/emu/emu_web.c includes this after the app, in the
 * same unit, where __attribute__ works again): for app/web/emu/app_worklet.js, the open project as a .fzb file, out
 * and in, and an offline render of the pattern or the song for a WAV file, on an engine and a sequencer of their own
 * at 44,100 Hz, so the emulator's sound goes on meanwhile. Not on the FM-1. */
#include "engine/fzb_offline.h"

#define WEB_EXPORT __attribute__((used, visibility("default")))
#define WEB_RATE 44100u
static uint8_t web_fzb[FZB_FILE_MAX];
static fzb_project_t web_tmp;
static fzb_offline_t web_wav;
static int16_t web_lines[LINE_BYTES / 2u];
static float web_out[2u * 4096u];

WEB_EXPORT uint8_t *fzb_web_buf(void) { return web_fzb; }
WEB_EXPORT float *fzb_web_wav_buf(void) { return web_out; }
WEB_EXPORT int32_t fzb_web_export(void) { return fzb_save_fzb(&proj, web_fzb, sizeof web_fzb); }
WEB_EXPORT const char *fzb_web_name(void) { return proj.name; }   /* the project's name (for the file's) */
WEB_EXPORT uint32_t fzb_web_pattern(void) { return cur_pattern() + 1u; }   /* the pattern shown, 1 to 16 */
WEB_EXPORT uint32_t fzb_web_song_len(void) { return proj.song_len; }

WEB_EXPORT int32_t fzb_web_import(uint32_t n)  /* a .fzb into the open project, unsaved: 0, or the format's error */
{
    uint32_t t, f;
    int e = fzb_load_fzb(&web_tmp, web_fzb, n > sizeof web_fzb ? sizeof web_fzb : n);
    if (e != FZB_FMT_OK) {
        ui_say("NOT A PROJECT", fzb_fmt_error(e), 1);
        return e;
    }
    transport_stop();
    f = plat_lock();
    proj = web_tmp;
    plat_unlock(f);
    for (t = 0; t < FZB_TRACKS; t++)
        ui.lib[t] = NONE8;
    project_to_engine();
    select_pattern(0);
    data_touch();
    ui_say("PROJECT LOADED", "UNSAVED", 0);
    return 0;
}

WEB_EXPORT uint32_t fzb_web_wav_begin(int song, uint32_t loops)   /* its length in frames, the tail included */
{
    return fzb_offline_begin(&web_wav, &proj, cur_pattern(), song, loops, WEB_RATE, web_lines, sizeof web_lines);
}

WEB_EXPORT uint32_t fzb_web_wav_render(uint32_t max)   /* the next frames into fzb_web_wav_buf: how many */
{
    return fzb_offline_render(&web_wav, &proj, web_out, max < 4096u ? max : 4096u);
}
