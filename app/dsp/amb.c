/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 Casey McCune (the Breath Grid) */
/* The instrument (amb.h). One compilation unit, -O2. */
#include "amb.h"
#include "fastmath.h"
#include "breathgrid.h"

#if defined EN_HOST || defined PLAT_HOST
#define EN_POOL
#else
#define EN_POOL __attribute__((section(".pool")))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")

const char *const EN_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
const char *const EN_MODE_NAME[EN_NMODES] = {"Ionian", "Dorian", "Phrygian", "Lydian", "Mixolyd.", "Aeolian",
                                             "Pent maj", "Pent min"};
#define B(a, b, c, d, e, f, g) (1u << (a) | 1u << (b) | 1u << (c) | 1u << (d) | 1u << (e) | 1u << (f) | 1u << (g))
const uint16_t EN_MODE_POOL[EN_NMODES] = {
    B(0, 2, 4, 5, 7, 9, 11), B(0, 2, 3, 5, 7, 9, 10), B(0, 1, 3, 5, 7, 8, 10), B(0, 2, 4, 6, 7, 9, 11),
    B(0, 2, 4, 5, 7, 9, 10), B(0, 2, 3, 5, 7, 8, 10), B(0, 2, 4, 7, 9, 9, 9),  B(0, 3, 5, 7, 10, 10, 10)};
#undef B
uint8_t EN_LOOP_LEN[EN_NLOOP] = {13, 17, 23, 29};
static const uint8_t LOOP_LEN_AMB[EN_NLOOP] = {13, 17, 23, 29};   /* primes: they never line up (Eno's tape loops) */
static const uint8_t LOOP_LEN_DANCE[EN_NLOOP] = {8, 16, 16, 8};  /* the dance paces: 2 and 4 bars, by the bar */
const uint8_t EN_DRUM_N[EN_NDRUM] = {16, 12, 7};

static const en_param_t PARAMS[P_NPARAMS] = {
    {"Pad", 0, 100, 60},      {"Bells", 0, 100, 65},    {"Bass", 0, 100, 45},     {"Pulse", 0, 100, 40},
    {"Density", 0, 100, 40},  {"Evolve", 0, 100, 35},   {"Drift", 0, 100, 25},    {"Hits", 0, 100, 35},
    {"Echo", 0, 100, 45},     {"Echo time", 0, 5, 3},   {"Reverb", 0, 100, 65},   {"Size", 0, 100, 80},
    {"Bright", 0, 100, 40},   {"Swell", 0, 100, 60},    {"Bell tone", 0, 100, 50}, {"Motion", 0, 100, 50},
    {"Tune", -50, 50, 0},     {"MIDI out", 0, 1, 1},    {"Tempo", 30, 120, 60},   {"Root", 0, 11, 2},
    {"Mode", 0, EN_NMODES - 1, 1}, {"Bell oct", -2, 2, 0}, {"Pad tone", 0, 11, 0},
    {"Bass oct", -1, 1, 0},   {"Glide", 0, 100, 20},    {"Fifth", 0, 100, 35},
    {"Swing", 0, 100, 0},     {"Hats", 0, 100, 50},
    {"Session", 0, 15, 0},    {"Breath", 0, BG_NPAT - 1, 0}, {"Swell", 0, 100, 80}, {"Dip", 0, 100, 70},
    {"Shape", 0, BG_NSHAPE - 1, BG_SHAPE_BREATH}, {"Sound", 0, 3, 1}, {"Breath lvl", 0, 100, 70},
    {"Tide", 0, 4, 0},       {"Tide depth", 0, 100, 50}, {"Tide on", 0, 1, 0},
    {"Focus", 0, 100, 50},   {"Clock in", 0, 2, 0},
    {"Breaths", 0, 9, 0},    {"Break", 0, 4, 1},
    {"Mood", -50, 50, 0},    {"Rounds", 0, 2, 0},     {"Morph", 0, 4, 2},
    {"Binaural", 0, 100, 0}, {"Carrier", 0, 10, 8},   {"State", 0, 6, 2},     {"Movement", 0, 100, 40},
    {"Instrument", 0, 4, 0},
    {"Pace", 0, EN_NPACE - 1, 4}, {"Pump", 0, 100, 0}, {"Every", 0, 5, 0},
    {"Loop length", 0, 3, 2}, {"Snap", 0, 1, 1}, {"Garden", 0, 1, 0},
    {"Bass sound", 0, 7, 0}, {"Kit", 0, 2, 0},
    {"Rate", 0, 7, 3}, {"Depth", 0, 100, 0}, {"Shape", 0, 5, 0}, {"Target", 0, 3, 0},
    {"Rate", 0, 7, 3}, {"Depth", 0, 100, 0}, {"Shape", 0, 5, 0}, {"Target", 0, 3, 0},
    {"Noise", 0, 100, 0}, {"Type", 0, 3, 1}, {"Soft", 0, 100, 40}, {"Move", 0, 100, 30},
    {"Snap in", 0, 1, 0},
    {"Attack", 0, 100, 0}, {"Release", 0, 100, 0}, {"Attack", 0, 100, 50}, {"Release", 0, 100, 58},
};
/* the envelopes' times (s) from their knobs: the pad's attack 2 ms (as it was: tight to the breath) to 6 s, release
 * to 10 s; the drone's attack 0.1 to 10 s (2.6 s, as it was, at 50), release 0.2 to 12 s (4.2 s at 58) */
static float patk_s(int v) { return 0.0023f + 6.0f * (float)(v * v) * 0.0001f; }
static float prel_s(int v) { return 0.0023f + 10.0f * (float)(v * v) * 0.0001f; }
static float datk_s(int v) { return 0.1f + 9.9f * (float)(v * v) * 0.0001f; }
static float drel_s(int v) { return 0.2f + 11.8f * (float)(v * v) * 0.0001f; }
static const char *const LFO_RATE_NAME[8] = {"Breath", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars",
                                             "64 bars"};
static const char *const LFO_SHAPE_NAME[6] = {"Sine", "Triangle", "Saw", "Square", "Random", "Drift"};
static const char *const PL_DEST_NAME[4] = {"Filter", "Level", "Pan", "Pitch"};
static const char *const DL_DEST_NAME[4] = {"Cutoff", "Pitch", "Level", "Drive"};
static const char *const NZ_NAME[4] = {"White", "Rain", "Wind", "Ocean"};
static const char *const BSND_NAME_AMB[8] = {"Drone", "Fifths", "Sine", "Warm", "Reese", "Pulse", "Organ", "Rumble"};
static const char *const BSND_NAME_DANCE[8] = {"Saw", "Square", "Sub", "Warm", "Reese", "Pulse", "Organ", "Rumble"};
static const char *const KIT_NAME[3] = {"House", "Organic", "Plain"};
static const char *const LLEN_NAME[4] = {"1 bar", "2 bars", "4 bars", "8 bars"};
static const char *const BSOUND_NAME[4] = {"Off", "Ocean", "Voice", "Noise"};
static const char *const TIDE_NAME[5] = {"Round", "8 bars", "16 bars", "32 bars", "64 bars"};
static const uint8_t ROUND_BREATHS[10] = {0, 10, 15, 20, 25, 30, 40, 50, 60, 80};   /* Breaths: 0 always */
static const uint8_t BREAK_BARS[5] = {8, 16, 24, 32, 48};
static const char *const BREAK_NAME[5] = {"8 bars", "16 bars", "24 bars", "32 bars", "48 bars"};
static const char *const RCHANGE_NAME[3] = {"Same", "Chords", "Piece"};
/* Pace: up to 72 the breath tempo itself, an ambient pulse; from 90 the track's tempo, the breath at half, the pulse
 * a dance groove (the kick on every beat, the open hat between) */
static const uint8_t PACE_BPM[EN_NPACE] = {45, 48, 50, 55, 60, 62, 64, 72, 90, 96, 100, 110, 120, 124, 128, 144};
int en_pace_bpm(int i) { return PACE_BPM[(unsigned)i < EN_NPACE ? i : 4]; }
int en_pace_breath(int i) { return (unsigned)i < EN_NPACE && i >= 8 ? PACE_BPM[i] / 2 : en_pace_bpm(i); }
const uint8_t EN_EVERY[6] = {1, 2, 3, 4, 6, 8};
static int dance;                               /* the pace is a dance one */
static int lens_set;                            /* the garden loops' lengths set for the pace */
static float pump_a = 1.0f, pump_b = 1.0f;      /* Pump: the duck at the last chunk's start, this one's */
/* the LFOs (BreatheFM): the pad's and the drone's, each -1..1 times its depth (0..1), worked out once a chunk */
typedef struct {
    float p, r0, r1, out;                       /* the phase (0..1); Random/Drift's last and next values; the value */
} lfo_t;
static lfo_t lfo_pad, lfo_dr;
static float pad_lfo_filter, pad_lfo_level = 1.0f, pad_lfo_pan, pad_pitch = 1.0f;   /* the pad LFO, applied */
static float dr_lfo_cut, dr_lfo_pitch = 1.0f, dr_lfo_level = 1.0f, dr_lfo_drive;   /* the drone LFO, applied */
static const char *const PAD_NAME[12] = {"Rhodes", "Voices", "Choir", "Strings", "Glass", "Warm",
                                         "Dark", "Dub", "Poly", "Hollow", "Supersaw", "Sine"};
static const char *const INST_NAME_AMB[5] = {"Bell", "Flute", "Kalimba", "Handpan", "Glass"};
static const char *const INST_NAME_DANCE[5] = {"Piano", "E.Piano", "Organ", "Pluck", "Stab"};
static const char *const MORPH_NAME[5] = {"Instant", "8 bars", "16 bars", "32 bars", "64 bars"};
/* binaural: carriers (Hz; at A = 444 the healing frequencies fall on A, C, G, F#), states (the beat, Hz) */
static const float BIN_CARRIER[11] = {111.0f, 136.1f, 174.0f, 222.0f, 264.0f, 396.0f, 432.0f, 444.0f, 528.0f, 639.0f, 741.0f};
static const float BIN_BEAT[7] = {2.0f, 4.0f, 6.0f, 8.0f, 10.0f, 16.0f, 40.0f};
static const char *const BIN_STATE_NAME[7] = {"Delta 2", "Theta 4", "Theta 6", "Alpha 8", "Alpha 10", "Beta 16", "Gamma 40"};
const en_param_t *en_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }

/* the pieces: eight recipes for the whole garden (the FM-1's PRESETS, the web app's cards). Tune and
 * MIDI out are taken from here by neither: they belong to the player, not the piece */
/*                     Pad Bel Bas Pul  Den Evo Dri Hit  Ech ET Rev Siz  Bri Swe Ton Mot  Tun MI Tem Rt Md Oc  PT  BO Gli Fif  Swi Hat
 * (PT: the pad's colour, 0 Rhodes, 1 Voices; BO: the bass's octave) */
static const struct {
    const char *name;
    int8_t v[P_NPARAMS];
} PIECES[EN_NPIECES] = {
    {"Garden",       {60, 65, 45, 40, 40, 35, 25, 35, 45, 3, 65, 80, 40, 60, 50, 50, 0, 1, 72, 2, 1, 0, 0, 0, 20, 35, 0, 50}},
    {"Departures",   {35, 75, 0, 0, 35, 30, 40, 0, 30, 3, 70, 85, 20, 55, 5, 40, 0, 1, 60, 1, 0, -1, 0, 0, 30, 25, 0, 40}},
    {"Voices",       {85, 0, 25, 0, 30, 30, 50, 0, 20, 5, 80, 90, 67, 70, 30, 55, 0, 1, 56, 5, 5, 0, 1, -1, 45, 30, 0, 40}},
    {"Afternoon",    {50, 65, 35, 25, 55, 45, 20, 30, 50, 2, 60, 75, 60, 50, 60, 55, 0, 1, 84, 7, 3, 0, 0, 0, 15, 40, 15, 65}},
    {"Night Bus",    {45, 55, 55, 60, 45, 50, 15, 55, 55, 1, 55, 70, 35, 40, 75, 70, 0, 1, 96, 9, 5, 0, 0, 0, 10, 45, 30, 70}},
    {"Shoreline",    {40, 60, 30, 0, 30, 40, 40, 0, 85, 4, 55, 95, 30, 80, 0, 85, 0, 1, 64, 4, 6, 0, 0, 0, 40, 20, 0, 30}},
    {"Glass",        {35, 80, 30, 20, 60, 55, 25, 25, 45, 2, 65, 80, 55, 45, 90, 50, 0, 1, 76, 3, 7, 1, 0, 1, 10, 30, 10, 85}},
    {"Tides",        {55, 60, 40, 35, 45, 75, 10, 40, 50, 3, 65, 85, 60, 60, 55, 95, 0, 1, 70, 10, 4, 0, 1, 0, 25, 55, 10, 50}},
};

const char *en_piece_name(int i) { return PIECES[(unsigned)i < EN_NPIECES ? i : 0].name; }
void en_piece(int i, int16_t *par, uint16_t *pool)
{
    int p;
    i = (unsigned)i < EN_NPIECES ? i : 0;
    for (p = 0; p < P_NPARAMS; p++)
        par[p] = p < EN_NPIECE_PARAMS ? PIECES[i].v[p] : PARAMS[p].def;
    *pool = EN_MODE_POOL[PIECES[i].v[P_MODE]];
}

static const char *const ETIME_NAME[6] = {"1/4.", "1/2", "1/2.", "1 bar", "2 bars", "4 bars"};
static const float ETIME_BEATS[6] = {1.5f, 2.0f, 3.0f, 4.0f, 8.0f, 16.0f};

static char *itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg)
        v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}

static float drift_secs(int v) { return 20.0f * fm_exp2f((float)v * 0.039069f); }   /* 20 s .. 5 min */

void en_param_text(int i, int v, char *b)
{
    static const char *const ONOFF[2] = {"Off", "On"};
    const char *s = 0;
    if (i == P_ETIME)
        s = ETIME_NAME[(unsigned)v < 6u ? v : 0];
    else if (i == P_MIDI)
        s = ONOFF[v ? 1 : 0];
    else if (i == P_PADTONE)
        s = PAD_NAME[(unsigned)v < 12u ? v : 0];
    else if (i == P_BINST)
        s = (dance ? INST_NAME_DANCE : INST_NAME_AMB)[(unsigned)v < 5u ? v : 0];
    else if (i == P_MODE)
        s = EN_MODE_NAME[(unsigned)v < EN_NMODES ? v : 0];
    else if (i == P_ROOT)
        s = EN_NOTE_NAME[(unsigned)v < 12u ? v : 0];
    else if (i == P_BPAT)
        s = BG_PAT_NAME[(unsigned)v < BG_NPAT ? v : 0];
    else if (i == P_SESSION)
        s = bg_session_short(v);
    else if (i == P_CLKDIV)
        s = v == 1 ? "Half" : v == 2 ? "As sent" : "Auto";
    else if (i == P_BROUND)
        s = v ? 0 : "Always";
    else if (i == P_BBREAK)
        s = BREAK_NAME[(unsigned)v < 5u ? v : 0];
    else if (i == P_RCHANGE)
        s = RCHANGE_NAME[(unsigned)v < 3u ? v : 0];
    else if (i == P_MORPH)
        s = MORPH_NAME[(unsigned)v < 5u ? v : 0];
    else if (i == P_BINSTATE)
        s = BIN_STATE_NAME[(unsigned)v < 7u ? v : 0];
    else if (i == P_BINLVL && !v)
        s = "Off";
    else if (i == P_BSHAPE)
        s = BG_SHAPE_NAME[(unsigned)v < BG_NSHAPE ? v : 0];
    else if (i == P_BSOUND)
        s = BSOUND_NAME[(unsigned)v < 4u ? v : 0];
    else if (i == P_BLFO)
        s = TIDE_NAME[(unsigned)v < 5u ? v : 0];
    else if (i == P_BLTGT)
        s = v ? "All" : "Breath";
    else if (i == P_LLEN)
        s = LLEN_NAME[(unsigned)v < 4u ? v : 0];
    else if (i == P_LSNAP)
        s = v ? "1/16" : "Free";
    else if (i == P_LWITH)
        s = v ? "Play" : "Rest";
    else if (i == P_BSND)
        s = (dance ? BSND_NAME_DANCE : BSND_NAME_AMB)[(unsigned)v < 8u ? v : 0];
    else if (i == P_KIT)
        s = KIT_NAME[(unsigned)v < 3u ? v : 0];
    else if (i == P_PLRATE || i == P_DLRATE)
        s = LFO_RATE_NAME[(unsigned)v < 8u ? v : 0];
    else if (i == P_PLSHAPE || i == P_DLSHAPE)
        s = LFO_SHAPE_NAME[(unsigned)v < 6u ? v : 0];
    else if (i == P_PLDEST)
        s = PL_DEST_NAME[(unsigned)v < 4u ? v : 0];
    else if (i == P_DLDEST)
        s = DL_DEST_NAME[(unsigned)v < 4u ? v : 0];
    else if (i == P_NZTYPE)
        s = NZ_NAME[(unsigned)v < 4u ? v : 0];
    else if (i == P_MSNAP)
        s = v ? "Scale" : "Off";
    else if (i >= P_PATK && i <= P_DREL) {       /* an envelope's time, in seconds */
        const float t = i == P_PATK ? patk_s(v) : i == P_PREL ? prel_s(v) : i == P_DATK ? datk_s(v) : drel_s(v);
        if (t < 0.095f) {
            b[0] = '0';
            b[1] = 0;
        } else {
            const int d = (int)(t * 10.0f + 0.5f);
            itoa_s(d / 10, b);
            for (i = 0; b[i]; i++)
                ;
            b[i++] = '.';
            b[i++] = (char)('0' + d % 10);
            b[i++] = ' ';
            b[i++] = 's';
            b[i] = 0;
        }
        return;
    }
    if (i == P_PACE) {                           /* the pace: its tempo (a clock coming in: the clock's) */
        if (en_ext && en_ext_bpm > 0.0f) {
            b[0] = 'C';
            b[1] = 'l';
            b[2] = 'k';
            b[3] = ' ';
            itoa_s((int)(en_ext_bpm + 0.5f), b + 4);
            return;
        }
        itoa_s(en_pace_bpm(v), b);
        return;
    }
    if (i == P_EVERY) {                          /* every so many rounds */
        b = itoa_s(EN_EVERY[(unsigned)v < 6u ? v : 0], b);
        *b++ = ' ';
        *b++ = v ? 'r' : 'r';
        *b++ = 'n';
        *b++ = 'd';
        if (v)
            *b++ = 's';
        *b = 0;
        return;
    }
    if (i == P_BINCAR) {                         /* the carrier, Hz */
        float f = BIN_CARRIER[(unsigned)v < 11u ? v : 0];
        b = itoa_s((int)f, b);
        if (f - (float)(int)f > 0.05f) {
            *b++ = '.';
            *b++ = (char)('0' + (int)((f - (float)(int)f) * 10.0f + 0.5f));
        }
        *b = 0;
        return;
    }
    if (i == P_BROUND && v) {                    /* Breaths: the count */
        itoa_s(ROUND_BREATHS[(unsigned)v < 10u ? v : 0], b);
        return;
    }
    if (s) {
        int k = 0;
        while (s[k] && k < 9) {
            b[k] = s[k];
            k++;
        }
        b[k] = 0;
        return;
    }
    if (i == P_DRIFT) {
        int sec = (int)(drift_secs(v) + 0.5f);
        if (sec < 60) {
            b = itoa_s(sec, b);
            *b++ = 's';
            *b = 0;
        } else {
            b = itoa_s(sec / 60, b);
            *b++ = ':';
            *b++ = (char)('0' + sec % 60 / 10);
            *b++ = (char)('0' + sec % 10);
            *b = 0;
        }
        return;
    }
    if (i == P_SWING) {                          /* as a swing percentage: 50% (straight) .. 75% */
        b = itoa_s(50 + v / 4, b);
        *b++ = '%';
        *b = 0;
        return;
    }
    if ((i == P_TUNE || i == P_BOCT || i == P_BASSOCT) && v > 0)
        *b++ = '+';
    itoa_s(v, b);
}

/* ------------------------------------------------------- the pure parts --- */
uint32_t en_euclid(int k, int n, int rot)
{
    /* Bjorklund's algorithm (as Toussaint's "The Euclidean Algorithm Generates Traditional Musical
     * Rhythms"): k groups "x" and n - k groups ".", the remainders folded onto the heads until at most
     * one remains. Groups are bit strings, LSB first: (bits, length). */
    uint32_t gb[32], m = 0;
    uint8_t gl[32];
    int ng, heads, tails, i, pos = 0;
    if (n <= 0 || n > 32 || k <= 0)
        return 0;
    if (k > n)
        k = n;
    for (i = 0; i < n; i++) {
        gb[i] = i < k ? 1u : 0u;
        gl[i] = 1;
    }
    ng = n;
    heads = k;
    tails = n - k;
    while (tails > 1 && heads > 0) {
        int pairs = heads < tails ? heads : tails;
        for (i = 0; i < pairs; i++) {           /* a tail onto each head */
            gb[i] |= gb[ng - pairs + i] << gl[i];
            gl[i] = (uint8_t)(gl[i] + gl[ng - pairs + i]);
        }
        if (heads > tails) {                    /* the unpaired heads become the new tails */
            tails = heads - pairs;
            heads = pairs;
        } else {
            tails -= pairs;
            heads = pairs;
        }
        ng = heads + tails;
    }
    for (i = 0; i < ng; i++) {
        uint32_t j;
        for (j = 0; j < gl[i]; j++)
            if (gb[i] >> j & 1u)
                m |= 1u << (((pos + (int)j + rot) % n + n) % n);
        pos += gl[i];
    }
    return m;
}

int en_scale(uint32_t pool, int *steps)
{
    int i, m = 0;
    pool |= 1u;
    for (i = 0; i < 12; i++)
        if (pool >> i & 1u)
            steps[m++] = i;
    return m;
}

int en_chord_tones(uint32_t pool, int root, int deg, int *pcs)
{
    static const uint8_t OFF[7] = {0, 2, 4, 6, 1, 3, 5};   /* stacked thirds, then what's left */
    int st[12], m = en_scale(pool, st), want, n = 0, i, j;
    want = m >= 6 ? 4 : 3;
    deg = ((deg % m) + m) % m;
    for (i = 0; i < 7 && n < want; i++) {
        int pc = (root + st[(deg + OFF[i]) % m]) % 12, dup = 0;
        for (j = 0; j < n; j++)
            dup |= pcs[j] == pc;
        if (!dup)
            pcs[n++] = pc;
    }
    return n;
}

static int nearest(int from, int pc, int lo, int hi)    /* the note of class pc nearest from, in lo..hi */
{
    int n = from + ((pc - from) % 12 + 12) % 12;          /* at or above */
    if (n - from > 6)
        n -= 12;
    while (n < lo)
        n += 12;
    while (n > hi)
        n -= 12;
    return n;
}

