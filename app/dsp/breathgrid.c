/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Casey McCune */
/* The Breath Grid: patterns, sessions and the breath's shape (breathgrid.h). */
#include "breathgrid.h"
#include "fastmath.h"
#include "sessions.h"

const char *const BG_PAT_NAME[BG_NPAT] = {"Free", "4/8", "2/4", "4/4", "2/2", "1/1", ".5/.5"};
const float BG_PAT_IN[BG_NPAT] = {0.0f, 4.0f, 2.0f, 4.0f, 2.0f, 1.0f, 0.5f};
const float BG_PAT_OUT[BG_NPAT] = {0.0f, 8.0f, 4.0f, 4.0f, 2.0f, 1.0f, 0.5f};
const char *const BG_SHAPE_NAME[BG_NSHAPE] = {"Breath", "V", "U"};
const char *const BG_KIND_NAME[BG_NKIND] = {"Arrival", "Drop-in", "Round", "Release", "Hold", "Recovery", "Space",
                                            "Integration", "End", "Close", "Break"};

#define SPB 16.0f                                    /* sixteenths a bar */
#define INFINITE (BG_NTEMPLATES + 1)

int bg_nsessions(void) { return BG_NTEMPLATES + 2; }
int bg_template(int s) { return s >= 1 && s <= BG_NTEMPLATES; }
typedef char bg_endless_check[BG_ENDLESS == BG_NTEMPLATES + 1 ? 1 : -1];   /* Endless comes after the templates */

const char *bg_session_name(int s)
{
    if (s <= 0)
        return "Off";
    if (s == INFINITE)
        return "Infinite";
    return s <= BG_NTEMPLATES ? BG_TEMPLATES[s - 1].name : "Off";
}

const char *bg_session_short(int s)
{
    if (s >= 1 && s <= BG_NTEMPLATES)
        return BG_TEMPLATES[s - 1].short_name;
    return s == INFINITE ? "Endless" : "Off";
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
    w->round_pos = w->round_len = 0.0f;
    w->breaths_left = -1;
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
    float at = 0.0f, r_at = 0.0f;                    /* where the round we're in started */
    int i, n, prev_round = -1;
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
        if ((st.kind == BG_ROUND || st.kind == BG_DROPIN) && (int)st.round * 2 + (st.kind == BG_DROPIN) != prev_round)
            r_at = at;                               /* a round's first pattern */
        prev_round = st.kind == BG_ROUND || st.kind == BG_DROPIN ? (int)st.round * 2 + (st.kind == BG_DROPIN) : -1;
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
            w->round_pos = w->round_len = 0.0f;
            w->breaths_left = -1;
            if (st.kind == BG_ROUND || st.kind == BG_DROPIN) {
                int k;
                float rl = at + len - r_at, bl = (BG_PAT_IN[st.pat] + BG_PAT_OUT[st.pat]) * 4.0f;
                w->breaths_left = bl > 0.0f ? (int32_t)(len / bl + 0.5f) - w->breath : -1;
                for (k = i + 1; k < n && s != INFINITE; k++) {   /* the round's later patterns */
                    bg_step_t nx = BG_STEPS[BG_TEMPLATES[s - 1].first + k];
                    if (nx.kind != st.kind || nx.round != st.round)
                        break;
                    rl += (float)nx.bars * SPB;
                    bl = (BG_PAT_IN[nx.pat] + BG_PAT_OUT[nx.pat]) * 4.0f;
                    if (bl > 0.0f && w->breaths_left >= 0)
                        w->breaths_left += (int32_t)((float)nx.bars * SPB / bl + 0.5f);
                }
                if (s == INFINITE)
                    w->breaths_left = (int32_t)(len / 32.0f + 0.5f) - w->breath;
                w->round_pos = pos - r_at;
                w->round_len = rl;
            }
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
    w->round_pos = w->round_len = 0.0f;
    w->breaths_left = -1;
}

float bg_next_start(int s, float pos, int kind)
{
    float at = 0.0f;
    int i;
    if (s < 1 || s > BG_NTEMPLATES)
        return -1.0f;
    for (i = 0; i < BG_TEMPLATES[s - 1].n; i++) {
        bg_step_t st = BG_STEPS[BG_TEMPLATES[s - 1].first + i];
        if (st.kind == kind && at >= pos)
            return at;
        at += (float)st.bars * SPB;
    }
    return -1.0f;
}

/* the curves, x 0..1 through an inhale (0 to 1) or an exhale (1 to 0):
 *   Breath  matched to Casey's own 4/4 breath (a recording, 2026-12-11): the inhale starts with a clear onset and
 *           keeps rising to the top; the exhale falls at once from the top, nearly straight, to nothing. Two edges a
 *           breath, at the turns, as the breath itself has
 *   V       straight lines, a sharp peak
 *   U       a quarter sine each way: rounded over the top (soft: little to follow) */
