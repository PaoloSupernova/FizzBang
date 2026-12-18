/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The .fzb format and the store objects (fzb_format.h, docs/FORMAT.md). All multi-byte numbers little-endian. */
#include "fzb_format.h"

/* ------------------------------------------------------------------------------------------------- CRC-32 --- */
uint32_t fzb_crc32(uint32_t crc, const void *p, uint32_t n)
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu,
    };
    const uint8_t *b = (const uint8_t *)p;
    crc = ~crc;
    while (n--) {
        crc ^= *b++;
        crc = (crc >> 4) ^ T[crc & 15u];
        crc = (crc >> 4) ^ T[crc & 15u];
    }
    return ~crc;
}

const char *fzb_fmt_error(int e)
{
    switch (e) {
    case FZB_FMT_OK:
        return "OK";
    case FZB_FMT_E_SHORT:
        return "FILE CUT SHORT";
    case FZB_FMT_E_MAGIC:
        return "NOT A PROJECT";
    case FZB_FMT_E_CRC:
        return "FILE DAMAGED";
    case FZB_FMT_E_NEWER:
        return "NEWER VERSION";
    case FZB_FMT_E_SPACE:
        return "NO ROOM";
    default:
        return "BAD FILE";
    }
}

/* ------------------------------------------------------------------------------------------------- writing --- */
typedef struct {
    uint8_t *b;
    uint32_t cap, n, sec;
    int full;
} wr_t;

static void put8(wr_t *w, uint32_t v)
{
    if (w->n < w->cap)
        w->b[w->n++] = (uint8_t)v;
    else
        w->full = 1;
}
static void put16(wr_t *w, uint32_t v)
{
    put8(w, v);
    put8(w, v >> 8);
}
static void put32(wr_t *w, uint32_t v)
{
    put16(w, v);
    put16(w, v >> 16);
}
static void put_str(wr_t *w, const char *s, uint32_t n)       /* fixed width, NUL padded */
{
    uint32_t i, end = 0;
    for (i = 0; i < n; i++) {
        if (!end && !s[i])
            end = 1;
        put8(w, end ? 0u : (uint8_t)s[i]);
    }
}
static void sec_begin(wr_t *w, uint32_t type, uint32_t index)
{
    put8(w, type);
    put8(w, index);
    w->sec = w->n;
    put16(w, 0);                                /* the length, filled in by sec_end */
}
static void sec_end(wr_t *w)
{
    uint32_t len = w->n - w->sec - 2u;
    if (!w->full && len <= 0xFFFFu) {
        w->b[w->sec] = (uint8_t)len;
        w->b[w->sec + 1u] = (uint8_t)(len >> 8);
    } else {
        w->full = 1;
    }
}

static void put_project(wr_t *w, const fzb_project_t *p)
{
    uint32_t i;
    sec_begin(w, FZB_SEC_PROJECT, 0);
    put_str(w, p->name, FZB_NAME_LEN);
    put16(w, p->tempo10);
    put8(w, p->swing);
    put8(w, p->accent);
    put8(w, p->mutes);
    put32(w, p->seed);
    sec_end(w);
    sec_begin(w, FZB_SEC_MASTER, 0);
    put8(w, FZB_M_COUNT);
    for (i = 0; i < FZB_M_COUNT; i++)
        put8(w, p->master.p[i]);
    sec_end(w);
    sec_begin(w, FZB_SEC_SONG, 0);
    put8(w, p->song_len);
    put8(w, p->song_loop);
    for (i = 0; i < p->song_len; i++) {
        put8(w, p->song[i].pattern);
        put8(w, p->song[i].repeats);
    }
    sec_end(w);
}

static void put_sound(wr_t *w, const fzb_project_t *p, uint32_t t)
{
    const fzb_sound_t *s = &p->kit[t];
    uint32_t i, j;
    sec_begin(w, FZB_SEC_SOUND, t);
    put_str(w, p->sound_name[t], FZB_SOUND_NAME_LEN);
    put8(w, FZB_P_COUNT);
    for (i = 0; i < FZB_P_COUNT; i++)
        put8(w, s->p[i]);
    put8(w, FZB_MACROS * FZB_MACRO_TARGETS);
    for (i = 0; i < FZB_MACROS; i++)
        for (j = 0; j < FZB_MACRO_TARGETS; j++) {
            put8(w, s->macro[i][j].param);
            put8(w, (uint8_t)s->macro[i][j].depth);
        }
    sec_end(w);
}