void en_voice_lead(const int *from, const int *pcs, int nt, int *to, int lo, int hi)
{
    static const uint8_t PERM[24][4] = {
        {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 2, 3, 1}, {0, 3, 1, 2}, {0, 3, 2, 1},
        {1, 0, 2, 3}, {1, 0, 3, 2}, {1, 2, 0, 3}, {1, 2, 3, 0}, {1, 3, 0, 2}, {1, 3, 2, 0},
        {2, 0, 1, 3}, {2, 0, 3, 1}, {2, 1, 0, 3}, {2, 1, 3, 0}, {2, 3, 0, 1}, {2, 3, 1, 0},
        {3, 0, 1, 2}, {3, 0, 2, 1}, {3, 1, 0, 2}, {3, 1, 2, 0}, {3, 2, 0, 1}, {3, 2, 1, 0}};
    int t[4], p, v, best = 1 << 30;
    for (v = 0; v < 4; v++)
        t[v] = pcs[v < nt ? v : 0];                        /* three tones: the root doubled */
    for (p = 0; p < 24; p++) {
        int c = 0, n[4], a, b;
        for (v = 0; v < 4; v++) {
            n[v] = nearest(from[v], t[PERM[p][v]], lo, hi);
            c += n[v] > from[v] ? n[v] - from[v] : from[v] - n[v];
        }
        for (a = 0; a < 4; a++)                            /* no two voices on one note */
            for (b = a + 1; b < 4; b++)
                if (n[a] == n[b])
                    c += 40;
        if (c < best) {
            best = c;
            for (v = 0; v < 4; v++)
                to[v] = n[v];
        }
    }
}

const char *en_chord_name(const int *pcs, int n, char *buf)
{
    uint32_t iv = 0;
    int i, k = 0, third, fifth;
    const char *q = "", *r = EN_NOTE_NAME[pcs[0] % 12];
    for (i = 1; i < n; i++)
        iv |= 1u << ((pcs[i] - pcs[0] + 12) % 12);
    third = iv >> 4 & 1u ? 4 : iv >> 3 & 1u ? 3 : 0;
    fifth = iv >> 7 & 1u ? 7 : iv >> 6 & 1u ? 6 : iv >> 8 & 1u ? 8 : 0;
    if (third == 4) {
        q = fifth == 8 ? "aug" : iv >> 11 & 1u ? "M7" : iv >> 10 & 1u ? "7" : iv >> 9 & 1u ? "6"
            : iv >> 2 & 1u ? "add9" : "";
    } else if (third == 3) {
        if (fifth == 6)
            q = iv >> 10 & 1u ? "m7b5" : iv >> 9 & 1u ? "dim7" : "dim";
        else
            q = iv >> 10 & 1u ? "m7" : iv >> 11 & 1u ? "mM7" : iv >> 9 & 1u ? "m6" : iv >> 2 & 1u ? "madd9" : "m";
    } else {
        q = iv >> 5 & 1u ? (iv >> 10 & 1u ? "7sus4" : "sus4") : iv >> 2 & 1u ? "sus2" : "5";
    }
    while (*r)
        buf[k++] = *r++;
    while (*q)
        buf[k++] = *q++;
    buf[k] = 0;
    return buf;
}

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_POOL, C_PLAY, C_NEXT, C_FREEZE, C_SEED, C_PANIC, C_CLOCK, C_REGROW, C_ENDR, C_BELL, C_LREC, C_LCLR,
       C_LLOAD, C_BOFF };
#define QN 256u                                   /* a whole piece of settings at once (project_apply) and more */
static uint32_t q[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never, at the UI's rate) */
    q[w % QN] = c << 24 | ((uint32_t)a & 0xFFu) << 16 | ((uint32_t)b & 0xFFFFu);
    BARRIER();
    q_w = w + 1;
}
void en_set(int p, int v) { post(C_SET, p, v); }
void en_pool(uint32_t pool) { post(C_POOL, 0, (int)(pool & 0xFFFu)); }
void en_play(int on) { post(C_PLAY, on, 0); }
void en_next(void) { post(C_NEXT, 0, 0); }
void en_freeze(int on) { post(C_FREEZE, on, 0); }
void en_seed(uint32_t s) { post(C_SEED, 0, (int)(s & 0xFFFFu)); }
void en_panic(void) { post(C_PANIC, 0, 0); }
void en_clock(int msg) { post(C_CLOCK, msg, 0); }
void en_regrow(void) { post(C_REGROW, 0, 0); }
void en_end_round(void) { post(C_ENDR, 0, 0); }
void en_bell(int note, int vel) { post(C_BELL, note, vel); }
void en_bell_off(int note) { post(C_BOFF, note, 0); }
void en_lrec_rec(void) { post(C_LREC, 0, 0); }
void en_lrec_clear(void) { post(C_LCLR, 0, 0); }
static en_lrec_t lr_pending;                    /* a preset's loop on its way to the engine */
void en_lrec_post(const en_lrec_t *src)
{
    lr_pending = *src;
    post(C_LLOAD, 0, 0);
}

/* -------------------------------------------------------------- state --- */
volatile uint8_t en_playing, en_frozen, en_ext;
volatile uint8_t en_chord[EN_NPAD], en_chord_root, en_chord_n;
volatile float en_drift, en_pad_level, en_bass_level;
volatile uint8_t en_loop_pos[EN_NLOOP];
volatile int8_t en_loop_note[EN_NLOOP][EN_LOOP_MAX];
en_lrec_t en_lrec;
volatile uint8_t en_lr_state;
volatile uint16_t en_lr_pos, en_lr_len = 192;
volatile float en_loop_glow[EN_NLOOP];
volatile uint8_t en_drum_pos[EN_NDRUM];
volatile uint32_t en_drum_pat[EN_NDRUM];
volatile float en_drum_glow[EN_NDRUM];
volatile uint32_t en_bars;
volatile float en_arc;
volatile uint8_t en_pulse_rest;
volatile uint8_t en_pad_note[EN_NPAD];
volatile float en_pad_amp[EN_NPAD];

static int16_t par[P_NPARAMS];
static uint32_t pool = 0xAADu;                  /* Ionian until told */
static int nsteps, steps[12];                   /* the scale */
static int deg;                                 /* the chord's scale degree */
static int chord_pcs[4], chord_nt;
static float tunefac = 1.0f;
static uint32_t rng = 0x9E3779B9u;

static uint32_t rnd(void)                       /* Marsaglia's xorshift (Xorshift RNGs, 2003): shifts 13, 17, 5 */
{
    uint32_t x = rng;
    x = x ^ (x << 13);
    x = x ^ (x >> 17);
    rng = x ^ (x << 5);
    return rng;
}
static float frand(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
static int irand(int n) { return n > 0 ? (int)((rnd() >> 8) % (uint32_t)n) : 0; }

static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (par[P_MIDI])
        en_midi_out(st, d1, d2);
}

static float mtof(float n) { return 440.0f * tunefac * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }

/* a sine table: 1024 points a turn, plus one */
#define SN 1024
static float sint[SN + 1];
static inline float sine(float ph)              /* ph in turns, any value >= 0 */
{
    float x = (ph - (float)(int)ph) * (float)SN;
    int i = (int)x;
    float f = x - (float)i;
    return sint[i] + (sint[i + 1] - sint[i]) * f;
}

/* ------------------------------------------------- slow random motion --- */
#define NMOD 9                                  /* 0..5 the pads', 6..8 the echo's */
#define NMOD_PAD 6
static struct {
    float v, tgt, rate;
    uint32_t left;                              /* samples until a new target */
} mod[NMOD];

static void mods_step(uint32_t n)
{
    int i;
    for (i = 0; i < NMOD; i++) {
        if (mod[i].left <= n) {
            float secs = 7.0f + 33.0f * frand();
            mod[i].tgt = frand() * 2.0f - 1.0f;
            mod[i].left = (uint32_t)(secs * EN_SR);
            mod[i].rate = (float)n / (secs * EN_SR * 0.5f);
        } else {
            mod[i].left -= n;
        }
        mod[i].v += (mod[i].tgt - mod[i].v) * fm_minf(mod[i].rate, 1.0f);
    }
}
static float motion;                            /* 0..1: Motion */

/* ---------------------------------------------------------------- pad --- */
/* Breathing voices, as the sung tape loops of Music for Airports' "2/1": each voice swells in, hangs
 * and fades on its own cycle (unequal lengths, set by Swell), taking its note of the chord as it
 * starts, so the chord forms and dissolves rather than sitting there. The timbre: two saws a few
 * cents apart through two formant band-passes, a vowel that Bright moves from "oo" through "ah" to
 * "eh", with a little of the first formant's low-pass for body. */
typedef struct {
    float ph[2], inc[2];
    float note, target;                         /* MIDI: the note of this breath, the next one's */
    float t, rate, peak, amp;                   /* t 0..1 through the breath, per 32 samples */
    float ic[4];                                /* the two filters' states */
    float cs[3];                                /* the new colours' filter (two poles), Supersaw's third phase */
    float c1[4], c2[4];                         /* their coefficients: a1, a2, a3, k */
    float vib, pan;
    float hf;                                   /* a handoff's fade: 1 normal */
    uint8_t midi_note, hand;                    /* hand: 1 fading out of the old key, 2 into the new */
    uint8_t voices;                             /* this breath's colour: P_PADTONE, 0 Rhodes, 1 Voices, 2.. BreatheFM's */
} pad_t;
static pad_t pad[EN_NPAD];
static float pad_gate, pad_gain, pad_vol, bright, swell;
static const float PAD_PAN[EN_NPAD] = {-0.55f, -0.18f, 0.18f, 0.55f};
static const float BREATH[EN_NPAD] = {1.0f, 1.21f, 1.43f, 1.67f};    /* unequal cycles, as 2/1's 12..20 s loops */
static const float START_T[EN_NPAD] = {0.0f, 0.9f, 0.82f, 0.95f};    /* the first breaths overlap */
static const float VOWEL[4][2] = {{320.0f, 800.0f}, {480.0f, 900.0f}, {730.0f, 1090.0f}, {530.0f, 1840.0f}};
static float arcm;                              /* the slow arc, -1 sparse .. +1 full, times Motion */
/* the Breath Grid: pulses since the session (or play) started, where that is, the breath's level for the pad
 * (-1: free, each voice on its own cycle as AMB-1), the breath count (a new breath: the voices take their notes) */
static uint32_t bg_pulses;
static int bg_sess_now;                         /* the session last set */
static bg_where_t bgw;
static float bg_lv = -1.0f, bg_peak, bg_floor;
static int bg_shape;
/* what the breath does now (bg_phase: BG_IN, BG_OUT, BG_HELD, BG_FREE), how far through, how long (s) */
static int bs_dir;
static float bs_x, bs_secs;
/* the tide: the breath itself breathes, slowly. 1 full .. 1 - depth; the music's share of it (Tide on All) */
static float tide = 1.0f, tide_music = 1.0f, bg_dip;
/* no session: generative rounds. A round of so many breaths (or always), ended by its count or by hand with the
 * close (in, a pause, a long out), then a break of free breathing to an 8-bar line, then the next round. A session
 * ended by hand goes to its release. In a break (and a session's space) the garden leans darker */
enum { GR_ROUND, GR_CLOSE, GR_BREAK, GR_ARRIVE };   /* GR_ARRIVE: Endless's arrival */
static int gr_phase, gr_count, gr_round = 1, gr_end;
static int32_t gr_last = -1;
static float gr_t0, gr_until, bg_skip, dark;
static int pat_want(void)                       /* the pattern asked for: Endless breathes 4/4 if it's left Free */
{
    return par[P_SESSION] == BG_ENDLESS && par[P_BPAT] == BG_PFREE ? BG_P44 : par[P_BPAT];
}
volatile int16_t en_bg_breaths = -1;
volatile uint8_t en_bg_ending;
static float pad_air = 0.5f;                    /* the pad's air (no longer a knob: P_AIR is Focus) */
static int32_t bg_count = -1;
static int bg_rhythm = 1;                       /* the pulse plays (a session: in rounds only) */
/* a pattern on its own: the one breathing now, from where (sixteenths), and the one asked for, which takes over at
 * the bottom of the breath (from Free: on the next bar) */
static int bg_pat = BG_PFREE;
static float bg_origin, bg_switch = -1.0f;
volatile uint8_t en_bg_kind, en_bg_pat, en_bg_round;
volatile float en_bg_bar, en_bg_left, en_bg_level = -1.0f, en_bg_tide = 1.0f;
volatile uint8_t en_bg_dir;
static uint8_t clk_skip;                        /* Clock in Half: every other pulse let by */
/* a clock coming in (BreatheFM): its tempo measured over each beat (24 ticks), and the machine following it: the
 * groove from 88 BPM up (back below 84), the breath at half the track there; Clock in: Auto (that), Half, As sent */
static uint32_t clk_now, clk_beat_at, clk_ticks;   /* samples rendered; at the last beat; ticks since the start */
static float ext_bpm;                           /* 0: none measured yet */
volatile float en_ext_bpm;                      /* (UI) the clock's tempo, while one comes in (0: none) */
volatile uint8_t en_dance;                      /* (UI) the groove: the pace's, or the clock's */
volatile float en_bg_hold = -1.0f;              /* (UI) seconds left in a held breath (-1: not holding) */
volatile float en_lfo[2];                       /* (UI) the pad's and the drone's LFO now: -1..1 times depth */

static float breath(float t)                    /* rise, hang, fall, a short rest */
{
    if (t < 0.4f)
        return 0.5f - 0.5f * fm_cosf(FM_PI * t * 2.5f);
    if (t < 0.55f)
        return 1.0f;
    if (t < 0.9f)
        return 0.5f + 0.5f * fm_cosf(FM_PI * (t - 0.55f) * (1.0f / 0.35f));
    return 0.0f;
}

static void svf_coefs(float *c, float f, float k)
{
    float g = fm_tanf(FM_PI * fm_clampf(f, 40.0f, 16000.0f) * (1.0f / EN_SR));
    c[0] = 1.0f / (1.0f + g * (g + k));
    c[1] = g * c[0];
    c[2] = g * c[1];
    c[3] = k;
}

static void midi(uint32_t st, uint32_t d1, uint32_t d2);
static void pad_breathe(pad_t *v, int i)        /* a new breath: its length, its strength, its note */
{
    float secs = (4.0f + 0.12f * swell) * BREATH[i] * (0.85f + 0.3f * frand());
    v->rate = 32.0f / (secs * EN_SR);
    v->peak = 0.6f + 0.4f * frand();
    if (en_playing && v->midi_note)
        midi(0x80, v->midi_note, 0);
    v->note = v->target;
    v->voices = (uint8_t)par[P_PADTONE];
    v->midi_note = (uint8_t)v->target;
    if (en_playing)
        midi(0x90, v->midi_note, (uint32_t)(50.0f + 40.0f * v->peak));
}

/* a new key (piece, root, scale): the voices still singing the old one fade out in about a second and
 * breathe again on the new chord; a voice at rest just takes its new note. Chord drift doesn't do
 * this: there the old notes are meant to hang over */
#define HAND_STEP (32.0f / (1.0f * EN_SR))
static void pad_handoff(void)
{
    int i;
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        if (v->amp > 0.002f && ((float)v->midi_note != v->target || v->voices != par[P_PADTONE]))
            v->hand = 1;
        else if (!v->hand)
            v->note = v->target;
    }
}

/* a chord change: a voice singing a note the new chord doesn't have fades out in about a second and
 * breathes in on its new note; a voice on a shared note holds it to the end of its breath */
static void pad_leave(void)
{
    int i, k;
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        int pc = v->midi_note % 12, shared = 0;
        for (k = 0; k < chord_nt; k++)
            shared |= chord_pcs[k] == pc;
        if (v->amp > 0.002f && !shared && !v->hand)
            v->hand = 1;
        else if (v->amp <= 0.002f && !v->hand)
            v->note = v->target;
    }
}

static void pad_coefs(pad_t *v, int i)          /* every 32 samples: the breath, pitch, the vowel */
{
    float f, vw, f1, f2;
    int a;
    if (v->hand == 1) {                         /* out of the old key */
        v->hf -= HAND_STEP;
        if (v->hf <= 0.0f) {
            v->hf = 0.0f;
            v->hand = 2;
            v->t = 0.15f;                       /* a breath already rising, on the new chord */
            pad_breathe(v, i);
        }
    } else if (v->hand == 2) {                  /* into the new */
        v->hf += HAND_STEP * 0.6f;
        if (v->hf >= 1.0f) {
            v->hf = 1.0f;
            v->hand = 0;
        }
    }
    if (bg_lv < 0.0f) {                         /* free: each voice on its own cycle */
        v->t += v->rate;
        if (v->t >= 1.0f) {
            v->t -= 1.0f;
            pad_breathe(v, i);
        }
    }
    v->vib += (4.6f + 0.4f * (float)i) * 32.0f / EN_SR;
    if (v->vib >= 1.0f)
        v->vib -= 1.0f;
    f = mtof(v->note + 0.08f * motion * mod[i].v);                          /* a slow drift, as tape */
    v->inc[0] = f * 0.99856f * (1.0f / EN_SR);  /* -2.5 and +2.5 cents */
    v->inc[1] = f * 1.00144f * (1.0f / EN_SR);
    vw = fm_clampf((float)bright * 0.01f + 0.25f * arcm + 0.2f * motion * mod[(i + 2) % NMOD_PAD].v
                   + (bg_lv >= 0.0f ? pad_air * (0.5f * bg_lv - 0.2f) : 0.0f), 0.0f, 1.0f) * 2.999f;   /* Air: "oo" out, "ah" in */
    a = (int)vw;
    vw -= (float)a;
    f1 = VOWEL[a][0] + (VOWEL[a + 1][0] - VOWEL[a][0]) * vw;
    f2 = VOWEL[a][1] + (VOWEL[a + 1][1] - VOWEL[a][1]) * vw;
    svf_coefs(v->c1, f1 * (1.0f + 0.03f * (float)i), 0.45f);
    svf_coefs(v->c2, f2 * (1.0f - 0.02f * (float)i), 0.3f);
}

static inline float blep_saw(float t, float dt)
{
    float y = 2.0f * t - 1.0f;
    if (t < dt) {
        float x = t / dt;
        y -= x + x - x * x - 1.0f;
    } else if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        y -= x * x + x + x + 1.0f;
    }
    return y;
}

static inline float svf_bp(const float *c, float *st, float x, float *lp);

/* ---------------------------------------------------- analog oscillators --- */
/* BreatheFM: a saw without aliasing: the naive ramp, its jump at the wrap smoothed by a two-sample polynomial
 * (PolyBLEP, Välimäki and Huovilainen's). t: the phase (0..1), dt: its step a sample. A pulse is a saw less itself
 * half a turn on */
static inline float blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}
static inline float saw_bl(float t, float dt) { return 2.0f * t - 1.0f - blep(t, dt); }
static inline float pulse_bl(float t, float dt)
{
    float t2 = t + 0.5f;
    if (t2 >= 1.0f)
        t2 -= 1.0f;
    return 0.5f * (saw_bl(t, dt) - saw_bl(t2, dt));
}

/* ------------------------------------------------------------------ bass --- */
/* Its sound, by the pace. Ambient: Drone (two saws a few cents apart, drifting, and the sub, through a low-pass that
 * opens on the inhale), Fifths (the same and a saw at the fifth: a dub chord), Sine (the old pure bass). The dance
 * paces: Saw and Square (a note on each off-beat, its filter snapping shut: a house bass), Sub (the sine, held) */
enum { BS_DRONE, BS_FIFTHS, BS_SINE, BS_SAW, BS_SQUARE, BS_SUB, BS_WARM, BS_REESE, BS_PULSE, BS_ORGAN, BS_RUMBLE };
static struct {
    float ph, inc, note, target, amp;
    float p1, p2, p3, drift, dv;                /* the saws' phases; their slow drift */
    float nenv, fenv, ndec, s[2], c[4];         /* a dance note: its level, its filter's envelope; the filter */
    uint8_t midi_note, rest;                    /* rest: sitting this chord out */
} bass;
static int bass_sound(void)
{
    const unsigned v = (unsigned)par[P_BSND] < 8u ? (unsigned)par[P_BSND] : 0u;
    if (v >= 3u)                                /* the drones: the same at every pace */
        return BS_WARM + (int)v - 3;
    return dance ? BS_SAW + (int)v : (int)v;
}
static void bass_hit(float vel)                 /* a dance bass note: on the off-beat */
{
    bass.nenv = vel;
    bass.fenv = 1.0f;
}
static float bass_vol, glide_k = 1.0f / (0.25f * EN_SR);      /* glide_k: 1 / the glide's time in samples */

/* ----------------------------------------------------------------- bells --- */
#define NBELL 6
typedef struct {
    float cph, mph, cinc, minc, amp, adec, idx, idec, att, gl, gr;
    float bph, binc, bamp, bdec;                /* BreatheFM: the body, a second partial (hum, unison string, ...) */
    float xph, xinc, xamp, xdec;                /* the extra partial */
    float amp2, adec2, nz, nzdec, breath, ar, rel;   /* the quick part; the strike's noise; the air; attack; release */
    float zl;                                   /* the noise, low-passed (~300 Hz): air at the pitch, a hammer's thud */
    float rdec;                                 /* its release, once let go (a sample's multiplier) */
    uint8_t sus;                                /* it holds its level while held */
    uint8_t an;                                 /* analog: 1 a saw, 2 two (0: FM) */
    float p2, inc2, fe, fed, fbase, fen, fk, fs[2], fc[4];   /* analog: the second saw; the filter, its envelope */
    int32_t gate;                               /* samples it holds (an organ), then lets go; -1: it rings */
    int32_t wait;
    uint8_t on, note, loop, played;             /* played: from the keys (its own level, not Bells') */
} bell_t;
static bell_t bell[NBELL];
static float bell_vol, btone;
static int8_t loop_note[EN_NLOOP][EN_LOOP_MAX];
static uint8_t loop_vel[EN_NLOOP][EN_LOOP_MAX], loop_pos[EN_NLOOP];
static const uint8_t LOOP_BASE[EN_NLOOP] = {72, 67, 79, 62};     /* each loop's register */
static const float LOOP_PAN[EN_NLOOP] = {-0.6f, 0.35f, 0.7f, -0.25f};
static const float RATIO[5] = {1.0f, 2.0f, 3.0f, 3.5f, 4.77f};

/* ----------------------------------------------------------------- pulse --- */
typedef struct {
    float ph, inc, inc_end, amp, adec, idx, x1, x2, att, mph[4], pend;
    int32_t wait;                               /* swing: samples until a hit that waits (pend: its velocity) */
    uint8_t on, note;
} drum_t;
static drum_t drum[EN_NDRUM];
static uint8_t drum_pos[EN_NDRUM];
static uint32_t drum_pat[EN_NDRUM];
static float pulse_vol, swing, hat_f = 0.9f, hat_open = 0.42f;
static float step_len, pulse_left;               /* a sixteenth, in samples; to the next MIDI clock pulse */
static uint32_t noise = 22222u;
static const uint8_t DRUM_KMAX[EN_NDRUM] = {5, 7, 3};
static const uint8_t DRUM_GM[EN_NDRUM] = {36, 42, 46};          /* kick, closed hat, open hat */
/* the hats' metal: four square waves at the 808's inharmonic ratios (Hz / EN_SR) */
static const float HAT_INC[4] = {304.4f / EN_SR, 369.6f / EN_SR, 522.7f / EN_SR, 800.0f / EN_SR};

/* ------------------------------------------------------------------ space --- */
static float echo_send, rev_send, echo_len, echo_len_t, echo_fb = 0.55f;
static float rev_in_gain = 1.0f;                /* falls to 0 while frozen */

/* -------------------------------------------------------------- harmony --- */
static void scale_set(void)
{
    nsteps = en_scale(pool, steps);
}

static int bell_note(int l, int off)            /* a loop slot's note, from the chord's degree */
{
    int d = deg + off, oct = d / nsteps, s = steps[d % nsteps], base, root = par[P_ROOT], n;
    base = LOOP_BASE[l] - ((LOOP_BASE[l] - root) % 12 + 12) % 12;   /* the root at or below the register */
    n = base + s + 12 * oct + 12 * par[P_BOCT];
    while (n > 103)
        n -= 12;
    while (n < 36)
        n += 12;
    return n;
}

