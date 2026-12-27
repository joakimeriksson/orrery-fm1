/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MD_PROJECT_CODEC_H
#define MD_PROJECT_CODEC_H
#include "project.h"

/* The project's bytes (decision 003, which revises decision 002's v1 regions for the five tracks): explicit little
 * endian, field by field, never a memcpy of the model. MD_PROJECT_BYTES (8096) in all, in the 8176-byte bank.
 *
 * md_project_encode validates the project first (md_project_validate: whatever the editor admitted encodes), then
 * writes all MD_PROJECT_BYTES of out, the CRC last. Nothing else is touched.
 *
 * md_project_decode reads `length` bytes (at least the project's; a bank's trailing bytes are ignored) into
 * *staging and validates the result. It checks the frame first (magic, schema, the header's and the whole's lengths,
 * the five tracks), then the CRC, then that every reserved byte is zero, then the model (md_project_validate:
 * instruments, sounds, effects, locks, references). On any failure it returns the reason and *staging is not a
 * project: the caller keeps the one it has and publishes staging only on MD_OK. MD_ERR_FORMAT for a frame, a CRC or
 * a reserved byte, MD_ERR_VERSION for another schema, the validator's reason after that.
 *
 * Both are main-loop work: no allocation, no host calls, the stack a few words. */
int md_project_encode(const md_project_t *p, const md_project_env_t *env, uint8_t out[MD_PROJECT_BYTES]);
/* an image's name without decoding it (a list of saved projects): MD_OK and its name (NUL-terminated) when its frame,
 * schema and CRC are right; MD_ERR_VERSION a newer schema; MD_ERR_FORMAT anything else (name empty) */
int md_project_peek(const uint8_t *in, uint32_t length, char name[MD_PROJECT_NAME_BYTES]);
int md_project_decode(const uint8_t *in, uint32_t length, const md_project_env_t *env, md_project_t *staging);
/* IEEE CRC-32 (reflected 0xedb88320, initial and final XOR 0xffffffff) over n bytes; the codec's is over the whole
 * project with its CRC field zero. */
uint32_t md_project_crc(const uint8_t *data, uint32_t n);
#endif