static void put_pattern(wr_t *w, const fzb_pattern_t *pat, uint32_t index)
{
    uint32_t t, s, i;
    sec_begin(w, FZB_SEC_PATTERN, index);
    put8(w, pat->length);
    for (t = 0; t < FZB_TRACKS; t++)
        put8(w, pat->track_len[t]);
    for (t = 0; t < FZB_TRACKS; t++)
        put8(w, pat->track_swing[t]);
    for (t = 0; t < FZB_TRACKS; t++) {
        uint32_t used = 0;                      /* up to the last step that is not the default: nothing is lost */
        for (s = 0; s < FZB_STEPS; s++)
            if (pat->step[t][s] != FZB_STEP_DEFAULT)
                used = s + 1u;
        put8(w, used);
        for (s = 0; s < used; s++)
            put32(w, pat->step[t][s]);
    }
    put16(w, pat->nlocks);
    for (i = 0; i < pat->nlocks; i++) {
        put8(w, pat->lock[i].track);
        put8(w, pat->lock[i].step);
        put8(w, pat->lock[i].param);
        put8(w, pat->lock[i].value);
    }
    sec_end(w);
}

int32_t fzb_save_fzb(const fzb_project_t *p, uint8_t *out, uint32_t cap)
{
    wr_t w = {out, cap, 0, 0, 0};
    uint32_t i, crc;
    for (i = 0; i < FZB_FILE_HEADER; i++)
        put8(&w, 0);
    put_project(&w, p);
    for (i = 0; i < FZB_TRACKS; i++)
        put_sound(&w, p, i);
    for (i = 0; i < FZB_PATTERNS; i++)
        put_pattern(&w, &p->pattern[i], i);
    if (w.full)
        return FZB_FMT_E_SPACE;
    crc = fzb_crc32(0, out + FZB_FILE_HEADER, w.n - FZB_FILE_HEADER);
    out[0] = 'F', out[1] = 'Z', out[2] = 'B', out[3] = 'P';
    out[4] = (uint8_t)FZB_FORMAT_VERSION, out[5] = 0;
    out[6] = (uint8_t)FZB_FILE_HEADER, out[7] = 0;
    for (i = 0; i < 4; i++) {
        out[8u + i] = (uint8_t)((w.n - FZB_FILE_HEADER) >> (8u * i));
        out[12u + i] = (uint8_t)(crc >> (8u * i));
    }
    return (int32_t)w.n;
}

int32_t fzb_save_part(const fzb_project_t *p, uint32_t part, uint8_t *buf, uint32_t cap)
{
    wr_t w = {buf, cap, 0, 0, 0};
    if (part >= FZB_PARTS)
        return 0;
    if (part == 0u)
        put_project(&w, p);                     /* project, master and song: about 200 bytes */
    else if (part <= FZB_TRACKS)
        put_sound(&w, p, part - 1u);
    else
        put_pattern(&w, &p->pattern[part - 1u - FZB_TRACKS], part - 1u - FZB_TRACKS);
    return w.full ? FZB_FMT_E_SPACE : (int32_t)w.n;
}

int32_t fzb_save_sections(const fzb_project_t *p, fzb_sink_fn sink, void *ctx, uint8_t *buf, uint32_t cap)
{
    uint32_t part, total = 0;
    for (part = 0; part < FZB_PARTS; part++) {
        int32_t n = fzb_save_part(p, part, buf, cap);
        int e;
        if (n < 0)
            return n;
        e = sink(ctx, buf, (uint32_t)n);
        if (e)
            return e < 0 ? e : FZB_FMT_E_SPACE;
        total += (uint32_t)n;
    }
    return (int32_t)total;
}

static int32_t put_object(uint8_t *out, uint32_t cap, uint32_t kind, const fzb_project_t *p, const fzb_pattern_t *pat)
{
    wr_t w = {out, cap > FZB_OBJECT_MAX ? FZB_OBJECT_MAX : cap, 0, 0, 0};
    uint32_t i;
    put8(&w, 'F');
    put8(&w, 'Z');
    put8(&w, kind);
    put8(&w, FZB_FORMAT_VERSION);
    if (kind == FZB_OBJ_PROJECT) {
        put_project(&w, p);
        for (i = 0; i < FZB_TRACKS; i++)
            put_sound(&w, p, i);
    } else {
        put_pattern(&w, pat, 0);
    }
    return w.full ? FZB_FMT_E_SPACE : (int32_t)w.n;
}