static void pad_retarget(void)                  /* the chord's tones to the four voices */
{
    int from[4], to[4], i;
    chord_nt = en_chord_tones(pool, par[P_ROOT], deg, chord_pcs);
    for (i = 0; i < EN_NPAD; i++)
        from[i] = (int)(pad[i].target + 0.5f);
    en_voice_lead(from, chord_pcs, chord_nt, to, 48, 77);
    for (i = 0; i < EN_NPAD; i++) {             /* each voice takes its note at its next breath */
        pad[i].target = (float)to[i];
        en_chord[i] = (uint8_t)to[i];
    }
    en_chord_root = (uint8_t)chord_pcs[0];
    en_chord_n = (uint8_t)chord_nt;
}

static void bass_to(int pc)
{
    int n = 36 + pc % 12 + 12 * par[P_BASSOCT];     /* C2..B2, an octave down or up */
    bass.target = (float)n;
    if (en_playing && bass.midi_note != n) {
        midi(0x82, bass.midi_note, 0);
        midi(0x92, (uint32_t)n, 80);
    }
    bass.midi_note = (uint8_t)n;
}

static float drift_left, drift_total, evolve;   /* evolve: Evolve, 0..1 */
static uint8_t change_pending, fifth_done;

static void drift_reset(void)
{
    drift_total = drift_secs(par[P_DRIFT]) * (0.7f + 0.6f * frand()) * EN_SR;
    drift_left = drift_total;
    fifth_done = 0;
}

static void chord_change(void)                  /* to another degree: the near, strong moves first */
{
    static const float W7[7] = {4.0f, 2.0f, 1.0f, 3.0f, 3.0f, 3.0f, 0.4f};
    float w[12], sum = 0.0f, r;
    int i;
    for (i = 0; i < nsteps; i++) {
        w[i] = i == deg ? 0.0f : nsteps == 7 ? W7[i] : i == 0 ? 3.0f : 1.5f;
        sum += w[i];
    }
    r = frand() * sum;
    for (i = 0; i < nsteps; i++) {
        r -= w[i];
        if (r <= 0.0f && w[i] > 0.0f)
            break;
    }
    if (i >= nsteps)
        i = deg == 0 ? (nsteps > 1 ? 1 : 0) : 0;
    deg = i;
    pad_retarget();
    pad_leave();
    bass_to(chord_pcs[0]);
    /* Evolve: the bass sometimes sits a chord out, more often when the arc is sparse */
    bass.rest = frand() < evolve * 0.3f + 0.25f * fm_maxf(-arcm, 0.0f);
    drift_reset();
}

/* ------------------------------------------------------------- the loops --- */
static int rand_offset(void)                    /* scale steps above the chord's degree */
{
    if (frand() < 0.72f) {                      /* a chord tone, sometimes an octave up */
        int o = 2 * irand(chord_nt);
        return o + (frand() < 0.3f ? nsteps : 0);
    }
    return 1 + 2 * irand(3);                    /* a passing note: the 2nd, 4th or 6th */
}

static int loop_count(int l)
{
    int i, c = 0;
    for (i = 0; i < EN_LOOP_LEN[l]; i++)
        c += loop_note[l][i] >= 0;
    return c;
}

static int loop_target(void)                    /* 0..5 notes: Density, swelled and thinned by the arc */
{
    float d = (float)par[P_DENSITY] * 0.05f * (1.0f + 0.8f * arcm);
    return (int)(fm_clampf(d, 0.0f, 5.0f) + frand());
}
static uint8_t loop_rest[EN_NLOOP];             /* this pass: silent (Evolve) */

static void loop_add(int l)
{
    int len = EN_LOOP_LEN[l], i, s;
    for (i = 0; i < 8; i++) {
        s = irand(len);
        if (loop_note[l][s] < 0) {
            loop_note[l][s] = (int8_t)rand_offset();
            loop_vel[l][s] = (uint8_t)(50 + irand(50));
            return;
        }
    }
}

static int loop_pick(int l)                     /* a random sounding slot, -1 none */
{
    int len = EN_LOOP_LEN[l], i, s = irand(len);
    for (i = 0; i < len; i++, s = (s + 1) % len)
        if (loop_note[l][s] >= 0)
            return s;
    return -1;
}

static void loop_publish(int l)
{
    int i;
    for (i = 0; i < EN_LOOP_MAX; i++)
        en_loop_note[l][i] = i < EN_LOOP_LEN[l] ? loop_note[l][i] : -1;
}

static void loop_regrow(int l)
{
    int i, n = loop_target();
    for (i = 0; i < EN_LOOP_MAX; i++)
        loop_note[l][i] = -1;
    for (i = 0; i < n; i++)
        loop_add(l);
    loop_publish(l);
}

static void loop_pass(int l)                    /* the end of a pass: grow, prune, evolve */
{
    int c = loop_count(l), t = loop_target(), s;
    for (; c < t; c++)                          /* Density: to its count by the end of a pass */
        loop_add(l);
    for (; c > t && (s = loop_pick(l)) >= 0; c--)
        loop_note[l][s] = -1;
    loop_rest[l] = frand() < evolve * 0.15f + 0.15f * fm_maxf(-arcm, 0.0f);
    if (frand() < evolve * 0.7f && (s = loop_pick(l)) >= 0) {
        if (frand() < 0.5f) {
            loop_note[l][s] = (int8_t)rand_offset();             /* another note */
        } else {
            int d = irand(EN_LOOP_LEN[l]);                       /* the same note, elsewhere */
            if (loop_note[l][d] < 0) {
                loop_note[l][d] = loop_note[l][s];
                loop_vel[l][d] = loop_vel[l][s];
                loop_note[l][s] = -1;
            }
        }
    }
    loop_publish(l);
}

/* each loop its own bell: index, decay and ratio a little apart, so the four can be told apart */
static const float LOOP_IDX[EN_NLOOP] = {1.0f, 0.55f, 1.5f, 0.8f}, LOOP_DEC[EN_NLOOP] = {1.0f, 1.35f, 0.75f, 1.6f};
static const int8_t LOOP_RAT[EN_NLOOP] = {0, 0, 1, -1};

/* the bells' instruments (BreatheFM): two lists, by the pace. The ambient paces: Bell, Flute, Kalimba, Handpan, Glass;
 * the dance paces: Piano, E.Piano, Organ, Pluck, Stab. Each is the bells' FM pair (carrier at the note, modulator at
 * a ratio, its depth fading), plus:
 *   body   a second partial (a ratio, a few tenths of a hertz off so the two beat, its level, its ring)
 *   extra  a third (piano's stretched octave, a handpan's fifth, an organ's drawbar)
 *   strike a burst of noise at the start (a hammer, a key's click, a hand), its level and length
 *   breath noise heard at the note's own pitch for as long as it sounds (a flute's air)
 *   fast   a part of the note that fades quickly (a piano's first, louder decay), its share and t60
 *   attack its rise (0: the bells' own, by Tone), and gate: beats a garden note holds before letting go
 *   sus    1: it holds its level while its key is held (flute, organ); 0: it fades as it would
 *   damp   seconds it takes to stop once its key is let go (a piano's damper); 0: it rings on (a bell)
 *   an     0: the FM voice above; 1: an analog one, a saw through a resonant low-pass; 2: two saws a little apart
 *   fmul, fenv, fdec, fk   (analog) the filter: its floor (times the note), how far its envelope opens it (octaves),
 *          how fast that closes (s), its damping (lower: more resonant) */
