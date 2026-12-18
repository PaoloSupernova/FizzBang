/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's data on the FM-1 (docs/FORMAT.md, "On the FM-1"): the open project, its three slots in fm1-base's store,
 * the settings object and the autosave scratch. Part of app.c's unity build (included there).
 *
 * A slot is a project object (globals, master, song, sounds, and its save stamp) and 16 pattern objects. A save writes
 * the whole project to the scratch first (tagged SAVE, with the new stamp), then each pattern object that changed, then
 * the project object last. So a power cut part way leaves either the old slot whole, or a slot whose project object
 * still has the old stamp while the scratch holds the new save: the next start finishes that save from the scratch.
 *
 * Autosave (docs/PHASE0_REPORT.md P7): with unsaved changes, the sequencer stopped and 5 s without an edit, the project
 * goes to the scratch (tagged AUTO, with the slot's stamp). The next start brings it back, still marked unsaved. The
 * slot keeps the last save; only SAVE writes there.
 *
 * Saves run a step a frame (data_tick), so the main loop never stalls for long: a scratch sector erased a frame, then
 * a part of the project written there a frame (the globals, a sound, a pattern: 3.1 KB at most), then a store object a
 * frame. */
#include "engine/fzb_format.h"
#include "engine/fzb_scratch.h"

#define SLOT_OBJ(s, i) (OBJ_PROJ0 + (s) * FZB_SLOT_OBJS + (i))   /* i 0: the project object; 1 to 16: its patterns */
#define SCR_SECTORS 11u
#define SCR_A PLAT_XDATA1_LO                                 /* 0xE5000: two copies of 11 sectors */
#define SCR_B (SCR_A + SCR_SECTORS * FZB_FLASH_SECTOR)
#define SCR_PREFIX 12u                                       /* 'F' 'Z' 'W' version, kind, slot, 0, 0, stamp */
#define AUTOSAVE_IDLE_MS 5000u
enum { SCR_AUTO = 1, SCR_SAVE = 2 };
enum { JOB_NONE, JOB_SAVE, JOB_AUTO };
enum { ST_ERASE, ST_WRITE, ST_OBJECTS, ST_PROJECT };
typedef char data_check_objs[(FZB_SLOT_OBJS == 1u + FZB_PATTERNS) ? 1 : -1];
typedef char data_check_room[(SCR_B + SCR_SECTORS * FZB_FLASH_SECTOR <= PLAT_XDATA1_HI) ? 1 : -1];

static fzb_project_t proj PLAT_POOL;                         /* the open project (50.5 KB) */
static uint8_t obj_buf[FZB_OBJECT_MAX] __attribute__((aligned(4)));

#ifdef PLAT_HOST
static int data_cut = -1;                                    /* the simulator's power cut: after N store objects */
#define DATA_CUT_TICK(stop) \
    if (data_cut == 0)      \
        stop;
#define DATA_CUT_COUNT() \
    if (data_cut > 0)    \
        data_cut--;
#else
#define DATA_CUT_TICK(stop)
#define DATA_CUT_COUNT()
#endif

static struct {
    uint8_t slot;                  /* the open slot, 0 to 2 */
    uint8_t dirty;                 /* changes since the last save */
    uint32_t edits;                /* a count of changes */
    uint32_t stamp;                /* the open slot's save stamp (its project object's) */
    uint32_t crc[FZB_SLOT_OBJS];   /* what the slot holds, object by object (CRC-32 of each encoding, no stamp) */
    uint32_t idle_since;           /* plat_ms of the last change */
    uint32_t auto_edits;           /* edits when the scratch last took the project (AUTO or SAVE) */
    uint8_t auto_paused;           /* the project did not fit the scratch: autosave waits for a SAVE */
    /* a save or an autosave under way */
    uint8_t job, step, next_obj, net, part;
    uint32_t job_edits, job_stamp;
    fzb_scratch_t scr;
    int err;                       /* the last failure, 0 none */
    uint32_t saves, autosaves, finished, restored, store_fails;   /* counts, for the simulator's checks */
} dt;

/* ------------------------------------------------------------------------------------------ flash and store --- */
static int fl_erase(void *c, uint32_t off)
{
    (void)c;
    return plat_data_erase(off);
}
static int fl_write(void *c, uint32_t off, const void *src, uint32_t n)
{
    (void)c;
    return plat_data_write(off, src, n);
}
static int fl_read(void *c, uint32_t off, void *dst, uint32_t n)
{
    const uint8_t *p = plat_data(off);
    (void)c;
    if (!p || (n && !plat_data(off + n - 1u)))
        return -1;
    memcpy(dst, p, n);
    return 0;
}
static const fzb_flash_t FLASH = {fl_erase, fl_write, fl_read, 0};

static int32_t encode(uint32_t i)                         /* object i of the open project into obj_buf, no stamp */
{
    return i ? fzb_save_object_pattern(&proj.pattern[i - 1u], obj_buf, sizeof obj_buf)
             : fzb_save_object_project(&proj, obj_buf, sizeof obj_buf);
}

static uint32_t encoded_crc(uint32_t i)
{
    int32_t n = encode(i);
    return n > 0 ? fzb_crc32(0, obj_buf, (uint32_t)n) : 0u;
}

static void settings_save(void)
{
    uint8_t b[8] = {'F', 'Z', 'S', 1, 0, 0, 0, 0};
    b[4] = dt.slot;
    if (plat_store_save(OBJ_SETTINGS, b, sizeof b))
        dt.store_fails++;
}

static uint32_t settings_slot(void)
{
    uint8_t b[8];
    if (plat_store_load(OBJ_SETTINGS, b, sizeof b) >= 5 && b[0] == 'F' && b[1] == 'Z' && b[2] == 'S' && b[4] < FZB_SLOTS)
        return b[4];
    return 0;
}

/* -------------------------------------------------------------------------------------------- the open slot --- */
/* slot s into the open project, object by object; what is missing or damaged starts empty. Never half a pattern:
 * each loader leaves a valid pattern or a fresh one */
static void slot_load(uint32_t s)
{
    uint32_t i;
    int n;
    fzb_project_init(&proj);
    dt.stamp = 0;
    n = plat_store_load(SLOT_OBJ(s, 0u), obj_buf, sizeof obj_buf);
    if (n > 0 && fzb_load_object_project(&proj, obj_buf, (uint32_t)n) == FZB_FMT_OK)
        dt.stamp = fzb_object_stamp(obj_buf, (uint32_t)n);
    else if (n <= 0)
        new_project_kit(&proj);                             /* a slot never saved */
    for (i = 0; i < FZB_PATTERNS; i++) {
        n = plat_store_load(SLOT_OBJ(s, 1u + i), obj_buf, sizeof obj_buf);
        if (n > 0)
            (void)fzb_load_object_pattern(&proj.pattern[i], obj_buf, (uint32_t)n);
    }
    for (i = 0; i < FZB_SLOT_OBJS; i++)
        dt.crc[i] = encoded_crc(i);
    dt.slot = (uint8_t)s;
    dt.dirty = 0;
    dt.auto_edits = dt.edits;
    dt.auto_paused = 0;
}

/* one store object of the slot's save, if it changed (the project object always: it carries the stamp). 0 = done */
static int save_object(uint32_t i, uint32_t stamp)
{
    int32_t n = encode(i);
    uint32_t crc;
    if (n <= 0)
        return -1;
    crc = fzb_crc32(0, obj_buf, (uint32_t)n);
    if (i && crc == dt.crc[i])
        return 0;
    if (!i)
        n = fzb_object_add_stamp(obj_buf, n, sizeof obj_buf, stamp);
    if (n <= 0 || plat_store_save(SLOT_OBJ(dt.slot, i), obj_buf, (uint32_t)n)) {
        dt.store_fails++;
        return -1;
    }
    dt.crc[i] = crc;
    if (!i)
        dt.stamp = stamp;
    DATA_CUT_COUNT()
    return 0;
}

/* --------------------------------------------------------------------------------------------- the scratch --- */
/* part `part` of the open project into the scratch (the prefix before part 0; the commit after the last): 1 more to
 * write, 0 current now, -1 failed (the copy given up, the other one still current) */
static int scratch_part(uint32_t kind, uint32_t stamp, uint32_t part)
{
    int32_t n;
    if (part == 0u) {
        uint8_t pre[SCR_PREFIX] = {'F', 'Z', 'W', FZB_FORMAT_VERSION, 0, 0, 0, 0, 0, 0, 0, 0};
        uint32_t i;
        pre[4] = (uint8_t)kind;
        pre[5] = dt.slot;
        for (i = 0; i < 4u; i++)
            pre[8u + i] = (uint8_t)(stamp >> (8u * i));
        if (fzb_scratch_append(&dt.scr, pre, sizeof pre))
            goto fail;
    }
    n = fzb_save_part(&proj, part, obj_buf, sizeof obj_buf);
    if (n < 0 || (n > 0 && fzb_scratch_append(&dt.scr, obj_buf, (uint32_t)n)))
        goto fail;
    if (part + 1u < FZB_PARTS)
        return 1;
    if (fzb_scratch_commit(&dt.scr, kind | (uint32_t)dt.slot << 8) == 0)
        return 0;
fail:
    fzb_scratch_abandon(&dt.scr);
    return -1;
}

/* the scratch's current copy, if it is slot s's: its kind and stamp. 0 = none */
static uint32_t scratch_kind(uint32_t s, uint32_t *stamp)
{
    uint8_t pre[SCR_PREFIX];
    uint32_t len, tag, i;
    if (!fzb_scratch_has(&dt.scr, &len, &tag) || len < SCR_PREFIX || (tag >> 8 & 0xFFu) != s ||
        fzb_scratch_read(&dt.scr, 0, pre, sizeof pre) || pre[0] != 'F' || pre[1] != 'Z' || pre[2] != 'W' ||
        pre[5] != s || (pre[4] != SCR_AUTO && pre[4] != SCR_SAVE))
        return 0;
    for (*stamp = 0, i = 0; i < 4u; i++)
        *stamp |= (uint32_t)pre[8u + i] << (8u * i);
    return pre[4];
}

/* the scratch's project into p: section by section, each read bounded. 0 = loaded; else p is a fresh project */
static int scratch_load(fzb_project_t *p)
{
    uint8_t pre[SCR_PREFIX], h[4];
    uint32_t len, tag, off = SCR_PREFIX;
    fzb_project_init(p);
    if (!fzb_scratch_has(&dt.scr, &len, &tag) || len < SCR_PREFIX || fzb_scratch_read(&dt.scr, 0, pre, sizeof pre) ||
        pre[0] != 'F' || pre[1] != 'Z' || pre[2] != 'W' || !pre[3] || pre[3] > FZB_FORMAT_VERSION)
        return -1;
    while (off < len) {
        uint32_t n;
        if (len - off < 4u || fzb_scratch_read(&dt.scr, off, h, 4u))
            break;
        n = (uint32_t)h[2] | (uint32_t)h[3] << 8;
        if (n > sizeof obj_buf || n > len - off - 4u || fzb_scratch_read(&dt.scr, off + 4u, obj_buf, n))
            break;
        fzb_load_section(p, h[0], h[1], obj_buf, n);
        off += 4u + n;
    }
    if (off != len) {
        fzb_project_init(p);
        return -1;
    }
    return fzb_load_finish(p, pre[3]) == FZB_FMT_OK ? 0 : -1;
}

/* ------------------------------------------------------------------------------------------------- the API --- */
static void data_message(const char *a, const char *b);     /* (app.c: the screen and the screen reader) */

void data_touch(void)                                       /* the open project changed */
{
    dt.edits++;
    dt.dirty = 1;
    dt.idle_since = plat_ms();
}

static void job_finish(void)
{
    dt.job = JOB_NONE;
}

/* slot s opened: loaded, then its save that a power cut stopped finished, or its unsaved work brought back from the
 * scratch (still unsaved). The scratch holds one slot's unsaved work until the next autosave or save replaces it, so
 * opening that slot again later brings it back too */
static void slot_open(uint32_t s)
{
    uint32_t stamp = 0, kind;
    slot_load(s);
    kind = scratch_kind(s, &stamp);
    if (kind == SCR_SAVE && stamp == dt.stamp + 1u) {       /* a save was cut short: finish it, the project last */
        uint32_t i, ok = 1;
        if (scratch_load(&proj)) {
            slot_load(s);
            return;
        }
        for (i = 1; i <= FZB_SLOT_OBJS; i++)
            ok &= save_object(i % FZB_SLOT_OBJS, stamp) == 0;
        dt.finished++;
        if (!ok) {
            dt.dirty = 1;
            dt.edits++;
        }
        dt.auto_edits = dt.edits;
        data_message(ok ? "SAVE FINISHED" : "SAVE FAILED", "");
    } else if (kind == SCR_AUTO && stamp == dt.stamp) {     /* unsaved work since the slot's last save */
        if (scratch_load(&proj)) {
            slot_load(s);
            return;
        }
        dt.restored++;
        dt.dirty = 1;
        dt.edits++;
        dt.auto_edits = dt.edits;
        data_message("UNSAVED WORK", "RESTORED");
    }
}

static void data_boot(void)                                 /* the start: the scratch found, the last slot opened */
{
    memset(&dt, 0, sizeof dt);
    fzb_scratch_open(&dt.scr, &FLASH, SCR_A, SCR_B, SCR_SECTORS);
    slot_open(settings_slot());
}

void data_open(uint32_t s)                                  /* another slot: unsaved changes in this one are dropped */
{
    if (s >= FZB_SLOTS || dt.job)
        return;
    slot_open(s);
    settings_save();
}

int data_save(void)                    /* SAVE: 0 = started (it runs in data_tick), 1 = nothing to save, -1 = busy */
{
    if (!dt.dirty && dt.job != JOB_SAVE) {                  /* (the slot holds it already) */
        data_message("SAVED", "");
        return 1;
    }
    if (dt.job == JOB_AUTO) {
        fzb_scratch_abandon(&dt.scr);
        dt.job = JOB_NONE;
    }
    if (dt.job)
        return -1;
    dt.job = JOB_SAVE;
    dt.step = ST_ERASE;
    dt.job_edits = dt.edits;
    dt.job_stamp = dt.stamp + 1u;
    dt.net = 1;
    dt.err = 0;
    fzb_scratch_begin(&dt.scr);
    return 0;
}

int data_busy(void) { return dt.job != JOB_NONE; }
int data_saving(void) { return dt.job == JOB_SAVE; }

/* main loop, each frame: a save's next step; an autosave's, or the start of one */
static void data_tick(int playing)
{
    int r;
    uint32_t now = plat_ms();
    DATA_CUT_TICK(return)                                   /* (the power is off: nothing more happens) */
    if (dt.job == JOB_NONE) {
        if (dt.dirty && !playing && !dt.auto_paused && dt.edits != dt.auto_edits &&
            now - dt.idle_since >= AUTOSAVE_IDLE_MS) {
            dt.job = JOB_AUTO;
            dt.step = ST_ERASE;
            fzb_scratch_begin(&dt.scr);
        }
        return;
    }
    if (dt.job == JOB_AUTO && playing) {                    /* autosave only while stopped: try again later */
        fzb_scratch_abandon(&dt.scr);
        job_finish();
        return;
    }
    switch (dt.step) {
    case ST_ERASE:
        r = fzb_scratch_erase_step(&dt.scr);
        if (r == 0) {
            dt.step = ST_WRITE;
            dt.part = 0;
        } else if (r < 0) {
            fzb_scratch_abandon(&dt.scr);
            if (dt.job == JOB_SAVE) {
                dt.net = 0;                                 /* (no net: the slot's objects still go, project last) */
                dt.step = ST_OBJECTS;
                dt.next_obj = 1;
            } else {
                dt.err = r;
                job_finish();
            }
        }
        break;
    case ST_WRITE:                                          /* a part a frame */
        if (dt.part == 0u)
            dt.job_edits = dt.job == JOB_AUTO ? dt.edits : dt.job_edits;
        r = scratch_part(dt.job == JOB_AUTO ? SCR_AUTO : SCR_SAVE, dt.job == JOB_AUTO ? dt.stamp : dt.job_stamp,
                         dt.part++);
        if (r > 0)
            break;
        if (dt.job == JOB_AUTO) {
            if (r == 0) {
                dt.auto_edits = dt.job_edits;
                dt.autosaves++;
            } else {
                dt.auto_paused = 1;                         /* too big for the scratch: SAVE writes the slot */
                data_message("AUTOSAVE", "PAUSED");
            }
            job_finish();
        } else {
            dt.net = r == 0;                                /* (no copy there: the slot's objects still go) */
            dt.step = ST_OBJECTS;
            dt.next_obj = 1;
        }
        break;
    case ST_OBJECTS:                                        /* one pattern object a frame, those that changed */
        while (dt.next_obj < FZB_SLOT_OBJS) {
            uint32_t i = dt.next_obj++;
            int32_t n = encode(i);
            if (n > 0 && fzb_crc32(0, obj_buf, (uint32_t)n) == dt.crc[i])
                continue;                                   /* (unchanged: costs no flash, so on to the next) */
            if (save_object(i, dt.job_stamp))
                dt.err = -1;
            break;
        }
        if (dt.next_obj >= FZB_SLOT_OBJS)
            dt.step = ST_PROJECT;
        break;
    case ST_PROJECT:
        if (!dt.err && save_object(0, dt.job_stamp))
            dt.err = -1;
        if (!dt.err) {
            dt.saves++;
            dt.dirty = dt.edits != dt.job_edits;            /* (a change made while it saved stays unsaved) */
            dt.auto_edits = dt.job_edits;
            dt.auto_paused = 0;
            data_message("SAVED", "");
        } else {
            data_message("SAVE FAILED", "");
        }
        job_finish();
        break;
    }
}
