/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The autosave scratch area (fzb_scratch.h). A copy's layout: its first sector starts with the 32-byte head; data
 * fills the rest of each sector around the 8-byte gap at 0xF00.
 *
 *   head: "FZBS", version 1, sequence, data length, data CRC-32, the app's tag, 0, CRC-32 of the 28 bytes before */
#include "fzb_scratch.h"
#include "fzb_format.h"

#define SCR_MAGIC 0x53425A46u                  /* "FZBS" */
#define SCR_VERSION 1u
#define S0_A (FZB_SCRATCH_GAP - FZB_SCRATCH_HEAD)                       /* sector 0 before the gap: 3,808 */
#define S0_DATA (FZB_FLASH_SECTOR - FZB_SCRATCH_HEAD - FZB_SCRATCH_GAP_LEN) /* 4,056 */
#define SK_DATA (FZB_FLASH_SECTOR - FZB_SCRATCH_GAP_LEN)                    /* 4,088 */

static uint32_t rd32(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static void wr32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    b[2] = (uint8_t)(v >> 16);
    b[3] = (uint8_t)(v >> 24);
}

uint32_t fzb_scratch_capacity(const fzb_scratch_t *s)
{
    return s->sectors ? S0_DATA + (s->sectors - 1u) * SK_DATA : 0u;
}

/* data position to its offset in the copy, and how many bytes run on from there before a gap or a sector's end */
static uint32_t phys(uint32_t pos, uint32_t *run)
{
    uint32_t k, r;
    if (pos < S0_DATA) {
        if (pos < S0_A) {
            *run = S0_A - pos;
            return FZB_SCRATCH_HEAD + pos;
        }
        *run = S0_DATA - pos;
        return FZB_SCRATCH_GAP + FZB_SCRATCH_GAP_LEN + (pos - S0_A);
    }
    pos -= S0_DATA;
    k = 1u + pos / SK_DATA;
    r = pos % SK_DATA;
    if (r < FZB_SCRATCH_GAP) {
        *run = FZB_SCRATCH_GAP - r;
        return k * FZB_FLASH_SECTOR + r;
    }
    *run = SK_DATA - r;
    return k * FZB_FLASH_SECTOR + FZB_SCRATCH_GAP_LEN + r;
}

static int data_io(fzb_scratch_t *s, int copy, uint32_t pos, void *buf, const void *src, uint32_t n)
{
    uint8_t *d = (uint8_t *)buf;
    const uint8_t *w = (const uint8_t *)src;
    while (n) {
        uint32_t run, off = phys(pos, &run), m = n < run ? n : run;
        int e = src ? s->fl.write(s->fl.ctx, s->base[copy] + off, w, m) : s->fl.read(s->fl.ctx, s->base[copy] + off, d, m);
        if (e)
            return -1;
        if (src)
            w += m;
        else
            d += m;
        pos += m;
        n -= m;
    }
    return 0;
}

static uint32_t data_crc(fzb_scratch_t *s, int copy, uint32_t len, int *err)
{
    uint8_t b[64];
    uint32_t pos = 0, crc = 0;
    *err = 0;
    while (pos < len) {
        uint32_t m = len - pos < (uint32_t)sizeof b ? len - pos : (uint32_t)sizeof b;
        if (data_io(s, copy, pos, b, 0, m)) {
            *err = 1;
            return 0;
        }
        crc = fzb_crc32(crc, b, m);
        pos += m;
    }
    return crc;
}

static int check_copy(fzb_scratch_t *s, int c)
{
    uint8_t h[FZB_SCRATCH_HEAD];
    uint32_t len, crc;
    int err;
    if (s->fl.read(s->fl.ctx, s->base[c], h, FZB_SCRATCH_HEAD))
        return 0;
    if (rd32(h) != SCR_MAGIC || rd32(h + 4) != SCR_VERSION || rd32(h + 28) != fzb_crc32(0, h, 28))
        return 0;
    len = rd32(h + 12);
    if (len > fzb_scratch_capacity(s))
        return 0;
    crc = data_crc(s, c, len, &err);
    if (err || crc != rd32(h + 16))
        return 0;
    s->seq[c] = rd32(h + 8);
    s->len[c] = len;
    s->tag[c] = rd32(h + 20);
    return 1;
}

void fzb_scratch_open(fzb_scratch_t *s, const fzb_flash_t *fl, uint32_t a, uint32_t b, uint32_t sectors)
{
    int va, vb;
    s->fl = *fl;
    s->base[0] = a;
    s->base[1] = b;
    s->sectors = sectors;
    s->state = FZB_SCR_IDLE;
    s->cur = -1;
    va = check_copy(s, 0);
    vb = check_copy(s, 1);
    if (va && vb)
        s->cur = (int32_t)(s->seq[1] - s->seq[0]) > 0 ? 1 : 0;
    else if (va)
        s->cur = 0;
    else if (vb)
        s->cur = 1;
}