enum { I_BELL, I_FLUTE, I_KALIMBA, I_HANDPAN, I_GLASS, I_PIANO, I_EPIANO, I_ORGAN, I_PLUCK, I_STAB, I_N };
typedef struct {
    float ratio, idx, bright_s, ring, gain;
    float b_ratio, b_det, b_lvl, b_ring;
    float x_ratio, x_lvl, x_ring;
    float s_lvl, s_ms, breath, f_share, f_s, att_ms, gate, sus, damp;
    float an, fmul, fenv, fdec, fk;
} inst_t;
static const inst_t INST[I_N] = {
    /*            ratio idx  bright ring gain   body: ratio det lvl ring  extra: ratio lvl ring  strike ms breath  fast  s  att gate */
    /* Bell */    {0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.5f, 0.35f, 0.32f, 1.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Flute */   {1.0f, 0.25f, 2.0f, 0.8f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.1f, 0.7f, 0.18f, 30.0f, 0.5f, 0.0f, 0.0f, 70.0f, 2.0f, 1.0f, 0.18f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Kalimba */ {5.0f, 1.4f, 0.04f, 0.45f, 2.2f, 1.0f, 0.3f, 0.3f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Handpan */ {2.0f, 0.35f, 0.3f, 1.3f, 1.34f, 2.0f, 0.3f, 0.35f, 0.8f, 3.0f, 0.16f, 0.45f, 0.1f, 8.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Glass */   {3.5f, 0.9f, 1.4f, 1.3f, 1.8f, 2.0f, 0.6f, 0.3f, 1.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Piano */   {1.0f, 2.0f, 0.4f, 1.1f, 1.5f, 1.0f, 0.8f, 0.55f, 1.25f, 2.003f, 0.22f, 0.5f, 0.35f, 6.0f, 0.0f, 0.45f, 0.7f, 1.5f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* E.Piano */ {14.0f, 0.9f, 0.05f, 1.0f, 0.95f, 1.0f, 0.6f, 0.95f, 1.0f, 2.0f, 0.12f, 0.4f, 0.0f, 0.0f, 0.0f, 0.3f, 0.9f, 1.0f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Organ */   {2.0f, 0.15f, 9.0f, 9.0f, 0.88f, 2.0f, 0.0f, 0.7f, 9.0f, 3.0f, 0.45f, 9.0f, 0.25f, 3.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.9f, 1.0f, 0.15f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* Pluck */   {1.0f, 3.0f, 0.06f, 0.35f, 4.0f, 2.0f, 0.0f, 0.2f, 0.5f, 0.0f, 0.0f, 0.0f, 0.15f, 2.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.15f, 1.0f, 1.0f, 5.0f, 0.14f, 0.7f},
    /* Stab */    {1.0f, 2.8f, 0.15f, 0.22f, 1.1f, 1.0f, 1.5f, 0.6f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 1.0f, 0.12f, 2.0f, 1.2f, 4.0f, 0.22f, 0.5f},
};
static const uint8_t INST_AMB[5] = {I_BELL, I_FLUTE, I_KALIMBA, I_HANDPAN, I_GLASS};
static const uint8_t INST_DANCE[5] = {I_PIANO, I_EPIANO, I_ORGAN, I_PLUCK, I_STAB};
static int inst_now(void)                       /* the instrument the Sound knob names, by the pace */
{
    const unsigned v = (unsigned)par[P_BINST] < 5u ? (unsigned)par[P_BINST] : 0u;
    return dance ? INST_DANCE[v] : INST_AMB[v];
}

static int bell_played, stab_inner;             /* the next bell_voice is played by hand; a stab's own notes */
#define GATE_HELD 0x7FFFFFFF                    /* a gate: held till its key is let go */
static int32_t bell_len = -1;                   /* the next bell_voice's gate: samples, GATE_HELD, or -1 (its own) */
static void bell_voice(int l, int n, float vel, int32_t wait)
{
    int i, best = 0, ri;
    const int id = inst_now();
    const inst_t *in = &INST[id];
    float lo = 9.0f, t60, p;
    bell_t *v;
    for (i = 0; i < NBELL; i++) {               /* a free voice, or the quietest */
        float a = bell[i].on ? bell[i].amp + bell[i].amp2 : -1.0f;
        if (a < lo) {
            lo = a;
            best = i;
        }
    }
    v = &bell[best];
    if (v->on)
        midi(0x81, v->note, 0);
    v->on = 1;
    v->played = (uint8_t)bell_played;
    v->note = (uint8_t)n;
    v->loop = (uint8_t)l;
    v->cph = v->mph = v->bph = v->xph = 0.0f;
    v->cinc = mtof((float)n) * (1.0f / EN_SR);
    ri = par[P_BTONE] * 5 / 101 + LOOP_RAT[l];
    v->minc = v->cinc * (id != I_BELL ? in->ratio : RATIO[ri < 0 ? 0 : ri > 4 ? 4 : ri]);
    t60 = 4.2f - (float)(n - 60) * 0.06f;       /* the low bells ring longer */
    t60 = fm_clampf(t60, 1.6f, 5.0f) * LOOP_DEC[l] * in->ring;
    v->adec = fm_expf(-6.9f / (t60 * EN_SR));
    /* Bell tone: 0 a round, nearly pure tone; 100 a long metallic clang (index in radians, as turns) */
    const float bt = fm_clampf(btone + 0.006f * (float)par[P_MOOD], 0.0f, 1.0f);   /* Mood brightens the bells */
    if (id == I_BELL) {
        v->idx = (0.15f + 6.5f * bt * bt) * LOOP_IDX[l] * (0.6f + 0.4f * vel) * (1.0f / FM_TWO_PI);
        v->idec = fm_expf(-6.9f / ((0.35f + 2.6f * bt) * EN_SR));
    } else {                                    /* another instrument: its own brightness and how fast it fades */
        v->idx = in->idx * (0.6f + 0.8f * bt) * (0.6f + 0.4f * vel) * (1.0f / FM_TWO_PI);
        v->idec = fm_expf(-6.9f / (in->bright_s * (0.6f + 0.8f * bt) * (0.7f + 0.3f * vel) * EN_SR));
    }
    {                                           /* the note's two parts: the long, and the quick */
        const float a = vel * in->gain;
        v->amp = a * (1.0f - in->f_share);
        v->amp2 = a * in->f_share;
        v->adec2 = in->f_s > 0.0f ? fm_expf(-6.9f / (in->f_s * EN_SR)) : 0.0f;
    }
    v->binc = (mtof((float)n) * in->b_ratio + in->b_det) * (1.0f / EN_SR);
    v->bamp = vel * in->gain * in->b_lvl;
    v->bdec = in->b_ring > 0.0f ? fm_expf(-6.9f / (t60 * in->b_ring * EN_SR)) : 0.0f;
    v->xinc = mtof((float)n) * in->x_ratio * (1.0f / EN_SR);
    v->xamp = vel * in->gain * in->x_lvl;
    v->xdec = in->x_ring > 0.0f ? fm_expf(-6.9f / (t60 * in->x_ring * EN_SR)) : 0.0f;
    v->nz = in->s_lvl * vel * in->gain;
    v->nzdec = in->s_ms > 0.0f ? fm_expf(-6.9f / (in->s_ms * 0.001f * EN_SR)) : 0.0f;
    v->breath = in->breath;
    v->ar = in->att_ms > 0.0f ? 1.0f / (in->att_ms * 0.001f * EN_SR * 0.3f) : 0.0f;
    if (in->damp <= 0.0f && !in->sus)           /* a bell: it rings, whatever the key */
        v->gate = -1;
    else if (bell_len != -1)                    /* held by hand, or as long as it was held (the loop) */
        v->gate = bell_len == GATE_HELD ? GATE_HELD : bell_len + wait;
    else                                        /* the garden: so many beats */
        v->gate = in->gate > 0.0f ? (int32_t)(in->gate * step_len * (dance ? 2.0f : 4.0f)) : -1;
    v->sus = in->sus > 0.0f && v->gate != -1;
    v->an = (uint8_t)in->an;
    if (v->an) {                                /* the analog voice: a saw (and its twin, 7 cents up) and the filter */
        v->p2 = 0.37f;
        v->inc2 = v->cinc * 1.0041f;
        v->fe = 1.0f;
        v->fed = fm_expf(-6.9f * 32.0f / (in->fdec * (0.6f + 0.8f * bt) * EN_SR));
        v->fbase = mtof((float)n) * in->fmul;
        v->fen = in->fenv * (0.5f + 0.5f * vel);
        v->fk = in->fk;
        v->fs[0] = v->fs[1] = 0.0f;
    }
    v->rdec = fm_expf(-6.9f / ((in->damp > 0.0f ? in->damp : 0.12f) *
                              (in->sus > 0.0f ? (dance ? 4.0f : 10.0f) : 1.0f) * EN_SR));   /* a held sound lets go
                                                                                       * slowly when it's ambient */
    v->rel = 1.0f;
    v->att = 0.0f;
    p = (LOOP_PAN[l] + 1.0f) * (FM_PI / 4.0f);
    v->gl = fm_cosf(p);
    v->gr = fm_sinf(p);
    v->wait = wait;
    en_loop_glow[l] = 1.0f;
    midi(0x91, (uint32_t)n, (uint32_t)(vel * 110.0f));
    if (id == I_STAB && !stab_inner) {          /* a stab: its third and fifth from the scale, one chord a key */
        const int rel = ((n - par[P_ROOT]) % 12 + 12) % 12;
        int third = 4, fifth = 7, k;
        for (k = 3; k <= 4; k++)                 /* the scale's third above the note (minor first) */
            if (pool >> ((rel + k) % 12) & 1u) {
                third = k;
                break;
            }
        for (k = 7; k >= 6; k--)                 /* its fifth (a flat one only if the scale has no other) */
            if (pool >> ((rel + k) % 12) & 1u) {
                fifth = k;
                break;
            }
        if (!(pool >> ((rel + fifth) % 12) & 1u) && pool >> ((rel + 8) % 12) & 1u)
            fifth = 8;
        stab_inner = 1;
        bell_voice((l + 1) % EN_NLOOP, n + third, vel * 0.8f, wait);
        bell_voice((l + 2) % EN_NLOOP, n + fifth, vel * 0.75f, wait);
        stab_inner = 0;
    }
}

static void bell_ring(int l, int slot)
{
    int n = bell_note(l, loop_note[l][slot]);
    float vel = (float)loop_vel[l][slot] * 0.01f;
    int32_t wait = irand(dance ? 400 : 2600);   /* a human hand: up to 60 ms late (in a groove, 9) */
    bell_voice(l, n, vel, wait);
    if (n + 12 <= 103 && frand() < 0.08f + 0.12f * fm_maxf(arcm, 0.0f))
        bell_voice(l, n + 12, vel * 0.4f, wait + 300 + irand(2000));   /* now and then, its octave */
}

/* ---------------------------------------------------------------- pulse --- */
static const uint8_t DRUM_ROT[EN_NDRUM] = {0, 2, 3};
static int drum_k[EN_NDRUM], drum_kb[EN_NDRUM], drum_rot[EN_NDRUM], pulse_rest;   /* rest: bars left */

static void drum_publish(int d)
{
    drum_pat[d] = en_euclid(drum_k[d], EN_DRUM_N[d], drum_rot[d]);
    en_drum_pat[d] = drum_pat[d];
}

static void drums_pattern(void)                 /* Hits: the patterns' home */
{
    int d;
    for (d = 0; d < EN_NDRUM; d++) {
        drum_kb[d] = drum_k[d] = (par[P_HITS] * DRUM_KMAX[d] + 50) / 100;
        drum_rot[d] = DRUM_ROT[d];
        drum_publish(d);
    }
}

static void drums_evolve(void)                  /* a bar: a pattern turns, or gains or loses a hit */
{
    int d = irand(EN_NDRUM), n = EN_DRUM_N[d];
    if (!drum_kb[d])
        return;
    if (frand() < 0.5f) {
        drum_rot[d] = (drum_rot[d] + (frand() < 0.5f ? 1 : n - 1)) % n;
    } else {
        int k = drum_k[d] + (frand() < 0.5f ? 1 : -1);
        if (k >= drum_kb[d] - 1 && k <= drum_kb[d] + 1 && k >= 1 && k <= n)
            drum_k[d] = k;
    }
    drum_publish(d);
}

static void drum_fire(int d, float vel)
{
    drum_t *v = &drum[d];
    v->on = 1;
    v->amp = vel;
    v->att = 0.0f;
    switch (d) {
    case 0: {                                   /* thump: the chord's root, low, falling into place */
        float f = mtof((float)(36 + chord_pcs[0]));
        v->note = DRUM_GM[0];
        if (dance) {                            /* the dance paces' kick: the root two octaves down (45..62 Hz), a
                                                 * rounded drop from three times it, a soft beater, a fuller body */
            f = mtof((float)(24 + chord_pcs[0]));
            if (f < 45.0f)
                f *= 2.0f;
            v->inc = f * 3.0f * (1.0f / EN_SR);
            v->inc_end = f * (1.0f / EN_SR);
            v->adec = fm_expf(-6.9f / (0.38f * EN_SR));
            v->idx = 0.22f * vel;               /* the beater: softer than a click */
            v->att = 1.0f;                      /* no fade in: the beater */
            v->ph = 0.0f;
            break;
        }
        v->idx = 0.0f;
        v->inc = f * 2.2f * (1.0f / EN_SR);
        v->inc_end = f * (1.0f / EN_SR);
        v->adec = fm_expf(-6.9f / (0.45f * EN_SR));
        break;
    }
    case 1:                                     /* closed hat: short; it chokes the open one */
        v->note = DRUM_GM[1];
        v->adec = fm_expf(-6.9f / (0.06f * EN_SR));
        drum[2].adec = fm_expf(-6.9f / (0.02f * EN_SR));
        break;
    default:                                    /* open hat: a long, soft "tss" */
        v->note = DRUM_GM[2];
        v->adec = fm_expf(-6.9f / (hat_open * EN_SR));
        break;
    }
    en_drum_glow[d] = 1.0f;
    midi(0x99, v->note, (uint32_t)(vel * 100.0f));
    midi(0x89, v->note, 0);
}

static void drum_hit(int d, float vel, int off)  /* off: an off sixteenth, which Swing delays */
{
    int32_t w = off ? (int32_t)(swing * step_len) : 0;
    if (w > 0) {
        drum[d].wait = w;
        drum[d].pend = vel;
    } else {
        drum_fire(d, vel);
    }
}

static int32_t xd_wait_min(void);
static int32_t drums_wait(void)                 /* samples to the next hit that waits; 0: none */
{
    int32_t m = xd_wait_min();
    int d;
    for (d = 0; d < EN_NDRUM; d++)
        if (drum[d].wait > 0 && (!m || drum[d].wait < m))
            m = drum[d].wait;
    return m;
}

static void drums_wait_step(int32_t k)          /* k samples went by: hits whose wait is over */
{
    int d;
    for (d = 0; d < EN_NDRUM; d++)
        if (drum[d].wait > 0 && (drum[d].wait -= k) <= 0) {
            drum[d].wait = 0;
            drum_fire(d, drum[d].pend);
        }
}

static uint32_t sixteenth;                      /* the grid's count (tick, below) */
/* the dance kits' other drums (BreatheFM): a clap, a shaker and two congas, beside the kick and the open hat. House:
 * the clap on two and four, the shaker on every sixteenth of the track; Latin: the clap and the congas' tumbao; Plain:
 * the kick and the hat alone. Mostly dry, as a groove's drums are */
enum { XD_CLAP, XD_SHAKER, XD_CONGA_HI, XD_CONGA_LO, NXD };
typedef struct {
    float amp, adec, ph, inc, inc_end, e, s[2], pend;
    int32_t t, wait;                            /* samples since the hit; until a hit that waits (half a step) */
    uint8_t on;
} xdrum_t;
static xdrum_t xd[NXD];
static float xd_c[2][4];                        /* the clap's band-pass, the shaker's low-pass (its high-pass is x - lp) */
static const uint8_t XD_GM[NXD] = {39, 70, 62, 64};   /* GM: hand clap, maracas, mute hi conga, low conga */
static const uint16_t CONGA_HI = 0x4408u, CONGA_LO = 0x2080u;   /* Organic: the bar's sixteenths, a few bongo-like
                                                                 * hits around the shaker */
static void xd_fire(int d, float vel)
{
    xdrum_t *v = &xd[d];
    v->on = 1;
    v->amp = vel;
    v->t = 0;
    v->e = 1.0f;
    switch (d) {
    case XD_CLAP: v->adec = fm_expf(-6.9f / (0.004f * EN_SR)); break;   /* the bursts' (the tail's after) */
    case XD_SHAKER: v->adec = fm_expf(-6.9f / (0.05f * EN_SR)); break;
    default: {
        const float f = d == XD_CONGA_HI ? 330.0f : 215.0f;
        v->inc = f * 1.5f * (1.0f / EN_SR);
        v->inc_end = f * (1.0f / EN_SR);
        v->ph = 0.0f;
        v->adec = fm_expf(-6.9f / ((d == XD_CONGA_HI ? 0.16f : 0.26f) * EN_SR));
        break;
    }
    }
    midi(0x99, XD_GM[d], (uint32_t)(vel * 100.0f));
    midi(0x89, XD_GM[d], 0);
}
static void xd_hit(int d, float vel, int32_t wait)
{
    if (wait > 0) {
        xd[d].wait = wait;
        xd[d].pend = vel;
    } else {
        xd_fire(d, vel);
    }
}
static int32_t xd_wait_min(void)
{
    int32_t m = 0;
    int d;
    for (d = 0; d < NXD; d++)
        if (xd[d].wait > 0 && (!m || xd[d].wait < m))
            m = xd[d].wait;
    return m;
}
static void xd_wait_step(int32_t k)
{
    int d;
    for (d = 0; d < NXD; d++)
        if (xd[d].wait > 0 && (xd[d].wait -= k) <= 0) {
            xd[d].wait = 0;
            xd_fire(d, xd[d].pend);
        }
}
static void xd_step(float pa)                   /* a step at the dance paces (the track's eighth): the kit's hits in it */
{
    const int kit = (unsigned)par[P_KIT] < 3u ? par[P_KIT] : 0;
    const uint32_t s16 = (sixteenth & 7u) * 2u;  /* the track's sixteenth this step starts on (of 16 a bar) */
    const int32_t half = (int32_t)(step_len * 0.5f);
    if (kit == 2)
        return;
    if (s16 == 4u || s16 == 12u)                 /* two and four (Organic: a softer clap) */
        xd_hit(XD_CLAP, (kit ? 0.5f : 0.8f + 0.1f * frand()) * pa, 0);
    xd_hit(XD_SHAKER, (kit ? 0.2f : 0.3f + 0.08f * frand()) * pa, 0);   /* the shaker: every sixteenth, the off ones
                                                                         * stronger (Organic: softer, a touch late) */
    xd_hit(XD_SHAKER, (kit ? 0.36f : 0.5f + 0.1f * frand()) * pa, kit ? half + half / 8 : half);
    if (kit == 1) {
        int i;
        for (i = 0; i < 2; i++) {
            const uint32_t b = 1u << (s16 + (uint32_t)i);
            if (CONGA_HI & b)
                xd_hit(XD_CONGA_HI, (0.55f + 0.2f * frand()) * pa, i ? half : 0);
            if (CONGA_LO & b)
                xd_hit(XD_CONGA_LO, (0.7f + 0.15f * frand()) * pa, i ? half : 0);
        }
    }
}

/* the grid: one call a sixteenth (MIDI clock: 6 ticks) */
static int lr_garden_rests(void);
static void tick(void)
{
    int d, l;
    const float pa = fm_clampf(1.0f + 1.3f * arcm, 0.3f, 1.15f);   /* the arc: the pulse fades (never out) */
    if ((sixteenth & 15u) == 0u) {              /* a bar: Evolve's rests and turns */
        if (pulse_rest > 0)
            pulse_rest--;
        else if (frand() < evolve * 0.015f)
            pulse_rest = 2 + irand(3);           /* a short breath: 2 to 4 bars */
        en_pulse_rest = (uint8_t)(pulse_rest > 0);
        if (frand() < evolve * 0.25f)
            drums_evolve();
    }
    if (dance) {                                /* the dance groove: the kick on each beat (every other sixteenth at
                                                 * the breath tempo), the open hat on the off-beat */
        if (!pulse_rest && bg_rhythm) {
            if (!(sixteenth & 1u))
                drum_hit(0, (0.9f + 0.1f * frand()) * pa, 0);
            else
                drum_hit(2, (0.55f + 0.15f * frand()) * pa, 1);
            xd_step(pa);
        }
        if (sixteenth & 1u && bg_rhythm && !bass.rest && (bass_sound() == BS_SAW || bass_sound() == BS_SQUARE))
            bass_hit(0.85f + 0.15f * frand());   /* the house bass: on the off-beat (it plays through the drums' rests) */
    }
    for (d = 0; d < EN_NDRUM && !dance; d++) {
        if (drum_pat[d] >> drum_pos[d] & 1u && !pulse_rest && bg_rhythm)
            drum_hit(d, ((drum_pos[d] == 0 ? 0.95f : 0.6f) + 0.25f * frand()) * pa, (int)(sixteenth & 1u));
        en_drum_pos[d] = drum_pos[d];
        if (++drum_pos[d] >= EN_DRUM_N[d])
            drum_pos[d] = 0;
    }
    if ((sixteenth & (dance ? 1u : 3u)) == 0u) {   /* the loops step in quarter notes (the track's at the dance paces) */
        const int under = lr_garden_rests();
        for (l = 0; l < EN_NLOOP; l++) {
            int s = loop_pos[l];
            if (loop_note[l][s] >= 0 && !loop_rest[l] && !under)
                bell_ring(l, s);
            en_loop_pos[l] = (uint8_t)s;
            if (++loop_pos[l] >= EN_LOOP_LEN[l]) {
                loop_pos[l] = 0;
                loop_pass(l);
            }
        }
    }
    if ((sixteenth & 15u) == 0u && change_pending && !en_frozen) {   /* chords move on the bar */
        change_pending = 0;
        chord_change();
    }
    sixteenth++;
    en_bars = sixteenth;
}

/* ------------------------------------------------- reverb: Dattorro's plate --- */
/* J. Dattorro, "Effect Design, Part 1", JAES 1997 (as in FoMni): a predelay, four input diffusers,
 * then a figure-eight tank of two halves, each a modulated allpass, a delay, a damping lowpass, an
 * allpass and a delay, feeding the other half. Stereo out from seven taps a side. The paper's lengths
 * are for 29761 Hz; DS() scales them to 44.1 kHz. */
#define DS(n) (((n) * 14818 + 5000) / 10000)          /* 44100 / 29761 */
#define PRE_N 1323                                   /* 30 ms */
#define EXC DS(16)
enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
static const int DL_LEN[L_N] = {PRE_N, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};
#define DL_TOTAL (PRE_N + DS(142) + DS(107) + DS(379) + DS(277) + DS(672) + DS(4453) + DS(1800) + DS(3720) + DS(908) + \
                  DS(4217) + DS(2656) + DS(3163) + 2 * (EXC + 2))
static float pl_buf[DL_TOTAL] EN_POOL;
typedef struct {
    float *b;
    int n, i;
} dl_t;
static dl_t dl[L_N];
static float pl_bw, pl_damp_l, pl_damp_r, pl_decay = 0.5f, pl_decay_t = 0.5f, pl_dd2 = 0.5f, lfo_s, lfo_c = 1.0f;

static inline float tap(const dl_t *d, int k)
{
    int j = d->i - k;
    return d->b[j < 0 ? j + d->n : j];
}
static inline void push(dl_t *d, float x)
{
    d->b[d->i] = x;
    if (++d->i >= d->n)
        d->i = 0;
}
static inline float allpass(dl_t *d, int len, float x, float g)
{
    float z = tap(d, len), v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}
static inline float allpass_mod(dl_t *d, float len, float x, float g)
{
    int k = (int)len;
    float f = len - (float)k, z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f, v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}

static inline void reverb(float in, float *ol, float *or_)
{
    float x, a, b, fb_l = tap(&dl[L_D2R], DS(3163)), fb_r = tap(&dl[L_D2L], DS(3720));
    push(&dl[L_PRE], in);
    x = tap(&dl[L_PRE], PRE_N);
    pl_bw += 0.6f * (x - pl_bw);
    x = allpass(&dl[L_IN1], DS(142), pl_bw, 0.75f);
    x = allpass(&dl[L_IN2], DS(107), x, 0.75f);
    x = allpass(&dl[L_IN3], DS(379), x, 0.625f);
    x = allpass(&dl[L_IN4], DS(277), x, 0.625f);
    {
        float s = lfo_s + 0.0001f * lfo_c, c = lfo_c - 0.0001f * s;
        lfo_s = s;
        lfo_c = c;
    }
    a = allpass_mod(&dl[L_APL], (float)DS(672) + (float)EXC * lfo_s, x + pl_decay * fb_l, -0.7f);
    push(&dl[L_D1L], a);
    b = tap(&dl[L_D1L], DS(4453));
    pl_damp_l += 0.45f * (b - pl_damp_l);
    b = allpass(&dl[L_AP2L], DS(1800), pl_damp_l * pl_decay, pl_dd2);
    push(&dl[L_D2L], b);
    a = allpass_mod(&dl[L_APR], (float)DS(908) + (float)EXC * lfo_c, x + pl_decay * fb_r, -0.7f);
    push(&dl[L_D1R], a);
    b = tap(&dl[L_D1R], DS(4217));
    pl_damp_r += 0.45f * (b - pl_damp_r);
    b = allpass(&dl[L_AP2R], DS(2656), pl_damp_r * pl_decay, pl_dd2);
    push(&dl[L_D2R], b);
    *ol = 0.6f * (tap(&dl[L_D1R], DS(266)) + tap(&dl[L_D1R], DS(2974)) - tap(&dl[L_AP2R], DS(1913)) +
                  tap(&dl[L_D2R], DS(1996)) - tap(&dl[L_D1L], DS(1990)) - tap(&dl[L_AP2L], DS(187)) -
                  tap(&dl[L_D2L], DS(1066)));
    *or_ = 0.6f * (tap(&dl[L_D1L], DS(353)) + tap(&dl[L_D1L], DS(3627)) - tap(&dl[L_AP2L], DS(1228)) +
                   tap(&dl[L_D2L], DS(2673)) - tap(&dl[L_D1R], DS(2111)) - tap(&dl[L_AP2R], DS(335)) -
                   tap(&dl[L_D2R], DS(121)));
}

static void plate_init(void)
{
    float *p = pl_buf;
    int k, i;
    for (k = 0; k < L_N; k++) {
        dl[k].b = p;
        dl[k].n = DL_LEN[k];
        dl[k].i = 0;
        p += DL_LEN[k];
    }
    for (i = 0; i < DL_TOTAL; i++)
        pl_buf[i] = 0.0f;
    pl_bw = pl_damp_l = pl_damp_r = 0.0f;
    lfo_s = 0.0f;
    lfo_c = 1.0f;
}

/* ------------------------------------------------- echo: tape and Echoplex --- */
/* After Discreet Music's chain: an Echoplex (a short, smearing echo, ~160 ms, fed back) and a tape loop
 * (long: up to ~5.6 s, synced to the tempo), each repeat a little darker and thinner, with a little
 * wow. The tape runs at a quarter rate (11 kHz, 16-bit, mono): it loses its highs anyway. Two heads:
 * the first plays the loop's length, the second a part of it (3/4 at first). With Motion the echo
 * evolves: each head wanders across the field, the feedback leans now on one head, now on the other
 * (the repeats fall in changing patterns, left and right), and now and then the second head slides to
 * another part of the loop, as a head moved by hand (the repeats bend a little in pitch on the way).
 * The Echoplex has a second tap, for the right. */
#define TAPE_N 62000                             /* 5.6 s at 11.025 kHz */
#define TAPE_SR 11025.0f
static int16_t tape[TAPE_N] EN_POOL;
static int tape_w, tape_ph;
static float tape_acc, tape_lp, tape_hp, tape_p1, tape_p2, tape_c1, tape_c2;
static const float HEAD2[5] = {0.75f, 0.6667f, 0.625f, 0.5f, 0.375f};   /* the second head's parts */
static float head2 = 0.75f, head2_t = 0.75f, head2_v;   /* its place (of the loop), target, speed */
static float fb_lean;                            /* 0..1: how much of the feedback is the second head's */
static float hg[4] = {1.0f, 0.0f, 0.0f, 1.0f};   /* the heads' pan gains: 1 left, 1 right, 2 left, 2 right */
static uint32_t head_left;                       /* samples until the second head may move */
#define PLEX_N 7100                              /* 160 ms at 44.1 kHz */
#define PLEX_TAP 2700                            /* the right's tap: ~100 ms */
static int16_t plex[PLEX_N];
static int plex_w;
static float plex_lp, plex_lp2;

static inline float tape_read(float d)           /* d quarter-rate samples ago */
{
    int k = (int)d, i0, i1;
    float f = d - (float)k, a, c;
    i0 = tape_w - k;
    i1 = i0 - 1;
    if (i0 < 0)
        i0 += TAPE_N;
    if (i1 < 0)
        i1 += TAPE_N;
    a = (float)tape[i0];
    c = (float)tape[i1];
    return (a + (c - a) * f) * (1.0f / 12000.0f);
}
static inline int16_t s16(float x)
{
    x *= 12000.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
}

static float breath_bpm = 60.0f;                /* the breath's tempo: the pace's, or the clock's */
static void echo_time(void)
{
    int i = par[P_ETIME];
    float beat, t;
    if (breath_bpm <= 1.0f)
        return;                                  /* not yet (en_init applies in order) */
    beat = 60.0f / breath_bpm;
    t = ETIME_BEATS[i] * beat;
    while (t * TAPE_SR > (float)(TAPE_N - 8) && i > 0)
        t = ETIME_BEATS[--i] * beat;             /* too long for the tape: the next shorter */
    if (t * TAPE_SR > (float)(TAPE_N - 8))
        t = (float)(TAPE_N - 8) / TAPE_SR;
    echo_len_t = t * TAPE_SR;
    if (echo_len <= 0.0f)
        echo_len = echo_len_t;
}

/* once a chunk: where the heads sit in the field, how the feedback leans, the second head's slide */
static void heads_step(uint32_t n)
{
    float p, want, vmax;
    int i;
    for (i = 0; i < 2; i++) {
        p = fm_clampf((i ? 0.7f : -0.7f) + 0.9f * motion * mod[6 + i].v, -1.0f, 1.0f);
        p = (p + 1.0f) * (FM_PI / 4.0f);
        hg[2 * i] = fm_cosf(p);
        hg[2 * i + 1] = fm_sinf(p);
    }
    fb_lean = 0.25f * motion * (1.0f + mod[8].v);
    if (head_left <= n) {
        head_left = (uint32_t)((20.0f + 40.0f * frand()) * EN_SR);
        if (en_playing && !en_frozen && frand() < motion)
            head2_t = HEAD2[(int)(frand() * 4.999f)];
    } else {
        head_left -= n;
    }
    /* its speed (a part of the loop per tape sample): at most a bend of ~14 cents, easing in and out */
    vmax = 0.008f / fm_maxf(echo_len, 100.0f);
    want = fm_clampf((head2_t - head2) * (1.0f / (2.0f * TAPE_SR)), -vmax, vmax);
    head2_v += (want - head2_v) * fm_minf((float)n * (1.0f / EN_SR), 1.0f);
}

/* one sample of both: the input (a mono send) to the tape's heads (el, er) and the Echoplex (xl, xr) */
static inline void echoes(float in, float *el, float *er, float *xl, float *xr)
{
    float y = (float)plex[plex_w] * (1.0f / 12000.0f);         /* the Echoplex: 160 ms, fed back, darker */
    int t = plex_w - PLEX_TAP;
    plex_lp += 0.35f * (y - plex_lp);
    plex_lp2 += 0.35f * ((float)plex[t < 0 ? t + PLEX_N : t] * (1.0f / 12000.0f) - plex_lp2);
    plex[plex_w] = s16(in + 0.55f * plex_lp);
    if (++plex_w >= PLEX_N)
        plex_w = 0;
    *xl = plex_lp;
    *xr = plex_lp2;
    tape_acc += in + 0.3f * plex_lp;
    if (++tape_ph >= 4) {                        /* the tape, a quarter of the time */
        float d, h1, h2, fb;
        tape_ph = 0;
        echo_len += (echo_len_t - echo_len) * 0.001f;
        head2 += head2_v;
        d = echo_len * (1.0f + 0.003f * motion * mod[5].v);   /* wow */
        if (d > (float)(TAPE_N - 4))
            d = (float)(TAPE_N - 4);
        h1 = tape_read(d);
        h2 = tape_read(d * head2);
        tape_lp += 0.55f * (h1 + fb_lean * (h2 - h1) - tape_lp);   /* each time round: darker, thinner */
        tape_hp += 0.03f * (tape_lp - tape_hp);
        fb = tape_lp - tape_hp;
        if (++tape_w >= TAPE_N)
            tape_w = 0;
        tape[tape_w] = s16(tape_acc * 0.25f + echo_fb * fb);
        tape_acc = 0.0f;
        tape_p1 = tape_c1;
        tape_p2 = tape_c2;
        tape_c1 = h1;
        tape_c2 = h2;
    }
    {   /* between the tape's samples: a line from the last to the next; then to the field */
        float f = (float)tape_ph * 0.25f;
        float h1 = tape_p1 + (tape_c1 - tape_p1) * f, h2 = tape_p2 + (tape_c2 - tape_p2) * f;
        *el = hg[0] * h1 + hg[2] * h2;
        *er = hg[1] * h1 + hg[3] * h2;
    }
}

/* ------------------------------------------------------------ parameters --- */
static int pulse;
static uint32_t ext_age;

static void tempo_set(void) { step_len = EN_SR * 60.0f / (breath_bpm * 4.0f); }
static void set_dance(int d);

static void set_dance(int d)                    /* the groove on or off: the garden loops by the bar there */
{
    if (d != dance || !lens_set) {
        int l;
        lens_set = 1;
        for (l = 0; l < EN_NLOOP; l++) {
            EN_LOOP_LEN[l] = d ? LOOP_LEN_DANCE[l] : LOOP_LEN_AMB[l];
            if (loop_pos[l] >= EN_LOOP_LEN[l])
                loop_pos[l] = 0;
            if (loop_count(l) == 0)
                loop_regrow(l);
        }
    }
    dance = d;
    en_dance = (uint8_t)d;
}

static void ext_follow(void)                    /* the clock's tempo: the breath's, and the groove */
{
    const int mode = par[P_CLKDIV];             /* 0 Auto, 1 Half, 2 As sent */
    const int d = mode == 1 ? 1 : mode == 2 ? ext_bpm >= 88.0f : dance ? ext_bpm >= 84.0f : ext_bpm >= 88.0f;
    set_dance(d);
    breath_bpm = d && mode != 2 ? ext_bpm * 0.5f : ext_bpm;
    tempo_set();
    echo_time();
    en_ext_bpm = ext_bpm;
}

static void ext_lost(void)                      /* no clock: the pace again */
{
    ext_bpm = 0.0f;
    en_ext_bpm = 0.0f;
    clk_ticks = 0;
    breath_bpm = (float)par[P_TEMPO];
    set_dance(par[P_PACE] >= 8);
    tempo_set();
    echo_time();
}

static void apply(int p, int v)
{
    const en_param_t *pi = &PARAMS[p];
    if (v < pi->lo)
        v = pi->lo;
    if (v > pi->hi)
        v = pi->hi;
    par[p] = (int16_t)v;
    switch (p) {
    case P_PAD: pad_vol = (float)(v * v) * 0.0001f; break;
    case P_BELLS: bell_vol = (float)(v * v) * 0.0001f; break;
    case P_BASS: bass_vol = (float)(v * v) * 0.0001f; break;
    case P_PULSE: pulse_vol = (float)(v * v) * 0.0001f; break;
    case P_HITS: drums_pattern(); break;
    case P_BASSOCT:
        if (nsteps)
            bass_to(bass.midi_note % 12);
        break;
    case P_GLIDE: glide_k = 1.0f / ((0.02f + 0.012f * (float)v) * EN_SR); break;   /* 20 ms .. 1.2 s */
    case P_SWING: swing = (float)v * 0.005f; break;      /* the off sixteenths up to half a step late */
    case P_HATS:
        hat_f = 0.55f + 0.0070f * (float)v;               /* the high-pass: ~4 kHz dark .. ~10 kHz bright */
        hat_open = 0.6f - 0.0035f * (float)v;             /* the open hat: long and soft .. short and crisp */
        break;
    case P_DRIFT:
        if (drift_total > 0.0f) {                /* keep the progress, at the new pace */
            float frac = drift_left / drift_total;
            drift_total = drift_secs(v) * EN_SR;
            drift_left = frac * drift_total;
        }
        break;
    case P_ECHO: echo_send = (float)(v * v) * 0.0001f; break;
    case P_ETIME: echo_time(); break;
    case P_REVERB: rev_send = (float)(v * v) * 0.0001f; break;
    case P_SIZE:
        pl_decay_t = 0.6f + 0.375f * (float)v * 0.01f;     /* to 0.975: a long hall */
        echo_fb = 0.5f + 0.32f * (float)v * 0.01f;
        break;
    case P_BRIGHT: bright = (float)v; break;
    case P_SWELL: swell = (float)v; break;
    case P_SESSION:                              /* a session starts from its top: when it changes (not resent) */
        if (v == bg_sess_now)
            break;
        bg_sess_now = v;
        bg_pulses = 0;
        bg_count = -1;
        bg_origin = 0.0f;
        bg_switch = -1.0f;
        bg_pat = par[P_SESSION] == BG_ENDLESS ? BG_PFREE : par[P_BPAT];
        gr_phase = par[P_SESSION] == BG_ENDLESS ? GR_ARRIVE : GR_ROUND;
        gr_until = (float)BG_ENDLESS_ARRIVAL * 16.0f;
        gr_count = 0, gr_round = 1, gr_end = 0, gr_last = -1, bg_skip = 0.0f;
        break;
    case P_BSWELL:
    case P_BDIP:
    case P_BSOUND: {                             /* Ocean or Voice carry the breath: the pad swells gently under it */
        bg_dip = (float)par[P_BDIP] * 0.01f;       /* the pad's own breathing, whatever the Sound */
        bg_peak = 0.3f + 0.7f * (float)par[P_BSWELL] * 0.01f;
        bg_floor = bg_peak * (1.0f - bg_dip);
        break;
    }
    case P_BSHAPE: bg_shape = v; break;
    case P_AIR: break;                           /* BreatheFM 7: P_AIR is the breath sound's Focus; the pad's air fixed */
    case P_EVOLVE: evolve = (float)v * 0.01f; break;
    case P_BTONE: btone = (float)v * 0.01f; break;
    case P_PADTONE: pad_handoff(); break;        /* the voices cross over as they did for a new key */
    case P_MOTION: motion = (float)v * 0.01f; break;
    case P_BOCT:                                 /* let it be heard now: a bell from the first loop */
        if (en_playing && nsteps) {
            int l, k;
            for (l = 0; l < EN_NLOOP; l++)
                for (k = 0; k < EN_LOOP_LEN[l]; k++)
                    if (loop_note[l][k] >= 0) {
                        bell_ring(l, k);
                        return;
                    }
        }
        break;
    case P_TUNE: tunefac = fm_exp2f((float)v * (1.0f / 1200.0f)); break;
    case P_TEMPO:
        tempo_set();
        echo_time();
        break;
    case P_PACE:                                 /* the breath tempo from the pace, and the groove */
        par[P_TEMPO] = (int16_t)en_pace_breath(v);
        if (en_ext && ext_bpm > 0.0f)            /* a clock leads: it keeps the tempo */
            break;
        breath_bpm = (float)par[P_TEMPO];
        set_dance(v >= 8);
        tempo_set();
        echo_time();
        break;
    case P_ROOT:
        if (nsteps) {
            pad_retarget();
            pad_handoff();
            bass_to(chord_pcs[0]);
        }
        break;
    case P_MIDI:
        if (!v)
            en_midi_out(0xB0, 123, 0);
        break;
    default: break;
    }
}

static void pool_set(uint32_t p)
{
    pool = (p | 1u) & 0xFFFu;
    scale_set();
    if (deg >= nsteps)
        deg = 0;
    pad_retarget();
    pad_handoff();
    bass_to(chord_pcs[0]);
}

static void regrow(void)                        /* a new piece: fresh loops, home chord, patterns home */
{
    int l;
    for (l = 0; l < EN_NLOOP; l++) {
        loop_regrow(l);
        loop_rest[l] = 0;
    }
    deg = 0;
    pad_retarget();
    pad_handoff();
    bass_to(chord_pcs[0]);
    bass.rest = 0;
    pulse_rest = 0;
    en_pulse_rest = 0;
    drums_pattern();
    drift_reset();
    change_pending = 0;
}

static void notes_off(void)
{
    int i;
    for (i = 0; i < 4; i++)
        en_midi_out(0xB0 | (uint32_t)i, 123, 0);
    en_midi_out(0xB9, 123, 0);
}

static void quiet(void)
{
    int i;
    for (i = 0; i < NBELL; i++)
        bell[i].on = 0;
    for (i = 0; i < EN_NDRUM; i++)
        drum[i].on = 0, drum[i].wait = 0;
    for (i = 0; i < EN_NPAD; i++)
        pad[i].amp = 0.0f;
    bass.amp = 0.0f;
    notes_off();
}

void en_init(void)
{
    int i;
    for (i = 0; i <= SN; i++)
        sint[i] = fm_sinf((float)i * (FM_TWO_PI / (float)SN));
    plate_init();
    for (i = 0; i < TAPE_N; i++)
        tape[i] = 0;
    for (i = 0; i < PLEX_N; i++)
        plex[i] = 0;
    tape_w = plex_w = tape_ph = 0;
    head2 = head2_t = 0.75f;
    head2_v = 0.0f;
    echo_len = 0.0f;
    q_r = q_w = 0;
    for (i = 0; i < NMOD; i++) {
        mod[i].v = mod[i].tgt = 0.0f;
        mod[i].left = 0;
    }
    for (i = 0; i < EN_NPAD; i++) {
        pad[i].note = pad[i].target = (float)(50 + 7 * i);
        pad[i].pan = PAD_PAN[i];
        pad[i].amp = 0.0f;
        pad[i].ph[0] = 0.0f;
        pad[i].ph[1] = 0.37f;
        pad[i].vib = 0.3f * (float)i;
        pad[i].midi_note = 0;
        pad[i].hf = 1.0f;
        pad[i].hand = 0;
    }
    arcm = 0.0f;
    pad_gain = 0.0f;
    for (i = 0; i < P_NPARAMS; i++)
        apply(i, PARAMS[i].def);
    pool_set(EN_MODE_POOL[par[P_MODE]]);
    for (i = 0; i < EN_NPAD; i++)
        pad[i].note = pad[i].target;
    bass.note = bass.target;
    for (i = 0; i < EN_NLOOP; i++) {
        loop_pos[i] = 0;
        loop_regrow(i);
    }
    drums_pattern();
    drift_reset();
    pl_decay = pl_decay_t;
}

/* ------------------------------------------------------- the recorded loop --- */
/* REC on the Loop page arms it; it records from the next bar for its length, then plays what was played, exactly
 * (snapped to sixteenths of the track, or free). REC while it plays: one more pass, added (overdub); REC while
 * recording: done. Positions count clock pulses from PLAY, a bar (4 beats of the track) every 48 */
static uint32_t lp_pulse;                       /* pulses since PLAY: the next one's index */
static uint32_t lr_end;                         /* the pulse the recording stops at */
static uint32_t lr_hold[EN_LREC_MAX];           /* a note just recorded: not played back before this pulse */
static int16_t lr_open[128];                    /* a key held while recording: its note's place in the loop, +1 (0: none) */

static uint32_t lr_len(void) { return 48u << par[P_LLEN]; }
static int lr_garden_rests(void)
{
    return dance && !par[P_LWITH] && (en_lrec.n > 0 || en_lr_state == EN_LR_ARMED || en_lr_state == EN_LR_REC);
}

void en_lrec_load(const en_lrec_t *src)
{
    uint32_t i, k = 0;
    for (i = 0; i < src->n && i < EN_LREC_MAX; i++)
        if (LN_T(src->ev[i]) < 48u * 8u * 8u)
            en_lrec.ev[k++] = src->ev[i];
    en_lrec.n = (uint16_t)k;
    en_lr_state = k ? EN_LR_PLAY : EN_LR_EMPTY;
    for (k = 0; k < 128u; k++)
        lr_open[k] = 0;
}

static void lr_cmd_rec(void)
{
    switch (en_lr_state) {
    case EN_LR_EMPTY: en_lr_state = EN_LR_ARMED; break;
    case EN_LR_ARMED: en_lr_state = en_lrec.n ? EN_LR_PLAY : EN_LR_EMPTY; break;
    case EN_LR_REC: case EN_LR_DUB: en_lr_state = en_lrec.n ? EN_LR_PLAY : EN_LR_EMPTY; break;
    case EN_LR_PLAY:
        en_lr_state = EN_LR_DUB;                 /* a pass from here */
        lr_end = lp_pulse + lr_len();
        break;
    }
}

static uint32_t lr_from[128];                   /* and when it went down */
static uint32_t lr_now(void)                    /* now, in eighths of a pulse since PLAY */
{
    const float pl = step_len * (1.0f / 6.0f);
    const float frac = en_ext || pl <= 0.0f ? 0.0f : 1.0f - fm_clampf(pulse_left / pl, 0.0f, 1.0f);
    return lp_pulse ? (lp_pulse - 1u) * 8u + (uint32_t)(frac * 8.0f) : 0u;
}

static void lr_note_off(int note)               /* a recorded note's key let go: how long it was held, in sixteenths */
{
    if (note >= 0 && note < 128 && lr_open[note]) {
        const int i = lr_open[note] - 1;
        uint32_t len = (lr_now() - lr_from[note] + 12u) / 24u;
        if (len < 1u)
            len = 1u;
        if (len > 511u)
            len = 511u;
        if (i < en_lrec.n && (int)LN_NOTE(en_lrec.ev[i]) == note)
            en_lrec.ev[i] = (en_lrec.ev[i] & ~(0x1FFu << 23)) | len << 23;
        lr_open[note] = 0;
    }
}

static void lr_record(int note, int vel)        /* a bell played while recording (or just before it starts) */
{
    const uint32_t L8 = lr_len() * 8u;
    uint32_t at = lr_now(), t, i;
    const uint32_t down = at;
    if (en_lr_state == EN_LR_ARMED) {           /* a sixteenth before the bar: the loop's first note */
        const uint32_t bar = (lp_pulse + 47u) / 48u * 48u;
        if (bar * 8u - at > 24u || !en_playing)
            return;
        at = bar * 8u;
    } else if (en_lr_state != EN_LR_REC && en_lr_state != EN_LR_DUB) {
        return;
    }
    t = at % L8;
    if (par[P_LSNAP])
        t = (t + 12u) / 24u * 24u % L8;          /* the track's sixteenth: 3 pulses */
    for (i = 0; i < en_lrec.n; i++)             /* the same note on the same spot: the newer */
        if (LN_T(en_lrec.ev[i]) == t && (int)LN_NOTE(en_lrec.ev[i]) == note)
            break;
    if (i == en_lrec.n) {
        if (en_lrec.n >= EN_LREC_MAX)
            return;
        en_lrec.n++;
    }
    en_lrec.ev[i] = LN_MAKE(t, note, vel, 1u);   /* a sixteenth, till its key is let go */
    lr_hold[i] = lp_pulse + 4u;                 /* heard now: not again this pass */
    lr_open[note & 127] = (int16_t)(i + 1);
    lr_from[note & 127] = down;
}

static void lr_pulse(void)                      /* each pulse: start, stop, and play the loop's notes in it */
{
    const uint32_t L = lr_len(), p = lp_pulse, pos = p % L;
    const float pl = step_len * (1.0f / 6.0f);
    uint32_t i;
    en_lr_len = (uint16_t)L;
    en_lr_pos = (uint16_t)pos;
    if (!dance)
        return;
    if (en_lr_state == EN_LR_ARMED && p % 48u == 0u) {
        en_lr_state = EN_LR_REC;
        lr_end = p + L;
    }
    if ((en_lr_state == EN_LR_REC || en_lr_state == EN_LR_DUB) && p >= lr_end)
        en_lr_state = en_lrec.n ? EN_LR_PLAY : EN_LR_EMPTY;
    if (!en_lrec.n || en_lr_state == EN_LR_ARMED)
        return;
    for (i = 0; i < en_lrec.n; i++) {
        const en_lnote_t e = en_lrec.ev[i];
        const uint32_t t = LN_T(e);
        if (t >= pos * 8u && t < pos * 8u + 8u && p >= lr_hold[i] && !(lr_open[LN_NOTE(e)] == (int16_t)(i + 1))) {
            bell_played = 1;
            bell_len = LN_LEN(e) ? (int32_t)((float)LN_LEN(e) * 0.5f * step_len) : -1;   /* held as it was */
            bell_voice((int)LN_NOTE(e) % EN_NLOOP, (int)LN_NOTE(e), 0.25f + 0.75f * (float)LN_VEL(e) * (1.0f / 127.0f),
                       en_ext ? 0 : (int32_t)((float)(t - pos * 8u) * 0.125f * pl));
            bell_len = -1;
            bell_played = 0;
        }
    }
}

/* ------------------------------------------------------------ transport --- */
static void clock_pulse(void)
{
    bg_pulses++;
    lr_pulse();
    lp_pulse++;
    if (pulse == 0)
        tick();
    if (!en_ext)
        midi(0xF8, 0, 0);
    if (++pulse >= 6)
        pulse = 0;
}

static void play_start(int from_top)
{
    int i;
    if (from_top) {
        pulse = 0;
        sixteenth = 0;
        lp_pulse = 0;
        bg_pulses = 0;
        bg_count = -1;
        bg_origin = 0.0f;
        bg_switch = -1.0f;
        bg_pat = par[P_SESSION] == BG_ENDLESS ? BG_PFREE : par[P_BPAT];
        gr_phase = par[P_SESSION] == BG_ENDLESS ? GR_ARRIVE : GR_ROUND;
        gr_until = (float)BG_ENDLESS_ARRIVAL * 16.0f;
        gr_count = 0, gr_round = 1, gr_end = 0, gr_last = -1, bg_skip = 0.0f;
        for (i = 0; i < EN_NDRUM; i++)
            drum_pos[i] = 0;
        for (i = 0; i < EN_NLOOP; i++)
            loop_pos[i] = 0;
    }
    pulse_left = 0.0f;
    en_playing = 1;
    pad_gate = 1.0f;
    for (i = 0; i < EN_NPAD; i++)               /* from silence: the breaths start over, overlapping */
        if (pad[i].amp < 1e-4f) {
            pad[i].t = START_T[i];
            pad[i].midi_note = 0;
            pad_breathe(&pad[i], i);
        }
    if (bass.amp < 1e-4f)
        bass.note = bass.target;
    midi(0x92, bass.midi_note, 80);
    if (!en_ext)
        midi(from_top ? 0xFA : 0xFB, 0, 0);
}

static void play_stop(void)
{
    int d;
    for (d = 0; d < EN_NDRUM; d++)
        drum[d].wait = 0;                        /* a swung hit still waiting stays unplayed */
    en_playing = 0;
    pad_gate = 0.0f;
    if (!en_ext)
        midi(0xFC, 0, 0);
    notes_off();
}

static void drain(void)
{
    while (q_r != q_w) {
        uint32_t c = q[q_r % QN];
        int a = (int)(c >> 16 & 0xFFu), b = (int)(int16_t)(c & 0xFFFFu);
        BARRIER();
        q_r++;
        switch (c >> 24) {
        case C_SET:
            if (a < P_NPARAMS)
                apply(a, b);
            break;
        case C_POOL: pool_set((uint32_t)b & 0xFFFu); break;
        case C_PLAY:
            if (a && !en_playing)
                play_start(1);
            else if (!a && en_playing)
                play_stop();
            break;
        case C_NEXT:
            if (en_playing)
                change_pending = 1;
            else
                chord_change();
            break;
        case C_FREEZE: en_frozen = (uint8_t)(a != 0); break;
        case C_SEED:
            rng ^= (uint32_t)(b & 0xFFFF) * 2654435761u;
            if (!rng)
                rng = 1u;
            break;
        case C_CLOCK:
            en_ext = 1;
            ext_age = 0;
            if (a == EN_CLK_TICK) {
                if (++clk_ticks % 24u == 0u) {   /* a beat: the tempo (30..240 BPM), smoothed */
                    const uint32_t dt = clk_now - clk_beat_at;
                    clk_beat_at = clk_now;
                    if (clk_ticks > 24u && dt > (uint32_t)(EN_SR / 4.0f) && dt < (uint32_t)(EN_SR * 2.0f)) {
                        const float b = 60.0f * EN_SR / (float)dt;
                        ext_bpm = ext_bpm > 0.0f && (b > ext_bpm ? b - ext_bpm : ext_bpm - b) < 6.0f ? ext_bpm + (b - ext_bpm) * 0.3f : b;
                        ext_follow();
                    }
                }
                if (en_playing && !(par[P_CLKDIV] != 2 && dance && (clk_skip ^= 1u)))   /* the groove: every other
                                                                                         * tick (24 ppqn of the track =
                                                                                         * 6 a step of the breath) */
                    clock_pulse();
            } else if (a == EN_CLK_START) {
                clk_skip = 0;
                play_start(1);
            } else if (a == EN_CLK_CONTINUE) {
                if (!en_playing)
                    play_start(0);
            } else if (en_playing) {
                play_stop();
            }
            break;
        case C_PANIC: quiet(); break;
        case C_REGROW: regrow(); break;
        case C_ENDR: gr_end = 1; break;
        case C_LREC: lr_cmd_rec(); break;
        case C_LLOAD: en_lrec_load(&lr_pending); break;
        case C_LCLR:
            en_lrec.n = 0;
            {
                int k;
                for (k = 0; k < 128; k++)
                    lr_open[k] = 0;
            }
            en_lr_state = EN_LR_EMPTY;
            break;
        case C_BELL:                             /* played: its loop's shade by the note, so they spread */
            if (dance)
                lr_record(a, b);
            bell_played = 1;
            bell_len = GATE_HELD;                /* held till its key is let go */
            bell_voice(a % EN_NLOOP, a, 0.25f + 0.75f * (float)b * (1.0f / 127.0f), 0);
            bell_len = -1;
            bell_played = 0;
            break;
        case C_BOFF: {                           /* a key let go: its notes (a stab's too) end, and the loop learns how long */
            int i;
            for (i = 0; i < NBELL; i++)
                if (bell[i].on && bell[i].played && bell[i].gate == GATE_HELD &&
                    (bell[i].note == a || bell[i].note == a + 7 || bell[i].note == a + 12))
                    bell[i].gate = 0;
            lr_note_off(a);
            break;
        }
        }
    }
}

/* --------------------------------------------------------------- render --- */
#define BLK 256
static float mixl[BLK], mixr[BLK], rsend[BLK], esend[BLK];

/* the pad's bus: a 12 dB low-pass, darker than it sounds on paper (Brian Eno darkened everything: the
 * Synthi's filter below half, then tape). No chorus: a modulated delay against pure tones beats (on
 * the FM-1's speaker above all), and that read as pulsing. The width comes from the voices' places,
 * the echo's two heads and the plate. */
static float padl[BLK], padr[BLK];
static float plp[4];

static inline float bnoise(void);
/* the pad's ensemble (BreatheFM): a stereo chorus after its low-pass, as a Juno's: the pad (in mono) through a short
 * delay swept by two triangles half a cycle apart, one heard left and one right, beside the dry pad. Width and a slow
 * shimmer, with no pitch you can hear move */
#define CHO_N 1024                              /* 23 ms */
static float cho_buf[CHO_N];                    /* 4 KB in RAM (the pool keeps its 8 KB headroom) */
static uint32_t cho_w;
static float cho_ph;
static inline float cho_tap(float d)            /* d samples back, between two */
{
    float p = (float)cho_w - d;
    int i;
    float f;
    if (p < 0.0f)
        p += (float)CHO_N;
    i = (int)p;
    f = p - (float)i;
    return cho_buf[i & (CHO_N - 1)] + (cho_buf[(i + 1) & (CHO_N - 1)] - cho_buf[i & (CHO_N - 1)]) * f;
}

static void pad_bus(uint32_t n)
{
    const float fc = fm_clampf(700.0f * fm_exp2f(bright * 0.03f + 0.6f * arcm
                                                 + (bg_lv >= 0.0f ? pad_air * (1.6f * bg_lv - 0.4f) : 0.0f)
                                                 - 1.1f * dark                       /* a break: darker */
                                                 + 0.024f * (float)par[P_MOOD]       /* Mood: +-1.2 octaves */
                                                 + pad_lfo_filter),                  /* the LFO: +-2 octaves */
                               150.0f, 12000.0f);  /* Air: the pad opens on the inhale, closes on the exhale */
    const float lfo_l = pad_lfo_level * (1.0f - 0.9f * fm_maxf(pad_lfo_pan, 0.0f)),   /* the LFO: level, and pan */
                lfo_r = pad_lfo_level * (1.0f - 0.9f * fm_maxf(-pad_lfo_pan, 0.0f));
    const float c = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR));
    uint32_t j;
    for (j = 0; j < n; j++) {
        float l, r;
        plp[0] += c * (padl[j] - plp[0]);
        plp[1] += c * (plp[0] - plp[1]);
        plp[2] += c * (padr[j] - plp[2]);
        plp[3] += c * (plp[2] - plp[3]);
        l = plp[1];
        r = plp[3];
        {                                       /* the ensemble */
            float ta, tb, wa, wb;
            cho_buf[cho_w] = 0.5f * (l + r);
            cho_ph += 0.47f / EN_SR;            /* about two seconds a sweep */
            if (cho_ph >= 1.0f)
                cho_ph -= 1.0f;
            ta = cho_ph < 0.5f ? 4.0f * cho_ph - 1.0f : 3.0f - 4.0f * cho_ph;
            tb = -ta;
            wa = cho_tap((7.5f + 2.2f * ta) * (EN_SR / 1000.0f));
            wb = cho_tap((7.5f + 2.2f * tb) * (EN_SR / 1000.0f));
            cho_w = (cho_w + 1u) & (CHO_N - 1u);
            l = l * 0.78f + wa * 0.62f;
            r = r * 0.78f + wb * 0.62f;
        }
        {
            const float pg = pump_a + (pump_b - pump_a) * (float)j / (float)n;   /* Pump: the pad ducks on the beat */
            l *= pg * lfo_l;
            r *= pg * lfo_r;
        }
        mixl[j] += l * 0.8f;
        mixr[j] += r * 0.8f;
        rsend[j] += (l + r) * 0.6f;
        esend[j] += (l + r) * 0.2f;
    }
    for (j = 0; j < 4; j++)
        plp[j] = fm_flush(plp[j]);
    cho_buf[(cho_w + CHO_N - 1u) & (CHO_N - 1u)] = fm_flush(cho_buf[(cho_w + CHO_N - 1u) & (CHO_N - 1u)]);
}

/* the newer colours (Dark .. Sine), out of the pad's loop so the older ones keep their cost; their states in cs */
static void pad_coefs(pad_t *v, int i);
static __attribute__((noinline)) void pad_colour(pad_t *v, int i, uint32_t n, float ka, float kr, float gl, float gr,
                                                 float air_on)
{                                               /* the chunk, as render_pad's loop does for the older colours */
    float p0 = v->ph[0], p1 = v->ph[1], amp = v->amp, s0 = v->cs[0], s1 = v->cs[1], s2 = v->cs[2], tgt = 0.0f,
          kk = ka, dk = 0.0f, shim = 0.0f;
    int col = v->voices;
    uint32_t j;
    for (j = 0; j < n; j++) {
    float x, a, b;
    if (!(j & 31u)) {
        float br;
        pad_coefs(v, i);
        col = v->voices;
        if (bg_lv >= 0.0f) {
            br = bg_lv;
            tgt = (bg_floor + (bg_peak - bg_floor) * br) * pad_gain * v->hf;
        } else {
            br = breath(v->t);
            tgt = br * v->peak * pad_gain * v->hf;
        }
        shim = air_on * br * br * 0.55f;
        kk = tgt > amp ? ka : kr;
        /* Dark, Dub, Poly: their own low-pass (a one-pole, 2 pi fc / SR), opening a little with the breath */
        dk = (col == 6 ? 380.0f : col == 7 ? 520.0f : 1500.0f) *
             fm_exp2f(1.4f * fm_clampf(br, 0.0f, 1.0f) + 1.2f * bright * 0.01f) * (FM_TWO_PI / EN_SR);
        if (dk > 0.6f)
            dk = 0.6f;
    }
    switch (col) {
    case 6:                                     /* Dark: two saws, low and closed, a slow two-pole */
        x = blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[1]);
        s0 += dk * (x - s0);
        s1 += dk * (s0 - s1);
        x = s1 * 0.9f;
        break;
    case 7: {                                   /* Dub: a hollow square (a saw less the saw half a turn on), dark */
        float q = p0 + 0.5f;
        if (q >= 1.0f)
            q -= 1.0f;
        x = blep_saw(p0, v->inc[0]) - blep_saw(q, v->inc[0]) + sine(p1);
        s0 += dk * (x - s0);
        s1 += dk * (s0 - s1);
        x = s1 * 0.56f;
        break;
    }
    case 8:                                     /* Poly: two saws, the classic polysynth pad, half open */
        x = blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[1]);
        s0 += dk * (x - s0);
        x = s0 * 0.85f;
        break;
    case 9:                                     /* Hollow: odd harmonics only, a soft square, as a clarinet */
        a = sine(p0) + 0.33f * sine(3.0f * p0) + 0.2f * sine(5.0f * p0) + 0.1f * sine(7.0f * p0);
        b = sine(p1) + 0.33f * sine(3.0f * p1);
        x = (a + b) * 0.55f;
        break;
    case 10:                                    /* Supersaw: three saws, the third wider (about -18 cents) */
        x = (blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[1]) + blep_saw(s2, v->inc[0] * 0.9897f)) * 0.55f;
        s2 += v->inc[0] * 0.9897f * pad_pitch;
        if (s2 >= 1.0f || s2 < 0.0f)
            s2 -= (float)(int)s2;
        break;
    default:                                    /* Sine: two sines a few cents apart, nothing else */
        x = (sine(p0) + sine(p1)) * 0.6f;
        break;
    }
    if (shim > 0.001f)
        x += shim * (0.5f * sine(2.0f * p0 + 0.25f) + 0.3f * sine(3.0f * p0));
    p0 += v->inc[0] * pad_pitch;
    if (p0 >= 1.0f)
        p0 -= 1.0f;
    p1 += v->inc[1] * pad_pitch;
    if (p1 >= 1.0f)
        p1 -= 1.0f;
    amp += (tgt - amp) * kk;
    x *= amp;
    padl[j] += x * gl;
    padr[j] += x * gr;
    }
    v->ph[0] = p0;
    v->ph[1] = p1;
    v->amp = amp;
    v->cs[0] = fm_flush(s0);
    v->cs[1] = fm_flush(s1);
    v->cs[2] = s2;
}

static void render_pad(uint32_t n)
{
    int i;
    float lvl = 0.0f;
    uint32_t j0;
    for (j0 = 0; j0 < n; j0++)
        padl[j0] = padr[j0] = 0.0f;
    const float g = pad_vol * 0.5f;
    pad_gain += (pad_gate - pad_gain) * fm_minf((float)n / ((pad_gate > 0.0f ? 2.0f : 5.0f) * EN_SR), 1.0f);
    /* the pad's envelope: how fast it rises with the breath, how slowly it lets go (both 0: as it always was) */
    const float ka = 1.0f - fm_expf(-1.0f / (patk_s(par[P_PATK]) * EN_SR)),
                kr = 1.0f - fm_expf(-1.0f / (prel_s(par[P_PREL]) * EN_SR));
    for (i = 0; i < EN_NPAD; i++) {
        pad_t *v = &pad[i];
        float p0 = v->ph[0], p1 = v->ph[1], amp = v->amp, s0 = v->ic[0], s1 = v->ic[1], s2 = v->ic[2], s3 = v->ic[3],
              gl, gr, pn, tgt = 0.0f, idx = 0.0f, shim = 0.0f, kk = ka;
        const float air_on = bg_lv >= 0.0f ? pad_air : 0.0f;
        uint32_t j;
        if (amp < 1e-5f && pad_gain < 1e-4f) {
            v->amp = 0.0f;
            continue;
        }
        pn = fm_clampf(v->pan + 0.35f * motion * mod[(i + 3) % NMOD_PAD].v, -1.0f, 1.0f);
        gl = fm_cosf((pn + 1.0f) * (FM_PI / 4.0f)) * g;
        gr = fm_sinf((pn + 1.0f) * (FM_PI / 4.0f)) * g;
        if (v->voices >= 6) {                    /* the newer colours: their own loop (the older ones keep their cost) */
            pad_colour(v, i, n, ka, kr, gl, gr, air_on);
            amp = v->amp;
            p0 = v->ph[0];
            p1 = v->ph[1];
            j = n;
        } else
        for (j = 0; j < n; j++) {
            float x, v1, v2, v3, b1, l1, b2;
            if (!(j & 31u)) {
                float br;
                pad_coefs(v, i);
                if (bg_lv >= 0.0f) {             /* on the breath: all four together, up on the inhale */
                    br = bg_lv;
                    tgt = (bg_floor + (bg_peak - bg_floor) * br) * pad_gain * v->hf;
                } else {
                    br = breath(v->t);
                    tgt = br * v->peak * pad_gain * v->hf;
                }
                /* the Rhodes blooms: more overtones as the breath swells (index in turns) */
                idx = (0.04f + 0.1f * bright * 0.01f + (0.1f + 0.25f * air_on) * br) * (1.0f + 0.4f * arcm);
                shim = air_on * br * br * 0.55f;  /* Air: the octave and the twelfth bloom near the top of the inhale */
                /* Dark, Dub, Poly: their own low-pass (a one-pole, 2 pi fc / SR), opening a little with the breath */
                kk = tgt > amp ? ka : kr;        /* the envelope: rising or letting go, for these 32 samples */

            }
            if (v->voices >= 2) {                /* BreatheFM's colours: two oscillators a few cents apart */
                float a = 0.0f, b = 0.0f;
                switch (v->voices) {
                case 2:                          /* Choir: a voice's first six harmonics, "ah", on each */
                    a = sine(p0) + 0.62f * sine(2.0f * p0) + 0.5f * sine(3.0f * p0) + 0.36f * sine(4.0f * p0) +
                        0.14f * sine(5.0f * p0) + 0.09f * sine(6.0f * p0);
                    b = sine(p1) + 0.62f * sine(2.0f * p1) + 0.5f * sine(3.0f * p1) + 0.36f * sine(4.0f * p1);
                    x = (a + b) * 0.42f;
                    break;
                case 3:                          /* Strings: two saws, an ensemble; the pad's low-pass softens them */
                    x = (blep_saw(p0, v->inc[0]) + blep_saw(p1, v->inc[1])) * 0.75f;
                    break;
                case 4: {                        /* Glass: FM at 2:1, brightening with the breath */
                    float m = sine(2.0f * p0) * (idx * 1.6f + 0.05f);
                    x = (sine(p0 + m + 2.0f) + 0.25f * sine(3.0f * p1)) * 1.05f;   /* + 2 turns: positive */
                    break;
                }
                default:                         /* Warm: a soft organ, the sine with a little of its second and third */
                    a = sine(p0) + 0.3f * sine(2.0f * p0) + 0.12f * sine(3.0f * p0);
                    b = sine(p1) + 0.3f * sine(2.0f * p1);
                    x = (a + b) * 0.6f;
                    break;
                }
                if (shim > 0.001f)
                    x += shim * (0.5f * sine(2.0f * p0 + 0.25f) + 0.3f * sine(3.0f * p0));
                p0 += v->inc[0] * pad_pitch;
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                p1 += v->inc[1] * pad_pitch;
                if (p1 >= 1.0f)
                    p1 -= 1.0f;
                amp += (tgt - amp) * kk;
                x *= amp;
                padl[j] += x * gl;
                padr[j] += x * gr;
                continue;
            }
            if (!v->voices) {                    /* FM, the modulator at the carrier's pitch: a Rhodes */
                float m = sine(p0) * idx;
                x = (sine(p0 + m + 1.0f) + 0.12f * sine(2.0f * p0)) * 1.2f;   /* one carrier: no beating */
                if (shim > 0.001f)
                    x += shim * (0.5f * sine(2.0f * p0 + 0.25f) + 0.3f * sine(3.0f * p0));
                p0 += v->inc[0] * pad_pitch;
                if (p0 >= 1.0f)
                    p0 -= 1.0f;
                amp += (tgt - amp) * kk;
                x *= amp;
                padl[j] += x * gl;
                padr[j] += x * gr;
                continue;
            }
            /* as Discreet Music's Synthi: a mellow triangle (a sine's neighbour), a little saw in it */
            x = (p0 < 0.5f ? 4.0f * p0 - 1.0f : 3.0f - 4.0f * p0) * 1.4f + 0.45f * blep_saw(p0, v->inc[0]) + 0.6f * sine(p0);
            p0 += v->inc[0] * pad_pitch;
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            v3 = x - s1;                         /* the first formant: TPT SVF (Zavalishin), bp and lp */
            v1 = v->c1[0] * s0 + v->c1[1] * v3;
            v2 = s1 + v->c1[1] * s0 + v->c1[2] * v3;
            s0 = 2.0f * v1 - s0;
            s1 = 2.0f * v2 - s1;
            b1 = v1 * v->c1[3];
            l1 = v2;
            v3 = x - s3;                         /* the second */
            v1 = v->c2[0] * s2 + v->c2[1] * v3;
            v2 = s3 + v->c2[1] * s2 + v->c2[2] * v3;
            s2 = 2.0f * v1 - s2;
            s3 = 2.0f * v2 - s3;
            b2 = v1 * v->c2[3];
            amp += (tgt - amp) * kk;
            x = b1 + 0.5f * b2 + 0.45f * l1;
            if (shim > 0.001f)
                x += shim * 2.4f * (0.5f * sine(2.0f * p0 + 0.25f) + 0.3f * sine(3.0f * p0));
            x *= amp;
            padl[j] += x * gl;                   /* to the pad's bus: smoothed and chorused below */
            padr[j] += x * gr;
        }
        v->ic[0] = fm_flush(s0);
        v->ic[1] = fm_flush(s1);
        v->ic[2] = fm_flush(s2);
        v->ic[3] = fm_flush(s3);
        v->amp = amp;
        v->ph[0] = p0;
        v->ph[1] = p1;
        en_pad_note[i] = (uint8_t)v->note;
        en_pad_amp[i] = amp;
        lvl = fm_maxf(lvl, amp);
    }
    en_pad_level = lvl;
    pad_bus(n);
}

static void render_bass(uint32_t n)
{
    uint32_t j;
    const int snd = bass_sound();
    const float g = bass_vol * 0.42f * dr_lfo_level, tgt = en_playing && !bass.rest ? 1.0f : 0.0f;
    /* the drone's envelope (the groove's off-beat basses keep their own quick gate) */
    const float rate = snd == BS_SAW || snd == BS_SQUARE
                           ? (tgt > 0.0f ? 1.0f / (2.5f * EN_SR) : 1.0f / (4.0f * EN_SR))
                           : 1.0f / ((tgt > 0.0f ? datk_s(par[P_DATK]) : drel_s(par[P_DREL])) * EN_SR);
    float ph = bass.ph, amp = bass.amp, inc;
    if (amp < 1e-5f && !en_playing) {
        bass.amp = 0.0f;
        en_bass_level = 0.0f;
        return;
    }
    bass.note += (bass.target - bass.note) * fm_minf((float)n * glide_k, 1.0f);   /* Glide */
    inc = mtof(bass.note) * (1.0f / EN_SR) * dr_lfo_pitch;   /* the drone LFO: pitch */
    const float bdrive = fm_clampf(1.3f + (bg_lv >= 0.0f ? 0.7f * fm_clampf(bg_lv, 0.0f, 1.0f) : 0.35f) + dr_lfo_drive,
                                   0.6f, 3.4f),
                bnorm = 1.15f * (27.0f + 9.0f * bdrive * bdrive) / (bdrive * (27.0f + bdrive * bdrive));   /* the peak
                                                                                                   * kept */
    if (snd == BS_DRONE || snd == BS_FIFTHS || (snd >= BS_WARM && snd != BS_ORGAN)) {   /* the drones: saws (or
                                                 * pulses) and the sub, the filter breathing */
        const float lv = bg_lv >= 0.0f ? fm_clampf(bg_lv, 0.0f, 1.0f) : 0.5f;
        float d1, d2, p1 = bass.p1, p2 = bass.p2, p3 = bass.p3, l5 = snd == BS_FIFTHS ? 0.6f : 0.0f;
        /* each drone: its detune (cents ~ 1730 x), the filter's range (x the note) and damping, the sub, the gain */
        const float det = snd == BS_REESE ? 0.0105f : snd == BS_WARM ? 0.0029f : snd == BS_RUMBLE ? 0.0035f : 0.0046f,
                    f_lo = snd == BS_WARM ? 0.9f : snd == BS_RUMBLE ? 0.6f : snd == BS_REESE ? 1.4f : 1.6f,
                    f_hi = snd == BS_WARM ? 1.6f : snd == BS_RUMBLE ? 1.2f : snd == BS_REESE ? 4.0f : 3.2f,
                    fk = snd == BS_WARM ? 1.4f : snd == BS_RUMBLE ? 0.45f : snd == BS_REESE ? 0.7f : 0.9f,
                    sub = snd == BS_RUMBLE ? 0.72f : snd == BS_WARM ? 0.62f : snd == BS_REESE ? 0.35f : 0.5f,
                    lg = snd == BS_WARM ? 1.9f : snd == BS_RUMBLE ? 1.0f : snd == BS_PULSE ? 1.15f : 1.4f;
        bass.dv += (frand() - 0.5f) * (snd == BS_REESE ? 0.0012f : 0.0004f);   /* the drift: a slow random walk */
        bass.dv *= 0.995f;
        bass.drift = fm_clampf(bass.drift + bass.dv, -1.0f, 1.0f);
        d1 = 1.0f + det + 0.0018f * bass.drift;   /* the Drone: about +8 cents, and -8 */
        d2 = 1.0f - det + 0.0012f * bass.drift;
        svf_coefs(bass.c, fm_clampf(mtof(bass.note) * (f_lo + f_hi * lv * lv) * fm_exp2f(dr_lfo_cut), 30.0f, 4000.0f),
                  fk);
        for (j = 0; j < n; j++) {
            float lp, x = snd == BS_PULSE ? 0.3f * (pulse_bl(p1, inc * d1) + pulse_bl(p2, inc * d2))
                                          : 0.32f * (saw_bl(p1, inc * d1) + saw_bl(p2, inc * d2));
            if (l5 > 0.0f)
                x += l5 * 0.32f * saw_bl(p3, inc * 1.4983f);
            svf_bp(bass.c, bass.s, x, &lp);
            x = lp * lg + sine(ph * 0.5f + 0.25f) * sub;   /* the sub, an octave down */
            {
                const float y = fm_clampf(x * bdrive, -3.0f, 3.0f), y2 = y * y;
                x = y * (27.0f + y2) / (27.0f + 9.0f * y2) * bnorm;
            }
            p1 += inc * d1;
            p2 += inc * d2;
            p3 += inc * 1.4983f;
            p1 -= (float)(int)p1;
            p2 -= (float)(int)p2;
            p3 -= (float)(int)p3;
            ph += inc;
            if (ph >= 2.0f)
                ph -= 2.0f;
            amp += (tgt - amp) * rate;
            x *= amp * g;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 0.15f;               /* a little room: a drone, not a line */
        }
        bass.p1 = p1;
        bass.p2 = p2;
        bass.p3 = p3;
    } else if (snd == BS_SAW || snd == BS_SQUARE) {   /* the house bass: an off-beat note, the filter snapping */
        float p1 = bass.p1, ne = bass.nenv, fe = bass.fenv;
        const float nd = fm_expf(-6.9f / (0.32f * EN_SR)), fd = fm_expf(-6.9f * 32.0f / (0.13f * EN_SR)),
                    k = snd == BS_SAW ? 0.55f : 0.9f, f0 = mtof(bass.note);
        for (j = 0; j < n; j++) {
            float lp, x;
            if (!(j & 31u)) {
                svf_coefs(bass.c, fm_clampf(f0 * 1.3f * fm_exp2f(3.4f * fe + dr_lfo_cut), 30.0f, 6000.0f), k);
                fe *= fd;
            }
            x = snd == BS_SAW ? saw_bl(p1, inc) : 1.4f * pulse_bl(p1, inc);
            svf_bp(bass.c, bass.s, x, &lp);
            x = (lp * 0.9f + sine(ph * 0.5f + 0.25f) * 0.55f) * ne;
            {
                const float y = fm_clampf(x * 1.6f, -3.0f, 3.0f), y2 = y * y;
                x = y * (27.0f + y2) / (27.0f + 9.0f * y2) * 0.85f;
            }
            p1 += inc;
            p1 -= (float)(int)p1;
            ph += inc;
            if (ph >= 2.0f)
                ph -= 2.0f;
            ne *= nd;
            amp += (tgt - amp) * rate;
            x *= amp * g * 2.4f;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 0.02f;               /* dry: the groove's */
        }
        bass.p1 = p1;
        bass.nenv = ne < 1e-6f ? 0.0f : ne;
        bass.fenv = fe < 1e-6f ? 0.0f : fe;
    } else {                                    /* Sine (ambient) and Sub (the dance paces): the pure bass, held; Organ:
                                                 * drawbars, 16' 8' 5 1/3' 4' */
        const int org = snd == BS_ORGAN;
        for (j = 0; j < n; j++) {
            float x = org ? sine(ph * 0.5f + 0.25f) * 0.5f + sine(ph) * 0.55f + sine(ph * 1.5f) * 0.28f +
                                sine(ph * 2.0f) * 0.22f
                          : sine(ph) * 0.75f + sine(ph * 0.5f + 0.25f) * 0.45f + sine(ph * 2.0f) * 0.12f;
            {                                   /* warmth: soft saturation (tanh's Pade), more on the inhale */
                const float y = fm_clampf(x * bdrive, -3.0f, 3.0f), y2 = y * y;
                x = y * (27.0f + y2) / (27.0f + 9.0f * y2) * bnorm;
            }
            ph += inc;
            if (ph >= 2.0f)                      /* two turns: the sub-octave's period */
                ph -= 2.0f;
            amp += (tgt - amp) * rate;
            x *= amp * g;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * (dance ? 0.02f : 0.08f);
        }
    }
    bass.s[0] = fm_flush(bass.s[0]);
    bass.s[1] = fm_flush(bass.s[1]);
    bass.ph = ph;
    bass.amp = amp;
    en_bass_level = amp;
}

/* the bells' sympathetic strings (BreatheFM): two resonators tuned to the key's root and its fifth, two and three
 * octaves up, that ring on whatever the bells play near them, as a sitar's or a piano's open strings do: a halo in the
 * key, mostly into the room */
static float bring[BLK], sym_s[4], sym_c[2][4];
static int sym_root = -1, sym_live;            /* sym_live: chunks since a bell last fed it, while it rings */
static void render_sym(uint32_t n)
{
    uint32_t j;
    if (bring[0] == 0.0f && bring[n - 1] == 0.0f && bring[n >> 1] == 0.0f) {
        if (sym_live > 1000) {                  /* ~6 s quiet: rung out */
            for (j = 0; j < 4; j++)
                sym_s[j] = 0.0f;
            return;
        }
        sym_live++;
    } else {
        sym_live = 0;
    }
    if (sym_root != par[P_ROOT]) {
        const float f = mtof((float)(72 + par[P_ROOT]));
        sym_root = par[P_ROOT];
        svf_coefs(sym_c[0], f, 0.02f);           /* Q 50: a long, narrow ring */
        svf_coefs(sym_c[1], f * 1.4983f, 0.025f);
    }
    for (j = 0; j < n; j++) {
        float lp, a = svf_bp(sym_c[0], sym_s, bring[j], &lp) * 0.03f,      /* 1/k at the peak: brought back */
              b = svf_bp(sym_c[1], sym_s + 2, bring[j], &lp) * 0.0375f;
        mixl[j] += (a * 0.7f + b * 0.3f) * 0.3f;  /* the root a little left, the fifth a little right */
        mixr[j] += (a * 0.3f + b * 0.7f) * 0.3f;
        rsend[j] += (a + b) * 0.5f;
        bring[j] = 0.0f;
    }
    for (j = 0; j < 4; j++)
        sym_s[j] = fm_flush(sym_s[j]);
}

static void render_bells(uint32_t n)
{
    int i;
    const float g = bell_vol * 0.62f * (1.0f - 0.4f * dark), arate = 0.0004f + 0.0056f * fm_minf(btone * 2.0f, 1.0f);
    for (i = 0; i < NBELL; i++) {
        bell_t *v = &bell[i];
        float cph = v->cph, mph = v->mph, amp = v->amp, idx = v->idx, att = v->att, bph = v->bph, bamp = v->bamp;
        const float gv = v->played ? bell_vol * 0.42f : g;   /* a played bell: the Bells page's Level sets it too
                                                           * (not darkened in a break: it's played) */
        uint32_t j = 0;
        if (!v->on)
            continue;
        if (v->wait > 0) {
            if ((uint32_t)v->wait >= n) {
                v->wait -= (int32_t)n;
                continue;
            }
            j = (uint32_t)v->wait;
            v->wait = 0;
        }
        {
            float xph = v->xph, xamp = v->xamp, amp2 = v->amp2, nz = v->nz, rel = v->rel, zl = v->zl;
            const float ar = v->ar > 0.0f ? v->ar : arate, br = v->breath;
            const int extra = xamp > 0.00005f, noisy = nz > 0.00005f || br > 0.0f;
            if (v->gate > 0 && v->gate != GATE_HELD) {   /* held for its time, then let go */
                v->gate -= (int32_t)(n - j);
                if (v->gate < 0)
                    v->gate = 0;
            }
            const float rdec = v->gate == 0 ? v->rdec : 1.0f;
            const float adec = v->sus ? 1.0f : v->adec;   /* a flute or an organ keeps its level, held; let go, only its
                                                            * release takes it down (no decay on top) */
            if (v->an) {                         /* analog: saws through the low-pass, its envelope closing */
                float p2 = v->p2, fe = v->fe;
                const float k = gv, twin = v->an == 2 ? 1.0f : 0.0f;
                for (; j < n; j++) {
                    float lp, x;
                    if (!(j & 31u)) {
                        svf_coefs(v->fc, fm_clampf(v->fbase * fm_exp2f(v->fen * fe), 30.0f, 15000.0f), v->fk);
                        fe *= v->fed;
                    }
                    x = saw_bl(cph, v->cinc) + twin * saw_bl(p2, v->inc2);
                    svf_bp(v->fc, v->fs, x * (twin > 0.0f ? 0.5f : 0.8f), &lp);
                    x = lp * (amp + amp2) * att * k * rel;
                    mixl[j] += x * v->gl;
                    mixr[j] += x * v->gr;
                    rsend[j] += x * 0.35f;
                    esend[j] += x * 0.4f;
                    cph += v->cinc;
                    if (cph >= 1.0f)
                        cph -= 1.0f;
                    p2 += v->inc2;
                    if (p2 >= 1.0f)
                        p2 -= 1.0f;
                    amp *= adec;
                    amp2 *= v->adec2;
                    att += (1.0f - att) * ar;
                    rel *= rdec;
                }
                v->p2 = p2;
                v->fe = fe < 1e-6f ? 0.0f : fe;
                v->fs[0] = fm_flush(v->fs[0]);
                v->fs[1] = fm_flush(v->fs[1]);
                bamp = 0.0f;
            }
            if (!extra && !noisy && amp2 == 0.0f && v->gate < 0) {   /* a plain FM pair and its body: the quick way */
                (void)adec;
                const float k = gv * rel;
                for (; j < n; j++) {
                    float p = cph + sine(mph) * idx + 4.0f, x;
                    x = (sine(p) * amp + sine(bph) * bamp) * att * k;
                    mixl[j] += x * v->gl;
                    mixr[j] += x * v->gr;
                    rsend[j] += x * 0.7f;
                    esend[j] += x * 0.85f;
                    bring[j] += x;
                    bph += v->binc;
                    if (bph >= 1.0f)
                        bph -= 1.0f;
                    bamp *= v->bdec;
                    cph += v->cinc;
                    mph += v->minc;
                    if (cph >= 1.0f)
                        cph -= 1.0f;
                    if (mph >= 1.0f)
                        mph -= 1.0f;
                    amp *= v->adec;
                    idx *= v->idec;
                    att += (1.0f - att) * ar;
                }
            }
            for (; j < n; j++) {
                float m = sine(mph) * idx, x, c;
                float p = cph + m + 4.0f;        /* + 4 turns: positive for the table */
                c = sine(p);
                x = c * (amp + amp2) + sine(bph) * bamp;
                if (extra) {
                    x += sine(xph) * xamp;
                    xph += v->xinc;
                    if (xph >= 1.0f)
                        xph -= 1.0f;
                    xamp *= v->xdec;
                }
                if (noisy) {                     /* the strike, and a flute's air at its own pitch */
                    const float z = bnoise();
                    zl += (z - zl) * 0.043f;
                    x += (0.5f * z + 2.0f * zl) * nz + 3.0f * zl * br * c * (amp + amp2);   /* zl x the note: a band at it */
                    nz *= v->nzdec;
                }
                x *= att * gv * rel;
                rel *= rdec;
                mixl[j] += x * v->gl;
                mixr[j] += x * v->gr;
                rsend[j] += x * 0.7f;
                esend[j] += x * 0.85f;
                bring[j] += x;                   /* to the sympathetic strings */
                bph += v->binc;
                if (bph >= 1.0f)
                    bph -= 1.0f;
                bamp *= v->bdec;
                cph += v->cinc;
                mph += v->minc;
                if (cph >= 1.0f)
                    cph -= 1.0f;
                if (mph >= 1.0f)
                    mph -= 1.0f;
                amp *= adec;
                amp2 *= v->adec2;
                idx *= v->idec;
                att += (1.0f - att) * ar;        /* the strike: ~4 ms (or soft, by Tone), or the instrument's own */
            }
            v->xph = xph;
            v->xamp = xamp < 1e-6f ? 0.0f : xamp;   /* faded: zero, never a denormal (slow on some FPUs) */
            v->amp2 = amp2 < 1e-6f ? 0.0f : amp2;
            v->nz = nz < 1e-6f ? 0.0f : nz;
            v->rel = rel;
            v->zl = fm_flush(zl);
        }
        v->cph = cph;
        v->mph = mph;
        v->amp = amp;
        v->idx = idx < 1e-7f ? 0.0f : idx;      /* its brightness gone: zero (a denormal index costs on x86) */
        v->att = att;
        v->bph = bph;
        v->bamp = bamp < 1e-6f ? 0.0f : bamp;
        if ((amp + v->amp2 < (v->sus ? 0.00003f : 0.0008f) && bamp < 0.0008f) || v->rel < 0.001f) {
            v->on = 0;
            midi(0x81, v->note, 0);
        }
    }
}

/* a hat: the metal and noise, high-passed (Chamberlin SVF, ~4 to 10 kHz by Hats); no pitch, little echo */
static void render_hat(drum_t *v, uint32_t n, float g, float pl, float pr)
{
    uint32_t j;
    int k;
    float x1, x2, amp, att;
    if (!v->on)
        return;
    x1 = v->x1, x2 = v->x2, amp = v->amp, att = v->att;
    for (j = 0; j < n; j++) {
        float in = 0.0f, hp, x;
        for (k = 0; k < 4; k++) {
            v->mph[k] += HAT_INC[k];
            if (v->mph[k] >= 1.0f)
                v->mph[k] -= 1.0f;
            in += v->mph[k] < 0.5f ? 0.25f : -0.25f;
        }
        noise = noise * 1664525u + 1013904223u;
        in = 0.5f * in + 0.6f * (float)(int32_t)noise * (1.0f / 2147483648.0f);
        hp = in - x2 - 0.8f * x1;
        x1 += hat_f * hp;
        x2 += hat_f * x1;
        x = hp * amp * att * g;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        rsend[j] += x * 0.2f;
        esend[j] += x * 0.08f;
        amp *= v->adec;
        att += (1.0f - att) * 0.3f;
    }
    v->x1 = fm_flush(x1);
    v->x2 = fm_flush(x2);
    v->amp = amp;
    v->att = att;
    v->on = amp > 0.0005f;
}

static void render_drums(uint32_t n)
{
    uint32_t j;
    const float g = pulse_vol * 1.1f;
    drum_t *v;
    v = &drum[0];                                /* thump: a sine falling to its note */
    if (v->on && (v->idx > 0.0f || dance)) {   /* the dance kick: tight, driven a little, with a click */
        float ph = v->ph, inc = v->inc, amp = v->amp, click = v->idx;
        for (j = 0; j < n; j++) {
            float x = (fm_tanhf(1.3f * sine(ph)) * amp * 1.5f + bnoise() * click) * g;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 0.04f;
            ph += inc;
            if (ph >= 1.0f)
                ph -= 1.0f;
            inc += (v->inc_end - inc) * 0.0017f;  /* the drop: ~13 ms, rounded */
            amp *= v->adec;
            click *= 0.975f;                     /* ~1 ms, and soft */
        }
        v->ph = ph;
        v->inc = inc;
        v->amp = amp;
        v->idx = click < 1e-6f ? 0.0f : click;   /* the click gone: zero, never a denormal */
        v->on = amp > 0.0005f;
    } else if (v->on) {
        float ph = v->ph, inc = v->inc, amp = v->amp, att = v->att;
        for (j = 0; j < n; j++) {
            float x = sine(ph) * amp * att * g;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 0.1f;
            ph += inc;
            if (ph >= 1.0f)
                ph -= 1.0f;
            inc += (v->inc_end - inc) * 0.0012f;
            amp *= v->adec;
            att += (1.0f - att) * 0.02f;
        }
        v->ph = ph;
        v->inc = inc;
        v->amp = amp;
        v->att = att;
        v->on = amp > 0.0005f;
    }
    render_hat(&drum[1], n, g * 0.2f, 0.6f, 1.0f);    /* closed: a little right */
    render_hat(&drum[2], n, g * 0.14f, 1.0f, 0.7f);   /* open: a little left */
}

static void render_xdrums(uint32_t n)
{
    uint32_t j;
    const float g = pulse_vol * 1.1f;
    xdrum_t *v;
    int d;
    if (!xd_c[0][0] && !xd_c[0][1]) {
        svf_coefs(xd_c[0], 1150.0f, 0.9f);
        svf_coefs(xd_c[1], 5200.0f, 1.2f);
    }
    v = &xd[XD_CLAP];                           /* three bursts 8 ms apart, then a tail */
    if (v->on) {
        const float td = fm_expf(-6.9f / (0.14f * EN_SR));
        const int32_t b8 = (int32_t)(0.008f * EN_SR);
        for (j = 0; j < n; j++) {
            float lp, x = svf_bp(xd_c[0], v->s, bnoise(), &lp);
            if (v->t == b8 || v->t == 2 * b8)
                v->e = 1.0f;
            else if (v->t == 3 * b8)
                v->e = 0.7f;
            x *= v->e * v->amp * g * 2.4f;
            v->e *= v->t >= 3 * b8 ? td : v->adec;
            v->t++;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 0.12f;
        }
        v->on = v->t < 3 * b8 || v->e > 0.0005f;
    }
    v = &xd[XD_SHAKER];                         /* high noise, a quick rise */
    if (v->on) {
        for (j = 0; j < n; j++) {
            float lp, z = bnoise(), x;
            svf_bp(xd_c[1], v->s, z, &lp);
            x = (z - lp) * v->e * v->amp * g * 0.9f * fm_minf((float)v->t * (1.0f / 150.0f), 1.0f);
            v->e *= v->adec;
            v->t++;
            mixl[j] += x * 0.6f;
            mixr[j] += x;
            rsend[j] += x * 0.05f;
        }
        v->on = v->e > 0.0005f;
    }
    for (d = XD_CONGA_HI; d <= XD_CONGA_LO; d++) {   /* a skin: a sine falling into its note, a slap of noise */
        v = &xd[d];
        if (!v->on)
            continue;
        for (j = 0; j < n; j++) {
            float x = (sine(v->ph) + bnoise() * (v->t < 90 ? 0.25f : 0.0f)) * v->e * v->amp * g * 0.5f;
            v->ph += v->inc;
            if (v->ph >= 1.0f)
                v->ph -= 1.0f;
            v->inc += (v->inc_end - v->inc) * 0.003f;
            v->e *= v->adec;
            v->t++;
            mixl[j] += x * (d == XD_CONGA_HI ? 1.0f : 0.6f);
            mixr[j] += x * (d == XD_CONGA_HI ? 0.6f : 1.0f);
            rsend[j] += x * 0.08f;
        }
        v->on = v->e > 0.0005f;
    }
    for (d = 0; d < NXD; d++) {
        xd[d].s[0] = fm_flush(xd[d].s[0]);
        xd[d].s[1] = fm_flush(xd[d].s[1]);
        if (!xd[d].on)
            xd[d].e = 0.0f;
    }
}

/* ------------------------------------------------------------------ noise --- */
/* the noise layer (BreatheFM): generated, no recordings. White (soft: a low-pass closing, 16 kHz to ~1 kHz); Rain (a
 * hiss and drops: short chirping sines at random, here and there); Wind (noise through a band swept by slow gusts);
 * Ocean (waves of low-passed noise, 9 to 13 s each, or the breath's own with Move up). Soft darkens and smooths each;
 * Move: how much it rises and falls with the breath (0: steady) */
#define NDROP 8
static struct {
    float lp[8], amp, s[2][2], c[2][4];         /* filters; the level (faded) */
    float gust, gv, band, bv;                   /* wind: the gust, the band's place, their drift */
    float wave, wph, wlen;                      /* ocean: the wave's level, its phase, its length (s) */
    uint32_t nz2;                               /* a second noise: the right */
    int32_t dwait;                              /* rain: samples to the next drop */
    struct {
        float ph, inc, amp, dec, gl, gr;
    } d[NDROP];
} nz;
static inline float noise_r(void)
{
    nz.nz2 = nz.nz2 * 1664525u + 1013904223u;
    return (float)(int32_t)nz.nz2 * (1.0f / 2147483648.0f);
}
static void render_noise(uint32_t n)
{
    const int type = par[P_NZTYPE];
    const float soft = (float)par[P_NZSOFT] * 0.01f, move = (float)par[P_NZMOVE] * 0.01f,
                lvb = bg_lv >= 0.0f ? fm_clampf(bg_lv, 0.0f, 1.0f) : 0.5f,
                follow = 1.0f - move * (1.0f - lvb) * 0.85f,             /* with the breath */
                tgt = en_playing && !dance ? (float)(par[P_NZLVL] * par[P_NZLVL]) * 0.00006f * follow : 0.0f;
    /* (the groove: no noise; it fades, then costs nothing) */
    uint32_t j;
    int i;
    if (tgt <= 0.0f && nz.amp < 1e-6f) {
        nz.amp = 0.0f;
        return;
    }
    if (!nz.nz2)
        nz.nz2 = 0x9E3779B9u;
    if (type == 0) {                            /* white: two one-poles, closing with Soft */
        const float fc = 16000.0f * fm_exp2f(-3.9f * soft) * (0.75f + 0.25f * follow),
                    a = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR)), comp = 0.8f + 1.6f * soft;
        for (j = 0; j < n; j++) {
            nz.amp += (tgt - nz.amp) * 0.0005f;
            nz.lp[0] += (bnoise() - nz.lp[0]) * a;
            nz.lp[1] += (nz.lp[0] - nz.lp[1]) * a;
            nz.lp[2] += (noise_r() - nz.lp[2]) * a;
            nz.lp[3] += (nz.lp[2] - nz.lp[3]) * a;
            mixl[j] += nz.lp[1] * nz.amp * comp;
            mixr[j] += nz.lp[3] * nz.amp * comp;
        }
    } else if (type == 1) {                     /* rain: a hiss, and drops */
        const float fc = 9000.0f * fm_exp2f(-2.4f * soft), a = 1.0f - fm_expf(-FM_TWO_PI * fc * (1.0f / EN_SR)),
                    rate = (70.0f + 90.0f * follow) * (1.0f / EN_SR);   /* drops a second */
        int ndrop = 0;                          /* any drop ringing (else the drops' loop is skipped) */
        for (i = 0; i < NDROP; i++)
            if (nz.d[i].amp > 0.0005f)
                ndrop = 1;
        for (j = 0; j < n; j++) {
            float l, r, dl = 0.0f, dr = 0.0f;
            nz.amp += (tgt - nz.amp) * 0.0005f;
            nz.lp[4] += (bnoise() - nz.lp[4]) * a;   /* two poles: Soft darkens it properly */
            nz.lp[0] += (nz.lp[4] - nz.lp[0]) * a;
            nz.lp[5] += (noise_r() - nz.lp[5]) * a;
            nz.lp[2] += (nz.lp[5] - nz.lp[2]) * a;
            nz.lp[1] += (nz.lp[0] - nz.lp[1]) * 0.03f;   /* (a high-pass: what the one-pole leaves) */
            nz.lp[3] += (nz.lp[2] - nz.lp[3]) * 0.03f;
            l = (nz.lp[0] - nz.lp[1]) * (0.5f + 0.7f * soft);
            r = (nz.lp[2] - nz.lp[3]) * (0.5f + 0.7f * soft);
            if (--nz.dwait <= 0) {              /* a drop: the quietest voice; the next in 0 to 2 times the mean */
                int k = 0;
                ndrop = 1;
                nz.dwait = 1 + (int32_t)(2.0f * frand() / rate);
                for (i = 1; i < NDROP; i++)
                    if (nz.d[i].amp < nz.d[k].amp)
                        k = i;
                {
                    const float f = (1400.0f + 3600.0f * frand()) * (1.0f - 0.5f * soft), p = frand();
                    nz.d[k].ph = 0.0f;
                    nz.d[k].inc = f * (1.0f / EN_SR);
                    nz.d[k].amp = (0.2f + 0.8f * frand() * frand()) * (1.0f - 0.2f * soft);
                    nz.d[k].dec = fm_expf(-6.9f / ((0.004f + 0.009f * frand() + 0.006f * soft) * EN_SR));
                    nz.d[k].gl = 1.0f - p;
                    nz.d[k].gr = p;
                }
            }
            for (i = 0; i < NDROP && ndrop; i++)
                if (nz.d[i].amp > 0.0005f) {
                    const float x = sine(nz.d[i].ph) * nz.d[i].amp;
                    nz.d[i].ph += nz.d[i].inc;
                    nz.d[i].inc *= 1.00004f;    /* a drop rises a little as it rings */
                    if (nz.d[i].ph >= 1.0f)
                        nz.d[i].ph -= 1.0f;
                    nz.d[i].amp *= nz.d[i].dec;
                    dl += x * nz.d[i].gl;
                    dr += x * nz.d[i].gr;
                }
            mixl[j] += (l + dl * 0.6f) * nz.amp * 1.6f;
            mixr[j] += (r + dr * 0.6f) * nz.amp * 1.6f;
            rsend[j] += (l + r + (dl + dr) * 0.6f) * nz.amp * 0.4f;
        }
        for (i = 0; i < NDROP; i++)
            if (nz.d[i].amp <= 0.0005f)
                nz.d[i].amp = 0.0f;
    } else if (type == 2) {                     /* wind: a band, swept by gusts */
        float lp;
        nz.gv += (frand() - 0.5f) * 0.02f;      /* the gusts and the band: slow random walks */
        nz.gv *= 0.97f;
        nz.gust = fm_clampf(nz.gust + nz.gv * 0.05f, 0.25f, 1.0f);
        nz.bv += (frand() - 0.5f) * 0.02f;
        nz.bv *= 0.97f;
        nz.band = fm_clampf(nz.band + nz.bv * 0.04f, 0.0f, 1.0f);
        {
            const float f = (220.0f + 900.0f * nz.band * nz.gust) * (1.0f - 0.45f * soft), k = 0.55f + 0.9f * soft;
            svf_coefs(nz.c[0], f, k);
            svf_coefs(nz.c[1], f * 1.19f, k);
        }
        for (j = 0; j < n; j++) {
            float l, r;
            nz.amp += (tgt * (0.35f + 0.65f * nz.gust) - nz.amp) * 0.0003f;
            l = svf_bp(nz.c[0], nz.s[0], bnoise(), &lp);
            r = svf_bp(nz.c[1], nz.s[1], noise_r(), &lp);
            mixl[j] += l * nz.amp * 2.2f * (1.0f + 1.2f * soft);   /* (Soft narrows it: its level kept) */
            mixr[j] += r * nz.amp * 2.2f * (1.0f + 1.2f * soft);
            rsend[j] += (l + r) * nz.amp * 0.5f;
        }
    } else {                                    /* ocean: waves of low-passed noise */
        float lp, env;
        if (nz.wlen <= 0.0f)
            nz.wlen = 11.0f;
        nz.wph += (float)n / (nz.wlen * EN_SR);
        if (nz.wph >= 1.0f) {
            nz.wph -= 1.0f;
            nz.wlen = 9.0f + 4.0f * frand();
        }
        env = nz.wph < 0.4f ? nz.wph * 2.5f : 1.0f - (nz.wph - 0.4f) * (1.0f / 0.6f);   /* in, then the wash out */
        env = env * env * (3.0f - 2.0f * env);
        env = env * (1.0f - move) + lvb * move;  /* Move: the breath's own waves */
        nz.wave += (env - nz.wave) * 0.05f;
        {
            const float f = (180.0f + 1500.0f * nz.wave * fm_sqrtf(nz.wave)) * (1.0f - 0.5f * soft);
            svf_coefs(nz.c[0], f, 1.1f);
            svf_coefs(nz.c[1], f * 1.12f, 1.1f);
        }
        for (j = 0; j < n; j++) {
            float l, r;
            const float lv = (0.18f + 0.82f * nz.wave) *
                             (en_playing && !dance ? (float)(par[P_NZLVL] * par[P_NZLVL]) * 0.00006f : 0.0f);
            nz.amp += (lv - nz.amp) * 0.0005f;
            svf_bp(nz.c[0], nz.s[0], bnoise(), &l);
            svf_bp(nz.c[1], nz.s[1], noise_r(), &r);
            mixl[j] += l * nz.amp * 2.0f;
            mixr[j] += r * nz.amp * 2.0f;
            rsend[j] += (l + r) * nz.amp * 0.6f;
        }
        (void)lp;
    }
    for (i = 0; i < 8; i++)
        nz.lp[i] = fm_flush(nz.lp[i]);
    for (i = 0; i < 2; i++) {
        nz.s[i][0] = fm_flush(nz.s[i][0]);
        nz.s[i][1] = fm_flush(nz.s[i][1]);
    }
}

