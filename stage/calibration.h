/* SPDX-License-Identifier: GPL-3.0-only */
/* Single-pitch sound check. Replace with local track.h for rehearsals. */
#define TEMPO 120
#define STEPS 64
#define LEAD 32
static const unsigned sections[] = {0, 16, 32};
static const char *const titles[] = {"CHECK", "PULSE", "LEAD"};
static const unsigned char bassline[STEPS] = {[16] = 48, [32] = 48, [48] = 48};
static const chord_t chords[] = {{16, {60}}, {48, {0}}};
static const hit_t hits[] = {{2000, 86000000, 4000, 4000, 360, 0}, {80000, 86000000, 3000, 3000, 360, 1}};
static const drum_t drums[] = {{16, 120, 9000}};
static const sweep_t falls[] = {{0, 71000000, 1000}, {2048, 69000000, 0}};
static const int16_t openShape[512] = {[0] = 10000, [256] = -10000}, softShape[512] = {0};
static const int16_t envOpen[200] = {[0] = 4096, [1] = 3072}, envSoft[200] = {0};
enum { hit_base = 25088, reed_start = 16, reed_end = 32, reed_up = 32, reed_down = 32 };