int fzb_scratch_has(const fzb_scratch_t *s, uint32_t *len, uint32_t *tag)
{
    if (s->cur < 0)
        return 0;
    if (len)
        *len = s->len[s->cur];
    if (tag)
        *tag = s->tag[s->cur];
    return 1;
}

int fzb_scratch_read(fzb_scratch_t *s, uint32_t off, void *dst, uint32_t n)
{
    if (s->cur < 0 || off > s->len[s->cur] || n > s->len[s->cur] - off)
        return -1;
    return data_io(s, s->cur, off, dst, 0, n);
}

void fzb_scratch_begin(fzb_scratch_t *s)
{
    s->tgt = s->cur == 0 ? 1 : 0;
    s->state = FZB_SCR_ERASING;
    s->esec = 0;
    s->wpos = 0;
    s->crc = 0;
}

int fzb_scratch_erase_step(fzb_scratch_t *s)
{
    if (s->state == FZB_SCR_WRITING)
        return 0;
    if (s->state != FZB_SCR_ERASING)
        return -1;
    if (s->esec < s->sectors) {
        if (s->fl.erase(s->fl.ctx, s->base[s->tgt] + s->esec * FZB_FLASH_SECTOR)) {
            s->state = FZB_SCR_FAILED;
            return -1;
        }
        s->esec++;
    }
    if (s->esec >= s->sectors) {
        s->state = FZB_SCR_WRITING;
        return 0;
    }
    return 1;
}

/* the sectors the data up to pos + n (not included) touches are erased: appending there is safe */
static int erased_to(const fzb_scratch_t *s, uint32_t end)
{
    uint32_t run;
    if (s->state == FZB_SCR_WRITING || !end)
        return 1;
    return s->state == FZB_SCR_ERASING && phys(end - 1u, &run) / FZB_FLASH_SECTOR < s->esec;
}

int fzb_scratch_prepare(fzb_scratch_t *s, uint32_t n)
{
    if (s->state != FZB_SCR_ERASING && s->state != FZB_SCR_WRITING)
        return -1;
    if (n > fzb_scratch_capacity(s) - s->wpos)
        return -1;
    while (!erased_to(s, s->wpos + n))                  /* (one sector a call of erase_step: as few as the bytes need) */
        if (fzb_scratch_erase_step(s) < 0)
            return -1;
    return 0;
}

int fzb_scratch_append(fzb_scratch_t *s, const void *src, uint32_t n)
{
    if ((s->state != FZB_SCR_WRITING && s->state != FZB_SCR_ERASING) || n > fzb_scratch_capacity(s) - s->wpos ||
        !erased_to(s, s->wpos + n)) {
        s->state = FZB_SCR_FAILED;
        return -1;
    }
    if (data_io(s, s->tgt, s->wpos, 0, src, n)) {
        s->state = FZB_SCR_FAILED;
        return -1;
    }
    s->crc = fzb_crc32(s->crc, src, n);
    s->wpos += n;
    return 0;
}

int fzb_scratch_commit(fzb_scratch_t *s, uint32_t tag)
{
    uint8_t h[FZB_SCRATCH_HEAD], back[FZB_SCRATCH_HEAD];
    uint32_t seq = s->cur >= 0 ? s->seq[s->cur] + 1u : 1u, i;
    int err;
    if (s->state != FZB_SCR_WRITING && !(s->state == FZB_SCR_ERASING && s->esec > 0u))   /* (the head's sector, at least) */
        return -1;
    if (data_crc(s, s->tgt, s->wpos, &err) != s->crc || err) {   /* read back: what the flash holds is what was sent */
        s->state = FZB_SCR_FAILED;
        return -1;
    }
    wr32(h, SCR_MAGIC);
    wr32(h + 4, SCR_VERSION);
    wr32(h + 8, seq);
    wr32(h + 12, s->wpos);
    wr32(h + 16, s->crc);
    wr32(h + 20, tag);
    wr32(h + 24, 0);
    wr32(h + 28, fzb_crc32(0, h, 28));
    if (s->fl.write(s->fl.ctx, s->base[s->tgt], h, FZB_SCRATCH_HEAD) ||
        s->fl.read(s->fl.ctx, s->base[s->tgt], back, FZB_SCRATCH_HEAD)) {
        s->state = FZB_SCR_FAILED;
        return -1;
    }
    for (i = 0; i < FZB_SCRATCH_HEAD; i++)
        if (back[i] != h[i]) {
            s->state = FZB_SCR_FAILED;
            return -1;
        }
    s->cur = s->tgt;
    s->seq[s->cur] = seq;
    s->len[s->cur] = s->wpos;
    s->tag[s->cur] = tag;
    s->state = FZB_SCR_IDLE;
    return 0;
}

void fzb_scratch_abandon(fzb_scratch_t *s)
{
    s->state = FZB_SCR_IDLE;
}