static void render_breath(uint32_t n);
/* ------------------------------------------------------------------ binaural --- */
/* Two pure tones, the carrier in the left ear and the carrier plus the beat in the right: in headphones the beat is
 * heard between them. The carrier and the beat glide when changed (a few seconds); in a hold (release, hold,
 * recovery) the beat sinks to 4 Hz, then returns. Movement: a slow swell of its level over 8 bars, and the carrier
 * drifting a few cents (both ears together, so the beat stays). Dry: a reverb would blur the ears together */
volatile float en_bin_beat;
static float bin_ph[2], bin_car = 528.0f, bin_beat = 6.0f, bin_amp, bin_lfo;
static void render_binaural(uint32_t n)
{
    const int lv = par[P_BINLVL];
    const int hold = bgw.kind == BG_RELEASE || bgw.kind == BG_HOLD || bgw.kind == BG_RECOVERY || bgw.kind == BG_CLOSE;
    const float car_t = BIN_CARRIER[(unsigned)par[P_BINCAR] < 11u ? par[P_BINCAR] : 8];
    float beat_t = BIN_BEAT[(unsigned)par[P_BINSTATE] < 7u ? par[P_BINSTATE] : 2], k = (float)n / EN_SR, amp_t, mv, inc0, inc1;
    uint32_t j;
    if (hold && beat_t > 4.0f)
        beat_t = 4.0f;
    bin_car += (car_t - bin_car) * fm_minf(k / 3.0f, 1.0f);
    bin_beat += (beat_t - bin_beat) * fm_minf(k / 4.0f, 1.0f);
    en_bin_beat = bin_beat;
    mv = (float)par[P_BINMOVE] * 0.01f;
    bin_lfo += k * breath_bpm / (60.0f * 32.0f);   /* 8 bars a turn */
    if (bin_lfo >= 1.0f)
        bin_lfo -= 1.0f;
    amp_t = en_playing && lv ? (float)lv * (float)lv * 0.000011f : 0.0f;   /* 50: about 24 dB under the music */
    amp_t *= 1.0f - mv * 0.65f * (0.5f - 0.5f * fm_cosf(FM_TWO_PI * bin_lfo));
    if (amp_t <= 0.0f && bin_amp < 1e-6f) {
        bin_amp = 0.0f;
        return;
    }
    {
        const float f = bin_car * (1.0f + 0.004f * mv * fm_sinf(FM_TWO_PI * bin_lfo * 2.0f));   /* a few cents' drift */
        inc0 = f * (1.0f / EN_SR);
        inc1 = (f + bin_beat) * (1.0f / EN_SR);
    }
    for (j = 0; j < n; j++) {
        bin_amp += (amp_t - bin_amp) * 0.0005f;
        mixl[j] += sine(bin_ph[0]) * bin_amp;
        mixr[j] += sine(bin_ph[1]) * bin_amp;
        bin_ph[0] += inc0;
        bin_ph[1] += inc1;
        if (bin_ph[0] >= 1.0f)
            bin_ph[0] -= 1.0f;
        if (bin_ph[1] >= 1.0f)
            bin_ph[1] -= 1.0f;
    }
}

