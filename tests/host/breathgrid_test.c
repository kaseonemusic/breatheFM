/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Casey McCune */
/* The Breath Grid's tests: the templates' blocks where The Breath Grid puts them, the breath's shape, Infinite. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "breathgrid.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)
static float at_bar(float bar1) { return (bar1 - 1.0f) * 16.0f; }   /* sixteenths at the start of bar N (1-based) */

int main(void)
{
    bg_where_t w;
    int s;
    /* The Inner Journey (T8, session 8): Round 1 4/8 at bar 65, its hold 165..180, round 4 1/1 from bar 553 */
    s = 8;
    CHECK(!strcmp(bg_session_name(s), "The Inner Journey"), "name %s", bg_session_name(s));
    CHECK(bg_session_bars(s) == 728, "total");
    bg_locate(s, at_bar(1), &w);   CHECK(w.kind == BG_ARRIVAL, "arrival %d", w.kind);
    bg_locate(s, at_bar(65), &w);  CHECK(w.kind == BG_ROUND && w.pat == BG_P48 && w.round == 1, "round 1 4/8");
    bg_locate(s, at_bar(161), &w); CHECK(w.kind == BG_RELEASE, "release at 161: %d", w.kind);
    bg_locate(s, at_bar(165), &w); CHECK(w.kind == BG_HOLD, "hold at 165");
    bg_locate(s, at_bar(181), &w); CHECK(w.kind == BG_RECOVERY, "recovery at 181");
    bg_locate(s, at_bar(185), &w); CHECK(w.kind == BG_SPACE, "space at 185");
    bg_locate(s, at_bar(513), &w); CHECK(w.kind == BG_ROUND && w.pat == BG_P22 && w.round == 4, "round 4 2/2");
    bg_locate(s, at_bar(553), &w); CHECK(w.kind == BG_ROUND && w.pat == BG_P11, "round 4 1/1 at 553");
    bg_locate(s, at_bar(633), &w); CHECK(w.kind == BG_INTEGRATION && NEAR(w.left, 96.0f), "integration, 96 left");
    bg_locate(s, at_bar(729), &w); CHECK(w.kind == BG_DONE, "done");
    /* round 4 (2/2 then 1/1, bars 513..584): one round, 72 bars, wherever in it */
    bg_locate(8, at_bar(553), &w); CHECK(NEAR(w.round_len, 72.0f * 16.0f) && NEAR(w.round_pos, 40.0f * 16.0f), "round 4 as one: %f %f", w.round_len, w.round_pos);
    bg_locate(8, at_bar(513), &w); CHECK(NEAR(w.round_pos, 0.0f), "round 4 starts");
    bg_locate(8, at_bar(170), &w); CHECK(w.round_len == 0.0f, "no round in a hold");
    /* breaths left: The Inner Journey's round 4 is 2/2 x 40 bars (40 breaths) then 1/1 x 32 bars (64) */
    bg_locate(8, at_bar(513), &w); CHECK(w.breaths_left == 104, "round 4 at its start: %d", (int)w.breaths_left);
    bg_locate(8, at_bar(553), &w); CHECK(w.breaths_left == 64, "round 4 at 1/1: %d", (int)w.breaths_left);
    bg_locate(8, at_bar(584.5f), &w); CHECK(w.breaths_left == 1, "round 4 last breath: %d", (int)w.breaths_left);
    CHECK(NEAR(bg_next_start(8, at_bar(520), BG_RELEASE), at_bar(585)), "the next release after round 4's start");
    /* the close: in 4 beats, held 5, out 7 */
    w.kind = BG_CLOSE;
    w.in_step = 16.0f; CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 1.0f), "close: top at beat 4");
    w.in_step = 32.0f; CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 1.0f), "close: held at beat 8");
    w.in_step = 64.0f; CHECK(bg_level(&w, BG_SHAPE_V) < 0.01f, "close: out at beat 16");
    /* every template's total, step by step */
    for (s = 1; s <= 14; s++) {
        bg_locate(s, at_bar((float)bg_session_bars(s)), &w);
        CHECK(w.kind == BG_INTEGRATION || w.kind == BG_ROUND, "T%d last bar is %d", s, w.kind);
        bg_locate(s, at_bar((float)bg_session_bars(s) + 1.0f), &w);
        CHECK(w.kind == BG_DONE, "T%d ends on its total", s);
    }
    /* 4/4: up for 4 beats, down for 4; bottom at 0, top at beat 4, halfway down at beat 6 (V) */
    bg_pattern(BG_P44, 0.0f, &w);  CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 0.0f), "4/4 bottom");
    bg_pattern(BG_P44, 16.0f, &w); CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 1.0f), "4/4 top %f", bg_level(&w, BG_SHAPE_V));
    bg_pattern(BG_P44, 24.0f, &w); CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 0.5f), "4/4 half down (V)");
    CHECK(bg_level(&w, BG_SHAPE_U) > 0.7f, "4/4 half down (U) rounder: %f", bg_level(&w, BG_SHAPE_U));
    bg_pattern(BG_P44, 32.0f, &w); CHECK(w.breath == 1 && NEAR(bg_level(&w, BG_SHAPE_BREATH), 0.0f), "4/4 second breath");
    /* Breath (matched to Casey's 4/4): a clear onset, still rising, the top at the turn, straight down */
    bg_pattern(BG_P44, 1.5f, &w);  CHECK(bg_level(&w, BG_SHAPE_BREATH) > 0.35f, "breath onset: %f", bg_level(&w, BG_SHAPE_BREATH));
    bg_pattern(BG_P44, 8.0f, &w);  CHECK(bg_level(&w, BG_SHAPE_BREATH) < 0.65f, "breath still rising at half the inhale");
    bg_pattern(BG_P44, 15.9f, &w); CHECK(bg_level(&w, BG_SHAPE_BREATH) > 0.95f, "breath near the top before the turn");
    bg_pattern(BG_P44, 18.0f, &w); CHECK(bg_level(&w, BG_SHAPE_BREATH) < 0.92f, "breath falling at once after the turn");
    bg_pattern(BG_P44, 24.0f, &w); CHECK(fabsf(bg_level(&w, BG_SHAPE_BREATH) - 0.45f) < 0.05f, "breath half out: %f", bg_level(&w, BG_SHAPE_BREATH));
    {
        float x, beats;
        bg_pattern(BG_P44, 20.0f, &w);
        CHECK(bg_phase(&w, &x, &beats) == BG_OUT && NEAR(x, 0.25f) && NEAR(beats, 4.0f), "phase: out, a quarter, 4 beats");
        bg_locate(8, at_bar(170), &w);
        CHECK(bg_phase(&w, &x, &beats) == BG_HELD, "phase: held in the hold");
    }
    /* 4/8: top at beat 4, bottom at beat 12; 5 breaths a minute at 60 */
    bg_pattern(BG_P48, 16.0f, &w); CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 1.0f), "4/8 top");
    bg_pattern(BG_P48, 32.0f, &w); CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 0.5f), "4/8 half down at beat 8");
    CHECK(NEAR(bg_bpm_breaths(BG_P48, 60.0f), 5.0f) && NEAR(bg_bpm_breaths(BG_P44, 48.0f), 6.0f), "breaths/min");
    /* .5/.5: a breath a beat */
    bg_pattern(BG_P55, 2.0f, &w);  CHECK(NEAR(bg_level(&w, BG_SHAPE_V), 1.0f), ".5/.5 top at half a beat");
    /* Infinite: arrival 32, round 64, release, holds 16, 24, 32, 40, 40 */
    s = 15;
    CHECK(!strcmp(bg_session_name(s), "Infinite"), "infinite name");
    bg_locate(s, at_bar(33), &w);  CHECK(w.kind == BG_ROUND && w.pat == BG_P44, "inf round 1");
    bg_locate(s, at_bar(101), &w); CHECK(w.kind == BG_HOLD && NEAR(w.step_len, 16.0f * 16.0f), "inf hold 1 16 bars");
    {
        float bar = 33.0f;
        int k;
        const int holds[5] = {16, 24, 32, 40, 40};
        for (k = 0; k < 5; k++) {
            bg_locate(s, at_bar(bar + 64 + 4), &w);
            CHECK(w.kind == BG_HOLD && NEAR(w.step_len, holds[k] * 16.0f), "inf hold %d", k);
            bar += 64 + 4 + holds[k] + 4 + 16;
        }
        CHECK(fmodf(bar - 1.0f, 8.0f) == 0.0f, "inf rounds start on 8-bar lines");
    }
    printf(fails ? "breathgrid: %d failed\n" : "breathgrid: all passed\n", fails);
    return fails != 0;
}