int32_t fzb_save_object_project(const fzb_project_t *p, uint8_t *out, uint32_t cap)
{
    return put_object(out, cap, FZB_OBJ_PROJECT, p, 0);
}

int32_t fzb_save_object_pattern(const fzb_pattern_t *pat, uint8_t *out, uint32_t cap)
{
    return put_object(out, cap, FZB_OBJ_PATTERN, 0, pat);
}

/* ------------------------------------------------------------------------------------------------- reading --- */
typedef struct {
    const uint8_t *b;
    uint32_t n, pos;
} rd_t;

static uint32_t get8(rd_t *r) { return r->pos < r->n ? r->b[r->pos++] : (r->pos = r->n + 1u, 0u); }
static uint32_t get16(rd_t *r)
{
    uint32_t a = get8(r);
    return a | get8(r) << 8;
}
static uint32_t get32(rd_t *r)
{
    uint32_t a = get16(r);
    return a | get16(r) << 16;
}
static int more(const rd_t *r) { return r->pos < r->n; }
static void get_str(rd_t *r, char *d, uint32_t width, uint32_t keep)
{
    uint32_t i;
    for (i = 0; i < width; i++) {
        uint32_t c = get8(r);
        if (i < keep)
            d[i] = (char)c;
    }
    d[keep - 1u] = 0;
}

static void read_project(rd_t *r, fzb_project_t *p)
{
    if (!more(r))
        return;
    get_str(r, p->name, FZB_NAME_LEN, FZB_NAME_LEN);
    if (more(r))
        p->tempo10 = (uint16_t)get16(r);
    if (more(r))
        p->swing = (uint8_t)get8(r);
    if (more(r))
        p->accent = (uint8_t)get8(r);
    if (more(r))
        p->mutes = (uint8_t)get8(r);
    if (more(r))
        p->seed = get32(r);
}

static void read_master(rd_t *r, fzb_project_t *p)
{
    uint32_t n = get8(r), i;
    for (i = 0; i < n && more(r); i++) {
        uint32_t v = get8(r);
        if (i < FZB_M_COUNT)
            p->master.p[i] = (uint8_t)v;
    }
}

static void read_song(rd_t *r, fzb_project_t *p)
{
    uint32_t n = get8(r), i;
    p->song_loop = (uint8_t)get8(r);
    p->song_len = (uint8_t)(n > FZB_SONG_ROWS ? FZB_SONG_ROWS : n);
    for (i = 0; i < n && more(r); i++) {
        uint32_t pat = get8(r), rep = get8(r);
        if (i < FZB_SONG_ROWS) {
            p->song[i].pattern = (uint8_t)pat;
            p->song[i].repeats = (uint8_t)rep;
        }
    }
    if (i < p->song_len)
        p->song_len = (uint8_t)i;               /* cut short: what came */
}

static void read_sound(rd_t *r, fzb_project_t *p, uint32_t t)
{
    fzb_sound_t *s = &p->kit[t];
    uint32_t n, i;
    if (!more(r))
        return;
    get_str(r, p->sound_name[t], FZB_SOUND_NAME_LEN, FZB_SOUND_NAME_LEN);
    n = get8(r);                                /* parameters: a later version may have more (ignored) or fewer
                                                 * (the rest keep their defaults) */
    for (i = 0; i < n && more(r); i++) {
        uint32_t v = get8(r);
        if (i < FZB_P_COUNT)
            s->p[i] = (uint8_t)v;
    }
    n = get8(r);
    for (i = 0; i < n && more(r); i++) {
        uint32_t prm = get8(r), d = get8(r);
        if (i < FZB_MACROS * FZB_MACRO_TARGETS) {
            s->macro[i / FZB_MACRO_TARGETS][i % FZB_MACRO_TARGETS].param = (uint8_t)prm;
            s->macro[i / FZB_MACRO_TARGETS][i % FZB_MACRO_TARGETS].depth = (int8_t)(d > 127u ? (int32_t)d - 256 : (int32_t)d);
        }
    }
}