/* where an LFO is (0..1): a breath (the inhale's top at the half), or so many of the breath's bars */
static float lfo_phase(int rate)
{
    if (rate <= 0) {
        if (bs_dir == BG_IN)
            return 0.5f * bs_x;
        if (bs_dir == BG_OUT)
            return 0.5f + 0.5f * bs_x;
        return bs_dir == BG_HELD ? (bs_x < 0.0f ? 0.0f : lfo_pad.p) : 0.0f;
    } else {
        static const float BARS[8] = {0.0f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f};
        const float pos = ((float)sixteenth + (float)pulse * (1.0f / 6.0f)) * (1.0f / 16.0f) / BARS[rate & 7];
        return pos - (float)(int)pos;
    }
}
static float lfo_run(lfo_t *l, int rate, int shape, int depth)
{
    const float p = lfo_phase(rate), was = l->p;
    float v;
    if (p < was - 0.5f) {                       /* a new cycle: Random's and Drift's next values */
        l->r0 = l->r1;
        l->r1 = frand() * 2.0f - 1.0f;
    }
    l->p = p;
    switch (shape) {
    case 1: v = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;   /* triangle */
    case 2: v = 2.0f * p - 1.0f; break;                                 /* saw */
    case 3: v = p < 0.5f ? 1.0f : -1.0f; break;                         /* square */
    case 4: v = l->r1; break;                                           /* random: a new value each cycle */
    case 5: v = l->r0 + (l->r1 - l->r0) * (0.5f - 0.5f * fm_cosf(FM_PI * p)); break;   /* drift: smoothly between */
    default: v = -fm_cosf(FM_TWO_PI * p); break;                        /* sine: low at the start, high at the half */
    }
    l->out += (v * (float)depth * 0.01f - l->out) * 0.25f;   /* a little smoothing: no clicks on the square */
    return l->out;
}
static void lfos(void)
{
    const float a = lfo_run(&lfo_pad, par[P_PLRATE], par[P_PLSHAPE], par[P_PLDEPTH]),
                b = lfo_run(&lfo_dr, par[P_DLRATE], par[P_DLSHAPE], par[P_DLDEPTH]);
    const int pd = par[P_PLDEST], dd = par[P_DLDEST];
    en_lfo[0] = a;
    en_lfo[1] = b;
    pad_lfo_filter = pd == 0 ? 2.0f * a : 0.0f;                  /* +-2 octaves */
    pad_lfo_level = pd == 1 ? 1.0f - 0.35f * (fm_fabsf(a) - a) - 0.2f * fm_fabsf(a) : 1.0f;
    pad_lfo_pan = pd == 2 ? a : 0.0f;
    pad_pitch = pd == 3 ? fm_exp2f(a * (30.0f / 1200.0f)) : 1.0f;   /* +-30 cents */
    dr_lfo_cut = dd == 0 ? 1.6f * b : 0.0f;                      /* +-1.6 octaves */
    dr_lfo_pitch = dd == 1 ? fm_exp2f(b * (25.0f / 1200.0f)) : 1.0f;
    dr_lfo_level = dd == 2 ? 1.0f - 0.35f * (fm_fabsf(b) - b) - 0.2f * fm_fabsf(b) : 1.0f;
    dr_lfo_drive = dd == 3 ? 1.2f * b : 0.0f;
}

