/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Paul Holliday */
/* The .fzb project format and the FM-1's store objects, one encoding for both (docs/FORMAT.md).
 *
 *   .fzb   a 16-byte header (magic "FZBP", version, header size, body length, CRC-32 of the body), then sections
 *   object the FM-1 keeps a project as one project object (globals, master, song, the eight sounds) and sixteen
 *          pattern objects: a 4-byte header ('F', 'Z', kind, version), then the same sections. fm1-base's store
 *          checks each object with its own CRC-32 and keeps the previous copy until the new one is whole.
 *
 * A section is: type (1 byte), index (1 byte), length (2 bytes, little-endian), payload. A reader skips types it does
 * not know and takes defaults for anything a payload leaves out, so a later version can add fields and sections
 * without a migration. A change of meaning bumps the version and adds a migration (fzb_migrate in format.c).
 * Loading never trusts the bytes: each read is bounded, and the result goes through fzb_project_sanitise. */
#ifndef FZB_FORMAT_H
#define FZB_FORMAT_H
#include "fzb_project.h"

#define FZB_FORMAT_VERSION 1u
#define FZB_FILE_HEADER 16u
#define FZB_FILE_MAX 51200u                /* the largest .fzb: 16 full patterns, each with 256 locks */
#define FZB_OBJECT_MAX 3840u               /* fm1-base's store object payload */

enum {
    FZB_FMT_OK = 0,
    FZB_FMT_E_SHORT = -1,                  /* too short for its header or its stated length */
    FZB_FMT_E_MAGIC = -2,                  /* not a FizzBang project or object */
    FZB_FMT_E_CRC = -3,                    /* damaged */
    FZB_FMT_E_NEWER = -4,                  /* made by a newer FizzBang */
    FZB_FMT_E_SPACE = -5,                  /* the output buffer is too small */
    FZB_FMT_E_BAD = -6                     /* a section that cannot be right (it runs past the end) */
};

enum { FZB_SEC_PROJECT = 1, FZB_SEC_SOUND = 2, FZB_SEC_PATTERN = 3, FZB_SEC_SONG = 4, FZB_SEC_MASTER = 5, FZB_SEC_STAMP = 6 };
enum { FZB_OBJ_PROJECT = 1, FZB_OBJ_PATTERN = 2 };

uint32_t fzb_crc32(uint32_t crc, const void *p, uint32_t n);    /* zlib's CRC-32: start with 0 */
const char *fzb_fmt_error(int e);                                /* a few words for the screen */

int32_t fzb_save_fzb(const fzb_project_t *p, uint8_t *out, uint32_t cap);        /* bytes, or FZB_FMT_E_SPACE */
/* into p: 0, or an error with p left as a fresh project (never half-loaded) */
int fzb_load_fzb(fzb_project_t *p, const uint8_t *in, uint32_t n);

/* streaming, for a writer with little RAM: each section encoded into buf (FZB_SECTION_MAX bytes is enough) and handed to
 * sink, which returns 0 to go on. The .fzb body without its header; the total bytes, or an error */
#define FZB_SECTION_MAX 3112u
typedef int (*fzb_sink_fn)(void *ctx, const uint8_t *b, uint32_t n);
int32_t fzb_save_sections(const fzb_project_t *p, fzb_sink_fn sink, void *ctx, uint8_t *buf, uint32_t cap);
/* the same a part at a time, for a writer that spreads the work: part 0 (project, master, song), 1 to 8 (the sounds),
 * 9 to 24 (the patterns); its sections into buf, the bytes (0 past the last part), or an error */
#define FZB_PARTS (1u + FZB_TRACKS + FZB_PATTERNS)
int32_t fzb_save_part(const fzb_project_t *p, uint32_t part, uint8_t *buf, uint32_t cap);
/* streaming the other way: after fzb_project_init, each section's payload in turn, then fzb_load_finish (the
 * migrations, then fzb_project_sanitise) */
void fzb_load_section(fzb_project_t *p, uint32_t type, uint32_t index, const uint8_t *payload, uint32_t len);
int fzb_load_finish(fzb_project_t *p, uint32_t version);

int32_t fzb_save_object_project(const fzb_project_t *p, uint8_t *out, uint32_t cap);
int32_t fzb_save_object_pattern(const fzb_pattern_t *pat, uint8_t *out, uint32_t cap);
/* the project's globals, master, song and sounds from a project object (its patterns are left as they are) */
int fzb_load_object_project(fzb_project_t *p, const uint8_t *in, uint32_t n);
int fzb_load_object_pattern(fzb_pattern_t *pat, const uint8_t *in, uint32_t n);
/* the FM-1's save stamp: which save wrote an object (docs/FORMAT.md, "Save stamps"). add: a STAMP section on the end of
 * an encoded object of n bytes, the new length or FZB_FMT_E_SPACE; stamp: the object's, 0 for none */
int32_t fzb_object_add_stamp(uint8_t *obj, int32_t n, uint32_t cap, uint32_t stamp);
uint32_t fzb_object_stamp(const uint8_t *in, uint32_t n);

#endif
