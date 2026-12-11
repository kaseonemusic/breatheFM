/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Casey McCune */
/* The Breath Grid: patterns, sessions and the breath's shape (breathgrid.h). */
#include "breathgrid.h"
#include "fastmath.h"
#include "sessions.h"

const char *const BG_PAT_NAME[BG_NPAT] = {"Free", "4/8", "2/4", "4/4", "2/2", "1/1", ".5/.5"};
const float BG_PAT_IN[BG_NPAT] = {0.0f, 4.0f, 2.0f, 4.0f, 2.0f, 1.0f, 0.5f};
const float BG_PAT_OUT[BG_NPAT] = {0.0f, 8.0f, 4.0f, 4.0f, 2.0f, 1.0f, 0.5f};
const char *const BG_KIND_NAME[BG_NKIND] = {"Arrival", "Drop-in", "Round", "Release", "Hold", "Recovery", "Space",
                                            "Integration", "End"};

#define SPB 16.0f                                    /* sixteenths a bar */
#define INFINITE (BG_NTEMPLATES + 1)

int bg_nsessions(void) { return BG_NTEMPLATES + 2; }

const char *bg_session_name(int s)
{
    if (s <= 0)
        return "Off";
    if (s == INFINITE)
        return "Infinite";
    return s <= BG_NTEMPLATES ? BG_TEMPLATES[s - 1].name : "Off";
}

int bg_session_bars(int s) { return s >= 1 && s <= BG_NTEMPLATES ? BG_TEMPLATES[s - 1].total : 0; }

float bg_bpm_breaths(int pat, float bpm)
{
    float b = BG_PAT_IN[pat] + BG_PAT_OUT[pat];
    return b > 0.0f ? bpm / b : 0.0f;
}

static void breath_at(int pat, float in_step, bg_where_t *w)   /* the breath's phase inside a step */
{
    float len = (BG_PAT_IN[pat] + BG_PAT_OUT[pat]) * 4.0f;     /* sixteenths a breath */
    if (len <= 0.0f) {
        w->phase = 0.0f;
        w->breath = 0;
        return;
    }
    w->breath = (int32_t)(in_step / len);
    w->phase = (in_step - (float)w->breath * len) / len;
}

void bg_pattern(int pat, float pos, bg_where_t *w)
{
    w->kind = pat == BG_PFREE ? BG_ARRIVAL : BG_ROUND;
    w->pat = (uint8_t)pat;
    w->round = 0;
    w->step = 0;
    w->in_step = pos;
    w->step_len = 0.0f;
    w->bar = pos / SPB;
    w->left = -1.0f;
    breath_at(pat, pos, w);
}

/* Infinite: a 32-bar arrival, then rounds of 64 bars of 4/4, each followed by a hold set (the hold growing
 * 16, 24, 32, 40 bars, then staying at 40) and 16 bars of space */
static bg_step_t infinite_step(int i)
{
    bg_step_t s = {BG_ARRIVAL, BG_PFREE, 32, 0};
    int k, r;
    if (i == 0)
        return s;
    k = (i - 1) / 5;                                 /* the cycle */
    r = (i - 1) % 5;
    s.round = (uint8_t)(k + 1 > 255 ? 255 : k + 1);
    switch (r) {
    case 0: s.kind = BG_ROUND, s.pat = BG_P44, s.bars = 64; break;
    case 1: s.kind = BG_RELEASE, s.bars = 4; break;
    case 2: s.kind = BG_HOLD, s.bars = (uint16_t)(k < 3 ? 16 + 8 * k : 40); break;
    case 3: s.kind = BG_RECOVERY, s.bars = 4; break;
    default: s.kind = BG_SPACE, s.bars = 16; break;
    }
    return s;
}

void bg_locate(int s, float pos, bg_where_t *w)
{
    float at = 0.0f;
    int i, n;
    bg_step_t st = {BG_DONE, BG_PFREE, 0, 0};
    if (pos < 0.0f)
        pos = 0.0f;
    if (s <= 0 || s > INFINITE) {
        bg_pattern(BG_PFREE, pos, w);
        return;
    }
    n = s == INFINITE ? 0x7fffffff : BG_TEMPLATES[s - 1].n;
    for (i = 0; i < n; i++) {
        float len;
        st = s == INFINITE ? infinite_step(i) : BG_STEPS[BG_TEMPLATES[s - 1].first + i];
        len = (float)st.bars * SPB;
        if (pos < at + len) {
            w->kind = st.kind;
            w->pat = st.pat;
            w->round = st.round;
            w->step = (uint16_t)i;
            w->in_step = pos - at;
            w->step_len = len;
            w->bar = pos / SPB;
            w->left = s == INFINITE ? -1.0f : (float)BG_TEMPLATES[s - 1].total - pos / SPB;
            breath_at(st.pat, w->in_step, w);
            return;
        }
        at += len;
    }
    w->kind = BG_DONE;                               /* past the end: the session is over */
    w->pat = BG_PFREE;
    w->round = st.round;
    w->step = (uint16_t)n;
    w->in_step = pos - at;
    w->step_len = 0.0f;
    w->bar = pos / SPB;
    w->left = 0.0f;
    w->phase = 0.0f;
    w->breath = 0;
}

/* the curves: up (0..1 to 0..1) and down; shape 0 straight (a V at the top), 1 a quarter sine (rounded over the
 * top, an upside-down U) */
static float up(float x, float shape)
{
    x = fm_clampf(x, 0.0f, 1.0f);
    return x + shape * (fm_sinf(x * (FM_PI * 0.5f)) - x);
}
static float ramp(float b, float b0, float b1, float from, float to, float shape)   /* from..to over beats b0..b1 */
{
    float x = (b - b0) / (b1 - b0);
    return to > from ? from + (to - from) * up(x, shape) : to + (from - to) * up(1.0f - x, shape);
}

#define HOLD_LV 0.3f                                 /* the pad through an extended hold: low and still */

float bg_level(const bg_where_t *w, float shape)
{
    float b = w->in_step * 0.25f;                    /* beats into the step */
    switch (w->kind) {
    case BG_DROPIN:
    case BG_ROUND: {
        float in = BG_PAT_IN[w->pat], out = BG_PAT_OUT[w->pat], t = w->phase * (in + out);
        if (in + out <= 0.0f)
            return -1.0f;
        return t < in ? up(t / in, shape) : up(1.0f - (t - in) / out, shape);
    }
    case BG_RELEASE:                                 /* 16 beats: deep inhale, a brief hold, the full exhale */
        if (b < 5.0f)
            return ramp(b, 0.0f, 5.0f, 0.0f, 1.0f, shape);
        if (b < 7.0f)
            return 1.0f;
        if (b < 13.0f)
            return ramp(b, 7.0f, 13.0f, 1.0f, 0.0f, shape);
        return ramp(b, 13.0f, 16.0f, 0.0f, HOLD_LV, shape);
    case BG_HOLD:
        return HOLD_LV;
    case BG_RECOVERY:                                /* 16 beats: deep inhale, held about 10 s, let go */
        if (b < 4.0f)
            return ramp(b, 0.0f, 4.0f, HOLD_LV, 1.0f, shape);
        if (b < 14.0f)
            return 1.0f;
        return ramp(b, 14.0f, 16.0f, 1.0f, 0.5f, shape);
    default:
        return -1.0f;                                /* free: arrival, space, integration, the end */
    }
}