static void render_noise(uint32_t n);
static void render_chunk(int32_t *out, uint32_t n, float gain)
{
    uint32_t j;
    const float rg = rev_send * rev_in_gain * (1.0f - 0.25f * arcm), eg = echo_send;
    for (j = 0; j < n; j++)
        mixl[j] = mixr[j] = rsend[j] = esend[j] = 0.0f;
    lfos();
    render_pad(n);
    render_bass(n);
    render_noise(n);
    render_bells(n);
    render_sym(n);
    render_drums(n);
    if (dance)
        render_xdrums(n);
    render_breath(n);
    render_binaural(n);
    gain *= tide_music;
    for (j = 0; j < n; j++) {
        float wl, wr, l, r, el, er, xl, xr;
        echoes(esend[j] * eg, &el, &er, &xl, &xr);
        reverb((rsend[j] * rg + (el + er + xl + xr) * 0.35f * rev_send) * 0.8f, &wl, &wr);
        l = (mixl[j] + 0.75f * el + 0.3f * xl + 1.3f * wl) * 0.36f * gain;
        r = (mixr[j] + 0.75f * er + 0.3f * xr + 1.3f * wr) * 0.36f * gain;
        out[2 * j] = (int32_t)(fm_tanhf(l) * 8300000.0f);
        out[2 * j + 1] = (int32_t)(fm_tanhf(r) * 8300000.0f);
    }
}