static void read_pattern(rd_t *r, fzb_pattern_t *pat)
{
    uint32_t t, s, n, i;
    fzb_pattern_init(pat);
    if (!more(r))
        return;
    pat->length = (uint8_t)get8(r);
    for (t = 0; t < FZB_TRACKS; t++)
        pat->track_len[t] = (uint8_t)get8(r);
    for (t = 0; t < FZB_TRACKS; t++)
        pat->track_swing[t] = (uint8_t)get8(r);
    for (t = 0; t < FZB_TRACKS && more(r); t++) {
        n = get8(r);
        for (s = 0; s < n && more(r); s++) {
            uint32_t v = get32(r);
            if (s < FZB_STEPS)
                pat->step[t][s] = v;
        }
    }
    n = get16(r);
    for (i = 0; i < n && more(r); i++) {
        uint32_t tr = get8(r), st = get8(r), prm = get8(r), v = get8(r);
        if (pat->nlocks < FZB_PATTERN_LOCKS) {
            fzb_plock_t *l = &pat->lock[pat->nlocks++];
            l->track = (uint8_t)tr;
            l->step = (uint8_t)st;
            l->param = (uint8_t)prm;
            l->value = (uint8_t)v;
        }
    }
    fzb_pattern_sanitise(pat);
}

static void read_one(fzb_project_t *p, fzb_pattern_t *one, uint32_t type, uint32_t index, const uint8_t *b, uint32_t len)
{
    rd_t r;
    r.b = b;
    r.n = len;
    r.pos = 0;
    if (p && type == FZB_SEC_PROJECT && index == 0u)
        read_project(&r, p);
    else if (p && type == FZB_SEC_MASTER && index == 0u)
        read_master(&r, p);
    else if (p && type == FZB_SEC_SONG && index == 0u)
        read_song(&r, p);
    else if (p && type == FZB_SEC_SOUND && index < FZB_TRACKS)
        read_sound(&r, p, index);
    else if (type == FZB_SEC_PATTERN && one)
        read_pattern(&r, one);
    else if (type == FZB_SEC_PATTERN && p && index < FZB_PATTERNS)
        read_pattern(&r, &p->pattern[index]);
    /* anything else: a later version's, skipped */
}

void fzb_load_section(fzb_project_t *p, uint32_t type, uint32_t index, const uint8_t *payload, uint32_t len)
{
    read_one(p, 0, type, index, payload, len);
}

/* walk the sections from pos; project and/or pattern targets; FZB_FMT_E_BAD if a section runs past the end */
static int read_sections(const uint8_t *b, uint32_t n, uint32_t pos, fzb_project_t *p, fzb_pattern_t *one)
{
    while (pos < n) {
        uint32_t type, index, len;
        if (n - pos < 4u)
            return FZB_FMT_E_BAD;
        type = b[pos];
        index = b[pos + 1u];
        len = (uint32_t)b[pos + 2u] | (uint32_t)b[pos + 3u] << 8;
        pos += 4u;
        if (len > n - pos)
            return FZB_FMT_E_BAD;
        read_one(p, one, type, index, b + pos, len);
        pos += len;
    }
    return FZB_FMT_OK;
}

/* the migrations, one a version bump, each taking a project decoded as its version said to the next version's
 * meaning. Version 1 is the first: none yet. */
static int migrate(fzb_project_t *p, uint32_t version)
{
    (void)p;
    if (version > FZB_FORMAT_VERSION)
        return FZB_FMT_E_NEWER;
    /* while (version < FZB_FORMAT_VERSION) { switch (version) { case 1: migrate_1_to_2(p); break; } version++; } */
    return FZB_FMT_OK;
}

int fzb_load_finish(fzb_project_t *p, uint32_t version)
{
    int e = migrate(p, version);
    if (e != FZB_FMT_OK)
        fzb_project_init(p);
    else
        fzb_project_sanitise(p);
    return e;
}

