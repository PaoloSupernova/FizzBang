/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* FizzBang's projects as files for a computer: fm1-base's companion services (base/docs/COMPANION.md) show the three
 * slots as project1.fzb, project2.fzb and project3.fzb, each the slot's last save (docs/FORMAT.md, "Projects as
 * files"). Part of app.c's unity build, after data.c.
 *
 * Reading builds the .fzb as it is read, from the slot's store objects: the 16-byte header, then each object's sections
 * in order (the project object's, then patterns 1 to 16), each pattern section's index set to its number, the save
 * stamp left out. The store objects hold the same sections a .fzb does, so nothing is decoded. A slot never saved is
 * an empty file.
 *
 * Writing takes the .fzb into the autosave scratch as it comes (its header checked first, then each section's head as
 * it passes, each piece erasing only the sectors it needs), checks its CRC-32 when it is whole, and commits it there
 * as a save of that slot (data.c's kind SAVE, with the slot's stamp + 1). Until then the slot and the scratch's old
 * copy stay as they were. From then a power cut changes nothing: the next start finishes it. The slot open now takes
 * it as a LOAD does, and saves it a step a frame (data.c's SAVE); another slot gets its objects from the scratch a step
 * a frame (JOB_IMPORT), the project object last, without being opened.
 *
 * The scratch holds the open project's unsaved changes between autosaves. A file sent takes it, so the next autosave
 * comes as soon as the panel is idle; until then those changes are in RAM only. A file takes 44,940 bytes at most (its
 * header and the scratch's room: about 14 patterns full of locks); a bigger one is refused at its begin. */

#define FILE_HEAD FZB_FILE_HEADER
#define SCR_ROOM (SCR_SECTORS ? 4056u + (SCR_SECTORS - 1u) * 4088u : 0u)   /* fzb_scratch_capacity: 44,936 */
static const char *const FILE_NAME[FZB_SLOTS] = {"project1.fzb", "project2.fzb", "project3.fzb"};
static const char *const SLOT_NAME[FZB_SLOTS] = {"PROJECT 1", "PROJECT 2", "PROJECT 3"};   /* (the screen's) */

static struct {
    uint8_t ok[FZB_SLOTS];                       /* the figures below are current */
    uint16_t part[FZB_SLOTS][FZB_SLOT_OBJS];     /* each object's bytes in the file */
    uint32_t size[FZB_SLOTS], crc[FZB_SLOTS];
    uint8_t version[FZB_SLOTS];
    /* a write under way */
    uint8_t w_slot;                              /* its slot + 1; 0 none */
    uint8_t w_head[FILE_HEAD];
    uint32_t w_size, w_got, w_crc, w_at;
    uint8_t p_h[4], p_hn;                        /* the sections as they pass: the head being gathered */
    uint32_t p_left, p_proj, p_pats;             /* the payload bytes left; the project object's bytes; patterns seen */
    uint8_t p_project;                           /* a PROJECT section came */
    uint32_t received;                           /* project files taken whole (the simulator's checks) */
} fl;

static void files_changed(uint32_t s)
{
    if (s < FZB_SLOTS)
        fl.ok[s] = 0;
}

static uint32_t fz_rd16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static uint32_t fz_rd32(const uint8_t *b) { return fz_rd16(b) | fz_rd16(b + 2) << 16; }

/* an empty pattern's section, as fzb_save_fzb writes it (format.c put_pattern, fzb_pattern_init): length 16, each
 * track's length and swing 0 (the pattern's), no steps from the default, no locks. A save writes no object for a
 * pattern that is empty and was empty, so a slot's file gets this in its place, and reads as fzb_save_fzb writes */
static const uint8_t EMPTY_PATTERN[4u + 27u] = {FZB_SEC_PATTERN, 0, 27, 0, 16};

/* object i of slot s into fzb_io_buf: its sections' bytes in the file (from fzb_io_buf + 4), a pattern's index set
 * to its number, up to the save stamp. 0: none */
static uint32_t obj_part(uint32_t s, uint32_t i)
{
    uint8_t *b = fzb_io_buf;
    int n = plat_store_load(SLOT_OBJ(s, i), b, FZB_OBJECT_MAX);
    uint32_t pos = 4u;
    if (n < 4 || b[0] != 'F' || b[1] != 'Z' || b[2] != (i ? FZB_OBJ_PATTERN : FZB_OBJ_PROJECT))
        n = 4;                                              /* (none, or damaged: the loader takes it as empty) */
    if (i && (n < 8 || b[4] != FZB_SEC_PATTERN)) {          /* (a pattern with no section: the empty one) */
        memcpy(b + 4, EMPTY_PATTERN, sizeof EMPTY_PATTERN);
        b[5] = (uint8_t)(i - 1u);
        return sizeof EMPTY_PATTERN;
    }
    while (pos + 4u <= (uint32_t)n) {
        uint32_t len = fz_rd16(b + pos + 2u);
        if (len > (uint32_t)n - pos - 4u || b[pos] == FZB_SEC_STAMP)
            break;
        if (i && b[pos] == FZB_SEC_PATTERN)
            b[pos + 1u] = (uint8_t)(i - 1u);
        pos += 4u + len;
    }
    return pos - 4u;
}

static int slot_scan(uint32_t s)                /* the file's size, CRC-32 and parts: 0, or -1 never saved */
{
    uint32_t i, body = 0, crc = 0;
    if (fl.ok[s])
        return fl.size[s] ? 0 : -1;
    fl.size[s] = 0;
    if (plat_store_load(SLOT_OBJ(s, 0u), fzb_io_buf, FZB_OBJECT_MAX) < 4) {
        fl.ok[s] = 1;
        return -1;
    }
    fl.version[s] = fzb_io_buf[3];
    for (i = 0; i < FZB_SLOT_OBJS; i++) {
        uint32_t n = obj_part(s, i);
        fl.part[s][i] = (uint16_t)n;
        crc = fzb_crc32(crc, fzb_io_buf + 4, n);
        body += n;
    }
    fl.size[s] = fl.part[s][0] ? FILE_HEAD + body : 0u;
    fl.crc[s] = crc;
    fl.ok[s] = 1;
    return fl.size[s] ? 0 : -1;
}

static void file_head(uint32_t s, uint8_t *h)
{
    uint32_t i, body = fl.size[s] - FILE_HEAD;
    h[0] = 'F', h[1] = 'Z', h[2] = 'B', h[3] = 'P';
    h[4] = fl.version[s], h[5] = 0;
    h[6] = FILE_HEAD, h[7] = 0;
    for (i = 0; i < 4u; i++) {
        h[8u + i] = (uint8_t)(body >> (8u * i));
        h[12u + i] = (uint8_t)(fl.crc[s] >> (8u * i));
    }
}

#define FILE_WAIT_MS 10000u                    /* a write with nothing new for this long is given up (a cable pulled) */

static void files_abandon(void)                /* a write under way given up: the slot and the scratch's old copy stay */
{
    if (fl.w_slot) {
        fl.w_slot = 0;
        fzb_scratch_abandon(&dt.scr);
    }
}

static int files_tick(void)                    /* data_tick: 1 = a write holds the scratch (no autosave meanwhile) */
{
    if (fl.w_slot && plat_ms() - fl.w_at > FILE_WAIT_MS)
        files_abandon();
    return fl.w_slot != 0;
}

/* the body's sections checked as they pass: each a type this version knows, each pattern once and in range, every
 * section small enough for the object it goes in. 0 = fine so far */
static int sections_check(const uint8_t *src, uint32_t n)
{
    while (n) {
        if (fl.p_left) {
            uint32_t m = fl.p_left < n ? fl.p_left : n;
            fl.p_left -= m;
            src += m, n -= m;
            continue;
        }
        fl.p_h[fl.p_hn++] = *src++;
        n--;
        if (fl.p_hn == 4u) {
            uint32_t type = fl.p_h[0], index = fl.p_h[1], len = fz_rd16(fl.p_h + 2);
            fl.p_hn = 0;
            fl.p_left = len;
            if (type == FZB_SEC_PATTERN) {
                if (index >= FZB_PATTERNS || fl.p_pats >> index & 1u || 8u + len > FZB_OBJECT_MAX)
                    return -1;
                fl.p_pats |= 1u << index;
            } else if (type == FZB_SEC_PROJECT || type == FZB_SEC_SOUND || type == FZB_SEC_SONG ||
                       type == FZB_SEC_MASTER) {
                fl.p_proj += 4u + len;
                fl.p_project |= type == FZB_SEC_PROJECT;
                if (4u + fl.p_proj + 8u > FZB_OBJECT_MAX)   /* (the object's head; its stamp after) */
                    return -1;
            } else {
                return -1;
            }
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------------------------ the platform's --- */
int app_file_busy(void) { return seq.playing || dt.job == JOB_SAVE || dt.job == JOB_IMPORT || dt.hold; }

int app_file(uint32_t i, plat_file_info_t *f)
{
    if (i >= FZB_SLOTS)
        return -1;
    (void)slot_scan(i);
    f->name = FILE_NAME[i];
    f->kind = PLAT_FK_PROJECT;
    f->flags = PLAT_FF_READ | PLAT_FF_WRITE;
    f->size = fl.size[i];
    f->room = FILE_HEAD + SCR_ROOM - SCR_PREFIX;            /* what the scratch takes: about 14 full patterns */
    return 0;
}

int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n)
{
    uint8_t h[FILE_HEAD];
    uint32_t k = 0, base = FILE_HEAD;
    if (i >= FZB_SLOTS)
        return -1;
    if (dt.job == JOB_SAVE || dt.job == JOB_IMPORT)
        return 1;                                           /* (a slot being written: not now, APP_FILE_READ_BUSY) */
    if (slot_scan(i) || off > fl.size[i] || n > fl.size[i] - off)
        return -1;
    if (off < FILE_HEAD) {
        uint32_t m = FILE_HEAD - off < n ? FILE_HEAD - off : n;
        file_head(i, h);
        memcpy(dst, h + off, m);
        dst += m, off += m, n -= m;
    }
    while (n && k < FZB_SLOT_OBJS) {                       /* the objects the rest falls in, each loaded as it comes */
        uint32_t len = fl.part[i][k];
        if (off < base + len) {
            uint32_t at = off - base, m = len - at < n ? len - at : n;
            if (obj_part(i, k) != len)
                return -1;                                  /* (it changed under the read: start again) */
            memcpy(dst, fzb_io_buf + 4u + at, m);
            dst += m, off += m, n -= m;
        }
        base += len;
        k++;
    }
    return n ? -1 : 0;
}

int app_file_begin(uint32_t i, uint32_t size)
{
    if (i >= FZB_SLOTS || size <= FILE_HEAD || size - FILE_HEAD > SCR_ROOM - SCR_PREFIX)
        return -1;
    if (i == dt.slot && dt.dirty)
        return -1;                                          /* (the open project has changes not saved: save first) */
    if (dt.job == JOB_AUTO || dt.job == JOB_CLEAN) {        /* (the scratch's: this file takes it instead) */
        fzb_scratch_abandon(&dt.scr);
        dt.job = JOB_NONE;
    }
    files_abandon();
    fl.w_got = fl.w_crc = 0;
    fl.p_hn = fl.p_project = 0;
    fl.p_left = fl.p_proj = fl.p_pats = 0;
    fl.w_slot = (uint8_t)(i + 1u);
    fl.w_size = size;
    fl.w_at = plat_ms();
    fzb_scratch_begin(&dt.scr);
    return 0;
}

int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n)
{
    if (fl.w_slot != i + 1u || off != fl.w_got || n > fl.w_size - off)
        return -1;
    fl.w_at = plat_ms();
    while (n && fl.w_got < FILE_HEAD) {                     /* the header: kept, checked once whole */
        fl.w_head[fl.w_got++] = *src++;
        n--;
        if (fl.w_got == FILE_HEAD) {
            uint8_t pre[SCR_PREFIX] = {'F', 'Z', 'W', 0, SCR_SAVE, 0, 0, 0, 0, 0, 0, 0};
            uint32_t stamp, k, ver = fz_rd16(fl.w_head + 4);
            int m;
            if (memcmp(fl.w_head, "FZBP", 4) || !ver || ver > FZB_FORMAT_VERSION || fz_rd16(fl.w_head + 6) != FILE_HEAD ||
                fz_rd32(fl.w_head + 8) != fl.w_size - FILE_HEAD) {
                fl.w_slot = 0;
                return -1;
            }
            m = plat_store_load(SLOT_OBJ(i, 0u), fzb_io_buf, FZB_OBJECT_MAX);
            stamp = (m > 0 ? fzb_object_stamp(fzb_io_buf, (uint32_t)m) : 0u) + 1u;
            pre[3] = (uint8_t)ver;
            pre[5] = (uint8_t)i;
            for (k = 0; k < 4u; k++)
                pre[8u + k] = (uint8_t)(stamp >> (8u * k));
            if (fzb_scratch_prepare(&dt.scr, SCR_PREFIX) || fzb_scratch_append(&dt.scr, pre, SCR_PREFIX)) {
                fl.w_slot = 0;
                return -1;
            }
        }
    }
    if (n) {
        if (sections_check(src, n) || fzb_scratch_prepare(&dt.scr, n) || fzb_scratch_append(&dt.scr, src, n)) {
            fl.w_slot = 0;
            return -1;
        }
        fl.w_crc = fzb_crc32(fl.w_crc, src, n);
        fl.w_got += n;
    }
    return 0;
}

/* the scratch's sections: the k-th after the prefix (its type, index, length and where its payload starts). 0 = there */
static int scr_section(uint32_t k, uint8_t *type, uint8_t *index, uint32_t *len, uint32_t *at)
{
    uint32_t total, tag, off = SCR_PREFIX, j;
    uint8_t h[4];
    if (!fzb_scratch_has(&dt.scr, &total, &tag))
        return -1;
    for (j = 0; off + 4u <= total; j++) {
        if (fzb_scratch_read(&dt.scr, off, h, 4u))
            return -1;
        *len = fz_rd16(h + 2);
        if (*len > total - off - 4u)
            return -1;
        if (j == k) {
            *type = h[0];
            *index = h[1];
            *at = off + 4u;
            return 0;
        }
        off += 4u + *len;
    }
    return -1;
}

/* JOB_IMPORT's next object: patterns 1 to 16 (each from its section, or empty when the file has none for it), then
 * the project object (every other section, then the stamp). 1 = more to do, 0 done, -1 failed */
static int import_step(void)
{
    uint32_t i = dt.next_obj, k, len, at, n = 4u;
    uint8_t type, index;
    uint8_t *b = fzb_io_buf;                                /* (each object built whole, then written) */
    b[0] = 'F', b[1] = 'Z', b[2] = (uint8_t)(i ? FZB_OBJ_PATTERN : FZB_OBJ_PROJECT), b[3] = dt.imp_version;
    for (k = 0; scr_section(k, &type, &index, &len, &at) == 0; k++) {
        int take = i ? type == FZB_SEC_PATTERN && index == i - 1u : type != FZB_SEC_PATTERN && type != FZB_SEC_STAMP;
        if (!take)
            continue;
        if (n + 4u + len > FZB_OBJECT_MAX - 8u || fzb_scratch_read(&dt.scr, at, b + n + 4u, len))
            goto fail;
        b[n] = type, b[n + 1u] = i ? 0u : index, b[n + 2u] = (uint8_t)len, b[n + 3u] = (uint8_t)(len >> 8);
        n += 4u + len;
        if (i)
            break;                                          /* (one pattern section an object) */
    }
    if (!i) {
        int32_t m = fzb_object_add_stamp(b, (int32_t)n, FZB_OBJECT_MAX, dt.job_stamp);
        if (m < 0 || plat_store_save(SLOT_OBJ(dt.imp_slot, 0u), b, (uint32_t)m))
            goto fail;
        files_changed(dt.imp_slot);
        fl.received++;
        if (dt.dirty)
            dt.auto_edits = dt.edits - 1u;                  /* (the open project's autosave copy went: another soon) */
        data_message(SLOT_NAME[dt.imp_slot], "RECEIVED");
        return 0;
    }
    if (plat_store_save(SLOT_OBJ(dt.imp_slot, i), b, n))
        goto fail;
    DATA_CUT_COUNT()
    files_changed(dt.imp_slot);
    dt.next_obj = (uint8_t)((i + 1u) % FZB_SLOT_OBJS);     /* 16, then 0: the project object last */
    return 1;
fail:
    dt.store_fails++;
    data_message("SAVE FAILED", "");
    return -1;
}

static void import_start(uint32_t s, uint32_t stamp, uint32_t version)
{
    dt.job = JOB_IMPORT;
    dt.imp_slot = (uint8_t)s;
    dt.imp_version = (uint8_t)version;
    dt.job_stamp = stamp;
    dt.next_obj = 1;
}

/* the start: the scratch holds a project file for another slot, one past that slot's stamp: a power cut stopped it */
static void import_finish_boot(void)
{
    uint8_t pre[SCR_PREFIX];
    uint32_t len, tag, stamp, s, k;
    int m;
    if (!fzb_scratch_has(&dt.scr, &len, &tag) || len < SCR_PREFIX || fzb_scratch_read(&dt.scr, 0, pre, SCR_PREFIX) ||
        memcmp(pre, "FZW", 3) || pre[4] != SCR_SAVE || (s = pre[5]) >= FZB_SLOTS || s == dt.slot)
        return;
    for (stamp = 0, k = 0; k < 4u; k++)
        stamp |= (uint32_t)pre[8u + k] << (8u * k);
    m = plat_store_load(SLOT_OBJ(s, 0u), fzb_io_buf, FZB_OBJECT_MAX);
    if (stamp == (m > 0 ? fzb_object_stamp(fzb_io_buf, (uint32_t)m) : 0u) + 1u)
        import_start(s, stamp, pre[3]);
}

int app_file_commit(uint32_t i, uint32_t size, uint32_t crc)
{
    (void)crc;
    if (fl.w_slot != i + 1u || fl.w_got != size || size != fl.w_size || fl.w_crc != fz_rd32(fl.w_head + 12) ||
        fl.p_hn || fl.p_left || !fl.p_project) {
        files_abandon();
        return -1;
    }
    if (fzb_scratch_commit(&dt.scr, SCR_SAVE | i << 8)) {
        files_abandon();
        return -1;
    }
    fl.w_slot = 0;
    files_changed(i);
    if (i == dt.slot) {                                     /* the slot open: as a LOAD, saved a step a frame */
        uint32_t stamp = dt.stamp + 1u, t;
        transport_stop();
        if (scratch_load(&proj)) {
            slot_load(i);
            project_to_engine();
            return -1;
        }
        project_to_engine();
        for (t = 0; t < FZB_TRACKS; t++)
            ui.lib[t] = NONE8;
        dt.force = 1;
        dt.net = 1;
        dt.job_edits = dt.edits;
        dt.job_stamp = stamp;
        dt.job = JOB_SAVE;
        dt.step = ST_OBJECTS;
        dt.next_obj = 1;
        dt.err = 0;
        dt.dirty = 1;
        fl.received++;
        data_message(SLOT_NAME[i], "RECEIVED");
    } else {
        uint8_t pre[SCR_PREFIX];
        uint32_t k, stamp = 0;
        if (fzb_scratch_read(&dt.scr, 0, pre, SCR_PREFIX))
            return -1;
        for (k = 0; k < 4u; k++)
            stamp |= (uint32_t)pre[8u + k] << (8u * k);
        import_start(i, stamp, pre[3]);
    }
    return 0;
}

int app_file_delete(uint32_t i)
{
    (void)i;
    return -1;                                              /* (not offered: PLAT_FF_DELETE is not set) */
}