static float curve_in(float x, int shape)
{
    x = fm_clampf(x, 0.0f, 1.0f);
    if (shape == BG_SHAPE_V)
        return x;
    if (shape == BG_SHAPE_U)
        return fm_sinf(x * (FM_PI * 0.5f));
    {
        float a = 1.0f - fm_minf(x * (1.0f / 0.08f), 1.0f);             /* the onset, the first 8% */
        return 0.35f * (1.0f - a * a) + 0.65f * x * fm_sqrtf(x) ;        /* then on up, faster near the top */
    }
}
static float curve_out(float x, int shape)          /* 1 at the top .. 0 */
{
    x = fm_clampf(x, 0.0f, 1.0f);
    if (shape == BG_SHAPE_V)
        return 1.0f - x;
    if (shape == BG_SHAPE_U)
        return fm_cosf(x * (FM_PI * 0.5f));
    return x >= 1.0f ? 0.0f : fm_powf(1.0f - x, 1.15f);
}

#define HOLD_LV 0.3f                                 /* the pad through an extended hold: low and still */

/* the part of the breath: what it does (in, out, held), how far through, how long (beats), between which levels */
typedef struct {
    int dir;
    float x, beats, from, to;
} seg_t;

static void seg_at(const bg_where_t *w, seg_t *g)
{
    float b = w->in_step * 0.25f;                    /* beats into the step */
#define SEG(d, b0, b1, f, t) (g->dir = (d), g->x = (b - (b0)) / ((b1) - (b0)), g->beats = (b1) - (b0), g->from = (f), g->to = (t))
    switch (w->kind) {
    case BG_DROPIN:
    case BG_ROUND: {
        float in = BG_PAT_IN[w->pat], out = BG_PAT_OUT[w->pat], t = w->phase * (in + out);
        if (in + out <= 0.0f)
            SEG(BG_FREE, 0.0f, 1.0f, 0.0f, 0.0f);
        else if (t < in)
            g->dir = BG_IN, g->x = t / in, g->beats = in, g->from = 0.0f, g->to = 1.0f;
        else
            g->dir = BG_OUT, g->x = (t - in) / out, g->beats = out, g->from = 1.0f, g->to = 0.0f;
        break;
    }
    case BG_RELEASE:                                 /* 16 beats: deep inhale, a brief hold, the full exhale */
        if (b < 5.0f)
            SEG(BG_IN, 0.0f, 5.0f, 0.0f, 1.0f);
        else if (b < 7.0f)
            SEG(BG_HELD, 5.0f, 7.0f, 1.0f, 1.0f);
        else if (b < 13.0f)
            SEG(BG_OUT, 7.0f, 13.0f, 1.0f, 0.0f);
        else
            SEG(BG_HELD, 13.0f, 16.0f, 0.0f, HOLD_LV);   /* empty, the pad settling to the hold */
        break;
    case BG_HOLD:
        SEG(BG_HELD, 0.0f, w->step_len * 0.25f, HOLD_LV, HOLD_LV);
        break;
    case BG_CLOSE:                                   /* 16 beats: in, a pause, a long out */
        if (b < 4.0f)
            SEG(BG_IN, 0.0f, 4.0f, 0.0f, 1.0f);
        else if (b < 9.0f)
            SEG(BG_HELD, 4.0f, 9.0f, 1.0f, 1.0f);
        else
            SEG(BG_OUT, 9.0f, 16.0f, 1.0f, 0.0f);
        break;
    case BG_RECOVERY:                                /* 16 beats: deep inhale, held about 10 s, let go */
        if (b < 4.0f)
            SEG(BG_IN, 0.0f, 4.0f, HOLD_LV, 1.0f);
        else if (b < 14.0f)
            SEG(BG_HELD, 4.0f, 14.0f, 1.0f, 1.0f);
        else
            SEG(BG_OUT, 14.0f, 16.0f, 1.0f, 0.5f);
        break;
    default:
        SEG(BG_FREE, 0.0f, 1.0f, 0.0f, 0.0f);       /* free: arrival, space, integration, the end */
        break;
    }
#undef SEG
    g->x = fm_clampf(g->x, 0.0f, 1.0f);
}

float bg_level(const bg_where_t *w, int shape)
{
    seg_t g;
    seg_at(w, &g);
    switch (g.dir) {
    case BG_IN: return g.from + (g.to - g.from) * curve_in(g.x, shape);
    case BG_OUT: return g.to + (g.from - g.to) * curve_out(g.x, shape);
    case BG_HELD: return g.from + (g.to - g.from) * curve_in(g.x, BG_SHAPE_U);
    default: return -1.0f;
    }
}

int bg_phase(const bg_where_t *w, float *x, float *beats)
{
    seg_t g;
    seg_at(w, &g);
    *x = g.x;
    *beats = g.beats;
    return g.dir;
}
