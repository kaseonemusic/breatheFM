/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Casey McCune */
/* The Breath Grid: Casey McCune's breathwork sessions as the engine follows them.
 *
 * The clock is the breath tempo (60 BPM by default: a beat is a second, a bar is 4 s). A pattern is beats in /
 * beats out. A session is a template from The Breath Grid (arrival, rounds, release, hold, recovery, space,
 * integration), every block on an 8-bar line, or Infinite: rounds and hold sets that go on until stopped.
 *
 * Pure: no engine state. The engine asks where a position (in sixteenths from the session's start) falls, and
 * what level the breath gives there. */
#pragma once
#include <stdint.h>

/* patterns: beats in / beats out */
enum { BG_PFREE, BG_P48, BG_P24, BG_P44, BG_P22, BG_P11, BG_P55, BG_NPAT };
extern const char *const BG_PAT_NAME[BG_NPAT];     /* "Free", "4/8", ... */
extern const float BG_PAT_IN[BG_NPAT], BG_PAT_OUT[BG_NPAT];   /* beats */

/* blocks */
enum { BG_ARRIVAL, BG_DROPIN, BG_ROUND, BG_RELEASE, BG_HOLD, BG_RECOVERY, BG_SPACE, BG_INTEGRATION, BG_DONE,
       BG_CLOSE,                                     /* a round ended by hand, or a generative round's end: in 4 beats,
                                                      * held 5, out 7 (at 60: 4 s, 5 s, 7 s; 4 bars) */
       BG_BREAK,                                     /* between generative rounds: free breathing */
       BG_NKIND };
#define BG_CLOSE_BARS 4
extern const char *const BG_KIND_NAME[BG_NKIND];

typedef struct {
    uint8_t kind, pat;
    uint16_t bars;                                   /* at the breath tempo */
    uint8_t round;                                   /* the round this block is in or after (0: before round 1) */
} bg_step_t;
typedef struct {
    const char *name, *short_name;                   /* the full name; the knob's (7 characters at most) */
    uint16_t first, n, total;                        /* its steps in BG_STEPS, its length in bars */
} bg_template_t;

/* sessions: 0 none (the pad breathes free, or on the manual pattern), 1..BG_NTEMPLATES the templates,
 * then Infinite */
int bg_nsessions(void);                              /* none + the templates + Infinite */
#define BG_ENDLESS 15                                /* (BG_NTEMPLATES + 1) Endless: the engine's own rounds (Pattern, Round, Break) after a
                                                      * 32-bar arrival; bg_locate's Infinite is kept for the tests */
#define BG_ENDLESS_ARRIVAL 32
int bg_template(int s);                              /* s is one of the fourteen templates */
const char *bg_session_name(int s);
const char *bg_session_short(int s);                 /* for the knob: "Inner", "Dose 3", "Infinite" */
int bg_session_bars(int s);                          /* 0: none or Infinite */

typedef struct {
    uint8_t kind, pat, round;
    uint16_t step;                                   /* the step's index in the session */
    float in_step;                                   /* sixteenths into the step */
    float step_len;                                  /* the step's length, sixteenths */
    float bar;                                       /* bars from the session's start, 0-based */
    float left;                                      /* bars to the session's end (-1 Infinite) */
    float phase;                                     /* 0..1 through the breath (a pattern only) */
    int32_t breath;                                  /* which breath of the step */
    float round_pos, round_len;                      /* sixteenths into the whole round (all its patterns), its
                                                      * length; 0 outside a round (and for a pattern on its own) */
    int32_t breaths_left;                            /* breaths to the round's end, this one counted; -1 unknown */
} bg_where_t;

/* where pos (sixteenths from the start) falls in session s (1..); s 0: nothing (kind BG_ARRIVAL, free) */
void bg_locate(int s, float pos, bg_where_t *w);

/* the start (sixteenths) of the first block of kind at or after pos in session s; -1 none (or Endless) */
float bg_next_start(int s, float pos, int kind);

/* a breath pattern on its own (no session): where pos falls */
void bg_pattern(int pat, float pos, bg_where_t *w);

/* the breath's shape: Breath (matched to Casey's breath: an onset, a rise to the top, then straight down), V, U */
enum { BG_SHAPE_BREATH, BG_SHAPE_V, BG_SHAPE_U, BG_NSHAPE };
extern const char *const BG_SHAPE_NAME[BG_NSHAPE];

/* the breath's level at a place: 0 (the bottom of the exhale) .. 1 (the top of the inhale). For the release, hold
 * and recovery: the deep inhale, the hold low, the inhale held about 10 s. Negative: a free block (the pad breathes
 * on its own) */
float bg_level(const bg_where_t *w, int shape);

/* what the breath is doing there: BG_IN, BG_OUT, BG_HELD (a breath held, full or empty) or BG_FREE; how far
 * through it (0..1) and how long it lasts (beats) */
enum { BG_FREE, BG_IN, BG_OUT, BG_HELD };
int bg_phase(const bg_where_t *w, float *x, float *beats);

/* breaths per minute of a pattern at a breath tempo */
float bg_bpm_breaths(int pat, float bpm);