int fzb_load_fzb(fzb_project_t *p, const uint8_t *in, uint32_t n)
{
    uint32_t version, hsize, body, crc;
    int e;
    fzb_project_init(p);
    if (n < FZB_FILE_HEADER)
        return FZB_FMT_E_SHORT;
    if (in[0] != 'F' || in[1] != 'Z' || in[2] != 'B' || in[3] != 'P')
        return FZB_FMT_E_MAGIC;
    version = (uint32_t)in[4] | (uint32_t)in[5] << 8;
    if (version == 0u)
        return FZB_FMT_E_MAGIC;
    if (version > FZB_FORMAT_VERSION)
        return FZB_FMT_E_NEWER;
    hsize = (uint32_t)in[6] | (uint32_t)in[7] << 8;
    body = (uint32_t)in[8] | (uint32_t)in[9] << 8 | (uint32_t)in[10] << 16 | (uint32_t)in[11] << 24;
    crc = (uint32_t)in[12] | (uint32_t)in[13] << 8 | (uint32_t)in[14] << 16 | (uint32_t)in[15] << 24;
    if (hsize < FZB_FILE_HEADER || hsize > n || body > n - hsize)
        return FZB_FMT_E_SHORT;
    if (fzb_crc32(0, in + hsize, body) != crc)
        return FZB_FMT_E_CRC;
    e = read_sections(in, hsize + body, hsize, p, 0);
    if (e == FZB_FMT_OK)
        e = migrate(p, version);
    if (e != FZB_FMT_OK) {
        fzb_project_init(p);
        return e;
    }
    fzb_project_sanitise(p);
    return FZB_FMT_OK;
}

static int object_head(const uint8_t *in, uint32_t n, uint32_t kind)
{
    if (n < 4u)
        return FZB_FMT_E_SHORT;
    if (in[0] != 'F' || in[1] != 'Z' || in[2] != kind || in[3] == 0u)
        return FZB_FMT_E_MAGIC;
    if (in[3] > FZB_FORMAT_VERSION)
        return FZB_FMT_E_NEWER;
    return FZB_FMT_OK;
}

int fzb_load_object_project(fzb_project_t *p, const uint8_t *in, uint32_t n)
{
    int e = object_head(in, n, FZB_OBJ_PROJECT);
    fzb_project_init_globals(p);
    if (e == FZB_FMT_OK)
        e = read_sections(in, n, 4u, p, 0);     /* (pattern sections in a project object would load too) */
    if (e == FZB_FMT_OK)
        e = migrate(p, in[3]);
    if (e != FZB_FMT_OK)
        fzb_project_init_globals(p);
    fzb_project_sanitise(p);
    return e;
}

/* the save stamp: a STAMP section at the end of an object, which the loaders skip as a type they do not know */
int32_t fzb_object_add_stamp(uint8_t *obj, int32_t n, uint32_t cap, uint32_t stamp)
{
    uint32_t u = (uint32_t)n;
    if (n < 4 || u + 8u > cap || u + 8u > FZB_OBJECT_MAX)
        return FZB_FMT_E_SPACE;
    obj[u] = FZB_SEC_STAMP;
    obj[u + 1u] = 0;
    obj[u + 2u] = 4;
    obj[u + 3u] = 0;
    obj[u + 4u] = (uint8_t)stamp;
    obj[u + 5u] = (uint8_t)(stamp >> 8);
    obj[u + 6u] = (uint8_t)(stamp >> 16);
    obj[u + 7u] = (uint8_t)(stamp >> 24);
    return n + 8;
}

uint32_t fzb_object_stamp(const uint8_t *in, uint32_t n)
{
    uint32_t pos = 4u, stamp = 0;
    while (n >= 4u && pos < n && n - pos >= 4u) {
        uint32_t len = (uint32_t)in[pos + 2u] | (uint32_t)in[pos + 3u] << 8;
        if (len > n - pos - 4u)
            break;
        if (in[pos] == FZB_SEC_STAMP && len >= 4u)
            stamp = (uint32_t)in[pos + 4u] | (uint32_t)in[pos + 5u] << 8 | (uint32_t)in[pos + 6u] << 16 |
                    (uint32_t)in[pos + 7u] << 24;
        pos += 4u + len;
    }
    return stamp;
}

int fzb_load_object_pattern(fzb_pattern_t *pat, const uint8_t *in, uint32_t n)
{
    int e = object_head(in, n, FZB_OBJ_PATTERN);
    fzb_pattern_init(pat);
    if (e == FZB_FMT_OK)
        e = read_sections(in, n, 4u, 0, pat);
    if (e != FZB_FMT_OK)
        fzb_pattern_init(pat);
    fzb_pattern_sanitise(pat);
    return e;
}