/* ------------------------------------------------- the breath's sound: Ocean, Voice --- */
/* Ocean: noise through a low-pass that opens as the breath comes in and closes as it goes, a wave on the inhale
 * and its wash on the exhale, low and quiet through a hold. Voice: a breath, after Casey's own (a recording of his
 * 4/4, 2026-12-11): in through the nose, a bright hiss (most of it about 3 kHz) with a clear start that eases off;
 * out through the mouth, a darker "haa" (about 0.7 and 1.15 kHz), louder, from its start straight down to nothing.
 * Both are noise shaped by the breath, so they follow any pattern from 4/8 to .5/.5 */
static float bn_s[12], bn_amp, bn_tgt, bn_k, bn_ex;   /* filter states; level now, wanted, smoothing; out's share */
static float bn_c[4][4];                              /* coefficients: ocean L, R; voice in; voice out (two) */
static float bn_c2[4];
static float bn_wob, bn_wobt;                         /* the ocean's slow unevenness */

static uint32_t bn_seed = 0x2545F491u;             /* its own noise: the garden's chances stay as they were */
static inline float bnoise(void)               /* (declared above pad_bus) */
{
    bn_seed = bn_seed * 1664525u + 1013904223u;
    return (float)(int32_t)bn_seed * (1.0f / 2147483648.0f);
}


/* the breath's loudness, from Casey's own 4/4 (a recording, 2026-12-11; 33 points through the inhale, 33 through the
 * exhale, the exhale's peak 1): a quick onset in, thinning as the lungs fill; the exhale loudest at its start, falling
 * almost by steps as the air runs out. Stretched to the pattern: a 4/8 exhale is the same breath, slower */
static const float BR_IN[33] = {0.000f, 0.240f, 0.264f, 0.242f, 0.222f, 0.211f, 0.209f, 0.204f, 0.194f, 0.186f,
                                0.173f, 0.172f, 0.173f, 0.153f, 0.150f, 0.138f, 0.133f, 0.130f, 0.118f, 0.119f,
                                0.117f, 0.109f, 0.108f, 0.103f, 0.107f, 0.095f, 0.084f, 0.077f, 0.070f, 0.068f,
                                0.062f, 0.050f, 0.000f};
static const float BR_OUT[33] = {0.000f, 1.000f, 0.953f, 0.976f, 0.915f, 0.782f, 0.738f, 0.731f, 0.676f, 0.608f,
                                 0.611f, 0.606f, 0.535f, 0.529f, 0.503f, 0.486f, 0.478f, 0.405f, 0.367f, 0.387f,
                                 0.380f, 0.331f, 0.340f, 0.295f, 0.262f, 0.222f, 0.200f, 0.178f, 0.144f, 0.122f,
                                 0.118f, 0.058f, 0.000f};
static float br_tab(const float *t, float x)
{
    float p = fm_clampf(x, 0.0f, 1.0f) * 32.0f;
    int i = (int)p;
    if (i >= 32)
        return t[32];
    return t[i] + (t[i + 1] - t[i]) * (p - (float)i);
}

/* each breath a little its own, as a person's: its loudness within about 1.5 dB, its colour within about 8% */
static float bn_var = 1.0f, bn_varf = 1.0f, bn_env;
static int bn_dir_was;
static uint32_t bv_seed = 0x2545F491u;              /* its own dice: the music's stay as they were */
static float bvrand(void)
{
    bv_seed = bv_seed * 1664525u + 1013904223u;
    return (float)(bv_seed >> 8) * (1.0f / 16777216.0f);
}
static float bn_kv = 1.0f, bn_mix_lp, bn_comp = 1.0f;   /* Focus: the bands' width, the soft body's share, the level kept */

static void breath_sound_step(void)                  /* once a chunk, after breath_step */
{
    const int snd = par[P_BSOUND];
    const float lvl = (float)par[P_BSLEVEL] * (float)par[P_BSLEVEL] * 0.000053f * tide;  /* a gentle curve: halfway
                                                                                         * (in dB) between the first
                                                                                         * level and the quietest */
    /* Focus (the Breathing page): up, the sound narrows into a resonant band, more present; down, it opens wide and
     * soft, with more of its body */
    const float fo = (float)par[P_AIR] * 0.01f;
    float x = bs_x, env = 0.0f;
    bn_kv = 1.6f - 1.3f * fo;
    bn_mix_lp = 0.4f * (1.0f - fo);
    bn_comp = (0.8f + 0.4f * fo) * fm_powf(bn_kv * (1.0f / 0.95f), 0.3f);   /* sharper is a little louder: present */
    if (bs_dir == BG_IN && bn_dir_was != BG_IN) {    /* a new breath */
        bn_var = 0.8f + 0.4f * bvrand();
        bn_varf = 0.92f + 0.16f * bvrand();
    }
    bn_dir_was = bs_dir;
    bn_tgt = 0.0f;
    if (bs_dir == BG_IN)
        env = br_tab(BR_IN, x) * 1.25f;
    else if (bs_dir == BG_OUT)
        env = br_tab(BR_OUT, x);
    bn_env = env;
    if (snd == 1 && bg_lv >= 0.0f) {                 /* Ocean: a wave in on the inhale, its wash out */
        float lv = fm_clampf(bg_lv, 0.0f, 1.0f), f;
        if ((bn_wobt -= 1.0f) <= 0.0f) {
            bn_wob = 0.75f + 0.5f * frand();
            bn_wobt = 40.0f + 80.0f * frand();
        }
        f = (160.0f + 1250.0f * lv * fm_sqrtf(lv)) * (0.85f + 0.3f * bn_wob) * (0.8f + 0.5f * fo);   /* dark, far off */
        svf_coefs(bn_c[0], f, 1.1f - 0.6f * fo);
        svf_coefs(bn_c[1], f * 1.12f, 1.1f - 0.6f * fo);
        bn_tgt = (0.15f + 0.85f * lv * fm_sqrtf(lv)) * 1.6f * bn_var * (1.25f - 0.4f * fo);   /* the resonance
                                                                         * lifts it: kept about level */
        bn_k = 0.0015f;
    } else if (snd == 2) {                           /* Voice: the recording's loudness; a hiss in, a "haa" out */
        bn_tgt = env * 1.3f * bn_var;
        bn_ex = bs_dir == BG_OUT ? 1.0f : bs_dir == BG_IN ? 0.0f : bn_ex;
        svf_coefs(bn_c[2], 2500.0f * bn_varf, bn_kv * 0.9f);
        /* the mouth's colour falls with the air (the band lower and darker as the exhale empties) */
        svf_coefs(bn_c[3], 650.0f * bn_varf * (0.85f + 0.15f * env), bn_kv * 0.5f);
        svf_coefs(bn_c2, 1050.0f * bn_varf * (0.85f + 0.15f * env), bn_kv * 0.6f);
        bn_k = 0.004f;
    } else if (snd == 3) {                           /* Noise: plain air with the recording's loudness, in brighter */
        const float f = (bs_dir == BG_IN ? 1800.0f : 1100.0f * (0.8f + 0.2f * env)) * bn_varf;
        bn_tgt = env * 4.5f * bn_var;
        svf_coefs(bn_c[0], f, bn_kv * 1.3f);
        svf_coefs(bn_c[1], f * 1.07f, bn_kv * 1.3f);
        bn_k = 0.004f;
    }
    bn_tgt *= lvl * pad_gain;
}

static inline float svf_bp(const float *c, float *st, float x, float *lp)   /* TPT SVF: band-pass, and low-pass */
{
    float v3 = x - st[1], v1 = c[0] * st[0] + c[1] * v3, v2 = st[1] + c[1] * st[0] + c[2] * v3;
    st[0] = 2.0f * v1 - st[0];
    st[1] = 2.0f * v2 - st[1];
    *lp = v2;
    return v1;
}

static void render_breath(uint32_t n)
{
    const int snd = par[P_BSOUND];
    uint32_t j;
    if (!snd || (bn_amp < 1e-5f && bn_tgt < 1e-5f)) {
        bn_amp = 0.0f;
        return;
    }
    for (j = 0; j < n; j++) {
        float l, r, lp;
        bn_amp += (bn_tgt - bn_amp) * bn_k;
        if (snd == 1) {                              /* Ocean: two low-passed noises, a little apart: width */
            svf_bp(bn_c[0], bn_s, bnoise(), &l);
            svf_bp(bn_c[1], bn_s + 2, bnoise(), &r);
            l *= bn_amp;
            r *= bn_amp;
            rsend[j] += (l + r) * 0.9f;               /* most of it in the plate: atmosphere */
            l *= 0.45f;
            r *= 0.45f;
        } else if (snd == 3) {                       /* Noise: two band-passed noises, a little apart */
            float bl = svf_bp(bn_c[0], bn_s, bnoise(), &lp) * bn_comp, ll = lp;
            float br = svf_bp(bn_c[1], bn_s + 2, bnoise(), &lp) * bn_comp;
            l = (bl + ll * bn_mix_lp) * bn_amp;
            r = (br + lp * bn_mix_lp) * bn_amp;
            rsend[j] += (l + r) * 0.4f;
            l *= 0.5f;
            r *= 0.5f;
        } else {
            float x = bnoise(), in, out, b1, b2;
            in = svf_bp(bn_c[2], bn_s + 4, x, &lp) * 1.1f * bn_comp + lp * (0.1f + bn_mix_lp);   /* the nose: a hiss */
            b1 = svf_bp(bn_c[3], bn_s + 6, x, &lp);
            b2 = svf_bp(bn_c2, bn_s + 8, x, &lp);
            out = ((b1 + 0.7f * b2) * bn_comp + (0.15f + bn_mix_lp) * lp) * 1.2f;               /* the mouth: "haa" */
            l = (in * (1.0f - bn_ex) + out * bn_ex) * bn_amp;
            rsend[j] += l * 0.5f;                    /* into the room with the music */
            l *= 0.55f;
            r = l;
        }
        {
            const float pg = pump_a + (pump_b - pump_a) * (float)j / (float)n;   /* Pump: the breath ducks too */
            mixl[j] += l * pg;
            mixr[j] += r * pg;
        }
    }
    for (j = 0; j < 12; j++)
        bn_s[j] = fm_flush(bn_s[j]);
}

/* the arc: a slow tide, minutes long, between sparse (-1) and full (+1); Motion sets how far it goes */
static float arc, arc_tgt;
static uint32_t arc_left;

/* the breath, once a chunk: where the session (or the pattern) is, to the sample, from the clock's pulses */
static void breath_step(void)
{
    float pos, frac = 0.0f;
    int i;
    if (!en_ext && en_playing && step_len > 0.0f)
        frac = fm_clampf(1.0f - pulse_left / (step_len * (1.0f / 6.0f)), 0.0f, 1.0f);
    pos = bg_pulses ? ((float)(bg_pulses - 1u) + frac) * (1.0f / 6.0f) : 0.0f;   /* sixteenths */
    en_bg_breaths = -1;
    if (bg_template(par[P_SESSION])) {
        bg_locate(par[P_SESSION], pos + bg_skip, &bgw);
        if (gr_end && bgw.kind != BG_ROUND && bgw.kind != BG_DROPIN)
            gr_end = 0;                         /* nothing to end */
        if (gr_end && (int32_t)bgw.step * 4096 + bgw.breath != gr_last && gr_last >= 0) {
            float to = bg_next_start(par[P_SESSION], pos + bg_skip, BG_RELEASE);   /* at the bottom: its release */
            if (to > pos + bg_skip) {
                bg_skip = to - pos;
                bg_locate(par[P_SESSION], pos + bg_skip, &bgw);
            }
            gr_end = 0;
        }
        gr_last = (int32_t)bgw.step * 4096 + bgw.breath;
        en_bg_breaths = (int16_t)bgw.breaths_left;
    } else if (gr_phase == GR_ARRIVE) {         /* Endless: music only, then round 1 on the line */
        bg_pattern(BG_PFREE, pos, &bgw);
        bgw.kind = BG_ARRIVAL;
        bgw.round = 1;
        bgw.left = (gr_until - pos) * (1.0f / 16.0f);
        gr_end = 0;
        if (pos >= gr_until) {
            gr_phase = GR_ROUND;
            gr_count = 0;
            gr_last = -1;
            bg_pat = pat_want();
            bg_origin = gr_until;
            bg_switch = -1.0f;
        }
    } else if (gr_phase == GR_CLOSE) {
        bg_pattern(BG_PFREE, pos, &bgw);
        bgw.kind = BG_CLOSE;
        bgw.step = 4000;
        bgw.in_step = pos - gr_t0;
        bgw.step_len = (float)BG_CLOSE_BARS * 16.0f;
        bgw.round = (uint8_t)gr_round;
        if (bgw.in_step >= bgw.step_len) {      /* closed: the break, to an 8-bar line */
            gr_t0 += bgw.step_len;
            gr_until = gr_t0 + (float)BREAK_BARS[(unsigned)par[P_BBREAK] < 5u ? par[P_BBREAK] : 0] * 16.0f;
            gr_until = 128.0f * (float)(int)((gr_until + 127.999f) * (1.0f / 128.0f));
            gr_phase = GR_BREAK;
        }
    } else if (gr_phase == GR_BREAK) {
        bg_pattern(BG_PFREE, pos, &bgw);
        bgw.kind = BG_BREAK;
        bgw.round = (uint8_t)gr_round;
        bgw.left = (gr_until - pos) * (1.0f / 16.0f);  /* bars to the next round */
        gr_end = 0;
        if (pos >= gr_until) {                  /* the next round, from the line */
            gr_phase = GR_ROUND;
            gr_round = gr_round < 255 ? gr_round + 1 : 255;
            gr_count = 0;
            gr_last = -1;
            bg_pat = pat_want();
            bg_origin = gr_until;
            bg_switch = -1.0f;
        }
    } else {
        if (pat_want() != bg_pat && bg_switch < 0.0f) {      /* asked for: when does it take over */
            float len = (BG_PAT_IN[bg_pat] + BG_PAT_OUT[bg_pat]) * 4.0f, d = pos - bg_origin;
            if (len <= 0.0f)
                len = 16.0f, d = pos;                       /* from Free: the next bar */
            bg_switch = pos - d + len * (float)(int)((d + len - 0.001f) / len);
            if (d - (bg_switch - len - (pos - d)) < 1.0f && bg_switch - len >= pos - d)
                bg_switch -= len;                   /* asked just after the bottom (a sixteenth's grace): now, from there */
            if (bg_switch < pos - 1.0f)
                bg_switch = pos;
        }
        if (bg_switch >= 0.0f && pos >= bg_switch) {
            bg_pat = pat_want();
            bg_origin = bg_switch;
            bg_switch = -1.0f;
        }
        bg_pattern(bg_pat, pos - bg_origin, &bgw);
        bgw.bar = pos * (1.0f / 16.0f);
        if (bg_pat == BG_PFREE) {
            gr_end = 0;
        } else {
            const int nb = ROUND_BREATHS[(unsigned)par[P_BROUND] < 10u ? par[P_BROUND] : 0];
            int32_t key = (int32_t)(bg_origin * 4.0f) + bgw.breath * 7;
            bgw.round = (uint8_t)gr_round;
            if (key != gr_last) {               /* a new breath: count it; the round's end comes at a bottom */
                gr_last = key;
                gr_count++;
                if (gr_end || (nb && gr_count > nb)) {
                    gr_phase = GR_CLOSE;
                    gr_t0 = bg_origin + (float)bgw.breath * (BG_PAT_IN[bg_pat] + BG_PAT_OUT[bg_pat]) * 4.0f;
                    gr_end = 0;
                    bg_pattern(BG_PFREE, pos, &bgw);
                    bgw.kind = BG_CLOSE;
                    bgw.step = 4000;
                    bgw.in_step = pos - gr_t0;
                    bgw.step_len = (float)BG_CLOSE_BARS * 16.0f;
                    bgw.round = (uint8_t)gr_round;
                }
            }
            if (gr_phase == GR_ROUND && nb)
                en_bg_breaths = (int16_t)(nb - gr_count + 1);
        }
    }
    bg_lv = en_playing ? bg_level(&bgw, bg_shape) : -1.0f;
    {                                           /* the tide: full at a round's start and end, an ebb between */
        static const float TIDE_BARS[5] = {32.0f, 8.0f, 16.0f, 32.0f, 64.0f};
        const float depth = (float)par[P_BLDEPTH] * 0.01f;
        float u = -1.0f;
        if (bgw.kind == BG_ROUND || bgw.kind == BG_DROPIN) {
            int r = par[P_BLFO];
            if (r == 0 && bgw.round_len > 0.0f)
                u = bgw.round_pos / bgw.round_len;
            else {
                float len = TIDE_BARS[(unsigned)r < 5u ? r : 0] * 16.0f;
                float p = bgw.round_len > 0.0f ? bgw.round_pos : bgw.in_step;   /* from the round's (pattern's) start */
                u = p / len - (float)(int)(p / len);
            }
        }
        tide = u < 0.0f ? 1.0f : 1.0f - depth * 0.5f * (1.0f - fm_cosf(2.0f * FM_PI * u));
        tide_music = par[P_BLTGT] ? 1.0f - 0.4f * (1.0f - tide) : 1.0f;      /* the music moves less: 40% */
        if (!par[P_BSOUND])                     /* the pad is the breath: its dip ebbs and flows */
            bg_floor = bg_peak * (1.0f - bg_dip * (0.25f + 0.75f * tide));
    }
    {
        float beats;
        bs_dir = en_playing ? bg_phase(&bgw, &bs_x, &beats) : BG_FREE;
        bs_secs = beats * 60.0f / (breath_bpm > 1.0f ? breath_bpm : 60.0f);
        en_bg_hold = bs_dir == BG_HELD ? bs_secs * (1.0f - bs_x) : -1.0f;   /* the hold's countdown */
    }
    bg_rhythm = (par[P_SESSION] <= 0 && bg_pat == BG_PFREE) || bgw.kind == BG_ROUND;   /* (Endless: rounds only) */
    dark += ((bgw.kind == BG_BREAK || bgw.kind == BG_SPACE ? 1.0f : 0.0f) - dark) * 0.0015f;   /* ~4 s */
    en_bg_ending = (uint8_t)gr_end;
    {                                           /* Pump: ducked on each beat, back over 60% of it (a sidechain) */
        const float amt = (float)par[P_PUMP] * 0.01f, bl = dance ? 2.0f : 4.0f;
        float ph = pos / bl - (float)(int)(pos / bl), x = 1.0f - fm_minf(ph * (1.0f / 0.6f), 1.0f);
        pump_a = pump_b;
        pump_b = en_playing ? 1.0f - 0.85f * amt * x * x : 1.0f;
    }
    if (bg_lv >= 0.0f) {
        int32_t c = (int32_t)bgw.step * 4096 + bgw.breath;
        if (c != bg_count) {                    /* a new breath: the voices take the chord's notes */
            bg_count = c;
            for (i = 0; i < EN_NPAD; i++)
                if (!pad[i].hand)
                    pad_breathe(&pad[i], i);
        }
    } else {
        bg_count = -1;
    }
    en_bg_kind = bgw.kind;
    en_bg_pat = bgw.pat;
    en_bg_round = bgw.round;
    en_bg_bar = bgw.bar;
    en_bg_left = bgw.left;
    en_bg_level = bg_lv;
    en_bg_tide = tide;
    en_bg_dir = (uint8_t)bs_dir;
}

static void control(uint32_t n)                 /* once a chunk: the slow things */
{
    int i;
    breath_step();
    breath_sound_step();
    mods_step(n);
    heads_step(n);
    if (arc_left <= n) {
        float r = frand() * 2.0f - 1.0f;
        arc_tgt = r * (0.6f + 0.4f * frand()) + (r > 0.0f ? 0.25f : -0.25f);   /* away from the middle */
        arc_left = (uint32_t)((50.0f + 100.0f * frand()) * EN_SR);
    } else {
        arc_left -= n;
    }
    if (en_playing)
        arc += (fm_clampf(arc_tgt, -1.0f, 1.0f) - arc) * (float)n * (1.0f / (35.0f * EN_SR));
    arcm = arc * motion;
    en_arc = arcm;
    pl_decay += ((en_frozen ? 0.9995f : pl_decay_t) - pl_decay) * 0.002f;
    pl_dd2 = fm_clampf(pl_decay + 0.15f, 0.25f, 0.5f);
    rev_in_gain += ((en_frozen ? 0.0f : 1.0f) - rev_in_gain) * 0.01f;
    if (en_playing && !en_frozen && !change_pending && !dance) {   /* the dance paces: no drift; the chords move
                                                                     * between rounds (Journey's Rounds) or by hand */
        drift_left -= (float)n;
        if (!fifth_done && drift_left < 0.5f * drift_total) {
            fifth_done = 1;                      /* halfway: the bass may lean on the fifth */
            if (frand() < (float)par[P_FIFTH] * 0.01f && chord_nt >= 3)
                bass_to(chord_pcs[2]);
        }
        if (drift_left <= 0.0f)
            change_pending = 1;
    }
    en_drift = drift_total > 0.0f ? 1.0f - fm_clampf(drift_left / drift_total, 0.0f, 1.0f) : 0.0f;
    for (i = 0; i < EN_NLOOP; i++)
        en_loop_glow[i] *= 0.985f;
    for (i = 0; i < EN_NDRUM; i++)
        en_drum_glow[i] *= 0.95f;
}

void en_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    const float gain = (float)gain_q12 * (1.0f / 4096.0f) * 2.0f;
    drain();
    clk_now += n;
    if (en_ext && ++ext_age > 100u) {
        en_ext = 0;
        ext_lost();
    }
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        int timed = en_playing && !en_ext;
        if (timed) {
            if (pulse_left <= 0.0f) {
                clock_pulse();
                pulse_left += step_len * (1.0f / 6.0f);
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
        }
        if (k > n)
            k = n;
        {
            int32_t w = drums_wait();            /* a swung hit lands on its sample */
            if (w > 0 && (uint32_t)w < k)
                k = (uint32_t)w;
        }
        if (timed)
            pulse_left -= (float)k;
        control(k);
        render_chunk(out, k, gain);
        drums_wait_step((int32_t)k);
        xd_wait_step((int32_t)k);
        out += 2 * k;
        n -= k;
    }
}
